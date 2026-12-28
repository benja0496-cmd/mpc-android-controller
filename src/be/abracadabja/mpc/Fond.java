package be.abracadabja.mpc;

import android.app.*;
import android.content.*;
import android.os.*;

/** Garde le service MIDI present quand l'application n'est plus a l'ecran : sinon la MPC peut enregistrer le telephone sans MIDI et le cacher. */
public final class Fond extends Service {
    private static final String CANAL = "liaison";
    @Override public IBinder onBind(Intent i) { return null; }
    @Override public int onStartCommand(Intent i, int f, int id) {
        if (i != null && "quitter".equals(i.getAction())) {
            stopForeground(true); stopSelf(); Liaison.prendre(this).arret(true); Liaison.prendre(this).quitter();
            MainActivity a = MainActivity.ici; if (a != null) a.finishAndRemoveTask();
            new Handler(Looper.getMainLooper()).postDelayed(new Runnable() { public void run() { android.os.Process.killProcess(android.os.Process.myPid()); } }, 1500);
            return START_NOT_STICKY;
        }
        Langue.lire(this);
        final int FIXE = 0x04000000;                                  // PendingIntent.FLAG_IMMUTABLE
        PendingIntent ouvrir = PendingIntent.getActivity(this, 0, new Intent(this, MainActivity.class), FIXE),
                quitter = PendingIntent.getService(this, 1, new Intent(this, Fond.class).setAction("quitter"), FIXE);
        Notification.Builder b = new Notification.Builder(this);
        if (Build.VERSION.SDK_INT >= 26) try {                         // canaux de notification : absents de la bibliotheque de compilation
            Class<?> k = Class.forName("android.app.NotificationChannel");
            Object c = k.getConstructor(String.class, CharSequence.class, int.class).newInstance(CANAL, Langue.t("Liaison avec la MPC", "Link with the MPC"), 2);
            NotificationManager.class.getMethod("createNotificationChannel", k).invoke(getSystemService(NOTIFICATION_SERVICE), c);
            Notification.Builder.class.getMethod("setChannelId", String.class).invoke(b, CANAL);
        } catch (Exception e) { android.util.Log.e("MPCControleur", "canal", e); }
        b.setSmallIcon(android.R.drawable.stat_sys_data_bluetooth).setContentTitle(Langue.t("MPC Contrôleur prêt", "MPC Controller ready")).setContentText(Langue.t("Le MIDI reste visible pour la MPC", "The MIDI stays visible for the MPC"))
                .setContentIntent(ouvrir).setOngoing(true).addAction(new Notification.Action.Builder(null, Langue.t("Quitter", "Quit"), quitter).build());
        startForeground(1, b.build());
        Liaison l = Liaison.prendre(this);
        if (MainActivity.ici == null && !l.ouverte()) { l.devant(false); l.demarrer(); }      // lance par le telephone, sans ecran
        return START_NOT_STICKY;
    }
}
