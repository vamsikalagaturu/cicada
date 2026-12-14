package io.github.vamsikalagaturu.cicada;

import android.app.AlarmManager;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;
import java.io.BufferedReader;
import java.io.File;
import java.io.FileReader;
import java.util.ArrayList;
import java.util.HashSet;
import java.util.List;
import java.util.Set;

/* Schedules what the native side wrote to alarms.txt (id, due ms, kind 0 timer / 1 reminder, title, body; tab
 * separated), cancelling anything scheduled before that is no longer listed. */
final class Alarms {
    static final String CH_RINGING = "ringing", CH_REMINDER = "reminders";
    static final int KIND_ALARM = 2;

    static void channels(Context c) {
        NotificationManager nm = c.getSystemService(NotificationManager.class);
        /* the channels that once carried the ringing sound; a channel's sound is fixed once it exists */
        nm.deleteNotificationChannel("alarms");
        nm.deleteNotificationChannel("timers");
        /* silent: Ringer plays the sound and buzzes */
        NotificationChannel a = new NotificationChannel(CH_RINGING, "Alarms and timers", NotificationManager.IMPORTANCE_HIGH);
        a.setSound(null, null);
        a.enableVibration(false);
        a.setBypassDnd(true);
        a.setLockscreenVisibility(android.app.Notification.VISIBILITY_PUBLIC);
        nm.createNotificationChannel(a);
        NotificationChannel r = new NotificationChannel(CH_REMINDER, "Reminders", NotificationManager.IMPORTANCE_HIGH);
        r.enableVibration(true);
        nm.createNotificationChannel(r);
    }

    static List<String[]> read(Context c, String name) {
        List<String[]> rows = new ArrayList<>();
        File f = new File(c.getFilesDir(), name);
        if (!f.exists()) return rows;
        try (BufferedReader in = new BufferedReader(new FileReader(f))) {
            for (String line; (line = in.readLine()) != null;) rows.add(line.split("\t", -1));
        } catch (Exception e) {
            rows.clear();
        }
        return rows;
    }

    private static PendingIntent pending(Context c, int id, Intent i, int flags) {
        if (i == null) i = new Intent(c, AlarmReceiver.class);
        return PendingIntent.getBroadcast(c, id, i, flags | PendingIntent.FLAG_IMMUTABLE);
    }

    static void sync(Context c) {
        AlarmManager am = c.getSystemService(AlarmManager.class);
        SharedPreferences sp = c.getSharedPreferences("alarms", Context.MODE_PRIVATE);
        for (String id : sp.getStringSet("ids", new HashSet<>())) {
            PendingIntent old = pending(c, Integer.parseInt(id), null, PendingIntent.FLAG_NO_CREATE);
            if (old != null) {
                am.cancel(old);
                old.cancel();
            }
        }
        Set<String> ids = new HashSet<>();
        long now = System.currentTimeMillis();
        boolean exact = am.canScheduleExactAlarms();
        for (String[] r : read(c, "alarms.txt")) {
            if (r.length < 5) continue;
            int id = Integer.parseInt(r[0]);
            long when = Long.parseLong(r[1]);
            if (when <= now) continue;
            Intent i = new Intent(c, AlarmReceiver.class)
                .putExtra("id", id).putExtra("kind", Integer.parseInt(r[2]))
                .putExtra("title", r[3]).putExtra("body", r[4]);
            PendingIntent pi = pending(c, id, i, PendingIntent.FLAG_UPDATE_CURRENT);
            if (!exact) am.setAndAllowWhileIdle(AlarmManager.RTC_WAKEUP, when, pi);
            else if (r[2].equals("0")) am.setAlarmClock(new AlarmManager.AlarmClockInfo(when, Widgets.open(c, Widgets.TIMER, false)), pi);
            else am.setExactAndAllowWhileIdle(AlarmManager.RTC_WAKEUP, when, pi);
            ids.add(r[0]);
        }
        /* alarms are listed as rules in widget.txt: each one's next ring is worked out here, and again after it rings */
        for (Store.Alarm a : Store.load(c).alarms) {
            long when = Store.next(a, Math.max(a.last, now));
            if (when == 0) continue;
            Intent i = new Intent(c, AlarmReceiver.class)
                .putExtra("id", a.id).putExtra("kind", KIND_ALARM).putExtra("when", when);
            PendingIntent pi = pending(c, a.id, i, PendingIntent.FLAG_UPDATE_CURRENT);
            if (exact) am.setAlarmClock(new AlarmManager.AlarmClockInfo(when, Widgets.open(c, Widgets.ALARM, false)), pi);
            else am.setAndAllowWhileIdle(AlarmManager.RTC_WAKEUP, when, pi);
            ids.add(String.valueOf(a.id));
        }
        sp.edit().putStringSet("ids", ids).apply();
    }
}
