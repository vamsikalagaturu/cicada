#include "app.h"
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

State M;

/* reminder alerts waiting for a tap; ringing timers are alerts by their state */
static Alert pending[8];
static int npending;

int64_t now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    return (int64_t)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

struct tm local_tm(int64_t ms)
{
    time_t t = (time_t)(ms / 1000);
    struct tm tm;
    localtime_r(&t, &tm);
    return tm;
}

/* libc only knows zones through TZ, so each lookup swaps it in and out; the result is cached per minute because
 * tzset() rereads the zone file */
int tz_offset_s(const char *tz, int64_t ms)
{
    static struct { const char *tz; int64_t minute; int off; } cache[MAX_CITIES * 2];
    int64_t minute = ms / 60000;
    unsigned slot = (unsigned)(((uintptr_t)tz >> 3) % (sizeof cache / sizeof cache[0]));
    if (cache[slot].tz == tz && cache[slot].minute == minute) return cache[slot].off;

    char keep[128] = "";
    const char *old = getenv("TZ");
    if (old) snprintf(keep, sizeof keep, "%s", old);
    setenv("TZ", tz, 1);
    tzset();
    time_t t = (time_t)(ms / 1000);
    struct tm tm;
    localtime_r(&t, &tm);
    if (old) setenv("TZ", keep, 1);
    else unsetenv("TZ");
    tzset();

    cache[slot].tz = tz;
    cache[slot].minute = minute;
    cache[slot].off = (int)tm.tm_gmtoff;
    return cache[slot].off;
}

struct tm zone_tm(const char *tz, int64_t ms)
{
    time_t t = (time_t)(ms / 1000) + tz_offset_s(tz, ms);
    struct tm tm;
    gmtime_r(&t, &tm);
    return tm;
}

void fmt_clock(char *out, int n, int hour, int min)
{
    if (M.h24) snprintf(out, n, "%02d:%02d", hour, min);
    else snprintf(out, n, "%d:%02d", hour % 12 ? hour % 12 : 12, min);
}

void fmt_dur(char *out, int n, int64_t ms, bool cs)
{
    if (ms < 0) ms = 0;
    int64_t s = ms / 1000;
    int h = (int)(s / 3600), m = (int)(s / 60 % 60), sec = (int)(s % 60);
    if (h && cs) snprintf(out, n, "%d:%02d:%02d.%02d", h, m, sec, (int)(ms / 10 % 100));
    else if (h) snprintf(out, n, "%d:%02d:%02d", h, m, sec);
    else if (cs) snprintf(out, n, "%02d:%02d.%02d", m, sec, (int)(ms / 10 % 100));
    else snprintf(out, n, "%02d:%02d", m, sec);
}

static int city_index(const char *tz, const char *name)
{
    for (int i = 0; i < ncities_all; i++)
        if (!strcmp(cities[i].tz, tz) && !strcmp(cities[i].name, name)) return i;
    return -1;
}

static void path_of(char *out, int n, const char *file) { snprintf(out, n, "%s/%s", plat_data_dir(), file); }

static Alarm *alarm_by_id(int id);

void model_load(void)
{
    memset(&M, 0, sizeof M);
    M.next_id = 100;
    M.h24 = true;
    M.updates = true;
    snprintf(M.timer_sound, sizeof M.timer_sound, "%s", SOUND_KALIMBA);
    snprintf(M.timer_sound_name, sizeof M.timer_sound_name, "Kalimba");
    char path[512], line[512];
    path_of(path, sizeof path, "state.txt");
    FILE *f = fopen(path, "r");
    if (!f) {
        for (int i = 0; i < ncities_all && M.ncity < 3; i++)
            if (!strcmp(cities[i].name, "New York") || !strcmp(cities[i].name, "London") ||
                !strcmp(cities[i].name, "Tokyo"))
                M.city[M.ncity++] = i;
        return;
    }
    int64_t now = now_ms();
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\n")] = 0;
        int a, b, x0, x1, x2, x3;
        long long x, y, z;
        char s1[SOUND_URI] = "", s2[96] = "";
        if (sscanf(line, "h24 %d", &a) == 1) M.h24 = a;
        else if (sscanf(line, "next %d", &a) == 1) M.next_id = a;
        else if (sscanf(line, "updates %d", &a) == 1) M.updates = a;
        else if (sscanf(line, "checked %lld", &x) == 1) M.checked_ms = x;
        else if (sscanf(line, "city %95s %95[^\n]", s1, s2) == 2 && M.ncity < MAX_CITIES) {
            int ci = city_index(s1, s2);
            if (ci >= 0) M.city[M.ncity++] = ci;
        } else if (sscanf(line, "timer %d %d %lld %lld %lld %31[^\n]", &a, &b, &x, &y, &z, s1) >= 5 &&
                   M.ntimer < MAX_TIMERS) {
            Timer *t = &M.timer[M.ntimer++];
            *t = (Timer){.id = a, .state = b, .dur_ms = x, .end_ms = y, .remain_ms = z};
            snprintf(t->label, sizeof t->label, "%s", s1);
            /* finished while cicada was closed: the notification already told */
            if ((t->state == T_RUN && t->end_ms < now - 60000) || t->state == T_RING) {
                t->state = T_IDLE;
                t->remain_ms = t->dur_ms;
            }
        } else if (sscanf(line, "sw %d %lld %lld", &a, &x, &y) == 3) {
            M.sw.running = a;
            M.sw.start_ms = x;
            M.sw.acc_ms = y;
        } else if (sscanf(line, "lap %lld", &x) == 1 && M.sw.nlaps < MAX_LAPS) {
            M.sw.laps[M.sw.nlaps++] = x;
        } else if (sscanf(line, "rem %d %d %lld %95[^\n]", &a, &b, &x, s1) == 4 && M.nrem < MAX_REM) {
            Reminder *r = &M.rem[M.nrem++];
            *r = (Reminder){.id = a, .done = b, .when_ms = x};
            snprintf(r->text, sizeof r->text, "%s", s1);
            if (!r->done && r->when_ms < now - 60000) r->done = true;
        } else if (sscanf(line, "alarm %d %d %d %d %d %d %lld %lld %31[^\n]", &a, &b, &x0, &x1, &x2, &x3, &x, &y, s1) >= 8 &&
                   M.nalarm < MAX_ALARMS) {
            Alarm *al = &M.alarm[M.nalarm++];
            *al = (Alarm){.id = a, .on = b, .hour = x0, .min = x1, .days = x2, .snooze_min = x3, .snooze_ms = x, .last_ms = y};
            snprintf(al->label, sizeof al->label, "%s", s1);
            if (!al->last_ms) al->last_ms = now;
        } else if (sscanf(line, "asound %d %199s %95[^\n]", &a, s1, s2) == 3) {
            Alarm *al = alarm_by_id(a);
            if (al) {
                snprintf(al->sound, sizeof al->sound, "%s", s1);
                snprintf(al->sound_name, sizeof al->sound_name, "%s", s2);
            }
        } else if (sscanf(line, "tsound %199s %95[^\n]", s1, s2) == 2) {
            snprintf(M.timer_sound, sizeof M.timer_sound, "%s", s1);
            snprintf(M.timer_sound_name, sizeof M.timer_sound_name, "%s", s2);
        }
    }
    fclose(f);
}

void model_save(void)
{
    if (!M.dirty) return;
    M.dirty = false;
    if (M.demo) return;
    char path[512], tmp[520];
    path_of(path, sizeof path, "state.txt");
    snprintf(tmp, sizeof tmp, "%s.tmp", path);
    FILE *f = fopen(tmp, "w");
    if (!f) return;
    fprintf(f, "h24 %d\nnext %d\nupdates %d\nchecked %lld\n", M.h24, M.next_id, M.updates, (long long)M.checked_ms);
    for (int i = 0; i < M.ncity; i++) fprintf(f, "city %s %s\n", cities[M.city[i]].tz, cities[M.city[i]].name);
    for (int i = 0; i < M.ntimer; i++) {
        Timer *t = &M.timer[i];
        fprintf(f, "timer %d %d %lld %lld %lld %s\n", t->id, t->state, (long long)t->dur_ms, (long long)t->end_ms,
                (long long)t->remain_ms, t->label);
    }
    fprintf(f, "sw %d %lld %lld\n", M.sw.running, (long long)M.sw.start_ms, (long long)M.sw.acc_ms);
    for (int i = 0; i < M.sw.nlaps; i++) fprintf(f, "lap %lld\n", (long long)M.sw.laps[i]);
    for (int i = 0; i < M.nrem; i++)
        fprintf(f, "rem %d %d %lld %s\n", M.rem[i].id, M.rem[i].done, (long long)M.rem[i].when_ms, M.rem[i].text);
    for (int i = 0; i < M.nalarm; i++) {
        Alarm *a = &M.alarm[i];
        fprintf(f, "alarm %d %d %d %d %d %d %lld %lld %s\n", a->id, a->on, a->hour, a->min, a->days, a->snooze_min,
                (long long)a->snooze_ms, (long long)a->last_ms, a->label);
        if (a->sound[0]) fprintf(f, "asound %d %s %s\n", a->id, a->sound, a->sound_name);
    }
    if (M.timer_sound[0]) fprintf(f, "tsound %s %s\n", M.timer_sound, M.timer_sound_name);
    fclose(f);
    rename(tmp, path);
    plat_sync();
}

static void push_alert(int id, int kind, const char *title, const char *body)
{
    if (npending == (int)(sizeof pending / sizeof pending[0])) {
        memmove(pending, pending + 1, sizeof pending[0] * (npending - 1));
        npending--;
    }
    Alert *a = &pending[npending++];
    *a = (Alert){.id = id, .kind = kind};
    snprintf(a->title, sizeof a->title, "%s", title);
    snprintf(a->body, sizeof a->body, "%s", body);
    plat_notify(title, body);
}

int64_t alarm_next(const Alarm *a, int64_t after)
{
    int64_t best = a->snooze_ms > after ? a->snooze_ms : 0;
    if (!a->on) return best;
    struct tm base = local_tm(after);
    for (int d = 0; d <= 7; d++) {
        struct tm c = base;
        c.tm_mday += d;
        c.tm_hour = a->hour;
        c.tm_min = a->min;
        c.tm_sec = 0;
        c.tm_isdst = -1;
        int64_t ms = (int64_t)mktime(&c) * 1000;
        if (ms <= after || (a->days && !(a->days & 1 << (c.tm_wday + 6) % 7))) continue;
        return best && best < ms ? best : ms;
    }
    return best;
}

int64_t alarm_due(const Alarm *a) { return alarm_next(a, a->last_ms); }

/* a ring missed by more than this while nothing was running (phone off, desktop app closed) is skipped */
#define ALARM_LATE_MS (10 * 60000)

/* the ring due at `at`, from the clock here or from Android's AlarmReceiver; each ring time is handled once */
static void alarm_ring(Alarm *a, int64_t at, int64_t now)
{
    if (at <= a->last_ms) return;
    a->last_ms = at;
    M.dirty = true;
    if (now - at > ALARM_LATE_MS) return;
    a->ringing = true;
    if (at == a->snooze_ms) a->snooze_ms = 0;
    else if (!a->days) a->on = false;
}

void model_tick(void)
{
    int64_t now = now_ms();
    for (int i = 0; i < M.nalarm; i++) {
        Alarm *a = &M.alarm[i];
        int64_t due = alarm_due(a);
        if (due && due <= now) alarm_ring(a, due, now);
    }
    for (int i = 0; i < M.ntimer; i++) {
        Timer *t = &M.timer[i];
        if (t->state != T_RUN || now < t->end_ms) continue;
        t->state = T_RING;
        t->remain_ms = 0;
        M.dirty = true;
        char body[64];
        fmt_dur(body, sizeof body, t->dur_ms, false);
        plat_notify(t->label[0] ? t->label : "Timer done", body);
    }
    for (int i = 0; i < M.nrem; i++) {
        Reminder *r = &M.rem[i];
        if (r->done || now < r->when_ms) continue;
        r->done = true;
        M.dirty = true;
        push_alert(r->id, ALERT_REMINDER, "Reminder", r->text);
    }
}

int model_alerts(Alert *out, int max)
{
    int n = 0;
    for (int i = 0; i < M.nalarm && n < max; i++) {
        Alarm *a = &M.alarm[i];
        if (!a->ringing) continue;
        out[n] = (Alert){.id = a->id, .kind = ALERT_ALARM};
        snprintf(out[n].title, sizeof out[n].title, "%s", a->label[0] ? a->label : "Alarm");
        fmt_clock(out[n].body, sizeof out[n].body, a->hour, a->min);
        n++;
    }
    for (int i = 0; i < M.ntimer && n < max; i++) {
        Timer *t = &M.timer[i];
        if (t->state != T_RING) continue;
        out[n] = (Alert){.id = t->id, .kind = ALERT_TIMER};
        snprintf(out[n].title, sizeof out[n].title, "%s", t->label[0] ? t->label : "Time's up");
        fmt_dur(out[n].body, sizeof out[n].body, t->dur_ms, false);
        n++;
    }
    for (int i = 0; i < npending && n < max; i++) out[n++] = pending[i];
    return n;
}

bool model_ringing(void)
{
    for (int i = 0; i < M.ntimer; i++)
        if (M.timer[i].state == T_RING) return true;
    for (int i = 0; i < M.nalarm; i++)
        if (M.alarm[i].ringing) return true;
    return npending > 0;
}

void model_dismiss(int id)
{
    for (int i = 0; i < M.nalarm; i++)
        if (M.alarm[i].id == id) alarm_stop(&M.alarm[i]);
    for (int i = 0; i < M.ntimer; i++)
        if (M.timer[i].id == id) timer_reset(&M.timer[i]);
    for (int i = 0; i < npending; i++)
        if (pending[i].id == id) {
            memmove(pending + i, pending + i + 1, sizeof pending[0] * (npending - i - 1));
            npending--;
            break;
        }
    plat_dismiss(id);
}

int64_t timer_left(const Timer *t)
{
    switch (t->state) {
    case T_RUN: {
        int64_t left = t->end_ms - now_ms();
        return left > 0 ? left : 0;
    }
    case T_RING: return 0;
    default: return t->remain_ms;
    }
}

Timer *timer_add(int64_t dur_ms, const char *label)
{
    if (M.ntimer == MAX_TIMERS || dur_ms <= 0) return NULL;
    Timer *t = &M.timer[M.ntimer++];
    *t = (Timer){.id = M.next_id++, .state = T_RUN, .dur_ms = dur_ms, .remain_ms = dur_ms, .end_ms = now_ms() + dur_ms};
    snprintf(t->label, sizeof t->label, "%s", label ? label : "");
    M.dirty = true;
    return t;
}

static void timer_toggle_at(Timer *t, int64_t at)
{
    if (t->state == T_RING || (t->state == T_RUN && t->end_ms <= at)) {
        model_dismiss(t->id);
    } else if (t->state == T_RUN) {
        t->remain_ms = t->end_ms - at;
        t->state = T_PAUSE;
    } else {
        if (t->remain_ms <= 0) t->remain_ms = t->dur_ms;
        t->end_ms = at + t->remain_ms;
        t->state = T_RUN;
    }
    M.dirty = true;
}

void timer_toggle(Timer *t) { timer_toggle_at(t, now_ms()); }

void timer_snooze(Timer *t, int64_t at)
{
    plat_dismiss(t->id);
    t->remain_ms = 60000;
    t->end_ms = at + 60000;
    t->state = T_RUN;
    M.dirty = true;
}

/* +1 min: on a ringing timer that is a one-minute snooze */
void timer_extend(Timer *t, int64_t ms)
{
    if (t->state == T_RING || (t->state == T_RUN && t->end_ms <= now_ms())) {
        timer_snooze(t, now_ms());
        return;
    }
    if (t->state == T_RUN) t->end_ms += ms;
    else t->remain_ms += ms;
    if (t->state == T_IDLE) t->state = T_PAUSE;
    M.dirty = true;
}

void timer_reset(Timer *t)
{
    t->state = T_IDLE;
    t->remain_ms = t->dur_ms;
    M.dirty = true;
}

void timer_remove(int idx)
{
    if (idx < 0 || idx >= M.ntimer) return;
    plat_dismiss(M.timer[idx].id);
    memmove(M.timer + idx, M.timer + idx + 1, sizeof M.timer[0] * (M.ntimer - idx - 1));
    M.ntimer--;
    M.dirty = true;
}

static int64_t sw_elapsed_at(int64_t at) { return M.sw.acc_ms + (M.sw.running ? at - M.sw.start_ms : 0); }

int64_t sw_elapsed(void) { return sw_elapsed_at(now_ms()); }

static void sw_toggle_at(int64_t at)
{
    if (M.sw.running) M.sw.acc_ms += at - M.sw.start_ms;
    else M.sw.start_ms = at;
    M.sw.running = !M.sw.running;
    M.dirty = true;
}

void sw_toggle(void) { sw_toggle_at(now_ms()); }

static void sw_lap_at(int64_t at)
{
    if (M.sw.nlaps == MAX_LAPS) return;
    M.sw.laps[M.sw.nlaps++] = sw_elapsed_at(at);
    M.dirty = true;
}

void sw_lap(void) { sw_lap_at(now_ms()); }

void sw_reset(void)
{
    M.sw = (Stopwatch){0};
    M.dirty = true;
}

void rem_add(int64_t when_ms, const char *text)
{
    if (M.nrem == MAX_REM) rem_clear_done();
    if (M.nrem == MAX_REM) return;
    int at = M.nrem;
    while (at > 0 && M.rem[at - 1].when_ms > when_ms) at--;
    memmove(M.rem + at + 1, M.rem + at, sizeof M.rem[0] * (M.nrem - at));
    M.rem[at] = (Reminder){.id = M.next_id++, .when_ms = when_ms};
    snprintf(M.rem[at].text, sizeof M.rem[at].text, "%s", text[0] ? text : "Reminder");
    M.nrem++;
    M.dirty = true;
}

void rem_remove(int idx)
{
    if (idx < 0 || idx >= M.nrem) return;
    memmove(M.rem + idx, M.rem + idx + 1, sizeof M.rem[0] * (M.nrem - idx - 1));
    M.nrem--;
    M.dirty = true;
}

void rem_clear_done(void)
{
    int n = 0;
    for (int i = 0; i < M.nrem; i++)
        if (!M.rem[i].done) M.rem[n++] = M.rem[i];
    if (n != M.nrem) M.dirty = true;
    M.nrem = n;
}

static Alarm *alarm_by_id(int id)
{
    for (int i = 0; i < M.nalarm; i++)
        if (M.alarm[i].id == id) return &M.alarm[i];
    return NULL;
}

const Alarm *alarm_clash(const Alarm *edit)
{
    for (int i = 0; i < M.nalarm; i++) {
        const Alarm *a = &M.alarm[i];
        if (a->id != edit->id && a->hour == edit->hour && a->min == edit->min && a->days == edit->days) return a;
    }
    return NULL;
}

/* adds edit (id 0) or replaces the alarm with its id; saving switches it on, counting from now */
Alarm *alarm_save(const Alarm *edit)
{
    if (alarm_clash(edit)) return NULL;
    Alarm *a = edit->id ? alarm_by_id(edit->id) : NULL;
    if (!a) {
        if (M.nalarm == MAX_ALARMS) return NULL;
        a = &M.alarm[M.nalarm++];
        *a = (Alarm){.id = M.next_id++};
    }
    plat_dismiss(a->id);
    int id = a->id;
    *a = *edit;
    a->id = id;
    a->on = true;
    a->ringing = false;
    a->snooze_ms = 0;
    a->last_ms = now_ms();
    /* kept in time-of-day order, which is how the list reads */
    while (a > M.alarm && a[-1].hour * 60 + a[-1].min > a->hour * 60 + a->min) {
        Alarm t = a[-1];
        a[-1] = *a;
        *a = t;
        a--;
    }
    while (a < M.alarm + M.nalarm - 1 && a[1].hour * 60 + a[1].min < a->hour * 60 + a->min) {
        Alarm t = a[1];
        a[1] = *a;
        *a = t;
        a++;
    }
    M.dirty = true;
    return a;
}

void alarm_switch(Alarm *a, bool on)
{
    a->on = on;
    a->ringing = false;
    a->snooze_ms = 0;
    if (on) a->last_ms = now_ms();
    plat_dismiss(a->id);
    M.dirty = true;
}

void alarm_stop(Alarm *a)
{
    a->ringing = false;
    a->snooze_ms = 0;
    plat_dismiss(a->id);
    M.dirty = true;
}

void alarm_snooze(Alarm *a, int64_t at)
{
    if (!a->snooze_min) {
        alarm_stop(a);
        return;
    }
    a->ringing = false;
    a->snooze_ms = at + a->snooze_min * 60000LL;
    plat_dismiss(a->id);
    M.dirty = true;
}

void alarm_remove(int idx)
{
    if (idx < 0 || idx >= M.nalarm) return;
    plat_dismiss(M.alarm[idx].id);
    memmove(M.alarm + idx, M.alarm + idx + 1, sizeof M.alarm[0] * (M.nalarm - idx - 1));
    M.nalarm--;
    M.dirty = true;
}

void timer_sound_set(const char *uri, const char *name)
{
    snprintf(M.timer_sound, sizeof M.timer_sound, "%s", uri);
    snprintf(M.timer_sound_name, sizeof M.timer_sound_name, "%s", uri[0] && name[0] ? name : "");
    M.dirty = true;
}

void city_add(int ci)
{
    if (M.ncity == MAX_CITIES) return;
    for (int i = 0; i < M.ncity; i++)
        if (M.city[i] == ci) return;
    M.city[M.ncity++] = ci;
    M.dirty = true;
}

void city_remove(int idx)
{
    if (idx < 0 || idx >= M.ncity) return;
    memmove(M.city + idx, M.city + idx + 1, sizeof M.city[0] * (M.ncity - idx - 1));
    M.ncity--;
    M.dirty = true;
}

/* id, due time, kind, title, body: what the Android side schedules with AlarmManager */
void export_alarms(const char *path)
{
    FILE *f = fopen(path, "w");
    if (!f) return;
    for (int i = 0; i < M.ntimer; i++) {
        Timer *t = &M.timer[i];
        if (t->state != T_RUN) continue;
        char d[32];
        fmt_dur(d, sizeof d, t->dur_ms, false);
        fprintf(f, "%d\t%lld\t0\t%s\t%s timer finished\n", t->id, (long long)t->end_ms,
                t->label[0] ? t->label : "Time's up", d);
    }
    for (int i = 0; i < M.nrem; i++)
        if (!M.rem[i].done)
            fprintf(f, "%d\t%lld\t1\tReminder\t%s\n", M.rem[i].id, (long long)M.rem[i].when_ms, M.rem[i].text);
    fclose(f);
}

void export_widget(const char *path)
{
    FILE *f = fopen(path, "w");
    if (!f) return;
    fprintf(f, "h24\t%d\nnext\t%d\n", M.h24, M.next_id);
    for (int i = 0; i < M.ncity; i++) fprintf(f, "city\t%s\t%s\t%s\n", cities[M.city[i]].name, cities[M.city[i]].tz, cities[M.city[i]].code);
    for (int i = 0; i < M.ntimer; i++) {
        Timer *t = &M.timer[i];
        fprintf(f, "timer\t%d\t%d\t%lld\t%lld\t%lld\t%s\n", t->id, t->state, (long long)t->dur_ms,
                (long long)t->end_ms, (long long)t->remain_ms, t->label);
    }
    fprintf(f, "sw\t%d\t%lld\t%lld\t%d\n", M.sw.running, (long long)M.sw.start_ms, (long long)M.sw.acc_ms, M.sw.nlaps);
    /* all of them: the widgets' lists scroll */
    for (int i = 0; i < M.sw.nlaps; i++) fprintf(f, "lap\t%lld\n", (long long)M.sw.laps[i]);
    for (int i = 0; i < M.nrem; i++)
        if (!M.rem[i].done) fprintf(f, "rem\t%d\t%lld\t%s\n", M.rem[i].id, (long long)M.rem[i].when_ms, M.rem[i].text);
    /* the rules, not ring times: Android schedules each alarm's next ring itself (Store.next) */
    for (int i = 0; i < M.nalarm; i++) {
        Alarm *a = &M.alarm[i];
        fprintf(f, "alarm\t%d\t%d\t%d\t%d\t%d\t%d\t%lld\t%lld\t%s\n", a->id, a->on, a->hour, a->min, a->days, a->snooze_min,
                (long long)a->snooze_ms, (long long)a->last_ms, a->label);
        if (a->sound[0]) fprintf(f, "asound\t%d\t%s\t%s\n", a->id, a->sound, a->sound_name);
    }
    if (M.timer_sound[0]) fprintf(f, "tsound\t%s\t%s\n", M.timer_sound, M.timer_sound_name);
    fclose(f);
}

static int by_name(const void *a, const void *b) { return strcmp(*(char *const *)a, *(char *const *)b); }

/* Widget buttons on Android drop one file per tap into cmd/ (Widgets.java), also while cicada is closed. Each
 * carries the time of the tap, so a stopwatch started from the home screen counts from then, not from now. */
void model_commands(void)
{
    char dir[512], path[800];
    path_of(dir, sizeof dir, "cmd");
    DIR *d = opendir(dir);
    if (!d) return;
    char *names[64];
    int n = 0;
    for (struct dirent *e; (e = readdir(d)) && n < 64;)
        if (e->d_name[0] != '.' && !strstr(e->d_name, ".tmp")) names[n++] = strdup(e->d_name);
    closedir(d);
    qsort(names, n, sizeof names[0], by_name);
    for (int k = 0; k < n; k++) {
        snprintf(path, sizeof path, "%s/%s", dir, names[k]);
        FILE *f = fopen(path, "r");
        char line[256], cmd[32], label[96] = "";
        long long at, dur = 0;
        int id = 0;
        if (f && fgets(line, sizeof line, f) &&
            sscanf(line, "%lld\t%31[^\t\n]\t%d\t%lld\t%95[^\n]", &at, cmd, &id, &dur, label) >= 2) {
            Timer *t = NULL;
            for (int i = 0; i < M.ntimer; i++)
                if (M.timer[i].id == id) t = &M.timer[i];
            Alarm *al = alarm_by_id(id);
            if (al && !strcmp(cmd, "a_ring")) alarm_ring(al, dur, now_ms());
            else if (al && !strcmp(cmd, "a_stop")) alarm_stop(al);
            else if (al && !strcmp(cmd, "a_snooze")) alarm_snooze(al, at);
            else if (al && !strcmp(cmd, "a_switch")) alarm_switch(al, !al->on);
            else if (!strcmp(cmd, "sw_toggle")) sw_toggle_at(at);
            else if (!strcmp(cmd, "sw_lap") && M.sw.running) sw_lap_at(at);
            else if (!strcmp(cmd, "sw_reset")) sw_reset();
            else if (!strcmp(cmd, "t_toggle") && t) timer_toggle_at(t, at);
            else if (!strcmp(cmd, "t_reset") && t) model_dismiss(t->id);
            else if (!strcmp(cmd, "t_snooze") && t) timer_snooze(t, at);
            else if (!strcmp(cmd, "t_add") && !t && dur > 0 && M.ntimer < MAX_TIMERS) {
                t = &M.timer[M.ntimer++];
                *t = (Timer){.id = id, .state = T_RUN, .dur_ms = dur, .remain_ms = dur, .end_ms = at + dur};
                snprintf(t->label, sizeof t->label, "%s", label);
                if (M.next_id <= id) M.next_id = id + 1;
                M.dirty = true;
            }
        }
        if (f) fclose(f);
        remove(path);
        free(names[k]);
    }
}

void model_demo(void)
{
    M.demo = true;
    M.ncity = 0;
    const char *names[] = {"San Francisco", "London", "Bengaluru", "Tokyo", "Sydney"};
    for (int k = 0; k < 5; k++)
        for (int i = 0; i < ncities_all; i++)
            if (!strcmp(cities[i].name, names[k])) M.city[M.ncity++] = i;
    int64_t now = now_ms();
    M.ntimer = 0;
    Timer *t = timer_add(25 * 60000, "Focus");
    t->end_ms = now + 17 * 60000 + 42000;
    t = timer_add(12 * 60000, "Pasta");
    t->state = T_PAUSE;
    t->remain_ms = 4 * 60000 + 9000;
    timer_add(3 * 60000, "Tea")->state = T_IDLE;
    M.sw = (Stopwatch){.running = true, .start_ms = now - 143270, .acc_ms = 0};
    int64_t laps[] = {31840, 63120, 97310, 126050};
    for (int i = 0; i < 4; i++) M.sw.laps[M.sw.nlaps++] = laps[i];
    M.nrem = 0;
    rem_add(now + 47 * 60000, "Call mom");
    rem_add(now + 26 * 3600000LL, "Water the plants");
    rem_add(now + 3 * 86400000LL, "Renew passport appointment");
    rem_add(now - 2 * 3600000LL, "Stand-up notes");
    M.rem[0].done = true;
    M.nalarm = 0;
    const struct { int h, m, days, snooze; bool on; const char *label; } demo[] = {
        {7, 0, 0x1F, 10, true, "Work"}, {9, 30, 0x60, 10, true, "Weekend"}, {6, 15, 0, 5, false, "Flight"}};
    for (int i = 0; i < 3; i++) {
        Alarm e = {.hour = demo[i].h, .min = demo[i].m, .days = demo[i].days, .snooze_min = demo[i].snooze};
        snprintf(e.label, sizeof e.label, "%s", demo[i].label);
        Alarm *a = alarm_save(&e);
        if (a && !demo[i].on) a->on = false;
    }
    M.dirty = false;
}
