package be.abracadabja.mpc;

import java.io.*;
import java.net.*;

/** Petit serveur ouvert seulement pendant la fenetre MISE A JOUR : il recoit un APK du reseau local. Sans Android : testable sur PC. */
final class Recepteur {
    interface Suite { void avance(int pourcent); /** Rend le texte a renvoyer au PC. */ String recu(File f); }
    static final int PORT = 8766, MAX = 60 << 20;
    private final String version; private final File dest; private final Suite suite; private ServerSocket srv; private volatile boolean fini;

    Recepteur(String version, File dest, Suite s) { this.version = version; this.dest = dest; suite = s; }
    void ouvrir() throws IOException {
        srv = new ServerSocket(); srv.setReuseAddress(true); srv.bind(new InetSocketAddress(PORT), 40);
        new Thread(new Runnable() { public void run() {
            while (!fini) try { Socket c = srv.accept(); try { client(c); } catch (Exception e) { /* client suivant */ } finally { c.close(); } }
                catch (IOException e) { if (!fini) try { Thread.sleep(200); } catch (InterruptedException x) { return; } }
        } }, "mise-a-jour").start();
    }
    void fermer() { fini = true; try { if (srv != null) srv.close(); } catch (IOException e) { /* deja ferme */ } }

    private static String ligne(InputStream in) throws IOException {
        StringBuilder b = new StringBuilder(); int c;
        while ((c = in.read()) >= 0 && c != '\n') { if (c != '\r') b.append((char) c); if (b.length() > 2000) throw new IOException("ligne trop longue"); }
        return b.toString();
    }
    private void client(Socket c) throws IOException {
        if (!c.getInetAddress().isSiteLocalAddress() && !c.getInetAddress().isLoopbackAddress()) return;       // reseau local seulement
        c.setSoTimeout(8000);
        InputStream in = new BufferedInputStream(c.getInputStream(), 65536); OutputStream out = c.getOutputStream();
        String q = ligne(in), l; long n = -1; boolean attend = false; int nb = 0;
        while ((l = ligne(in)).length() > 0 && nb++ < 60) {
            String m = l.toLowerCase(java.util.Locale.ROOT);
            if (m.startsWith("content-length:")) try { n = Long.parseLong(m.substring(15).trim()); } catch (NumberFormatException e) { n = -1; }
            if (m.startsWith("expect:")) attend = true;
        }
        if (q.startsWith("GET ")) { repondre(out, "200 OK", "MPC-CONTROLEUR " + version); return; }
        if (!q.startsWith("PUT ") || n <= 0 || n > MAX) { repondre(out, "400 Bad Request", "Envoi refuse"); return; }
        if (attend) { out.write("HTTP/1.1 100 Continue\r\n\r\n".getBytes("US-ASCII")); out.flush(); }
        long fait = 0; int pc = -1; byte[] b = new byte[65536];
        OutputStream f = new FileOutputStream(dest);
        try { while (fait < n) { int k = in.read(b, 0, (int) Math.min(b.length, n - fait)); if (k < 0) break; f.write(b, 0, k); fait += k;
            int p = (int) (fait * 100 / n); if (p != pc) { pc = p; suite.avance(p); } } } finally { f.close(); }
        if (fait != n) { repondre(out, "400 Bad Request", "Fichier incomplet"); return; }
        String r = suite.recu(dest); repondre(out, r.startsWith("OK") ? "200 OK" : "409 Conflict", r);
    }
    private static void repondre(OutputStream o, String code, String s) throws IOException {
        byte[] b = (s + "\r\n").getBytes("UTF-8");
        o.write(("HTTP/1.1 " + code + "\r\nContent-Type: text/plain; charset=utf-8\r\nContent-Length: " + b.length + "\r\nConnection: close\r\n\r\n").getBytes("US-ASCII")); o.write(b); o.flush();
    }
}
