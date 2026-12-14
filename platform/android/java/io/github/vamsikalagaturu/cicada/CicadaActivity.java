package io.github.vamsikalagaturu.cicada;

import android.Manifest;
import android.app.NativeActivity;
import android.app.NotificationManager;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.graphics.Insets;
import android.graphics.Rect;
import android.database.Cursor;
import android.media.AudioAttributes;
import android.media.MediaPlayer;
import android.media.RingtoneManager;
import android.util.Log;
import android.net.Uri;
import android.view.View;
import android.view.ViewTreeObserver;
import android.view.WindowInsets;
import android.os.Bundle;
import android.text.Editable;
import android.text.InputType;
import android.text.TextWatcher;
import android.view.WindowManager;
import android.view.inputmethod.EditorInfo;
import android.view.inputmethod.InputMethodManager;
import android.widget.EditText;
import android.widget.FrameLayout;

/* The native window plus what only Java can reach. Called from the native thread (platform_android.c). */
public class CicadaActivity extends NativeActivity {
    private volatile String answer;
    private static final long SPLASH_MAX = 1500;
    private volatile boolean drawn;

    /* the native side's first frame is on screen */
    public void ready() {
        drawn = true;
    }

    @Override
    protected void onCreate(Bundle state) {
        super.onCreate(state);
        /* edge to edge: the window never changes size as bars come and go, which raylib's fixed-size surface needs */
        getWindow().setDecorFitsSystemWindows(false);
        getWindow().setStatusBarColor(0);
        getWindow().setNavigationBarColor(0);
        getWindow().setNavigationBarContrastEnforced(false);
        Alarms.channels(this);
        remember(getIntent());
        /* The splash stays until the native side has drawn a frame: the first launch after an install compiles the
         * shaders, and the window would otherwise show empty in between. Not past SPLASH_MAX, whatever happens. */
        long shown = System.currentTimeMillis();
        View decor = getWindow().getDecorView();
        decor.getViewTreeObserver().addOnPreDrawListener(new ViewTreeObserver.OnPreDrawListener() {
            @Override
            public boolean onPreDraw() {
                if (!drawn && System.currentTimeMillis() - shown < SPLASH_MAX) {
                    decor.postDelayed(decor::invalidate, 16);
                    return false;
                }
                decor.getViewTreeObserver().removeOnPreDrawListener(this);
                return true;
            }
        });
        if (checkSelfPermission(Manifest.permission.POST_NOTIFICATIONS) != PackageManager.PERMISSION_GRANTED)
            requestPermissions(new String[] {Manifest.permission.POST_NOTIFICATIONS}, 1);
    }

    /* alarms.txt and widget.txt were just rewritten */
    public void sync() {
        Alarms.sync(this);
        Widgets.refreshAll(this);
    }

    private volatile int launch = -1;

    private void remember(Intent i) {
        int tab = i.getIntExtra("tab", -1);
        if (tab >= 0) launch = tab | (i.getBooleanExtra("new_reminder", false) ? 0x100 : 0);
        /* a ringing alarm's full-screen intent: show over the lock screen and wake it, for as long as cicada stays
         * in front (onStop takes it back) */
        if (i.getBooleanExtra("alarm", false)) {
            setShowWhenLocked(true);
            setTurnScreenOn(true);
        }
    }

    @Override
    protected void onStop() {
        super.onStop();
        setShowWhenLocked(false);
        setTurnScreenOn(false);
    }

    @Override
    protected void onNewIntent(Intent i) {
        super.onNewIntent(i);
        remember(i);
    }

    /* the tab a widget or notification opened cicada on, once; -1 if none */
    public int takeLaunch() {
        int l = launch;
        launch = -1;
        return l;
    }

    public void updateCheck() {
        Updater.check();
    }

    public int updateState() {
        return Updater.state;
    }

    public String updateText() {
        return Updater.text;
    }

    public void updateInstall() {
        Updater.install(this);
    }

    public void dismiss(int id) {
        Ringer.stop(id);
        getSystemService(NotificationManager.class).cancel(id);
    }

    /* the phone's alarm sounds, "uri\ttitle\n" each */
    public String sounds() {
        RingtoneManager rm = new RingtoneManager(this);
        rm.setType(RingtoneManager.TYPE_ALARM);
        StringBuilder b = new StringBuilder();
        try (Cursor c = rm.getCursor()) {
            while (c.moveToNext()) {
                String title = c.getString(RingtoneManager.TITLE_COLUMN_INDEX);
                b.append(rm.getRingtoneUri(c.getPosition())).append('\t')
                    .append(title == null ? "" : title.replace('\t', ' ').replace('\n', ' ')).append('\n');
            }
        } catch (RuntimeException e) {
            Log.w("cicada", "sounds", e);
        }
        return b.toString();
    }

    private MediaPlayer previewing;

    /* uri empty: the phone's alarm sound; null stops */
    public void preview(String uri) {
        runOnUiThread(() -> {
            if (previewing != null) {
                previewing.release();
                previewing = null;
            }
            if (uri == null) return;
            Uri u = uri.isEmpty() ? RingtoneManager.getDefaultUri(RingtoneManager.TYPE_ALARM) : Uri.parse(uri);
            MediaPlayer p = new MediaPlayer();
            try {
                p.setAudioAttributes(new AudioAttributes.Builder().setUsage(AudioAttributes.USAGE_ALARM)
                    .setContentType(AudioAttributes.CONTENT_TYPE_SONIFICATION).build());
                p.setDataSource(this, u);
                p.setLooping(true);
                p.prepare();
                p.setVolume(PREVIEW_VOLUME, PREVIEW_VOLUME);
                p.start();
                previewing = p;
            } catch (Exception e) {
                Log.w("cicada", "preview " + u, e);
                p.release();
            }
        });
    }

    /* the alarm stream is usually loud: a preview only has to tell sounds apart */
    private static final float PREVIEW_VOLUME = 0.4f;

    @Override
    protected void onPause() {
        super.onPause();
        preview(null);
    }

    /* The keyboard types into an invisible EditText and every change reaches the native side, which draws the text
     * in its own field. A real EditText rather than raw key events: swipe typing, autocorrect and voice all commit
     * text through its InputConnection. */
    private EditText typing;
    private boolean setting;

    public void askText(String title, String initial) {
        runOnUiThread(() -> {
            if (typing == null) {
                typing = new EditText(this);
                typing.setInputType(InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_FLAG_CAP_SENTENCES);
                typing.setSingleLine();
                typing.setImeOptions(EditorInfo.IME_ACTION_DONE);
                typing.setAlpha(0f);
                typing.setBackground(null);
                typing.addTextChangedListener(new TextWatcher() {
                    public void beforeTextChanged(CharSequence s, int a, int b, int n) {}
                    public void onTextChanged(CharSequence s, int a, int b, int n) {}
                    public void afterTextChanged(Editable s) { if (!setting) answer = s.toString(); }
                });
                typing.setOnEditorActionListener((view, action, event) -> {
                    hideKeyboard();
                    return true;
                });
                addContentView(typing, new FrameLayout.LayoutParams(1, 1));
                /* the window stays put: the native side moves its sheet above the keyboard (keyboard()) */
                getWindow().setSoftInputMode(WindowManager.LayoutParams.SOFT_INPUT_ADJUST_NOTHING);
            }
            typing.setHint(title);
            setting = true;
            typing.setText(initial);
            setting = false;
            typing.setSelection(typing.getText().length());
            typing.requestFocus();
            getSystemService(InputMethodManager.class).showSoftInput(typing, InputMethodManager.SHOW_IMPLICIT);
        });
    }

    public void endText() {
        runOnUiThread(this::hideKeyboard);
    }

    private void hideKeyboard() {
        if (typing == null) return;
        getSystemService(InputMethodManager.class).hideSoftInputFromWindow(typing.getWindowToken(), 0);
        typing.clearFocus();
    }

    /* pixels the on-screen keyboard covers at the bottom, 0 when it is hidden */
    public int keyboard() {
        WindowInsets w = getWindow().getDecorView().getRootWindowInsets();
        return w == null ? 0 : w.getInsets(WindowInsets.Type.ime()).bottom;
    }

    /* "left top right bottom" in pixels: how far system bars and the display cutout reach into the view the native
     * side draws in (the window may already sit below the status bar) */
    public String insets() {
        View v = getWindow().getDecorView();
        WindowInsets w = v.getRootWindowInsets();
        if (w == null) return null;
        Insets i = w.getInsets(WindowInsets.Type.systemBars() | WindowInsets.Type.displayCutout());
        int[] at = new int[2];
        v.getLocationOnScreen(at);
        Rect screen = getWindowManager().getCurrentWindowMetrics().getBounds();
        int left = Math.max(0, i.left - at[0]);
        int top = Math.max(0, i.top - at[1]);
        int right = Math.max(0, at[0] + v.getWidth() - (screen.width() - i.right));
        int bottom = Math.max(0, at[1] + v.getHeight() - (screen.height() - i.bottom));
        return left + " " + top + " " + right + " " + bottom;
    }

    public String takeText() {
        String a = answer;
        answer = null;
        return a;
    }
}
