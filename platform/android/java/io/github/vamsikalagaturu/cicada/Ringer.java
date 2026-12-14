package io.github.vamsikalagaturu.cicada;

import android.app.Notification;
import android.app.NotificationManager;
import android.app.Service;
import android.content.Context;
import android.content.Intent;
import android.content.pm.ServiceInfo;
import android.media.AudioAttributes;
import android.media.MediaPlayer;
import android.media.RingtoneManager;
import android.net.Uri;
import android.os.Handler;
import android.os.IBinder;
import android.os.Looper;
import android.os.VibrationEffect;
import android.os.Vibrator;
import android.os.VibratorManager;
import android.util.Log;
import java.util.LinkedHashMap;
import java.util.Map;

/* Plays a ringing alarm or timer until it is stopped, snoozed, or has rung for LIMIT. A notification's own sound
 * is cut short as soon as the screen comes on, so the ringing notifications are silent and the sound comes from
 * here: a foreground service, which also keeps cicada alive while it rings. The latest ring is the one heard;
 * each ringing id keeps its notification until it is stopped. */
public class Ringer extends Service {
    private static final long LIMIT = 10 * 60_000L, RAMP = 30_000L, STEP = 250;
    private static final float QUIET = 0.15f;
    private static final long[] BUZZ = {0, 700, 500};
    private static final AudioAttributes ALARM = new AudioAttributes.Builder()
        .setUsage(AudioAttributes.USAGE_ALARM)
        .setContentType(AudioAttributes.CONTENT_TYPE_SONIFICATION)
        .build();

    /* the running service, so a stop can reach it from a receiver without starting it */
    private static Ringer running;

    private final Map<Integer, Notification> ringing = new LinkedHashMap<>();
    private final Handler handler = new Handler(Looper.getMainLooper());
    private MediaPlayer player;
    private long started;

    /* sound: a ringtone URI, or empty for the phone's alarm sound */
    static void start(Context c, int id, Notification n, String sound) {
        Intent i = new Intent(c, Ringer.class).putExtra("id", id).putExtra("n", n).putExtra("sound", sound);
        c.startForegroundService(i);
    }

    static void stop(int id) {
        if (running != null) running.end(id);
    }

    @Override
    public int onStartCommand(Intent i, int flags, int startId) {
        running = this;
        Notification n = i == null ? null : (Notification) i.getParcelableExtra("n");
        if (n == null) {
            if (ringing.isEmpty()) stopSelf();
            return START_NOT_STICKY;
        }
        int id = i.getIntExtra("id", 0);
        ringing.put(id, n);
        startForeground(id, n, ServiceInfo.FOREGROUND_SERVICE_TYPE_MEDIA_PLAYBACK);
        play(i.getStringExtra("sound"));
        return START_NOT_STICKY;
    }

    private void end(int id) {
        if (!ringing.containsKey(id)) return;
        ringing.remove(id);
        getSystemService(NotificationManager.class).cancel(id);
        if (ringing.isEmpty()) {
            silence();
            stopForeground(STOP_FOREGROUND_REMOVE);
            stopSelf();
            return;
        }
        /* another is still ringing: its notification becomes the service's */
        Map.Entry<Integer, Notification> next = ringing.entrySet().iterator().next();
        startForeground(next.getKey(), next.getValue(), ServiceInfo.FOREGROUND_SERVICE_TYPE_MEDIA_PLAYBACK);
    }

    private void play(String sound) {
        silence();
        Uri uri = sound == null || sound.isEmpty() ? null : Uri.parse(sound);
        player = open(uri);
        if (player == null) player = open(RingtoneManager.getDefaultUri(RingtoneManager.TYPE_ALARM));
        if (player == null) player = open(RingtoneManager.getDefaultUri(RingtoneManager.TYPE_RINGTONE));
        started = System.currentTimeMillis();
        if (player != null) {
            player.setVolume(QUIET, QUIET);
            player.start();
            handler.post(ramp);
        }
        Vibrator v = getSystemService(VibratorManager.class).getDefaultVibrator();
        v.vibrate(VibrationEffect.createWaveform(BUZZ, 0), ALARM);
        handler.postDelayed(this::silence, LIMIT);
    }

    private MediaPlayer open(Uri uri) {
        if (uri == null) return null;
        MediaPlayer p = new MediaPlayer();
        try {
            p.setAudioAttributes(ALARM);
            p.setDataSource(this, uri);
            p.setLooping(true);
            p.prepare();
            return p;
        } catch (Exception e) {
            Log.w("cicada", "sound " + uri, e);
            p.release();
            return null;
        }
    }

    /* from quiet to full over RAMP */
    private final Runnable ramp = new Runnable() {
        @Override
        public void run() {
            if (player == null) return;
            float k = Math.min(1f, QUIET + (1f - QUIET) * (System.currentTimeMillis() - started) / RAMP);
            player.setVolume(k, k);
            if (k < 1f) handler.postDelayed(this, STEP);
        }
    };

    /* the sound and buzzing stop; the notifications stay until each ring is stopped */
    private void silence() {
        handler.removeCallbacksAndMessages(null);
        if (player != null) {
            player.stop();
            player.release();
            player = null;
        }
        getSystemService(VibratorManager.class).getDefaultVibrator().cancel();
    }

    @Override
    public void onDestroy() {
        silence();
        running = null;
        super.onDestroy();
    }

    @Override
    public IBinder onBind(Intent i) {
        return null;
    }
}
