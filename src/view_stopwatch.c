#include "ui.h"
#include <math.h>
#include <stdio.h>

void view_stopwatch(Rectangle r)
{
    int64_t el = sw_elapsed();
    bool wide = r.width > r.height * 1.05f;
    float pad = 16 * S;
    Rectangle ring, list;
    float by;
    if (wide) {
        float size = fminf(r.height - 130 * S, r.width * 0.5f - 2 * pad);
        float lx = r.x + r.width * 0.56f;
        ring = (Rectangle){r.x + (lx - r.x - size) / 2, r.y + pad, size, size};
        by = ring.y + size + 22 * S;
        list = (Rectangle){lx, r.y + pad, r.x + r.width - lx - pad, r.height - 2 * pad};
    } else {
        float size = fminf(r.width * 0.78f, r.height * 0.46f);
        ring = (Rectangle){r.x + (r.width - size) / 2, r.y + 4 * S, size, size};
        by = ring.y + size + 16 * S;
        list = (Rectangle){r.x + pad, by + 84 * S, r.width - 2 * pad, 0};
        list.height = r.y + r.height - list.y;
    }

    float minute = (el % 60000) / 60000.0f;
    draw_ring(ring, minute, PURPLE, FROST1, true, minute, M.sw.running ? 0.25f : 0);
    Vector2 c = {ring.x + ring.width / 2, ring.y + ring.height / 2};
    char buf[32];
    fmt_dur(buf, sizeof buf, el, true);
    float big = ring.width * (el >= 3600000 ? 0.13f : 0.17f);
    text_c(font_mono, buf, c.x, c.y, big, M.sw.running || !el ? NORD6 : fade(NORD6, 0.6f + 0.3f * sinf(T * 3)));
    int64_t last = M.sw.nlaps ? M.sw.laps[M.sw.nlaps - 1] : 0;
    if (M.sw.nlaps) {
        char l[48], d[24];
        fmt_dur(d, sizeof d, el - last, true);
        snprintf(l, sizeof l, "Lap %d   %s", M.sw.nlaps + 1, d);
        text_c(font_ui, l, c.x, c.y + big * 0.85f, 14 * S, MUTED);
    }
    text_c(font_bold, M.sw.running ? "Running" : el ? "Paused" : "Stopwatch", c.x, c.y - big * 0.9f, 14 * S,
           fade(PURPLE, 0.95f));

    float b = 64 * S, s = 52 * S, cx = r.x + (wide ? (r.width * 0.56f) / 2 : r.width / 2);
    Rectangle left = {cx - b / 2 - 30 * S - s, by + (b - s) / 2, s, s};
    if (M.sw.running) {
        if (icon_button(left, IC_FLAG, NORD4, fade(NORD2, 0.9f))) sw_lap();
    } else if (el) {
        if (icon_button(left, IC_RESET, NORD4, fade(NORD2, 0.9f))) sw_reset();
    } else {
        icon_button(left, IC_FLAG, fade(NORD4, 0.3f), fade(NORD2, 0.4f));
    }
    if (icon_button((Rectangle){cx - b / 2, by, b, b}, M.sw.running ? IC_PAUSE : IC_PLAY, NORD0, PURPLE)) sw_toggle();
    text_c(font_ui, M.sw.running ? "Lap" : el ? "Reset" : "", left.x + s / 2, left.y + s + 12 * S, 12 * S, MUTED);

    if (list.height < 60 * S) return;
    text(font_bold, "Laps", list.x + 4 * S, list.y, 15 * S, NORD5);
    if (!M.sw.nlaps) {
        text(font_ui, "Tap the flag while running to mark a lap", list.x + 4 * S, list.y + 30 * S, 13 * S, MUTED);
        return;
    }
    int best = -1, worst = -1;
    int64_t bmin = INT64_MAX, bmax = -1;
    for (int i = 0; i < M.sw.nlaps; i++) {
        int64_t d = M.sw.laps[i] - (i ? M.sw.laps[i - 1] : 0);
        if (d < bmin) bmin = d, best = i;
        if (d > bmax) bmax = d, worst = i;
    }
    if (M.sw.nlaps < 3) best = worst = -1;
    Rectangle area = {list.x, list.y + 28 * S, list.width, list.height - 28 * S};
    float rh = 44 * S;
    float off = scroll_area(4, area, M.sw.nlaps * rh);
    clip(area);
    for (int k = 0; k < M.sw.nlaps; k++) {
        int i = M.sw.nlaps - 1 - k;
        Rectangle row = {area.x, area.y + k * rh - off, area.width, rh - 6 * S};
        if (row.y + rh < area.y || row.y > area.y + area.height) continue;
        Color tint = i == best ? GREEN : i == worst ? RED : NORD4;
        panel(row, 12 * S, i == best || i == worst ? fade(tint, 0.12f) : fade(NORD1, 0.6f));
        char n[16], d[24], tot[24];
        snprintf(n, sizeof n, "Lap %d", i + 1);
        fmt_dur(d, sizeof d, M.sw.laps[i] - (i ? M.sw.laps[i - 1] : 0), true);
        fmt_dur(tot, sizeof tot, M.sw.laps[i], true);
        text(font_bold, n, row.x + 14 * S, row.y + (row.height - 15 * S) / 2, 15 * S, tint);
        if (i == best || i == worst)
            text(font_ui, i == best ? "fastest" : "slowest", row.x + 80 * S, row.y + (row.height - 12 * S) / 2, 12 * S, tint);
        text_r(font_mono, d, row.x + row.width * 0.68f, row.y + (row.height - 22 * S) / 2, 22 * S, NORD6);
        text_r(font_mono, tot, row.x + row.width - 14 * S, row.y + (row.height - 18 * S) / 2, 18 * S, MUTED);
    }
    unclip();
}
