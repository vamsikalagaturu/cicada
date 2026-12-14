#include "ui.h"
#include <math.h>
#include <stdio.h>

static const char *part_of_day(int h)
{
    if (h < 5) return "Night";
    if (h < 12) return "Morning";
    if (h < 17) return "Afternoon";
    if (h < 21) return "Evening";
    return "Night";
}

/* the soonest of: a running timer, an upcoming reminder */
static bool next_up(char *what, int n, char *when, int wn)
{
    int64_t now = now_ms(), best = INT64_MAX;
    for (int i = 0; i < M.ntimer; i++) {
        Timer *t = &M.timer[i];
        if (t->state != T_RUN || t->end_ms >= best) continue;
        best = t->end_ms;
        snprintf(what, n, "%s timer", t->label[0] ? t->label : "Timer");
    }
    for (int i = 0; i < M.nrem; i++) {
        Reminder *r = &M.rem[i];
        if (r->done || r->when_ms >= best) continue;
        best = r->when_ms;
        snprintf(what, n, "%s", r->text);
    }
    if (best == INT64_MAX) return false;
    int64_t mins = (best - now + 59999) / 60000;
    if (mins < 60) snprintf(when, wn, "in %lld min", (long long)mins);
    else if (mins < 48 * 60) snprintf(when, wn, "in %lld h %lld min", (long long)(mins / 60), (long long)(mins % 60));
    else snprintf(when, wn, "in %lld days", (long long)(mins / 1440));
    return true;
}

void view_clock(Rectangle r)
{
    int64_t now = now_ms();
    struct tm tm = local_tm(now);
    float sec = tm.tm_sec + (now % 1000) / 1000.0f;
    float ss = sec / 60.0f, mm = (tm.tm_min + sec / 60.0f) / 60.0f;
    float hh = ((tm.tm_hour % 12) + mm) / 12.0f;

    bool wide = r.width > r.height * 1.05f;
    float dial = wide ? fminf(r.height * 0.82f, r.width * 0.46f) : fminf(r.width * 0.80f, r.height * 0.50f);
    Rectangle d = wide ? (Rectangle){r.x + r.width * 0.27f - dial / 2, r.y + (r.height - dial) / 2, dial, dial}
                       : (Rectangle){r.x + (r.width - dial) / 2, r.y + 8 * S, dial, dial};
    draw_dial(d, hh, mm, ss, accent);

    float cx = wide ? r.x + r.width * 0.73f : r.x + r.width / 2;
    float y = wide ? r.y + r.height * 0.22f : d.y + dial + 22 * S;
    float big = wide ? 92 * S : 76 * S;

    char buf[64], sbuf[8];
    text_c(font_bold, part_of_day(tm.tm_hour), cx, y, 14 * S, fade(accent, 0.9f));
    y += 14 * S;
    fmt_clock(buf, sizeof buf, tm.tm_hour, tm.tm_min);
    snprintf(sbuf, sizeof sbuf, ":%02d", tm.tm_sec);
    float bw = measure(font_mono, buf, big).x, sw = measure(font_mono, sbuf, big * 0.42f).x;
    const char *ampm = M.h24 ? NULL : tm.tm_hour < 12 ? "AM" : "PM";
    float aw = ampm ? measure(font_bold, ampm, big * 0.22f).x : 0;
    float x0 = cx - (bw + sw + 4 * S) / 2;
    text(font_mono, buf, x0, y, big, NORD6);
    text(font_mono, sbuf, x0 + bw + 4 * S, y + big * 0.48f, big * 0.42f, accent);
    if (ampm) text(font_bold, ampm, x0 + bw + 4 * S + (sw - aw) / 2, y + big * 0.22f, big * 0.22f, MUTED);
    Rectangle toggle = {x0, y, bw + sw, big};
    if (clicked(toggle)) {
        M.h24 = !M.h24;
        M.dirty = true;
    }
    y += big * 1.02f;

    strftime(buf, sizeof buf, "%A, %-d %B %Y", &tm);
    text_c(font_ui, buf, cx, y + 9 * S, 17 * S, NORD4);
    y += 34 * S;

    float day = (tm.tm_hour * 3600 + tm.tm_min * 60 + sec) / 86400.0f;
    float bwid = fminf(wide ? r.width * 0.36f : r.width - 48 * S, 360 * S);
    Rectangle bar = {cx - bwid / 2, y, bwid, 6 * S};
    panel(bar, 3 * S, fade(NORD3, 0.6f));
    panel((Rectangle){bar.x, bar.y, bar.width * day, bar.height}, 3 * S, accent);
    DrawCircleV((Vector2){bar.x + bar.width * day, bar.y + bar.height / 2}, 6 * S, NORD6);
    y += 14 * S;
    char wk[8];
    strftime(wk, sizeof wk, "%V", &tm);
    snprintf(buf, sizeof buf, "Week %s", wk);
    text(font_ui, buf, bar.x, y, 13 * S, MUTED);
    snprintf(buf, sizeof buf, "Day %d  ·  %d%% of today", tm.tm_yday + 1, (int)(day * 100));
    text_r(font_ui, buf, bar.x + bar.width, y, 13 * S, MUTED);
    y += 32 * S;

    char what[96], when[48];
    if (next_up(what, sizeof what, when, sizeof when) && y + 60 * S < r.y + r.height) {
        Rectangle card = {bar.x, y, bar.width, 58 * S};
        panel(card, 16 * S, fade(NORD1, 0.72f));
        panel((Rectangle){card.x + 10 * S, card.y + 10 * S, 38 * S, 38 * S}, 19 * S, fade(YELLOW, 0.18f));
        icon(IC_BELL, card.x + 29 * S, card.y + 29 * S, 20 * S, YELLOW);
        text(font_ui, "Next up", card.x + 60 * S, card.y + 10 * S, 12 * S, MUTED);
        text(font_bold, what, card.x + 60 * S, card.y + 27 * S, 16 * S, NORD6);
        text_r(font_ui, when, card.x + card.width - 14 * S, card.y + 22 * S, 14 * S, YELLOW);
    }
}
