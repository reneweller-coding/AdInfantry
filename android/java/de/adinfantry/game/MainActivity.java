package de.adinfantry.game;

import android.app.NativeActivity;
import android.content.ClipData;
import android.content.ClipboardManager;
import android.content.Context;
import android.os.Build;
import android.os.Bundle;
import android.os.VibrationEffect;
import android.os.Vibrator;
import android.view.DisplayCutout;
import android.view.View;
import android.view.Window;
import android.view.WindowInsets;
import android.view.WindowInsetsController;
import android.view.WindowManager;

/**
 * The game is native (libmain.so, raylib). This class does what only Java can: hides the system's bars, keeps the
 * screen on, and gives src/Platform.cpp the cut-out, the clipboard and the vibration.
 */
public class MainActivity extends NativeActivity {
    @Override
    protected void onCreate(Bundle state) {
        super.onCreate(state);
        Window window = getWindow();
        window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        // 60 pictures a second are enough; 120 would only empty the battery.
        WindowManager.LayoutParams p = window.getAttributes();
        p.preferredRefreshRate = 60.0f;
        window.setAttributes(p);
    }

    @Override
    public void onWindowFocusChanged(boolean hasFocus) {
        super.onWindowFocusChanged(hasFocus);
        if (hasFocus) hideSystemBars();
    }

    @Override
    protected void onResume() {
        super.onResume();
        hideSystemBars();
    }

    private void hideSystemBars() {
        Window window = getWindow();
        if (Build.VERSION.SDK_INT >= 30) {
            window.setDecorFitsSystemWindows(false);
            WindowInsetsController c = window.getInsetsController();
            if (c != null) {
                c.hide(WindowInsets.Type.statusBars() | WindowInsets.Type.navigationBars());
                c.setSystemBarsBehavior(WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE);
            }
        } else {
            window.getDecorView().setSystemUiVisibility(View.SYSTEM_UI_FLAG_LAYOUT_STABLE
                | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN
                | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION | View.SYSTEM_UI_FLAG_FULLSCREEN
                | View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY);
        }
    }

    /** Called by the game: the pixels a camera's cut-out takes, left, top, right, bottom. */
    public int[] safeInsets() {
        int[] r = new int[4];
        if (Build.VERSION.SDK_INT < 28) return r;
        WindowInsets insets = getWindow().getDecorView().getRootWindowInsets();
        DisplayCutout cut = insets == null ? null : insets.getDisplayCutout();
        if (cut == null) return r;
        r[0] = cut.getSafeInsetLeft();
        r[1] = cut.getSafeInsetTop();
        r[2] = cut.getSafeInsetRight();
        r[3] = cut.getSafeInsetBottom();
        return r;
    }

    /** Called by the game: a text for the clipboard. */
    public void copyText(final String text) {
        runOnUiThread(new Runnable() {
            @Override
            public void run() {
                ClipboardManager c = (ClipboardManager) getSystemService(Context.CLIPBOARD_SERVICE);
                if (c != null) c.setPrimaryClip(ClipData.newPlainText("Ad Infantry", text));
            }
        });
    }

    /** Called by the game: a knock. */
    public void shake(int milliseconds, int strength) {
        Vibrator v = (Vibrator) getSystemService(Context.VIBRATOR_SERVICE);
        if (v != null && v.hasVibrator()) v.vibrate(VibrationEffect.createOneShot(Math.max(10, milliseconds), Math.min(255, Math.max(1, strength))));
    }

    /** Called by the game: the back key on the title page. */
    public void toBackground() {
        runOnUiThread(new Runnable() {
            @Override
            public void run() {
                moveTaskToBack(true);
            }
        });
    }
}
