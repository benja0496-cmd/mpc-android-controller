package be.abracadabja.mpc;

import android.bluetooth.*;
import android.bluetooth.le.*;
import android.content.Context;
import android.os.Handler;
import android.os.HandlerThread;
import android.os.ParcelUuid;
import android.os.SystemClock;
import java.util.UUID;

/** Bluetooth MIDI en peripherique : le telephone s'annonce, la MPC se connecte a lui. Tout tourne sur un seul fil. */
final class Liaison {
    interface Suivi { void change(); void note(String s); void recuBle(byte[] d); void recuUsb(byte[] d, int o, int n); void parti(); }

    private static final UUID SVC = UUID.fromString("03B80E5A-EDE8-4B33-A751-6CE34EC4C700");
    private static final UUID CHR = UUID.fromString("7772E5DB-3868-4112-A1A9-F2669D106BF3");
    private static final UUID CCCD = UUID.fromString("00002902-0000-1000-8000-00805f9b34fb");
    /** Quand aucune activite n'ecoute (application fermee, service en marche). */
    static final Suivi MUET = new Suivi() { public void change() { } public void note(String s) { android.util.Log.i("MPCControleur", s); }
        public void recuBle(byte[] d) { } public void recuUsb(byte[] d, int o, int n) { } public void parti() { } };
    private static Liaison seule;
    /** Une seule liaison pour toute l'application : elle survit a la fermeture de l'ecran. */
    static synchronized Liaison prendre(Context c) { if (seule == null) seule = new Liaison(c.getApplicationContext()); return seule; }

    private static final long PAUSE = 4000;       // la MPC doit d'abord voir partir l'ancien port

    volatile String etat = "Bluetooth : démarrage", detail = "";
    volatile int niveau;
    volatile boolean rapide;
    volatile float attente;                       // ms entre l'envoi et l'accuse de la pile Bluetooth (moyenne)

    private final Context ctx; volatile Suivi suivi = MUET; private final android.content.SharedPreferences memo;
    private final BluetoothManager bm; private final BluetoothAdapter ad;
    private final HandlerThread fil = new HandlerThread("ble", android.os.Process.THREAD_PRIORITY_URGENT_AUDIO);
    final Handler h;
    private volatile BluetoothGattServer srv; private BluetoothGattCharacteristic chr;
    private BluetoothLeAdvertiser adv; private AdvertiseCallback advCb;
    private volatile BluetoothDevice mpc; private BluetoothGatt client;
    private BluetoothDevice lien; private boolean trouve; private int reprises; private long livres;     // lien : la MPC, connectee mais peut-etre sans MIDI
    private boolean occupe, avecNom = true, devant = true; private long parti; volatile int mtu = 23;

    private Liaison(Context c) {
        ctx = c; memo = c.getSharedPreferences("liaison", 0);
        bm = (BluetoothManager) c.getSystemService(Context.BLUETOOTH_SERVICE);
        ad = bm == null ? null : bm.getAdapter();
        fil.start(); h = new Handler(fil.getLooper());
        c.registerReceiver(new android.content.BroadcastReceiver() { @Override public void onReceive(Context x, android.content.Intent i) {
            int e = i.getIntExtra(BluetoothAdapter.EXTRA_STATE, 0);           // eteint : affiche l'etat et libere tout ; rallume : tout remettre
            if (e == BluetoothAdapter.STATE_ON || e == BluetoothAdapter.STATE_OFF) demarrer(); } }, new android.content.IntentFilter(BluetoothAdapter.ACTION_STATE_CHANGED));
    }
    BluetoothAdapter adaptateur() { return ad; }
    boolean active() { return mpc != null; }

    private void dire(int n, String e, String d) { niveau = n; etat = e; detail = d; suivi.note(e + (d.length() > 0 ? " - " + d : "")); suivi.change(); }

    private final Runnable demarrer = new Runnable() { public void run() {
        try { ouvrir(); } catch (RuntimeException e) { dire(2, "Bluetooth : erreur", "" + e); } } };
    private final Runnable fermer = new Runnable() { public void run() { fermer(); } };
    private final Runnable annoncer = new Runnable() { public void run() {
        try { annoncer(); } catch (RuntimeException e) { dire(2, "Annonce : erreur", "" + e); } } };
    private final Runnable garde = new Runnable() { public void run() {       // accuse jamais recu : ne pas rester bloque
        if (occupe) { occupe = false; suivi.note("Envoi sans accusé, reprise"); suivi.parti(); } } };

    void demarrer() { h.removeCallbacks(demarrer); h.post(demarrer); }
    /** Coupe et se remontre, sans retirer le service MIDI : la MPC ne doit jamais trouver le telephone sans lui. */
    void relancer() { h.post(new Runnable() { public void run() {
        if (srv == null) { demarrer.run(); return; }
        BluetoothDevice d = mpc != null ? mpc : lien;
        if (d == null && advCb != null) { suivi.note("Déjà visible : rien à relancer (l'adresse doit rester la même)"); return; }
        suivi.note("Relance demandée");
        if (d != null) try { srv.cancelConnection(d); } catch (RuntimeException e) { suivi.note("" + e); }
        taire(); partie("relance"); } }); }
    /** Application a l'ecran ou non : l'annonce ne sert qu'a l'ecran, le service MIDI reste dans tous les cas. */
    void devant(final boolean oui) { h.post(new Runnable() { public void run() {
        if (devant == oui) return; devant = oui;
        if (mpc != null || srv == null) return;
        h.removeCallbacks(cacher); if (oui) annoncer.run(); else h.postDelayed(cacher, 600000); } }); }     // rester visible 10 min : chaque arret change l'adresse
    private final Runnable cacher = new Runnable() { public void run() { if (!devant && mpc == null) taire(); } };
    /** Ce que la MPC a fait, en clair. */
    String resume() {
        BluetoothDevice d = mpc != null ? mpc : lien; if (d == null) return "";
        String a = "?"; try { int b = d.getBondState(); a = b == BluetoothDevice.BOND_BONDED ? "oui" : b == BluetoothDevice.BOND_BONDING ? "en cours" : "non"; } catch (RuntimeException e) { /* sans importance */ }
        return "Associé : " + a + "   MIDI trouvé : " + (trouve ? "oui" : "non") + "|Relances : " + reprises + "   Livrés : " + livres;
    }
    /** Couper la liaison d'abord : retirer le service pendant qu'elle est ouverte ferait oublier le MIDI a la MPC. */
    void quitter() { h.removeCallbacks(demarrer); h.post(new Runnable() { public void run() {
        BluetoothDevice d = mpc != null ? mpc : lien; taire();
        if (srv == null || d == null) { fermer(); return; }
        try { srv.cancelConnection(d); } catch (RuntimeException e) { suivi.note("" + e); }
        h.postDelayed(fermer, 1000); } }); }
    boolean ouverte() { return srv != null; }
    /** « Quitter » est un choix : ne pas revenir tout seul au prochain demarrage du telephone. */
    void arret(boolean oui) { memo.edit().putString("arret", oui ? "1" : "").apply(); }
    boolean arretVoulu() { return "1".equals(memo.getString("arret", "")); }

    private void ouvrir() {
        fermer();
        if (ad == null) { dire(2, "Pas de Bluetooth sur ce téléphone", ""); return; }
        if (!ad.isEnabled()) { dire(2, "Bluetooth éteint", "Allume-le, l'application reprendra toute seule"); return; }
        adv = ad.getBluetoothLeAdvertiser();
        suivi.note("Mode périphérique : " + (adv != null ? "OUI" : "NON") + ", annonces multiples : " + (ad.isMultipleAdvertisementSupported() ? "oui" : "non"));
        if (adv == null) { dire(2, "Mode périphérique : NON", "Essaie le câble USB"); return; }
        servi = false; srv = bm.openGattServer(ctx, retour);
        if (srv == null) { dire(2, "Serveur Bluetooth refusé", "Touche RELANCER"); return; }
        if (!ajouter()) dire(2, "Service MIDI refusé", "Touche RELANCER");       // sinon : suite dans onServiceAdded
    }
    private boolean servi, revient; private int departs;
    private boolean ajouter() {
        BluetoothGattService s = new BluetoothGattService(SVC, BluetoothGattService.SERVICE_TYPE_PRIMARY);
        chr = new BluetoothGattCharacteristic(CHR,
                BluetoothGattCharacteristic.PROPERTY_READ | BluetoothGattCharacteristic.PROPERTY_WRITE_NO_RESPONSE | BluetoothGattCharacteristic.PROPERTY_NOTIFY,
                BluetoothGattCharacteristic.PERMISSION_READ | BluetoothGattCharacteristic.PERMISSION_WRITE);
        chr.addDescriptor(new BluetoothGattDescriptor(CCCD, BluetoothGattDescriptor.PERMISSION_READ | BluetoothGattDescriptor.PERMISSION_WRITE));
        s.addCharacteristic(chr);
        return srv.addService(s);
    }

    private void fermer() {
        h.removeCallbacks(annoncer); h.removeCallbacks(garde);
        taire(); lienNormal();
        BluetoothGattServer s = srv; BluetoothDevice d = mpc;
        srv = null; mpc = null; lien = null; occupe = false; mtu = 23; h.removeCallbacks(reprise); h.removeCallbacks(chercher);
        if (s != null) try { if (d != null) s.cancelConnection(d); s.close(); } catch (RuntimeException e) { suivi.note("" + e); }
        dire(0, "Bluetooth : préparation", "");
    }

    private void taire() {
        if (adv != null && advCb != null) try { adv.stopAdvertising(advCb); } catch (RuntimeException e) { suivi.note("" + e); }
        advCb = null;
    }
    private void annoncer() {
        if (srv == null || adv == null || mpc != null || !devant && advCb == null && !revient) return;
        revient = false;
        if (advCb != null) return;                                  // deja visible : recommencer donnerait une nouvelle adresse, la MPC s'y perd
        departs++; suivi.note("Annonce n° " + departs);
        AdvertiseSettings p = new AdvertiseSettings.Builder().setAdvertiseMode(AdvertiseSettings.ADVERTISE_MODE_LOW_LATENCY)
                .setTxPowerLevel(AdvertiseSettings.ADVERTISE_TX_POWER_HIGH).setConnectable(true).setTimeout(0).build();
        AdvertiseData d = new AdvertiseData.Builder().addServiceUuid(new ParcelUuid(SVC)).build();
        AdvertiseData r = new AdvertiseData.Builder().setIncludeDeviceName(avecNom).build();
        advCb = new AdvertiseCallback() {
            @Override public void onStartSuccess(AdvertiseSettings s) { final Object moi = this; h.post(new Runnable() { public void run() {
                if (advCb == moi && mpc == null) dire(0, "Visible : cherche « " + ad.getName() + " » sur la MPC", ""); } }); }
            @Override public void onStartFailure(final int e) { final Object moi = this; h.post(new Runnable() { public void run() {
                if (advCb != moi) return;
                advCb = null;
                if (e == ADVERTISE_FAILED_DATA_TOO_LARGE && avecNom) { avecNom = false; suivi.note("Nom du téléphone trop long pour l'annonce"); annoncer.run(); }
                else dire(2, "Annonce refusée (code " + e + ")", "Touche RELANCER"); } }); }
        };
        adv.startAdvertising(p, d, r, advCb);
    }

    // ------------------------------------------------ envoi
    /** Un paquet a la fois : suivi.parti() previent le moteur quand la pile Bluetooth peut prendre le suivant. */
    void envoyer(final byte[] p) { h.post(new Runnable() { private int essais; public void run() {
        if (mpc == null || srv == null) { suivi.parti(); return; }
        boolean ok = false;
        if (essais == 0) parti = SystemClock.elapsedRealtimeNanos();
        try { chr.setValue(p); ok = srv.notifyCharacteristicChanged(mpc, chr, false); } catch (RuntimeException e) { suivi.note("Envoi : " + e); }
        if (ok) { occupe = true; h.removeCallbacks(garde); h.postDelayed(garde, 1000); }
        else if (++essais < 100) h.postDelayed(this, 5);
        else { suivi.note("Paquet perdu"); suivi.parti(); }
    } }); }

    /** Demande un intervalle court (11 a 15 ms) a la MPC, qui decide. */
    void rapide() { h.post(new Runnable() { public void run() {
        if (rapide) { lienNormal(); suivi.note("Lien rapide : arrêté"); suivi.change(); return; }
        if (mpc == null) { suivi.note("Lien rapide : la MPC n'est pas connectée"); suivi.change(); return; }
        rapide = true; attente = 0; suivi.note("Lien rapide : demandé"); suivi.change();
        try { client = mpc.connectGatt(ctx, false, new BluetoothGattCallback() {
            @Override public void onConnectionStateChange(BluetoothGatt g, int s, int n) {
                if (n == BluetoothProfile.STATE_CONNECTED) suivi.note("Lien rapide : demande " + (g.requestConnectionPriority(BluetoothGatt.CONNECTION_PRIORITY_HIGH) ? "envoyée" : "refusée"));
                else suivi.note("Lien rapide : fermé (" + s + ")"); }
        }, BluetoothDevice.TRANSPORT_LE); } catch (RuntimeException e) { suivi.note("Lien rapide : " + e); }
        if (client == null) { rapide = false; suivi.change(); }
    } }); }
    private void lienNormal() {
        rapide = false; attente = 0;
        if (client != null) try { client.requestConnectionPriority(BluetoothGatt.CONNECTION_PRIORITY_BALANCED); client.close(); } catch (RuntimeException e) { suivi.note("" + e); }
        client = null;
    }

    // ------------------------------------------------ la MPC nous parle
    private void abonner(BluetoothDevice d, boolean on) {
        if (srv == null) return;
        if (on) {
            boolean deja = d.equals(mpc);
            mpc = d; trouve = true; h.removeCallbacks(reprise); h.removeCallbacks(chercher);
            memo.edit().putString("mpc", d.getAddress()).apply();
            if (deja) return;
            occupe = false; h.removeCallbacks(annoncer); taire();
            String n = null; try { n = d.getName(); } catch (RuntimeException e) { /* nom facultatif */ }
            dire(1, "Connecté : " + (n == null ? d.getAddress() : n), "");
        } else if (d.equals(mpc)) partie("port fermé par la MPC");
    }
    private void partie(String pourquoi) {
        lienNormal(); mpc = null; lien = null; trouve = false; reprises = 0; livres = 0; occupe = false; mtu = 23;
        h.removeCallbacks(garde); h.removeCallbacks(reprise); h.removeCallbacks(chercher);
        dire(0, "Déconnecté, retour dans 4 s", pourquoi);
        h.removeCallbacks(annoncer); if (!"relance".equals(pourquoi) && advCb != null) return;
        revient = true; h.postDelayed(annoncer, PAUSE);
        if (!devant) { h.removeCallbacks(cacher); h.postDelayed(cacher, 600000); }
    }

    /** La MPC, pas une montre ni des ecouteurs : deja connue, ou reconnue a son nom. */
    private boolean estLaMpc(BluetoothDevice d) {
        if (d.getAddress().equals(memo.getString("mpc", ""))) return true;
        String n = null; try { n = d.getName(); } catch (RuntimeException e) { /* nom facultatif */ }
        return n != null && (n.startsWith("MPC") || n.startsWith("Force") || n.startsWith("Akai"));
    }
    private void arrivee(BluetoothDevice d) {
        lien = d; trouve = false; reprises = 0;
        h.removeCallbacks(reprise); h.postDelayed(reprise, 5000);
        h.removeCallbacks(chercher); h.postDelayed(chercher, 8000);
        suivi.change();
    }
    /** Elle a lu le MIDI mais n'a pas redemande les envois : une machine deja associee peut s'en passer. */
    private final Runnable reprise = new Runnable() { public void run() {
        if (mpc != null || lien == null || srv == null || !trouve) return;
        suivi.note("Reprise sans nouvelle demande de la MPC"); abonner(lien, true); } };
    /** Elle est connectee sans avoir vu le MIDI : retirer puis remettre le service, Android la previent alors de chercher a nouveau. */
    private final Runnable chercher = new Runnable() { public void run() {
        if (mpc != null || lien == null || srv == null || trouve) return;
        if (reprises >= 3) { if (lien.getAddress().equals(memo.getString("mpc", ""))) { suivi.note("La MPC ne répond pas : envoi quand même"); abonner(lien, true); trouve = false; } return; }
        try {
            if (lien.getBondState() == BluetoothDevice.BOND_BONDING) { h.postDelayed(this, 6000); return; }
            reprises++; suivi.note("La MPC n'a pas trouvé le MIDI : nouvelle demande " + reprises + "/3");
            BluetoothGattService s = srv.getService(SVC); if (s != null) srv.removeService(s);
            h.postDelayed(new Runnable() { public void run() { try { if (srv != null) ajouter(); } catch (RuntimeException e) { suivi.note("" + e); } } }, 300);
        } catch (RuntimeException e) { suivi.note("" + e); }
        h.postDelayed(this, 6300); suivi.change(); } };
    private void vu(final BluetoothDevice d) { h.post(new Runnable() { public void run() {
        if (trouve) return;
        if (mpc == null && lien == null) arrivee(d);
        if (d.equals(lien)) { trouve = true; suivi.note("La MPC a trouvé le MIDI"); h.removeCallbacks(reprise); h.postDelayed(reprise, 4000); suivi.change(); } } }); }

    private final BluetoothGattServerCallback retour = new BluetoothGattServerCallback() {
        @Override public void onServiceAdded(final int st, BluetoothGattService s) { h.post(new Runnable() { public void run() {
            if (st == 0) { if (!servi || mpc == null) { servi = true; annoncer.run(); } } else dire(2, "Service MIDI refusé (code " + st + ")", "Touche RELANCER"); } }); }
        // Appele aussi pour une montre ou des ecouteurs : seule compte la connexion qui s'abonne au MIDI.
        @Override public void onConnectionStateChange(final BluetoothDevice d, final int st, final int n) { h.post(new Runnable() { public void run() {
            suivi.note((n == BluetoothProfile.STATE_CONNECTED ? "Lien ouvert " : "Lien coupé (" + st + ") ") + d.getAddress());
            if (n == BluetoothProfile.STATE_CONNECTED) { if (mpc == null && estLaMpc(d)) arrivee(d); }
            else if (d.equals(mpc)) partie("lien coupé, code " + st);
            else if (d.equals(lien)) { lien = null; trouve = false; h.removeCallbacks(reprise); h.removeCallbacks(chercher); suivi.change(); } } }); }
        @Override public void onMtuChanged(final BluetoothDevice d, final int m) { h.post(new Runnable() { public void run() {
            if (mpc == null || d.equals(mpc)) mtu = m; suivi.note("Taille de paquet : " + m); suivi.change(); } }); }
        @Override public void onNotificationSent(BluetoothDevice d, final int st) {
            final long t = SystemClock.elapsedRealtimeNanos();
            h.post(new Runnable() { public void run() {
                if (!occupe) return;
                occupe = false; livres++; h.removeCallbacks(garde);
                float ms = (t - parti) / 1e6f; attente = attente == 0 ? ms : attente * .9f + ms * .1f;
                suivi.parti(); } }); }
        @Override public void onCharacteristicReadRequest(BluetoothDevice d, int id, int off, BluetoothGattCharacteristic c) { repondre(d, id, off, new byte[0]); vu(d); }
        @Override public void onCharacteristicWriteRequest(BluetoothDevice d, int id, BluetoothGattCharacteristic c, boolean prep, boolean rep, int off, byte[] v) {
            if (rep) repondre(d, id, off, v);
            vu(d); if (v != null && v.length > 2) suivi.recuBle(v); }
        @Override public void onDescriptorReadRequest(BluetoothDevice d, int id, int off, BluetoothGattDescriptor x) {
            byte[] v = {(byte) (d.equals(mpc) ? 1 : 0), 0};
            repondre(d, id, off, off == 0 ? v : new byte[0]); vu(d); }
        @Override public void onDescriptorWriteRequest(final BluetoothDevice d, int id, BluetoothGattDescriptor x, boolean prep, boolean rep, int off, byte[] v) {
            final boolean on = v != null && v.length > 0 && (v[0] & 1) != 0;
            if (rep) repondre(d, id, off, v);
            h.post(new Runnable() { public void run() { abonner(d, on); } }); }
        @Override public void onExecuteWrite(BluetoothDevice d, int id, boolean ex) { repondre(d, id, 0, new byte[0]); }
        private void repondre(BluetoothDevice d, int id, int off, byte[] v) {
            BluetoothGattServer s = srv;
            if (s != null) try { s.sendResponse(d, id, BluetoothGatt.GATT_SUCCESS, off, v); } catch (RuntimeException e) { suivi.note("Réponse : " + e); } }
    };
}
