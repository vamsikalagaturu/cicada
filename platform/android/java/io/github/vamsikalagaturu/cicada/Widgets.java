package io.github.vamsikalagaturu.cicada;

import android.app.PendingIntent;
import android.appwidget.AppWidgetManager;
import android.content.ComponentName;
import android.content.Context;
import android.content.Intent;
import android.content.res.ColorStateList;
import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.drawable.Icon;
import android.net.Uri;
import android.os.SystemClock;
import android.text.format.DateFormat;
import android.util.SizeF;
import android.util.TypedValue;
import android.view.Gravity;
import android.view.View;
import android.widget.RemoteViews;
import android.widget.RemoteViews.RemoteCollectionItems;
import java.util.ArrayList;
import java.util.Calendar;
import java.util.Date;
import java.util.HashMap;
import java.util.List;
import java.util.Map;
import java.util.TimeZone;

/* All the home-screen widgets. Each is built once per size in SIZES; the launcher shows the largest that fits and
 * switches as the widget is resized, so nothing here needs to know the widget's actual size. TextClock and
 * Chronometer tick on their own: widgets are rebuilt only when widget.txt changes or an alarm fires. */
final class Widgets {
    /* widget kinds; below ALARM each is also the tab it opens (the clock widget opens the first, Alarms) */
    static final int CLOCK = 0, WORLD = 1, TIMER = 2, STOPWATCH = 3, REMIND = 4, ALARM = 5, DIAL = 6;
    private static final Class<?>[] PROVIDER = {
        ClockWidget.class, WorldWidget.class, TimerWidget.class, StopwatchWidget.class, RemindersWidget.class,
        AlarmsWidget.class, DialWidget.class};
    private static final int[] ACCENT = {0xFF88C0D0, 0xFFA3BE8C, 0xFFD08770, 0xFFB48EAD, 0xFFEBCB8B, 0xFF88C0D0, 0xFF88C0D0};
    private static final int[] BG = {
        R.drawable.widget_bg, R.drawable.widget_bg_green, R.drawable.widget_bg_orange, R.drawable.widget_bg_purple,
        R.drawable.widget_bg_yellow, R.drawable.widget_bg, R.drawable.widget_bg};
    private static final int NORD0 = 0xFF2E3440, TEXT = 0xFFECEFF4, MUTED = 0xFF8C97AC, RED = 0xFFBF616A,
        DIM_BUTTON = 0x33D8DEE9;
    /* dp; heights step by about one row of each widget's content. The narrowest is 90, not the 110 of one launcher
     * cell: hosts take their own padding off the size they match, and a widget no size fits gets the smallest of all
     * (one row high), whatever its height. */
    private static final float[][][] SIZES = {
        {{90, 50}, {90, 80}, {90, 100}, {90, 150}, {90, 180}, {90, 210}, {90, 240}, {90, 270},
         {240, 50}, {240, 80}, {240, 100}, {240, 160}, {240, 220}, {240, 260}, {240, 300}},
        {{90, 60}, {240, 60}, {90, 100}, {240, 100}, {90, 150}, {240, 150}, {90, 200}, {240, 200}, {240, 250}, {240, 300}},
        {{90, 60}, {240, 60}, {90, 100}, {240, 100}, {90, 150}, {240, 150}, {90, 200}, {240, 200}, {240, 260}},
        {{90, 60}, {240, 60}, {90, 100}, {240, 100}, {90, 150}, {240, 150}, {90, 200}, {240, 200}, {240, 260}},
        {{90, 60}, {240, 60}, {90, 80}, {240, 80}, {90, 150}, {240, 150}, {90, 200}, {240, 200}},
        {{90, 60}, {240, 60}, {90, 100}, {240, 100}, {90, 150}, {240, 150}, {90, 200}, {240, 200}, {240, 260}},
        {{80, 80}, {110, 110}, {140, 140}, {170, 170}, {200, 200}, {240, 240}, {290, 290}},
    };

    static int tab(int kind) { return kind >= ALARM ? 0 : kind; }

    static void refreshAll(Context c) {
        AppWidgetManager mgr = AppWidgetManager.getInstance(c);
        Store s = null;
        for (int k = 0; k < PROVIDER.length; k++) {
            int[] ids = mgr.getAppWidgetIds(new ComponentName(c, PROVIDER[k]));
            if (ids.length == 0) continue;
            if (s == null) s = Store.load(c);
            /* each dial has its own settings; the rest look alike */
            if (k == DIAL)
                for (int id : ids) mgr.updateAppWidget(id, sized(c, s, k, id));
            else mgr.updateAppWidget(ids, sized(c, s, k, AppWidgetManager.INVALID_APPWIDGET_ID));
        }
    }

    private static RemoteViews sized(Context c, Store s, int kind, int id) {
        Map<SizeF, RemoteViews> m = new HashMap<>();
        for (float[] wh : SIZES[kind]) {
            m.put(new SizeF(wh[0], wh[1]), build(c, s, kind, id, wh[0], wh[1]));
            /* A 90-wide size also serves widgets up to 239 wide, too roomy for the compact one-column layout
             * (narrow): each gets a 160-wide twin. Not the clock's, which has no compact layout and would pass the
             * 16 sizes a RemoteViews may hold. */
            if (wh[0] == 90 && kind != CLOCK && kind != DIAL)
                m.put(new SizeF(160, wh[1]), build(c, s, kind, id, 160, wh[1]));
        }
        return new RemoteViews(m);
    }

    static RemoteViews dialFor(Context c, int id, float size) {
        return dial(c, Store.load(c), id, size, size);
    }

    static PendingIntent open(Context c, int kind, boolean newReminder) {
        int tab = tab(kind);
        Intent i = new Intent(c, CicadaActivity.class)
            .addFlags(Intent.FLAG_ACTIVITY_NEW_TASK)
            .putExtra("tab", tab)
            .putExtra("new_reminder", newReminder);
        return PendingIntent.getActivity(c, tab | (newReminder ? 0x100 : 0), i,
            PendingIntent.FLAG_IMMUTABLE | PendingIntent.FLAG_UPDATE_CURRENT);
    }

    /* the data URI keeps each button's PendingIntent apart: extras alone do not */
    private static PendingIntent action(Context c, String cmd, int id, long dur, String label) {
        Intent i = new Intent(c, WidgetAction.class)
            .setData(Uri.parse("cicada://" + cmd + "/" + id + "/" + dur))
            .putExtra("label", label);
        return PendingIntent.getBroadcast(c, 0, i, PendingIntent.FLAG_IMMUTABLE | PendingIntent.FLAG_UPDATE_CURRENT);
    }

    /* Rows in a scrolling list cannot carry PendingIntents of their own: every tap in the list sends this one
     * broadcast, which the tapped view fills in with its command (fill). Mutable so the fill-in can set the data. */
    private static PendingIntent template(Context c) {
        return PendingIntent.getBroadcast(c, 1, new Intent(c, WidgetAction.class),
            PendingIntent.FLAG_MUTABLE | PendingIntent.FLAG_UPDATE_CURRENT);
    }

    private static void fill(RemoteViews r, int view, String cmd, int id, long dur, String label) {
        r.setOnClickFillInIntent(view, new Intent()
            .setData(Uri.parse("cicada://" + cmd + "/" + id + "/" + dur))
            .putExtra("label", label));
    }

    /* tapping a listed row anywhere but on its buttons opens the widget's tab, as the rest of the widget does */
    private static void opens(RemoteViews r, int kind) { fill(r, R.id.r_row, "open", tab(kind), 0, ""); }

    private static void list(Context c, RemoteViews v, RemoteCollectionItems.Builder rows) {
        v.setViewVisibility(R.id.w_list_box, View.VISIBLE);
        v.setRemoteAdapter(R.id.w_list, rows.build());
        v.setPendingIntentTemplate(R.id.w_list, template(c));
    }

    private static RemoteViews build(Context c, Store s, int kind, int id, float w, float h) {
        switch (kind) {
        case CLOCK: return clock(c, s, w, h);
        case WORLD: return world(c, s, w, h);
        case TIMER: return timer(c, s, w, h);
        case STOPWATCH: return stopwatch(c, s, w, h);
        case ALARM: return alarms(c, s, w, h);
        case DIAL: return dial(c, s, id, w, h);
        default: return reminders(c, s, w, h);
        }
    }

    /* dial_face.xml: its viewport, and the face's diameter in it (radius 124 plus half the 2-unit rim) */
    private static final float DIAL_VIEWPORT = 252, DIAL_FACE = 250;
    /* below this face diameter, dp, the text would be too small to read */
    private static final float DIAL_TEXT_MIN = 100;
    /* fractions of the face diameter, from the mockup: date and alarm-time text, the alarm icon (taller than the
     * digits for the bells above them), and the gap between date and alarm, which keeps both clear of the hub */
    private static final float DIAL_DATE_SIZE = 0.067f, DIAL_ALARM_SIZE = 0.063f, DIAL_ICON_SIZE = 0.078f,
        DIAL_GAP = 0.324f;

    private static RemoteViews dial(Context c, Store s, int id, float w, float h) {
        RemoteViews v = new RemoteViews(c.getPackageName(), R.layout.widget_dial);
        v.setOnClickPendingIntent(R.id.w_root, open(c, DIAL, false));
        hands(c, v, Math.min(w, h));
        float face = Math.min(w, h) * DIAL_FACE / DIAL_VIEWPORT;
        boolean text = face >= DIAL_TEXT_MIN;
        boolean day = DialSettings.shows(c, id, DialSettings.DAY), date = DialSettings.shows(c, id, DialSettings.DATE);
        String fmt = day && date ? "EEE d" : day ? "EEE" : "d";
        v.setCharSequence(R.id.d_date, "setFormat24Hour", fmt);
        v.setCharSequence(R.id.d_date, "setFormat12Hour", fmt);
        /* hidden lines stay INVISIBLE, not GONE: the other one keeps its place instead of sliding onto the hub */
        v.setViewVisibility(R.id.d_date, text && (day || date) ? View.VISIBLE : View.INVISIBLE);
        long now = System.currentTimeMillis(), first = 0;
        for (Store.Alarm a : s.alarms) {
            long t = Store.next(a, now);
            if (t != 0 && (first == 0 || t < first)) first = t;
        }
        boolean alarm = text && first != 0 && DialSettings.shows(c, id, DialSettings.ALARM);
        v.setViewVisibility(R.id.d_alarm, alarm ? View.VISIBLE : View.INVISIBLE);
        if (!text) return v;
        int dp = TypedValue.COMPLEX_UNIT_DIP;
        v.setTextViewTextSize(R.id.d_date, dp, face * DIAL_DATE_SIZE);
        v.setTextViewTextSize(R.id.d_alarm_time, dp, face * DIAL_ALARM_SIZE);
        v.setViewLayoutHeight(R.id.d_gap, face * DIAL_GAP, dp);
        v.setViewLayoutWidth(R.id.d_alarm_icon, face * DIAL_ICON_SIZE, dp);
        v.setViewLayoutHeight(R.id.d_alarm_icon, face * DIAL_ICON_SIZE, dp);
        if (first != 0) v.setTextViewText(R.id.d_alarm_time, when(s, first, now));
        return v;
    }

    /* AnalogClock scales its hands by its dial's size, then turns them. A turned vector is drawn from a bitmap of its
     * full size (400dp) shrunk with bilinear filtering alone, which jags its edges. So the hands are bitmaps drawn
     * for this size: d px, a little over the widget's so the clock only ever shrinks them a little, and the dial an
     * empty bitmap whose density makes it d px too (the clock scales by view / d, so the hands keep the face's
     * proportions whatever size the host really gives). */
    private static void hands(Context c, RemoteViews v, float size) {
        float d = size * 1.25f * c.getResources().getDisplayMetrics().density, u = d / DIAL_VIEWPORT;
        int dpi = c.getResources().getDisplayMetrics().densityDpi;
        Bitmap dial = Bitmap.createBitmap(64, 64, Bitmap.Config.ALPHA_8);
        dial.setDensity(Math.max(1, Math.round(64f * dpi / d)));
        v.setIcon(R.id.d_clock, "setDial", Icon.createWithBitmap(dial));
        /* as dial_hour.xml and dial_minute.xml: stroke, tip above the centre, tail below it, in viewport units */
        v.setIcon(R.id.d_clock, "setHourHand", hand(u, 9, 58, 10));
        v.setIcon(R.id.d_clock, "setMinuteHand", hand(u, 6, 93, 14));
    }

    private static Icon hand(float u, float stroke, float tip, float tail) {
        float half = tip + stroke / 2 + 1;
        Bitmap b = Bitmap.createBitmap(Math.round((stroke + 2) * u), Math.round(2 * half * u), Bitmap.Config.ALPHA_8);
        Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
        p.setStrokeWidth(stroke * u);
        p.setStrokeCap(Paint.Cap.ROUND);
        float cx = b.getWidth() / 2f, cy = b.getHeight() / 2f;
        new Canvas(b).drawLine(cx, cy + tail * u, cx, cy - tip * u, p);
        return Icon.createWithBitmap(b).setTint(0xFFE5E9F0);
    }

    private static final String[] DAYS = {"Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"};

    private static String days(Store.Alarm a) {
        if (a.days == 0x7F) return "Every day";
        if (a.days == 0x1F) return "Weekdays";
        if (a.days == 0x60) return "Weekends";
        if (a.days == 0) return "Once";
        StringBuilder b = new StringBuilder();
        for (int d = 0; d < 7; d++)
            if ((a.days & 1 << d) != 0) b.append(b.length() > 0 ? " " : "").append(DAYS[d]);
        return b.toString();
    }

    private static RemoteViews alarms(Context c, Store s, float w, float h) {
        RemoteViews v = panel(c, ALARM, w, h);
        long now = System.currentTimeMillis();
        boolean wide = w >= 240, header = h >= 150;
        /* the switches change on and off; the list shows every alarm, the next to ring first */
        List<Store.Alarm> list = new ArrayList<>(s.alarms);
        /* switched-off alarms (no next ring) go last */
        list.sort((a, b) -> Long.compare(Store.next(a, now) == 0 ? Long.MAX_VALUE : Store.next(a, now),
            Store.next(b, now) == 0 ? Long.MAX_VALUE : Store.next(b, now)));
        long first = list.isEmpty() ? 0 : Store.next(list.get(0), now);
        if (header) {
            String sub = first == 0 ? "" : "Next " + when(s, first, now);
            head(v, ALARM, "Alarms", wide ? sub : "");
            button(v, R.id.w_action, R.drawable.ic_w_plus, true, ACCENT[ALARM], open(c, ALARM, false));
        }
        if (list.isEmpty()) {
            v.addView(R.id.w_body, line(c, "", "No alarms", MUTED));
            return v;
        }
        /* one row high there is nothing to scroll to: the next alarm alone */
        boolean scroll = !low(h) && list.size() > 1;
        RemoteCollectionItems.Builder rows = new RemoteCollectionItems.Builder();
        for (int i = 0; i < (scroll ? list.size() : 1); i++) {
            Store.Alarm a = list.get(i);
            RemoteViews r = new RemoteViews(c.getPackageName(), R.layout.w_alarm_row);
            r.setTextViewText(R.id.r_time, hm(s, alarmTime(a)));
            r.setTextColor(R.id.r_time, a.on ? TEXT : MUTED);
            r.setTextViewText(R.id.r_label, a.label.isEmpty() ? "Alarm" : a.label);
            r.setTextViewText(R.id.r_status, a.snoozeAt > now ? "Snoozed" : days(a));
            r.setTextColor(R.id.r_status, a.on ? ACCENT[ALARM] : MUTED);
            if (!wide) {
                r.setViewVisibility(R.id.r_labels, View.GONE);
                size(r, R.id.r_time, 24);
            }
            /* one column wide the time alone fills the row; the switch is in the app, a tap away */
            r.setViewVisibility(R.id.r_switch, narrow(w) ? View.GONE : View.VISIBLE);
            r.setImageViewResource(R.id.r_switch, a.on ? R.drawable.ic_w_switch_on : R.drawable.ic_w_switch_off);
            if (!scroll) {
                r.setOnClickPendingIntent(R.id.r_switch, action(c, "a_switch", a.id, 0, ""));
                v.addView(R.id.w_body, r);
                return v;
            }
            fill(r, R.id.r_switch, "a_switch", a.id, 0, "");
            opens(r, ALARM);
            rows.addItem(i, r);
        }
        list(c, v, rows);
        return v;
    }

    /* today's ring time of the alarm, for showing its hour and minute */
    private static long alarmTime(Store.Alarm a) {
        Calendar k = Calendar.getInstance();
        k.set(Calendar.HOUR_OF_DAY, a.hour);
        k.set(Calendar.MINUTE, a.min);
        return k.getTimeInMillis();
    }

    /* dp: one column wide (below the 160-wide twin) and one row high, where the usual padding would leave no room */
    private static boolean narrow(float w) { return w < 160; }

    private static boolean low(float h) { return h < 100; }

    /* The panel's padding: 16 dp, but 10 at the sides one column wide and 6 above and below one row high. Set on
     * every size, since sizes share the views they are applied to (panel). */
    private static void padding(Context c, RemoteViews v, boolean narrow, boolean low) {
        float d = c.getResources().getDisplayMetrics().density;
        int x = Math.round((narrow ? 10 : 16) * d), y = Math.round((low ? 6 : 16) * d);
        v.setViewPadding(R.id.w_root, x, y, x, y);
    }

    private static RemoteViews panel(Context c, int kind, float w, float h) {
        RemoteViews v = new RemoteViews(c.getPackageName(), R.layout.widget_panel);
        padding(c, v, narrow(w), low(h));
        /* one column wide the title row holds the + alone */
        v.setViewVisibility(R.id.w_title, narrow(w) ? View.GONE : View.VISIBLE);
        v.setInt(R.id.w_root, "setBackgroundResource", BG[kind]);
        v.setOnClickPendingIntent(R.id.w_root, open(c, kind, false));
        /* Switching between a widget's sizes, the launcher re-applies the new size's views onto the ones it already
         * shows, so whatever another size turned on has to be turned off here, not just left at the layout's
         * defaults: a second + button, a list over the rows. */
        v.setInt(R.id.w_root, "setGravity", Gravity.CENTER_VERTICAL);
        v.setViewVisibility(R.id.w_head, View.GONE);
        v.setViewVisibility(R.id.w_action, View.GONE);
        v.setViewVisibility(R.id.w_list_box, View.GONE);
        v.setViewVisibility(R.id.w_fab, View.GONE);
        v.setViewVisibility(R.id.w_foot, View.GONE);
        v.removeAllViews(R.id.w_body);
        v.removeAllViews(R.id.w_foot);
        return v;
    }

    private static void head(RemoteViews v, int kind, String title, String sub) {
        v.setViewVisibility(R.id.w_head, View.VISIBLE);
        v.setTextViewText(R.id.w_title, title);
        v.setTextColor(R.id.w_title, ACCENT[kind]);
        v.setTextViewText(R.id.w_sub, sub);
    }

    private static void button(RemoteViews v, int id, int icon, boolean primary, int accent, PendingIntent pi) {
        look(v, id, icon, primary, accent);
        v.setOnClickPendingIntent(id, pi);
    }

    private static void look(RemoteViews v, int id, int icon, boolean primary, int accent) {
        v.setViewVisibility(id, View.VISIBLE);
        v.setImageViewResource(id, icon);
        v.setColorStateList(id, "setBackgroundTintList", ColorStateList.valueOf(primary ? accent : DIM_BUTTON));
        v.setInt(id, "setColorFilter", primary ? NORD0 : TEXT);
    }

    /* a timer's button: its own broadcast, or in a scrolling list a fill-in for the list's template */
    private static void timerButton(Context c, RemoteViews r, int id, int icon, boolean primary, String cmd, int timer,
        boolean listed) {
        look(r, id, icon, primary, ACCENT[TIMER]);
        if (listed) fill(r, id, cmd, timer, 0, "");
        else r.setOnClickPendingIntent(id, action(c, cmd, timer, 0, ""));
    }

    private static RemoteViews chip(Context c, String text, int accent, PendingIntent pi) {
        RemoteViews v = new RemoteViews(c.getPackageName(), R.layout.w_chip);
        v.setTextViewText(R.id.r_chip, text);
        v.setTextColor(R.id.r_chip, accent);
        v.setColorStateList(R.id.r_chip, "setBackgroundTintList", ColorStateList.valueOf(accent & 0x00FFFFFF | 0x2E000000));
        v.setOnClickPendingIntent(R.id.r_chip, pi);
        return v;
    }

    private static void size(RemoteViews v, int id, float sp) { v.setTextViewTextSize(id, TypedValue.COMPLEX_UNIT_SP, sp); }

    private static void chrono(RemoteViews v, int id, long ms, boolean running, boolean down) {
        chrono(v, id, ms, running, down, null);
    }

    /* counting up from ms, or down to zero from ms (rounded up, as the app shows it). A stopped Chronometer
     * recomputes its text from the clock whenever the launcher reapplies the views, so a stopped one is
     * given fixed text instead. */
    private static void chrono(RemoteViews v, int id, long ms, boolean running, boolean down, String format) {
        long base = down ? SystemClock.elapsedRealtime() + ms + 999 : SystemClock.elapsedRealtime() - ms;
        v.setChronometer(id, base, format, running);
        v.setChronometerCountDown(id, down);
        if (running) return;
        String text = Store.dur(down ? ms + 999 : ms);
        v.setTextViewText(id, format == null ? text : String.format(format, text));
    }

    private static String hm(Store s, long ms) {
        return DateFormat.format(s.h24 ? "HH:mm" : "h:mm a", new Date(ms)).toString();
    }

    private static String offset(String tz, long now) {
        int d = (TimeZone.getTimeZone(tz).getOffset(now) - TimeZone.getDefault().getOffset(now)) / 60000;
        if (d == 0) return " · same time";
        String sign = d > 0 ? "+" : "−";
        d = Math.abs(d);
        return " · " + sign + (d % 60 != 0 ? d / 60 + ":" + String.format("%02d", d % 60) : String.valueOf(d / 60)) + " h";
    }

    private static RemoteViews clock(Context c, Store s, float w, float h) {
        boolean wide = w >= 240, next = wide ? h >= 100 : h >= 150;
        /* the strip fits a 4x2; anything taller or narrower lists the cities as rows instead */
        boolean cities = wide && h >= 160 && h < 260, list = wide ? h >= 260 : h >= 150;
        RemoteViews v = new RemoteViews(c.getPackageName(), R.layout.widget_clock);
        /* below 80 dp high (one row once the host takes its padding) there is no room for the fitted time's box:
         * the fixed time, small; the clock has an 80-high size so a taller row keeps the big time */
        boolean tiny = h < 80, fixed = wide || tiny;
        padding(c, v, false, tiny);
        v.setOnClickPendingIntent(R.id.w_root, open(c, CLOCK, false));
        long now = System.currentTimeMillis();
        String fmt = s.h24 ? "HH:mm" : "h:mm";
        int time = fixed ? R.id.w_time : R.id.w_time_fit;
        v.setViewVisibility(R.id.w_time, fixed ? View.VISIBLE : View.GONE);
        v.setViewVisibility(R.id.w_time_fit, fixed ? View.GONE : View.VISIBLE);
        v.setCharSequence(time, "setFormat24Hour", fmt);
        v.setCharSequence(time, "setFormat12Hour", fmt);
        if (tiny) size(v, time, 24);
        else if (wide) size(v, time, h >= 220 ? 64 : next ? 54 : 46);
        /* the height caps the auto-sized text at this size; the width may shrink it further */
        else v.setViewLayoutHeight(time, (h >= 150 ? 48 : h >= 100 ? 44 : 36) * 1.2f, TypedValue.COMPLEX_UNIT_DIP);
        v.setViewVisibility(R.id.w_dates, wide ? View.VISIBLE : View.GONE);
        v.setViewVisibility(R.id.w_date_below, !wide && h >= 100 ? View.VISIBLE : View.GONE);

        int[][] slots = {
            {R.id.w_city1, R.id.w_city1_name, R.id.w_city1_time},
            {R.id.w_city2, R.id.w_city2_name, R.id.w_city2_time},
            {R.id.w_city3, R.id.w_city3_name, R.id.w_city3_time},
        };
        int shown = Math.min(3, s.cities.size());
        for (int i = 0; i < 3; i++) {
            boolean on = cities && i < s.cities.size();
            v.setViewVisibility(slots[i][0], on ? View.VISIBLE : View.GONE);
            if (!on) continue;
            v.setInt(slots[i][0], "setGravity", spread(i, shown));
            v.setTextViewText(slots[i][1], s.cities.get(i).code);
            v.setString(slots[i][2], "setTimeZone", s.cities.get(i).tz);
            v.setCharSequence(slots[i][2], "setFormat24Hour", s.h24 ? "HH:mm" : "h:mm a");
            v.setCharSequence(slots[i][2], "setFormat12Hour", s.h24 ? "HH:mm" : "h:mm a");
        }
        v.setViewVisibility(R.id.w_cities, cities && !s.cities.isEmpty() ? View.VISIBLE : View.GONE);

        boolean status = false;
        Store.Timer soonest = null;
        for (Store.Timer t : s.timers)
            if (t.state == Store.RUN && t.end > now && (soonest == null || t.end < soonest.end)) soonest = t;
        if (soonest != null) {
            v.setTextViewText(R.id.w_status_label, soonest.label.isEmpty() ? "Timer" : soonest.label);
            chrono(v, R.id.w_chrono, soonest.end - now, true, true);
            status = true;
        } else if (s.swRun) {
            v.setTextViewText(R.id.w_status_label, "Stopwatch");
            chrono(v, R.id.w_chrono, s.swElapsed(now), true, false);
            status = true;
        }
        int kind = soonest != null ? TIMER : STOPWATCH;
        v.setImageViewResource(R.id.w_status_icon, kind == TIMER ? R.drawable.ic_w_hourglass : R.drawable.ic_w_timer);
        v.setInt(R.id.w_status_icon, "setColorFilter", ACCENT[kind]);
        v.setTextColor(R.id.w_status_label, ACCENT[kind]);
        String remWhen = null, remText = null;
        for (Store.Reminder m : s.rems)
            if (m.when > now) {
                remWhen = when(s, m.when, now);
                remText = m.text;
                break;
            }
        boolean hasRem = remWhen != null;
        v.setViewVisibility(R.id.w_next, next && (status || hasRem) ? View.VISIBLE : View.GONE);
        v.setViewVisibility(R.id.w_status, status ? View.VISIBLE : View.GONE);
        v.setViewVisibility(R.id.w_status_label, wide ? View.VISIBLE : View.GONE);
        /* narrow: the chip alone fills the line */
        v.setViewVisibility(R.id.w_rem, hasRem && (wide || !status) ? View.VISIBLE : View.GONE);
        v.setTextViewText(R.id.w_rem_text, hasRem ? remWhen + "  ·  " + remText : "");
        /* a tall narrow clock has room for the reminder the chip pushed off its line */
        boolean below = !wide && h >= 240 && status && hasRem;
        v.setViewVisibility(R.id.w_rem_below, below ? View.VISIBLE : View.GONE);
        if (below) v.setTextViewText(R.id.w_rem_below_text, remWhen + "\n" + remText);

        /* dp: time, date and padding above the rows, the status line below them, one row */
        boolean busy = next && (status || hasRem);
        int rows = !list ? 0 : (int) ((h - (wide ? 134 : 114) - (busy ? 32 : 0)) / (wide ? 40 : 27));
        rows = Math.max(0, Math.min(rows, s.cities.size()));
        v.removeAllViews(R.id.w_city_list);
        String cfmt = s.h24 ? "HH:mm" : "h:mm a";
        for (int i = 0; i < rows; i++) {
            Store.City ct = s.cities.get(i);
            RemoteViews r = new RemoteViews(c.getPackageName(), R.layout.w_city_row);
            r.setTextViewText(R.id.r_name, ct.code);
            r.setTextColor(R.id.r_name, 0xFFD8DEE9);
            clockIn(r, R.id.r_time, ct.tz, cfmt);
            r.setViewVisibility(R.id.r_sub, wide ? View.VISIBLE : View.GONE);
            if (wide) {
                r.setString(R.id.r_day, "setTimeZone", ct.tz);
                r.setTextViewText(R.id.r_off, offset(ct.tz, now));
            } else {
                size(r, R.id.r_name, 13);
                size(r, R.id.r_time, 18);
            }
            v.addView(R.id.w_city_list, r);
        }
        v.setViewVisibility(R.id.w_city_list, rows > 0 ? View.VISIBLE : View.GONE);
        return v;
    }

    private static RemoteViews world(Context c, Store s, float w, float h) {
        RemoteViews v = panel(c, WORLD, w, h);
        boolean wide = w >= 240;
        long now = System.currentTimeMillis();
        String fmt = s.h24 ? "HH:mm" : "h:mm a";
        if (s.cities.isEmpty()) {
            v.addView(R.id.w_body, line(c, "", "Add cities in cicada", MUTED));
            return v;
        }
        if (wide && h < 150) {
            RemoteViews strip = new RemoteViews(c.getPackageName(), R.layout.w_strip);
            int n = Math.min(w >= 320 ? 4 : 3, s.cities.size());
            for (int i = 0; i < n; i++) {
                Store.City ct = s.cities.get(i);
                RemoteViews col = new RemoteViews(c.getPackageName(), R.layout.w_city_col);
                col.setInt(R.id.r_col, "setGravity", spread(i, n));
                col.setTextViewText(R.id.r_name, ct.code);
                clockIn(col, R.id.r_time, ct.tz, fmt);
                if (h >= 100) {
                    col.setViewVisibility(R.id.r_sub, View.VISIBLE);
                    col.setString(R.id.r_day, "setTimeZone", ct.tz);
                    col.setTextViewText(R.id.r_off, offset(ct.tz, now));
                }
                strip.addView(R.id.r_strip, col);
            }
            v.addView(R.id.w_body, strip);
            return v;
        }
        RemoteCollectionItems.Builder rows = new RemoteCollectionItems.Builder();
        /* one row high (or one city) there is nothing to scroll to: a list would only overflow by its last pixels and
         * show a scrollbar */
        boolean scroll = h >= 100 && s.cities.size() > 1;
        for (int i = 0; i < (scroll ? s.cities.size() : 1); i++) {
            Store.City ct = s.cities.get(i);
            RemoteViews r = new RemoteViews(c.getPackageName(), scroll ? R.layout.w_city_row : R.layout.w_city_one);
            r.setTextViewText(R.id.r_name, ct.code);
            clockIn(r, R.id.r_time, ct.tz, fmt);
            boolean sub = h >= 100;
            r.setViewVisibility(R.id.r_sub, sub ? View.VISIBLE : View.GONE);
            if (sub) {
                r.setString(R.id.r_day, "setTimeZone", ct.tz);
                r.setTextViewText(R.id.r_off, offset(ct.tz, now));
            }
            if (!wide) size(r, R.id.r_time, narrow(w) ? 18 : 20);
            if (!scroll) {
                v.addView(R.id.w_body, r);
                return v;
            }
            opens(r, WORLD);
            rows.addItem(i, r);
        }
        list(c, v, rows);
        return v;
    }

    /* equal columns, but the first hugs the left edge and the last the right, so a row of cities spans the widget */
    private static int spread(int i, int n) {
        int h = i == 0 ? Gravity.START : i == n - 1 ? Gravity.END : Gravity.CENTER_HORIZONTAL;
        return h | Gravity.TOP;
    }

    private static void clockIn(RemoteViews v, int id, String tz, String fmt) {
        v.setString(id, "setTimeZone", tz);
        v.setCharSequence(id, "setFormat24Hour", fmt);
        v.setCharSequence(id, "setFormat12Hour", fmt);
    }

    private static RemoteViews line(Context c, String left, String right, int color) {
        RemoteViews r = new RemoteViews(c.getPackageName(), R.layout.w_text_row);
        r.setTextViewText(R.id.r_left, left);
        r.setViewVisibility(R.id.r_left, left.isEmpty() ? View.GONE : View.VISIBLE);
        r.setTextViewText(R.id.r_right, right);
        r.setTextColor(R.id.r_right, color);
        return r;
    }

    private static int rank(Store.Timer t, long now) {
        if (Store.ringing(t, now)) return 0;
        return t.state == Store.RUN ? 1 : t.state == Store.PAUSE ? 2 : 3;
    }

    private static RemoteViews timer(Context c, Store s, float w, float h) {
        RemoteViews v = panel(c, TIMER, w, h);
        boolean wide = w >= 240;
        int accent = ACCENT[TIMER];
        long now = System.currentTimeMillis();
        List<Store.Timer> ts = new ArrayList<>(s.timers);
        ts.sort((a, b) -> rank(a, now) != rank(b, now) ? rank(a, now) - rank(b, now)
            : a.state == Store.RUN ? Long.compare(a.end, b.end) : 0);
        int running = 0;
        for (Store.Timer t : ts) running += t.state == Store.RUN && t.end > now ? 1 : 0;

        int[] presets = wide ? new int[] {1, 5, 10, 25} : new int[] {5, 10};
        if (ts.isEmpty()) {
            if (h >= 100) head(v, TIMER, "Timer", "Tap to start");
            RemoteViews strip = new RemoteViews(c.getPackageName(), R.layout.w_strip);
            for (int m : presets)
                strip.addView(R.id.r_strip, chip(c, m + " min", accent, action(c, "t_add", 0, m * 60000L, m + " min")));
            v.addView(R.id.w_body, strip);
            return v;
        }
        if (ts.size() == 1 && h >= 150) {
            v.addView(R.id.w_body, timerView(c, ts.get(0), now, true, false, wide, false, s));
            if (h >= 200 && wide) feet(c, v, presets, accent);
            return v;
        }
        boolean header = h >= 150;
        if (header) head(v, TIMER, "Timers", running + " running");
        float avail = h - 32 - (header ? 36 : 0);
        /* one row high there is nothing to scroll to: the first timer alone */
        if (low(h) || ts.size() == 1) {
            v.addView(R.id.w_body, timerView(c, ts.get(0), now, false, false, wide, narrow(w), s));
            return v;
        }
        RemoteCollectionItems.Builder rows = new RemoteCollectionItems.Builder();
        for (int i = 0; i < ts.size(); i++)
            rows.addItem(i, timerView(c, ts.get(i), now, false, true, wide, narrow(w), s));
        list(c, v, rows);
        /* the presets only when every timer fits above them: a list that has to scroll needs the room */
        if (wide && avail - ts.size() * 46 >= 44) feet(c, v, presets, accent);
        return v;
    }

    private static void feet(Context c, RemoteViews v, int[] presets, int accent) {
        v.setViewVisibility(R.id.w_foot, View.VISIBLE);
        for (int m : presets)
            v.addView(R.id.w_foot, chip(c, "+ " + m + " min", accent, action(c, "t_add", 0, m * 60000L, m + " min")));
    }

    /* listed: a row of a scrolling list, whose buttons fill in the list's template instead of holding their own */
    private static RemoteViews timerView(Context c, Store.Timer t, long now, boolean hero, boolean listed,
        boolean wide, boolean narrow, Store s) {
        int accent = ACCENT[TIMER];
        RemoteViews r = new RemoteViews(c.getPackageName(), hero ? R.layout.w_run_hero : R.layout.w_run_row);
        boolean ring = Store.ringing(t, now);
        r.setTextViewText(R.id.r_label, t.label.isEmpty() ? Store.dur(t.dur) : t.label);
        if (hero) r.setTextColor(R.id.r_label, accent);
        String status = ring ? "Time's up" : t.state == Store.RUN ? "Ends " + hm(s, t.end)
            : t.state == Store.PAUSE ? "Paused" : "Ready";
        r.setTextViewText(R.id.r_status, status);
        r.setTextColor(R.id.r_status, ring ? RED : t.state == Store.RUN ? accent : MUTED);
        chrono(r, R.id.r_chrono, ring ? -999 : Store.left(t, now), t.state == Store.RUN && !ring, true);
        r.setTextColor(R.id.r_chrono, t.state == Store.PAUSE ? MUTED : TEXT);
        if (listed) opens(r, TIMER);
        if (ring) {
            timerButton(c, r, R.id.r_b1, R.drawable.ic_w_check, true, "t_toggle", t.id, listed);
            timerButton(c, r, R.id.r_b2, R.drawable.ic_w_plus, false, "t_snooze", t.id, listed);
        } else {
            timerButton(c, r, R.id.r_b1, t.state == Store.RUN ? R.drawable.ic_w_pause : R.drawable.ic_w_play, true,
                "t_toggle", t.id, listed);
            /* in a list, an empty slot keeps the counts lined up */
            if (t.state == Store.IDLE) r.setViewVisibility(R.id.r_b2, hero ? View.GONE : View.INVISIBLE);
            else timerButton(c, r, R.id.r_b2, R.drawable.ic_w_reset, false, "t_reset", t.id, listed);
        }
        if (!hero && !wide) {
            /* the label alone, small: which timer is which still matters when there are several */
            r.setViewVisibility(R.id.r_status, View.GONE);
            size(r, R.id.r_label, 12);
            r.setTextColor(R.id.r_label, MUTED);
            r.setViewVisibility(R.id.r_b2, View.GONE);
            size(r, R.id.r_chrono, 22);
        }
        /* one column wide: the count and its button only */
        if (!hero) compactRow(r, narrow);
        if (!hero && narrow) labelsOff(r);
        return r;
    }

    /* One column wide, a count and its button in a row: a host leaves the widget about 74 dp, too little for the
     * usual 24 sp count, 8 dp gap and 36 dp button. */
    private static void compactRow(RemoteViews r, boolean narrow) {
        if (narrow) size(r, R.id.r_chrono, 16);
        r.setViewLayoutMargin(R.id.r_chrono, RemoteViews.MARGIN_END, narrow ? 4 : 8, TypedValue.COMPLEX_UNIT_DIP);
        r.setViewLayoutWidth(R.id.r_b1, narrow ? 28 : 36, TypedValue.COMPLEX_UNIT_DIP);
        r.setViewLayoutHeight(R.id.r_b1, narrow ? 28 : 36, TypedValue.COMPLEX_UNIT_DIP);
    }

    /* too narrow for a label: its emptied column still pushes the count and buttons to the end */
    private static void labelsOff(RemoteViews r) {
        r.setViewVisibility(R.id.r_label, View.GONE);
        r.setViewVisibility(R.id.r_status, View.GONE);
    }

    private static RemoteViews stopwatch(Context c, Store s, float w, float h) {
        RemoteViews v = panel(c, STOPWATCH, w, h);
        boolean wide = w >= 240, hero = h >= 150;
        int accent = ACCENT[STOPWATCH];
        long now = System.currentTimeMillis(), el = s.swElapsed(now);
        RemoteViews r = new RemoteViews(c.getPackageName(), hero ? R.layout.w_run_hero : R.layout.w_run_row);
        r.setTextViewText(R.id.r_label, "Stopwatch");
        r.setTextColor(R.id.r_label, hero ? accent : TEXT);
        String status = s.swRun ? (s.nlaps > 0 ? "Lap " + (s.nlaps + 1) : "Running") : el > 0 ? "Paused" : "Ready";
        r.setTextViewText(R.id.r_status, status);
        r.setTextColor(R.id.r_status, s.swRun ? accent : MUTED);
        chrono(r, R.id.r_chrono, el, s.swRun, false);
        r.setTextColor(R.id.r_chrono, s.swRun || el == 0 ? TEXT : MUTED);
        button(r, R.id.r_b1, s.swRun ? R.drawable.ic_w_pause : R.drawable.ic_w_play, true, accent, action(c, "sw_toggle", 0, 0, ""));
        if (s.swRun) button(r, R.id.r_b2, R.drawable.ic_w_flag, false, accent, action(c, "sw_lap", 0, 0, ""));
        else if (el > 0) button(r, R.id.r_b2, R.drawable.ic_w_reset, false, accent, action(c, "sw_reset", 0, 0, ""));
        else r.setViewVisibility(R.id.r_b2, View.GONE);
        if (!hero) {
            size(r, R.id.r_chrono, h >= 100 ? 30 : 24);
            if (!wide) {
                labelsOff(r);
                if (s.swRun) r.setViewVisibility(R.id.r_b2, View.GONE);
            }
            /* one column wide: the count and play/pause only */
            compactRow(r, narrow(w));
            if (narrow(w)) r.setViewVisibility(R.id.r_b2, View.GONE);
        } else if (narrow(w)) {
            /* the hero's big count wraps one column wide */
            size(r, R.id.r_chrono, 30);
        }
        v.addView(R.id.w_body, r);

        float left = h - 32 - (hero ? 156 : 48);
        /* the oldest lap kept has no split when earlier laps were left out of widget.txt */
        int known = s.nlaps == s.laps.size() ? s.laps.size() : s.laps.size() - 1;
        if (known == 0 || left < 24) return v;
        RemoteCollectionItems.Builder rows = new RemoteCollectionItems.Builder();
        for (int i = 0; i < known; i++) {
            int k = s.laps.size() - 1 - i;
            long lap = s.laps.get(k), prev = k > 0 ? s.laps.get(k - 1) : 0;
            RemoteViews row = line(c, "Lap " + (s.nlaps - i), cs(lap - prev), TEXT);
            row.setTextColor(R.id.r_left, MUTED);
            size(row, R.id.r_left, 12);
            size(row, R.id.r_right, 13);
            row.setInt(R.id.r_right, "setGravity", Gravity.END);
            opens(row, STOPWATCH);
            rows.addItem(i, row);
        }
        list(c, v, rows);
        return v;
    }

    private static String cs(long ms) {
        long s = ms / 1000;
        String base = s >= 3600 ? String.format("%d:%02d:%02d", s / 3600, s / 60 % 60, s % 60)
            : String.format("%02d:%02d", s / 60, s % 60);
        return base + String.format(".%02d", ms / 10 % 100);
    }

    private static String when(Store s, long when, long now) {
        Calendar a = Calendar.getInstance(), b = Calendar.getInstance();
        a.setTimeInMillis(now);
        b.setTimeInMillis(when);
        boolean today = a.get(Calendar.YEAR) == b.get(Calendar.YEAR) && a.get(Calendar.DAY_OF_YEAR) == b.get(Calendar.DAY_OF_YEAR);
        if (today) return hm(s, when);
        if (when - now < 6 * 86400000L) return DateFormat.format("EEE ", new Date(when)) + hm(s, when);
        return DateFormat.format("d MMM", new Date(when)).toString();
    }

    private static RemoteViews reminders(Context c, Store s, float w, float h) {
        RemoteViews v = panel(c, REMIND, w, h);
        int accent = ACCENT[REMIND];
        long now = System.currentTimeMillis();
        List<Store.Reminder> up = new ArrayList<>();
        for (Store.Reminder m : s.rems)
            if (m.when > now) up.add(m);
        boolean wide = w >= 240;
        /* From two cells high the reminders scroll, with the + floating over the list's top-right corner (no title:
         * it took a row of the little room there is). One cell high, or with nothing to list, the + sits beside the
         * next reminder. */
        if (h < 80 || up.isEmpty()) {
            RemoteViews r = new RemoteViews(c.getPackageName(), R.layout.w_run_row);
            Store.Reminder m = up.isEmpty() ? null : up.get(0);
            r.setTextViewText(R.id.r_label, m != null ? m.text : "Nothing coming up");
            r.setTextColor(R.id.r_label, m != null ? TEXT : MUTED);
            r.setInt(R.id.r_label, "setMaxLines", low(h) ? 1 : 2);
            if (narrow(w)) size(r, R.id.r_label, 12);
            r.setTextViewText(R.id.r_status, m != null ? when(s, m.when, now) : "");
            r.setTextColor(R.id.r_status, accent);
            r.setViewVisibility(R.id.r_status, m != null && !low(h) ? View.VISIBLE : View.GONE);
            /* one row high there is room for one line: the time leads it */
            if (m != null && low(h)) r.setTextViewText(R.id.r_label, when(s, m.when, now) + "  " + m.text);
            r.setViewVisibility(R.id.r_chrono, View.GONE);
            r.setViewVisibility(R.id.r_b2, View.GONE);
            button(r, R.id.r_b1, R.drawable.ic_w_plus, true, accent, open(c, REMIND, true));
            v.addView(R.id.w_body, r);
            return v;
        }
        /* the first reminder's text stops short of the + over it */
        int clear = Math.round(40 * c.getResources().getDisplayMetrics().density);
        RemoteCollectionItems.Builder rows = new RemoteCollectionItems.Builder();
        for (int i = 0; i < up.size(); i++) {
            Store.Reminder m = up.get(i);
            RemoteViews r = new RemoteViews(c.getPackageName(), wide ? R.layout.w_text_row : R.layout.w_stack_row);
            r.setTextViewText(R.id.r_left, when(s, m.when, now));
            r.setTextColor(R.id.r_left, accent);
            r.setTextViewText(R.id.r_right, m.text);
            if (i == 0) r.setViewPadding(R.id.r_right, 0, 0, clear, 0);
            opens(r, REMIND);
            rows.addItem(i, r);
        }
        list(c, v, rows);
        button(v, R.id.w_fab, R.drawable.ic_w_plus, true, accent, open(c, REMIND, true));
        return v;
    }
}
