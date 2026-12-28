package be.abracadabja.mpc;

import android.content.Context;
import android.graphics.Bitmap;
import java.io.*;
import java.nio.MappedByteBuffer;
import java.nio.channels.FileChannel;

/** Le programme C de la NanoPi, lance a cote de l'application : il dessine et parle le protocole de la MPC. */
final class Moteur {
    interface Sortie { void midi(byte[] p); void image(); void sombre(boolean oui); void action(int a); void capteurs(int m); void arrete(String pourquoi); void note(String s); }

    final Object verrou = new Object();
    Bitmap image, autre; boolean neuve;                               // protegee par « verrou »
    private final Sortie sortie; private Process p; private OutputStream vers; private volatile boolean fini;
    private MappedByteBuffer part;
    private final StringBuilder file = new StringBuilder();        // commandes a ecrire : jamais sur le fil d'affichage

    Moteur(Context c, int w, int h, Sortie s) throws IOException {
        sortie = s;
        File f = new File(c.getCacheDir(), "image"), prog = new File(c.getApplicationInfo().nativeLibraryDir, "libmoteur.so");
        RandomAccessFile r = new RandomAccessFile(f, "rw");
        r.setLength((long) w * h * 4);
        part = r.getChannel().map(FileChannel.MapMode.READ_ONLY, 0, (long) w * h * 4); r.close();
        image = Bitmap.createBitmap(w, h, Bitmap.Config.ARGB_8888); image.setHasAlpha(false);
        autre = Bitmap.createBitmap(w, h, Bitmap.Config.ARGB_8888); autre.setHasAlpha(false);
        ProcessBuilder pb = new ProcessBuilder(prog.getPath(), "--android", f.getPath(), "" + w, "" + h, new File(c.getFilesDir(), "controleur.conf").getPath());
        pb.environment().put("LANGUE_TEL", Langue.duTelephone());
        p = pb.start();
        vers = p.getOutputStream();
        fil("moteur-lire", new Runnable() { public void run() { lire(); } });
        fil("moteur-ecrire", new Runnable() { public void run() { ecrire(); } });
        fil("moteur-erreurs", new Runnable() { public void run() { erreurs(); } });
    }
    private static void fil(String n, final Runnable r) {
        new Thread(new Runnable() { public void run() {
            android.os.Process.setThreadPriority(android.os.Process.THREAD_PRIORITY_URGENT_DISPLAY); r.run(); } }, n).start();
    }

    void dire(String s) { synchronized (file) { file.append(s).append('\n'); file.notify(); } }
    void dire(char c, byte[] d, int o, int n) {
        final String X = "0123456789abcdef";
        StringBuilder b = new StringBuilder(2 + 2 * n).append(c).append(' ');
        for (int i = o; i < o + n; i++) b.append(X.charAt(d[i] >> 4 & 15)).append(X.charAt(d[i] & 15));
        dire(b.toString());
    }
    private void ecrire() {
        try { while (true) {
            byte[] b;
            synchronized (file) {
                while (file.length() == 0 && !fini) file.wait();
                if (file.length() == 0) break;
                b = file.toString().getBytes("UTF-8"); file.setLength(0);
            }
            vers.write(b); vers.flush();
        } } catch (Exception e) { /* le moteur s'est arrete : « lire » le signale */ }
        try { vers.close(); } catch (IOException e) { /* deja ferme */ }        // fin de l'entree : il enregistre et s'arrete
    }
    private void lire() {
        String fin = "";
        try {
            DataInputStream in = new DataInputStream(new BufferedInputStream(p.getInputStream(), 4096));
            while (true) {
                int t = in.read(); if (t < 0) break;
                int n = in.readUnsignedByte(); n |= in.readUnsignedByte() << 8;
                byte[] d = new byte[n]; in.readFully(d);
                if (t == 'M') sortie.midi(d);
                else if (t == 'F') { part.rewind(); autre.copyPixelsFromBuffer(part); synchronized (verrou) { Bitmap b = image; image = autre; autre = b; neuve = true; } sortie.image(); }
                else if (t == 'L' && n > 0) sortie.sombre(d[0] != 0);
                else if (t == 'A' && n > 0) sortie.action(d[0]);
                else if (t == 'S' && n > 0) sortie.capteurs(d[0]);
            }
        } catch (IOException e) { fin = "" + e.getMessage(); }
        int code = -1; try { code = p.waitFor(); } catch (InterruptedException e) { /* sans importance */ }
        if (!fini) sortie.arrete("code " + code + " " + fin);
    }
    private void erreurs() {
        try { BufferedReader r = new BufferedReader(new InputStreamReader(p.getErrorStream(), "UTF-8")); String l; int n = 0;
            while ((l = r.readLine()) != null) { android.util.Log.i("MPCMoteur", l); if (n++ < 30) sortie.note(l); }
        } catch (IOException e) { /* fin */ }
    }
    void finir() { synchronized (file) { fini = true; file.notify(); } }
}
