package io.github.vamsikalagaturu.cicada;

import android.app.PendingIntent;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.IntentFilter;
import android.content.pm.PackageInstaller;
import android.os.Build;
import java.io.ByteArrayOutputStream;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.nio.charset.StandardCharsets;
import org.json.JSONObject;

/* The latest GitHub release: its tag, and its APK handed to the system installer, which asks to confirm and, the
 * first time, to let cicada install apps. The states are UP_* in app.h. */
final class Updater {
    static final int IDLE = 0, CHECKING = 1, CHECKED = 2, DOWNLOADING = 3, FAILED = 5;
    private static final String RELEASES = "https://github.com/vamsikalagaturu/cicada/releases";
    private static final String API = "https://api.github.com/repos/vamsikalagaturu/cicada/releases/latest";
    private static final String DONE = "io.github.vamsikalagaturu.cicada.UPDATE_DONE";
    static volatile int state;
    static volatile String text = "";
    private static String tag = "";
    private static boolean listening;

    private Updater() {}

    private static synchronized boolean start(int s) {
        if (state == CHECKING || state == DOWNLOADING) return false;
        state = s;
        return true;
    }

    private static void fail(String why) {
        text = why;
        state = FAILED;
    }

    private static HttpURLConnection open(String url) throws Exception {
        HttpURLConnection c = (HttpURLConnection) new URL(url).openConnection();
        c.setConnectTimeout(15000);
        c.setReadTimeout(30000);
        c.setInstanceFollowRedirects(true);
        return c;
    }

    static void check() {
        if (!start(CHECKING)) return;
        new Thread(() -> {
            try {
                HttpURLConnection c = open(API);
                c.setRequestProperty("Accept", "application/vnd.github+json");
                if (c.getResponseCode() == 404) {
                    fail("No release published yet");
                    return;
                }
                ByteArrayOutputStream body = new ByteArrayOutputStream();
                try (InputStream in = c.getInputStream()) {
                    in.transferTo(body);
                }
                tag = new JSONObject(body.toString(StandardCharsets.UTF_8.name())).getString("tag_name");
                text = tag;
                state = CHECKED;
            } catch (Exception e) {
                fail("Could not reach GitHub");
            }
        }, "cicada-update").start();
    }

    static void install(Context ctx) {
        Context app = ctx.getApplicationContext();
        if (!start(DOWNLOADING)) return;
        listen(app);
        new Thread(() -> {
            PackageInstaller pi = app.getPackageManager().getPackageInstaller();
            int id = -1;
            try {
                PackageInstaller.SessionParams p =
                        new PackageInstaller.SessionParams(PackageInstaller.SessionParams.MODE_FULL_INSTALL);
                p.setAppPackageName(app.getPackageName());
                id = pi.createSession(p);
                try (PackageInstaller.Session s = pi.openSession(id)) {
                    HttpURLConnection c = open(RELEASES + "/latest/download/cicada.apk");
                    try (InputStream in = c.getInputStream();
                         OutputStream out = s.openWrite("cicada.apk", 0, c.getContentLengthLong())) {
                        in.transferTo(out);
                        s.fsync(out);
                    }
                    Intent done = new Intent(DONE).setPackage(app.getPackageName());
                    /* mutable: the installer adds its status to it */
                    PendingIntent pend = PendingIntent.getBroadcast(app, 0, done,
                            PendingIntent.FLAG_UPDATE_CURRENT | PendingIntent.FLAG_MUTABLE);
                    s.commit(pend.getIntentSender());
                }
            } catch (Exception e) {
                if (id >= 0) pi.abandonSession(id);
                fail("Could not download the update");
            }
        }, "cicada-update").start();
    }

    private static synchronized void listen(Context app) {
        if (listening) return;
        listening = true;
        BroadcastReceiver r = new BroadcastReceiver() {
            @Override
            public void onReceive(Context c, Intent i) {
                int st = i.getIntExtra(PackageInstaller.EXTRA_STATUS, PackageInstaller.STATUS_FAILURE);
                if (st == PackageInstaller.STATUS_PENDING_USER_ACTION) {
                    Intent confirm = i.getParcelableExtra(Intent.EXTRA_INTENT);
                    if (confirm != null) c.startActivity(confirm.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK));
                } else if (st == PackageInstaller.STATUS_SUCCESS || st == PackageInstaller.STATUS_FAILURE_ABORTED) {
                    /* installed (this process ends with the old version), or cancelled: Update is offered again */
                    text = tag;
                    state = CHECKED;
                } else if (st == PackageInstaller.STATUS_FAILURE_CONFLICT) {
                    fail("Installed from another build: uninstall it first");
                } else {
                    fail("The update did not install");
                }
            }
        };
        IntentFilter f = new IntentFilter(DONE);
        if (Build.VERSION.SDK_INT >= 33) app.registerReceiver(r, f, Context.RECEIVER_NOT_EXPORTED);
        else app.registerReceiver(r, f);
    }
}
