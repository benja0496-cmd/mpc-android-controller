package be.abracadabja.mpc;

import android.app.Activity;
import android.bluetooth.BluetoothAdapter;
import android.content.*;
import android.content.pm.PackageManager;
import android.graphics.*;
import android.os.*;
import android.view.*;
import java.io.IOException;
import java.text.SimpleDateFormat;
import java.util.Date;
import java.util.Locale;

public final class MainActivity extends Activity implements Liaison.Suivi, Moteur.Sortie, Capteurs.Suite {
    private static final String[] DROITS = {"android.permission.BLUETOOTH_ADVERTISE", "android.permission.BLUETOOTH_CONNECT"};
    static MainActivity ici;
    private final Handler ui = new Handler(Looper.getMainLooper());
    private Liaison ble; private Usb usb; private Vue vue; private Capteurs capt; private MiseAJour maj_;
    private volatile Moteur moteur; private boolean refuse, devant; private int relances; private String panne;
    private String dit = "";                                       // dernier etat envoye au moteur
    private final java.util.ArrayList<String> notes = new java.util.ArrayList<String>();

    @Override protected void onCreate(Bundle b) {
        super.onCreate(b);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        note(Build.MODEL + ", Android " + Build.VERSION.RELEASE);
        ici = this;
        ble = Liaison.prendre(this); ble.suivi = this;
        usb = new Usb(this, this, ble.h);
        capt = new Capteurs(this, getWindowManager().getDefaultDisplay(), this);
        vue = new Vue(this); setContentView(vue);
        if (droits()) lancer(); else requestPermissions(DROITS, 1);
        ui.post(regulier);
    }
    private boolean droits() {
        if (Build.VERSION.SDK_INT < 31) return true;
        for (String d : DROITS) if (checkSelfPermission(d) != PackageManager.PERMISSION_GRANTED) return false;
        return true;
    }
    private void lancer() {
        refuse = false;
        BluetoothAdapter a = ble.adaptateur();
        if (a != null && !a.isEnabled()) try { startActivity(new Intent(BluetoothAdapter.ACTION_REQUEST_ENABLE)); } catch (RuntimeException e) { note("" + e); }
        ble.arret(false);
        if (!ble.ouverte()) ble.demarrer();
        try { startService(new Intent(this, Fond.class)); } catch (RuntimeException e) { note("Service : " + e); }
        if (Build.VERSION.SDK_INT >= 33 && checkSelfPermission(NOTIF) != PackageManager.PERMISSION_GRANTED && !getPreferences(0).getBoolean("notif", false)) {
            getPreferences(0).edit().putBoolean("notif", true).apply(); requestPermissions(new String[]{NOTIF}, 2); }       // demandee une seule fois
    }
    private static final String NOTIF = "android.permission.POST_NOTIFICATIONS";
    @Override public void onRequestPermissionsResult(int c, String[] p, int[] r) {
        if (c != 1) return;
        if (droits()) lancer(); else { refuse = true; note("Autorisation « Appareils à proximité » refusée"); change(); }
    }
    @Override protected void onResume() { super.onResume(); devant = true; ble.devant(true); dire("P 0"); if (refuse && droits()) lancer(); }
    @Override protected void onPause() { devant = false; ble.devant(false); dire("P 1"); super.onPause(); }
    @Override public void onBackPressed() { dire("X"); }           // ferme un clavier ou une page, ne quitte jamais en plein jeu
    @Override protected void onDestroy() {
        ui.removeCallbacksAndMessages(null);
        Moteur m = moteur; moteur = null; if (m != null) m.finir();
        if (maj_ != null) maj_.fermer();
        capt.quitter(); usb.quitter(); if (ble.suivi == this) ble.suivi = Liaison.MUET; if (ici == this) ici = null; super.onDestroy();
    }
    @Override public void onWindowFocusChanged(boolean f) { super.onWindowFocusChanged(f);
        if (!f) dire("l");
        else getWindow().getDecorView().setSystemUiVisibility(View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION | View.SYSTEM_UI_FLAG_FULLSCREEN
                | View.SYSTEM_UI_FLAG_LAYOUT_STABLE | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN); }

    // ------------------------------------------------ moteur
    private void dire(String s) { Moteur m = moteur; if (m != null) m.dire(s); }
    private void demarrerMoteur(int w, int h) {
        Moteur m = moteur; moteur = null; if (m != null) m.finir();
        if (w < h || h < 200) return;                              // passage bref en portrait au lancement
        try { m = new Moteur(this, w, h, this); } catch (IOException e) { panne = "Moteur : " + e.getMessage(); vue.invalidate(); return; }
        panne = null; dit = ""; moteur = m;
        synchronized (notes) { for (String n : notes) m.dire("J " + n); }
        m.dire("Y " + capt.absents()); m.dire(devant ? "P 0" : "P 1"); maj.run();
    }
    @Override public void midi(byte[] p) { if (usb.active()) usb.envoyer(p); else ble.envoyer(p); }
    @Override public void capteurs(int m) { capt.vouloir(m); }
    @Override public void capteur(String l) { dire(l); }
    @Override public void image() { vue.postInvalidate(); }
    @Override public void sombre(final boolean oui) { ui.post(new Runnable() { public void run() {
        WindowManager.LayoutParams a = getWindow().getAttributes(); a.screenBrightness = oui ? 0.01f : -1f; getWindow().setAttributes(a); } }); }
    @Override public void action(final int a) { ui.post(new Runnable() { public void run() {
        if (a >= 10) { if (Langue.choisir(MainActivity.this, a == 11)) try { startService(new Intent(MainActivity.this, Fond.class)); } catch (RuntimeException e) { /* notification inchangee */ } return; }
        if (!droits()) { requestPermissions(DROITS, 1); return; }
        if (a == 1) ble.relancer(); else if (a == 2) ble.rapide(); else if (a == 3) { if (maj_ == null) maj_ = new MiseAJour(MainActivity.this); maj_.ouvrir(); } } }); }
    @Override public void arrete(final String s) { ui.post(new Runnable() { public void run() {
        note("Moteur arrêté : " + s); moteur = null;
        if (relances++ < 5) demarrerMoteur(vue.getWidth(), vue.getHeight()); else { panne = "Moteur arrêté : " + s; vue.invalidate(); } } }); }

    // ------------------------------------------------ liaison (tous fils)
    @Override public void change() { ui.post(maj); }
    @Override public void parti() { dire("k"); }
    @Override public void recuBle(byte[] d) { Moteur m = moteur; if (m != null && !usb.active()) m.dire('R', d, 0, d.length); }
    @Override public void recuUsb(byte[] d, int o, int n) { Moteur m = moteur; if (m != null) for (; n > 0; o += 256, n -= 256) m.dire('r', d, o, Math.min(n, 256)); }
    @Override public void note(String s) {
        s = new SimpleDateFormat("HH:mm:ss  ", Locale.FRANCE).format(new Date()) + s.replace('\n', ' ');
        synchronized (notes) { notes.add(s); if (notes.size() > 9) notes.remove(0); }
        android.util.Log.i("MPCControleur", s); dire("J " + s);
    }
    /** N'envoie au moteur que ce qui a change. */
    private final Runnable maj = new Runnable() { public void run() {
        if (moteur == null || ble == null || usb == null) return;
        String u = usb.nom, nom = "le téléphone";
        try { if (droits() && ble.adaptateur() != null) nom = "" + ble.adaptateur().getName(); } catch (RuntimeException e) { /* nom facultatif */ }
        int n = u != null ? 1 : refuse ? 2 : ble.niveau;
        String e = u != null ? "Câble USB : " + u : refuse ? "Autoriser « Appareils à proximité » : toucher RELANCER" : ble.etat + (ble.detail.length() > 0 ? " - " + ble.detail : "");
        String s = "N " + nom + "\nU " + (u != null ? 1 : 0) + "\nC " + (n == 1 ? 1 : 0) + "\nB " + n + " " + e + "\nQ " + (ble.rapide ? 1 : 0) + "\nT " + ble.mtu + "\nI " + (u != null ? "" : ble.resume());
        if (!s.equals(dit)) { dit = s; dire(s); }
    } };
    private final Runnable regulier = new Runnable() { public void run() { maj.run(); dire("E " + (usb.active() ? 0 : Math.round(ble.attente))); ui.postDelayed(this, 1000); } };

    /** Affiche l'image du moteur et lui transmet les doigts. */
    private final class Vue extends View {
        private final Paint p = new Paint(); private final Rect ici = new Rect();
        private final int[] px = new int[10], py = new int[10];
        Vue(Context x) { super(x); setBackgroundColor(0xFF000000); }
        @Override protected void onSizeChanged(int w, int h, int a, int b) { demarrerMoteur(w, h); }
        @Override protected void onDraw(Canvas c) {
            Moteur m = moteur;
            if (panne != null) { p.setColor(-1); p.setTextSize(getHeight() / 20f); c.drawText(panne, 40, getHeight() / 2f, p); return; }
            if (m != null) synchronized (m.verrou) { ici.set(0, 0, getWidth(), getHeight()); c.drawBitmap(m.image, null, ici, null);
                if (m.neuve) { m.neuve = false; m.dire("f"); } }      // affichee : le moteur peut dessiner la suivante
        }
        @Override public boolean onTouchEvent(MotionEvent e) {
            int i = e.getActionIndex();
            switch (e.getActionMasked()) {
                case MotionEvent.ACTION_DOWN: requestUnbufferedDispatch(e);
                case MotionEvent.ACTION_POINTER_DOWN: { int d = e.getPointerId(i); if (d < 10) { px[d] = (int) e.getX(i); py[d] = (int) e.getY(i); dire("d " + d + " " + px[d] + " " + py[d]); } break; }
                case MotionEvent.ACTION_MOVE: {
                    StringBuilder b = new StringBuilder();
                    for (int k = 0; k < e.getPointerCount(); k++) { int d = e.getPointerId(k), x = (int) e.getX(k), y = (int) e.getY(k);
                        if (d < 10 && (x != px[d] || y != py[d])) { px[d] = x; py[d] = y; b.append(b.length() > 0 ? "\n" : "").append("m ").append(d).append(' ').append(x).append(' ').append(y); } }
                    if (b.length() > 0) dire(b.toString()); break; }
                case MotionEvent.ACTION_POINTER_UP: dire("u " + e.getPointerId(i)); break;
                case MotionEvent.ACTION_UP: dire("u " + e.getPointerId(i)); break;
                case MotionEvent.ACTION_CANCEL: dire("l");
            }
            return true; }
    }
}
