package be.abracadabja.mpc;

import android.content.*;
import android.content.pm.PackageManager;
import android.os.Build;

/** Apres une mise a jour ou un redemarrage du telephone : remettre le MIDI en place avant que la MPC ne passe. */
public final class Reveil extends BroadcastReceiver {
    @Override public void onReceive(Context c, Intent i) {
        String a = i.getAction();
        if (!Intent.ACTION_BOOT_COMPLETED.equals(a) && !Intent.ACTION_MY_PACKAGE_REPLACED.equals(a)) return;
        if (Build.VERSION.SDK_INT >= 31 && c.checkSelfPermission("android.permission.BLUETOOTH_CONNECT") != PackageManager.PERMISSION_GRANTED) return;
        if (Liaison.prendre(c).arretVoulu()) return;
        Intent s = new Intent(c, Fond.class);
        try {
            if (Build.VERSION.SDK_INT >= 26) Context.class.getMethod("startForegroundService", Intent.class).invoke(c, s); else c.startService(s);
        } catch (Exception e) { android.util.Log.e("MPCControleur", "reveil", e); }
    }
}
