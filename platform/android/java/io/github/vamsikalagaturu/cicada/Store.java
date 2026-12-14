package io.github.vamsikalagaturu.cicada;

import android.content.Context;
import java.io.File;
import java.io.FileWriter;
import java.io.IOException;
import java.util.ArrayList;
import java.util.Calendar;
import java.util.List;
import java.util.Locale;

/* widget.txt, the snapshot the native side exports (export_widget in model.c), as the widgets read it and as their
 * buttons change it while cicada may be closed. Each change is also queued for the native side (model_commands),
 * whose state.txt stays the truth: the snapshot only has to look right until cicada next opens. */
final class Store {
    static final int IDLE = 0, RUN = 1, PAUSE = 2, RING = 3;

    static final class Timer {
        int id, state;
        long dur, end, remain;
        String label;
    }

    static final class City {
        String name, tz, code;
    }

    static final class Reminder {
        int id;
        long when;
        String text;
    }

    /* days: bit 0 Monday .. bit 6 Sunday, none rings once; the native Alarm in app.h */
    static final class Alarm {
        int id, hour, min, days, snooze;
        boolean on;
        long snoozeAt, last;
        String label;
        String sound = "", soundName = "";
    }

    boolean h24 = true;
    String timerSound = "", timerSoundName = "";
    int next = 100;
    final List<Alarm> alarms = new ArrayList<>();
    final List<City> cities = new ArrayList<>();
    final List<Timer> timers = new ArrayList<>();
    boolean swRun;
    long swStart, swAcc;
    int nlaps;
    final List<Long> laps = new ArrayList<>();
    final List<Reminder> rems = new ArrayList<>();

    static Store load(Context c) {
        Store s = new Store();
        for (String[] r : Alarms.read(c, "widget.txt")) {
            try {
                switch (r[0]) {
                case "h24": s.h24 = r[1].equals("1"); break;
                case "next": s.next = Integer.parseInt(r[1]); break;
                case "city": {
                    City ct = new City();
                    ct.name = r[1];
                    ct.tz = r[2];
                    ct.code = r.length > 3 ? r[3] : r[1].substring(0, Math.min(3, r[1].length())).toUpperCase();
                    s.cities.add(ct);
                    break;
                }
                case "timer": {
                    Timer t = new Timer();
                    t.id = Integer.parseInt(r[1]);
                    t.state = Integer.parseInt(r[2]);
                    t.dur = Long.parseLong(r[3]);
                    t.end = Long.parseLong(r[4]);
                    t.remain = Long.parseLong(r[5]);
                    t.label = r.length > 6 ? r[6] : "";
                    s.timers.add(t);
                    break;
                }
                case "sw":
                    s.swRun = r[1].equals("1");
                    s.swStart = Long.parseLong(r[2]);
                    s.swAcc = Long.parseLong(r[3]);
                    s.nlaps = Integer.parseInt(r[4]);
                    break;
                case "lap": s.laps.add(Long.parseLong(r[1])); break;
                case "rem": {
                    Reminder m = new Reminder();
                    m.id = Integer.parseInt(r[1]);
                    m.when = Long.parseLong(r[2]);
                    m.text = r.length > 3 ? r[3] : "";
                    s.rems.add(m);
                    break;
                }
                case "alarm": {
                    Alarm a = new Alarm();
                    a.id = Integer.parseInt(r[1]);
                    a.on = r[2].equals("1");
                    a.hour = Integer.parseInt(r[3]);
                    a.min = Integer.parseInt(r[4]);
                    a.days = Integer.parseInt(r[5]);
                    a.snooze = Integer.parseInt(r[6]);
                    a.snoozeAt = Long.parseLong(r[7]);
                    a.last = Long.parseLong(r[8]);
                    a.label = r.length > 9 ? r[9] : "";
                    s.alarms.add(a);
                    break;
                }
                /* follows its alarm's line */
                case "asound": {
                    Alarm a = s.alarm(Integer.parseInt(r[1]));
                    if (a != null) {
                        a.sound = r[2];
                        a.soundName = r.length > 3 ? r[3] : "";
                    }
                    break;
                }
                case "tsound":
                    s.timerSound = r[1];
                    s.timerSoundName = r.length > 2 ? r[2] : "";
                    break;
                }
            } catch (RuntimeException e) {
                // a line from an older or half-written file: skip it
            }
        }
        return s;
    }

    Timer timer(int id) {
        for (Timer t : timers)
            if (t.id == id) return t;
        return null;
    }

    static boolean ringing(Timer t, long now) { return t.state == RING || (t.state == RUN && t.end <= now); }

    static long left(Timer t, long now) {
        if (ringing(t, now)) return 0;
        return t.state == RUN ? t.end - now : t.remain;
    }

    long swElapsed(long at) { return swAcc + (swRun ? at - swStart : 0); }

    Alarm alarm(int id) {
        for (Alarm a : alarms)
            if (a.id == id) return a;
        return null;
    }

    /* the first ring after `after`, 0 if none: alarm_next in model.c */
    static long next(Alarm a, long after) {
        long best = a.snoozeAt > after ? a.snoozeAt : 0;
        if (!a.on) return best;
        for (int d = 0; d <= 7; d++) {
            Calendar k = Calendar.getInstance();
            k.setTimeInMillis(after);
            k.add(Calendar.DAY_OF_MONTH, d);
            k.set(Calendar.HOUR_OF_DAY, a.hour);
            k.set(Calendar.MINUTE, a.min);
            k.set(Calendar.SECOND, 0);
            k.set(Calendar.MILLISECOND, 0);
            long ms = k.getTimeInMillis();
            int bit = (k.get(Calendar.DAY_OF_WEEK) + 5) % 7;
            if (ms <= after || (a.days != 0 && (a.days & 1 << bit) == 0)) continue;
            return best != 0 && best < ms ? best : ms;
        }
        return best;
    }

    static long due(Alarm a) { return next(a, a.last); }

    /* false when that ring was already handled or is too late to sound: alarm_ring in model.c */
    static boolean ring(Alarm a, long at, long now) {
        if (at <= a.last) return false;
        a.last = at;
        if (now - at > 10 * 60000) return false;
        if (at == a.snoozeAt) a.snoozeAt = 0;
        else if (a.days == 0) a.on = false;
        return true;
    }

    /* the same rules as the native side's timer_toggle_at, sw_toggle_at, ... in model.c */
    void apply(String cmd, int id, long dur, String label, long at) {
        Timer t = timer(id);
        Alarm al = alarm(id);
        switch (cmd) {
        case "a_ring":
            if (al != null) ring(al, dur, at);
            break;
        case "a_stop":
            if (al != null) al.snoozeAt = 0;
            break;
        case "a_snooze":
            if (al != null) al.snoozeAt = al.snooze > 0 ? at + al.snooze * 60000L : 0;
            break;
        case "a_switch":
            if (al == null) break;
            al.on = !al.on;
            al.snoozeAt = 0;
            if (al.on) al.last = at;
            break;
        case "sw_toggle":
            if (swRun) swAcc += at - swStart;
            else swStart = at;
            swRun = !swRun;
            break;
        case "sw_lap":
            if (!swRun || nlaps >= 99) break;
            laps.add(swElapsed(at));
            nlaps++;
            break;
        case "sw_reset":
            swRun = false;
            swStart = swAcc = 0;
            nlaps = 0;
            laps.clear();
            break;
        case "t_toggle":
            if (t == null) break;
            if (ringing(t, at)) {
                t.state = IDLE;
                t.remain = t.dur;
            } else if (t.state == RUN) {
                t.remain = t.end - at;
                t.state = PAUSE;
            } else {
                if (t.remain <= 0) t.remain = t.dur;
                t.end = at + t.remain;
                t.state = RUN;
            }
            break;
        case "t_reset":
            if (t == null) break;
            t.state = IDLE;
            t.remain = t.dur;
            break;
        case "t_snooze":
            if (t == null) break;
            t.remain = 60000;
            t.end = at + 60000;
            t.state = RUN;
            break;
        case "t_add": {
            if (t != null || dur <= 0 || timers.size() >= 12) break;
            Timer n = new Timer();
            n.id = id;
            n.state = RUN;
            n.dur = n.remain = dur;
            n.end = at + dur;
            n.label = label;
            timers.add(n);
            next = Math.max(next, id + 1);
            break;
        }
        }
    }

    static String dur(long ms) {
        long s = Math.max(0, ms) / 1000;
        if (s >= 3600) return String.format(Locale.ROOT, "%d:%02d:%02d", s / 3600, s / 60 % 60, s % 60);
        return String.format(Locale.ROOT, "%02d:%02d", s / 60, s % 60);
    }

    /* widget.txt, and the timer lines of alarms.txt (reminder lines are kept as the native side wrote them) */
    void save(Context c) throws IOException {
        StringBuilder w = new StringBuilder();
        w.append("h24\t").append(h24 ? 1 : 0).append("\nnext\t").append(next).append('\n');
        for (City ct : cities) w.append("city\t").append(ct.name).append('\t').append(ct.tz).append('\t').append(ct.code).append('\n');
        for (Timer t : timers)
            w.append("timer\t").append(t.id).append('\t').append(t.state).append('\t').append(t.dur).append('\t')
                .append(t.end).append('\t').append(t.remain).append('\t').append(t.label).append('\n');
        w.append("sw\t").append(swRun ? 1 : 0).append('\t').append(swStart).append('\t').append(swAcc).append('\t')
            .append(nlaps).append('\n');
        for (long l : laps) w.append("lap\t").append(l).append('\n');
        for (Reminder m : rems) w.append("rem\t").append(m.id).append('\t').append(m.when).append('\t').append(m.text).append('\n');
        for (Alarm a : alarms) {
            w.append(String.format(Locale.ROOT, "alarm\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%s\n", a.id, a.on ? 1 : 0, a.hour,
                a.min, a.days, a.snooze, a.snoozeAt, a.last, a.label));
            if (!a.sound.isEmpty()) w.append("asound\t").append(a.id).append('\t').append(a.sound).append('\t').append(a.soundName).append('\n');
        }
        if (!timerSound.isEmpty()) w.append("tsound\t").append(timerSound).append('\t').append(timerSoundName).append('\n');
        write(c, "widget.txt", w.toString());

        StringBuilder a = new StringBuilder();
        for (String[] r : Alarms.read(c, "alarms.txt"))
            if (r.length >= 5 && !r[2].equals("0")) a.append(String.join("\t", r)).append('\n');
        for (Timer t : timers)
            if (t.state == RUN)
                a.append(t.id).append('\t').append(t.end).append("\t0\t").append(t.label.isEmpty() ? "Time's up" : t.label)
                    .append('\t').append(dur(t.dur)).append(" timer finished\n");
        write(c, "alarms.txt", a.toString());
    }

    private static int seq;

    /* one file per tap, written whole and then renamed in, so the native side never reads half of one */
    static void queue(Context c, long at, String cmd, int id, long dur, String label) throws IOException {
        File dir = new File(c.getFilesDir(), "cmd");
        dir.mkdirs();
        String name = String.format(Locale.ROOT, "%013d-%04d", at, seq++ % 10000);
        File tmp = new File(dir, name + ".tmp");
        try (FileWriter f = new FileWriter(tmp)) {
            f.write(at + "\t" + cmd + "\t" + id + "\t" + dur + "\t" + label + "\n");
        }
        if (!tmp.renameTo(new File(dir, name))) throw new IOException("rename " + tmp);
    }

    private static void write(Context c, String name, String text) throws IOException {
        File tmp = new File(c.getFilesDir(), name + ".tmp");
        try (FileWriter f = new FileWriter(tmp)) {
            f.write(text);
        }
        if (!tmp.renameTo(new File(c.getFilesDir(), name))) throw new IOException("rename " + tmp);
    }
}
