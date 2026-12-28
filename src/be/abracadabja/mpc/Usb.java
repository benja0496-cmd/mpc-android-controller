package be.abracadabja.mpc;

import android.content.Context;
import android.media.midi.*;
import android.os.Handler;
import java.io.IOException;

/** Secours par cable : quand Android est en mode USB "MIDI", le telephone est un port MIDI pour la MPC. */
final class Usb {
    volatile String nom;                         // null : pas de liaison USB
    private final Liaison.Suivi suivi; private final MidiManager mm; private final Handler h;
    private MidiDevice dev; private MidiInputPort port; private int id = -1;

    Usb(Context c, Liaison.Suivi s, Handler h) {
        suivi = s; this.h = h;
        mm = c.getPackageManager().hasSystemFeature("android.software.midi") ? (MidiManager) c.getSystemService(Context.MIDI_SERVICE) : null;
        suivi.note("MIDI Android : " + (mm != null ? "oui" : "non"));
        if (mm == null) return;
        mm.registerDeviceCallback(suiviPorts, h);
        for (final MidiDeviceInfo i : mm.getDevices()) h.post(new Runnable() { public void run() { essayer(i); } });
    }
    private final MidiManager.DeviceCallback suiviPorts = new MidiManager.DeviceCallback() {
        @Override public void onDeviceAdded(MidiDeviceInfo i) { essayer(i); }
        @Override public void onDeviceRemoved(MidiDeviceInfo i) { if (i.getId() == id) { suivi.note("USB débranché"); fermer(); suivi.change(); } }
    };
    private void essayer(final MidiDeviceInfo i) {
        final String n = "" + i.getProperties().getString(MidiDeviceInfo.PROPERTY_NAME);
        if (i.getType() != MidiDeviceInfo.TYPE_USB || i.getInputPortCount() < 1 || id != -1) return;
        id = i.getId(); suivi.note("Port USB : " + n);
        mm.openDevice(i, new MidiManager.OnDeviceOpenedListener() { @Override public void onDeviceOpened(MidiDevice d) {
            if (id != i.getId()) { ferme(d); return; }              // debranche entre-temps
            dev = d; port = d == null ? null : d.openInputPort(0);
            if (port == null) { suivi.note("USB : port refusé ou occupé"); fermer(); return; }
            if (i.getOutputPortCount() > 0) { MidiOutputPort o = d.openOutputPort(0);
                if (o != null) o.connect(new MidiReceiver() { @Override public void onSend(byte[] b, int off, int l, long t) {
                    suivi.recuUsb(b, off, l); } }); }
            nom = n; suivi.note("USB prêt"); suivi.change();
        } }, h);
    }
    boolean active() { return nom != null; }
    void envoyer(final byte[] p) { h.post(new Runnable() { public void run() {
        try { if (port != null) port.send(p, 0, p.length); } catch (IOException e) { suivi.note("USB : " + e.getMessage()); }
        suivi.parti(); } }); }
    private static void ferme(java.io.Closeable c) { if (c != null) try { c.close(); } catch (IOException e) { /* deja ferme */ } }
    private void fermer() { nom = null; id = -1; ferme(port); ferme(dev); port = null; dev = null; }
    void quitter() { if (mm != null) mm.unregisterDeviceCallback(suiviPorts); h.post(new Runnable() { public void run() { fermer(); } }); }
}
