package io.github.vamsikalagaturu.cicada;

import android.app.Notification;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.net.Uri;
import android.text.format.DateFormat;
import android.util.Log;
import java.io.IOException;
import java.util.Calendar;

public class AlarmReceiver extends BroadcastReceiver {
    @Override
    public void onReceive(Context c, Intent i) {
        int kind = i.getIntExtra("kind", 1);
        if (kind == Alarms.KIND_ALARM) {
            alarm(c, i.getIntExtra("id", 0), i.getLongExtra("when", 0));
            return;
        }
        int id = i.getIntExtra("id", 0);
        if (kind == 0) {
            timer(c, id, i.getStringExtra("title"), i.getStringExtra("body"));
            return;
        }
        Notification n = new Notification.Builder(c, Alarms.CH_REMINDER)
            .setSmallIcon(R.drawable.ic_notification)
            .setColor(0xFFEBCB8B)
            .setContentTitle(i.getStringExtra("title"))
            .setContentText(i.getStringExtra("body"))
            .setCategory(Notification.CATEGORY_REMINDER)
            .setVisibility(Notification.VISIBILITY_PUBLIC)
            .setContentIntent(Widgets.open(c, Widgets.REMIND, false))
            .setAutoCancel(true)
            .build();
        c.getSystemService(NotificationManager.class).notify(id, n);
        Widgets.refreshAll(c);
    }

    private static PendingIntent ringing(Context c, int kind, int id) {
        Intent show = new Intent(c, CicadaActivity.class)
            .addFlags(Intent.FLAG_ACTIVITY_NEW_TASK)
            .putExtra("tab", Widgets.tab(kind))
            .putExtra("alarm", true);
        return PendingIntent.getActivity(c, 0x200 | id, show,
            PendingIntent.FLAG_IMMUTABLE | PendingIntent.FLAG_UPDATE_CURRENT);
    }

    /* Ringer posts the notification and plays the sound; if Android refuses it the start, the ring is at least shown */
    private static void ring(Context c, int id, Notification n, String sound) {
        try {
            Ringer.start(c, id, n, sound);
        } catch (RuntimeException e) {
            Log.w("cicada", "ringer " + id, e);
            c.getSystemService(NotificationManager.class).notify(id, n);
        }
    }

    private static void timer(Context c, int id, String title, String body) {
        PendingIntent full = ringing(c, Widgets.TIMER, id);
        Notification n = new Notification.Builder(c, Alarms.CH_RINGING)
            .setSmallIcon(R.drawable.ic_notification)
            .setColor(0xFFD08770)
            .setContentTitle(title)
            .setContentText(body)
            .setCategory(Notification.CATEGORY_ALARM)
            .setFullScreenIntent(full, true)
            .setContentIntent(full)
            .setOngoing(true)
            .addAction(new Notification.Action.Builder(null, "+1 min", act(c, "t_snooze", id)).build())
            .addAction(new Notification.Action.Builder(null, "Stop", act(c, "t_reset", id)).build())
            .build();
        String sound = Store.load(c).timerSound;
        /* widget.txt written before timers had a sound: the native side's default (SOUND_KALIMBA in app.h) */
        if (sound.isEmpty()) sound = "android.resource://" + c.getPackageName() + "/raw/cicada_kalimba";
        ring(c, id, n, sound);
        Widgets.refreshAll(c);
    }

    private static PendingIntent act(Context c, String cmd, int id) {
        Intent i = new Intent(c, WidgetAction.class).setData(Uri.parse("cicada://" + cmd + "/" + id + "/0"));
        return PendingIntent.getBroadcast(c, 0, i, PendingIntent.FLAG_IMMUTABLE | PendingIntent.FLAG_UPDATE_CURRENT);
    }

    /* The ring is recorded here too, so the next one is scheduled even if cicada never opens; cicada replays the
     * queued a_ring and shows its own ringing screen, which the full-screen intent brings up over the lock screen. */
    private static void alarm(Context c, int id, long when) {
        Store s = Store.load(c);
        Store.Alarm a = s.alarm(id);
        long now = System.currentTimeMillis();
        if (a == null) return;
        boolean sound = Store.ring(a, when, now);
        try {
            Store.queue(c, now, "a_ring", id, when, "");
            s.save(c);
        } catch (IOException e) {
            Log.w("cicada", "alarm " + id, e);
        }
        Alarms.sync(c);
        Widgets.refreshAll(c);
        if (!sound) return;

        PendingIntent full = ringing(c, Widgets.ALARM, id);
        Calendar k = Calendar.getInstance();
        k.setTimeInMillis(when);
        String time = DateFormat.format(DateFormat.is24HourFormat(c) ? "HH:mm" : "h:mm a", k).toString();
        Notification.Builder b = new Notification.Builder(c, Alarms.CH_RINGING)
            .setSmallIcon(R.drawable.ic_notification)
            .setColor(0xFF88C0D0)
            .setContentTitle(a.label.isEmpty() ? "Alarm" : a.label)
            .setContentText(time)
            .setCategory(Notification.CATEGORY_ALARM)
            .setFullScreenIntent(full, true)
            .setContentIntent(full)
            .setOngoing(true);
        if (a.snooze > 0)
            b.addAction(new Notification.Action.Builder(null, "Snooze " + a.snooze + " min", act(c, "a_snooze", id)).build());
        b.addAction(new Notification.Action.Builder(null, "Stop", act(c, "a_stop", id)).build());
        ring(c, id, b.build(), a.sound);
    }
}
