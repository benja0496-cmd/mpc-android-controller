package be.abracadabja.mpc;

import android.content.Context;
import android.hardware.*;
import android.os.*;
import android.view.Display;

/** Gyroscope, lumiere et proximite : allumes seulement quand le moteur les demande. */
final class Capteurs implements SensorEventListener {
    interface Suite { void capteur(String ligne); void note(String s); }
    private final SensorManager sm; private final Sensor rot, lum, pro, acc; private final Display ecran; private final Suite suite;
    private final HandlerThread fil = new HandlerThread("capteurs", android.os.Process.THREAD_PRIORITY_DISPLAY); private final Handler h;
    private final float[] q = new float[4]; private int actif, sens = 1, n; private boolean progressif;

    Capteurs(Context c, Display d, Suite s) {
        suite = s; ecran = d; fil.start(); h = new Handler(fil.getLooper());
        sm = (SensorManager) c.getSystemService(Context.SENSOR_SERVICE);
        Sensor r = sm.getDefaultSensor(Sensor.TYPE_GAME_ROTATION_VECTOR);
        rot = r != null ? r : sm.getDefaultSensor(Sensor.TYPE_ROTATION_VECTOR);
        lum = sm.getDefaultSensor(Sensor.TYPE_LIGHT); pro = sm.getDefaultSensor(Sensor.TYPE_PROXIMITY);
        acc = sm.getDefaultSensor(Sensor.TYPE_LINEAR_ACCELERATION);
        suite.note("Capteurs : gyroscope " + (rot != null ? "oui" : "non") + ", lumière " + (lum != null ? "oui" : "non")
                + ", proximité " + (pro != null ? "oui (portée " + pro.getMaximumRange() + " cm)" : "non"));
    }
    int absents() { return (rot == null ? 7 : 0) | (lum == null ? 8 : 0) | (pro == null ? 16 : 0) | (acc == null ? 32 : 0); }
    /** m : bits 0 a 2 orientation, 3 lumiere, 4 proximite, 5 secousse. */
    void vouloir(final int m) { h.post(new Runnable() { public void run() {
        regler(rot, 7, m, 10000); regler(lum, 8, m, 0); regler(pro, 16, m, 0); regler(acc, 32, m, 10000);
        actif = m; } }); }
    private void regler(Sensor s, int bits, int m, int us) {
        boolean av = (actif & bits) != 0, ap = (m & bits) != 0;
        if (s == null || av == ap) return;
        if (ap) sm.registerListener(this, s, us, h); else sm.unregisterListener(this, s);
    }
    @Override public void onSensorChanged(SensorEvent e) {
        if (e.sensor == rot) {
            if (n++ % 20 == 0) sens = ecran.getRotation();
            SensorManager.getQuaternionFromVector(q, e.values);
            suite.capteur("G " + (int) (q[0] * 1e4f) + " " + (int) (q[1] * 1e4f) + " " + (int) (q[2] * 1e4f) + " " + (int) (q[3] * 1e4f) + " " + sens);
        } else if (e.sensor == acc) {
            float x = e.values[0], y = e.values[1], z = e.values[2], a = (float) Math.sqrt(x * x + y * y + z * z);
            if (a > 2) suite.capteur("A " + (int) (a * 100));            // au repos, rien a dire
        } else if (e.sensor == lum) suite.capteur("H " + (int) (e.values[0] * 10));
        else if (e.sensor == pro) {
            float v = e.values[0], max = pro.getMaximumRange();
            if (!progressif && v > .05f && v < max * .95f) { progressif = true; suite.note("Proximité : distance mesurée (" + v + " cm)"); }
            suite.capteur("D " + (int) (v * 100) + " " + (int) (max * 100));
        }
    }
    @Override public void onAccuracyChanged(Sensor s, int a) { }
    void quitter() { sm.unregisterListener(this); fil.quitSafely(); }
}
