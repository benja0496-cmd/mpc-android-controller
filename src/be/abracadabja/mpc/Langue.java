package be.abracadabja.mpc;

import android.content.*;
import java.util.Locale;

/** Francais ou anglais. Le choix se fait dans la page « Connecte » ; au premier lancement, celui du telephone. */
final class Langue {
    static volatile boolean en;
    static String t(String fr, String an) { return en ? an : fr; }
    private static SharedPreferences memo(Context c) { return c.getSharedPreferences("langue", 0); }
    static String duTelephone() { return "fr".equals(Locale.getDefault().getLanguage()) ? "fr" : "en"; }
    static void lire(Context c) { en = memo(c).getBoolean("en", "en".equals(duTelephone())); }
    static boolean choisir(Context c, boolean e) { boolean change = e != en; en = e; memo(c).edit().putBoolean("en", e).apply(); return change; }
}
