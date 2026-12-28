package be.abracadabja.mpc;

import android.app.*;
import android.content.*;
import android.content.pm.*;
import android.os.*;
import java.io.*;
import java.net.*;
import java.util.*;

/** Fenetre MISE A JOUR : recoit l'APK du PC, verifie que c'est bien cette application, signee par la meme cle, puis laisse Android demander l'accord. */
final class MiseAJour implements Recepteur.Suite {
    private static final String ETAT = "be.abracadabja.mpc.INSTALLATION";
    private final MainActivity a; private final Handler ui = new Handler(Looper.getMainLooper());
    private Recepteur r; private AlertDialog d; private BroadcastReceiver suivi;

    MiseAJour(MainActivity a) { this.a = a; }
    void ouvrir() {
        fermer();
        String ip = adresse();
        d = new AlertDialog.Builder(a).setTitle(Langue.t("Mise à jour par Wi-Fi (version ", "Wi-Fi update (version ") + version() + ")").setCancelable(false)
                .setMessage(ip == null ? Langue.t("Le téléphone n'est pas sur le Wi-Fi.", "The phone is not on the Wi-Fi.") : Langue.t("En attente du PC.\n\nSur le PC, lance ENVOYER-AU-TELEPHONE.bat\n\nAdresse du téléphone : ", "Waiting for the PC.\n\nOn the PC, run ENVOYER-AU-TELEPHONE.bat\n\nPhone address: ") + ip)
                .setNegativeButton(Langue.t("Fermer", "Close"), new DialogInterface.OnClickListener() { @Override public void onClick(DialogInterface x, int w) { fermer(); } }).show();
        if (ip == null) return;
        r = new Recepteur(version(), new File(a.getCacheDir(), "maj.apk"), this);
        try { r.ouvrir(); } catch (IOException e) { texte(Langue.t("Réception impossible : ", "Cannot receive: ") + e.getMessage()); }
    }
    void fermer() {
        if (r != null) r.fermer(); r = null;
        if (d != null) try { d.dismiss(); } catch (RuntimeException e) { /* deja fermee */ } d = null;
        if (suivi != null) try { a.unregisterReceiver(suivi); } catch (RuntimeException e) { /* deja fait */ } suivi = null;
    }
    private void texte(final String s) { ui.post(new Runnable() { public void run() { if (d != null) d.setMessage(s); } }); }
    private String version() { try { return a.getPackageManager().getPackageInfo(a.getPackageName(), 0).versionName; } catch (PackageManager.NameNotFoundException e) { return "?"; } }
    private static String adresse() {
        try { String autre = null;
            for (NetworkInterface n : Collections.list(NetworkInterface.getNetworkInterfaces())) for (InetAddress x : Collections.list(n.getInetAddresses()))
                if (x instanceof Inet4Address && x.isSiteLocalAddress()) { if (n.getName().contains("wlan")) return x.getHostAddress(); if (!n.getName().contains("rmnet")) autre = x.getHostAddress(); }
            return autre;
        } catch (Exception e) { return null; }
    }
    @Override public void avance(int p) { texte(Langue.t("Réception : ", "Receiving: ") + p + " %"); }
    @Override public String recu(File f) {
        String e = controle(f);
        if (e != null) { texte(Langue.t("Refusé : ", "Refused: ") + e); return Langue.t("Refuse : ", "Refused: ") + e; }
        ui.post(new Runnable() { public void run() { installer(new File(a.getCacheDir(), "maj.apk")); } });
        return Langue.t("OK : recu. Accepte l'installation sur le telephone.", "OK: received. Accept the installation on the phone.");
    }
    @SuppressWarnings("deprecation") private String controle(File f) {
        try {
            PackageManager pm = a.getPackageManager();
            PackageInfo n = pm.getPackageArchiveInfo(f.getPath(), PackageManager.GET_SIGNATURES), m = pm.getPackageInfo(a.getPackageName(), PackageManager.GET_SIGNATURES);
            if (n == null) return Langue.t("fichier illisible", "unreadable file");
            if (!m.packageName.equals(n.packageName)) return Langue.t("ce n'est pas MPC Controleur", "this is not MPC Controleur");
            if (n.signatures == null || !Arrays.equals(n.signatures, m.signatures)) return Langue.t("signature differente", "different signature");
            if (n.versionCode <= m.versionCode) return "version " + n.versionName + Langue.t(" deja installee ou plus ancienne", " already installed or older");
            return null;
        } catch (Exception e) { return "" + e.getMessage(); }
    }
    private void installer(File f) {
        texte(Langue.t("Accepte la demande d'installation d'Android.", "Accept Android's installation request."));
        try {
            suivi = new BroadcastReceiver() { @Override public void onReceive(Context c, Intent i) {
                int s = i.getIntExtra(PackageInstaller.EXTRA_STATUS, PackageInstaller.STATUS_FAILURE);
                if (s == PackageInstaller.STATUS_PENDING_USER_ACTION) { Intent q = i.getParcelableExtra(Intent.EXTRA_INTENT); if (q != null) a.startActivity(q); }
                else if (s != PackageInstaller.STATUS_SUCCESS) texte(Langue.t("Installation annulée ou refusée.\n", "Installation cancelled or refused.\n") + i.getStringExtra(PackageInstaller.EXTRA_STATUS_MESSAGE)); } };
            IntentFilter q = new IntentFilter(ETAT);
            if (Build.VERSION.SDK_INT >= 33) Context.class.getMethod("registerReceiver", BroadcastReceiver.class, IntentFilter.class, int.class).invoke(a, suivi, q, 4);     // 4 : RECEIVER_NOT_EXPORTED
            else a.registerReceiver(suivi, q);
            PackageInstaller pi = a.getPackageManager().getPackageInstaller();
            PackageInstaller.SessionParams p = new PackageInstaller.SessionParams(PackageInstaller.SessionParams.MODE_FULL_INSTALL); p.setAppPackageName(a.getPackageName());
            PackageInstaller.Session s = pi.openSession(pi.createSession(p));
            OutputStream o = s.openWrite("maj", 0, f.length()); InputStream in = new FileInputStream(f); byte[] b = new byte[65536]; int k;
            while ((k = in.read(b)) > 0) o.write(b, 0, k); s.fsync(o); o.close(); in.close();
            s.commit(PendingIntent.getBroadcast(a, 3, new Intent(ETAT).setPackage(a.getPackageName()), Build.VERSION.SDK_INT >= 31 ? 0x02000000 : 0).getIntentSender()); s.close();   // modifiable : Android y ajoute le resultat
        } catch (Exception e) { texte(Langue.t("Installation impossible : ", "Could not install: ") + e); }
    }
}
