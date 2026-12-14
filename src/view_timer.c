#include "ui.h"
#include <math.h>
#include <stdio.h>

static float set_min = 5;
static float drag_prev;
static bool drag_on;

static void human(char *out, int n, int64_t ms)
{
    int m = (int)(ms / 60000), s = (int)(ms / 1000 % 60);
    if (m >= 60) snprintf(out, n, m % 60 ? "%d h %d min" : "%d h", m / 60, m % 60);
    else if (s) snprintf(out, n, "%d min %d s", m, s);
    else snprintf(out, n, "%d min", m);
}

static void setter(Rectangle ring, Rectangle below)
{
    Vector2 c = {ring.x + ring.width / 2, ring.y + ring.height / 2};
    bool inside = CheckCollisionPointCircle(IN.press_pos, c, ring.width / 2) && ui_layer == ui_top_layer;
    if (IN.down && inside) {
        float a = atan2f(IN.pos.x - c.x, -(IN.pos.y - c.y));
        if (drag_on) {
            float d = a - drag_prev;
            if (d > PI) d -= 2 * PI;
            if (d < -PI) d += 2 * PI;
            set_min = fminf(fmaxf(set_min + d / (2 * PI) * 60, 0), 24 * 60);
        }
        drag_prev = a;
        drag_on = true;
    } else {
        drag_on = false;
        if (set_min < 1) set_min = 1;
        set_min = roundf(set_min);
    }
    float m = roundf(set_min);
    draw_ring(ring, fmodf(set_min, 60) / 60 + (set_min >= 60 && fmodf(set_min, 60) < 0.01f ? 1 : 0), ORANGE, YELLOW, true,
              fmodf(set_min, 60) / 60, 0);
    char buf[32];
    fmt_dur(buf, sizeof buf, (int64_t)m * 60000, false);
    float big = ring.width * 0.2f;
    text_c(font_mono, buf, c.x, c.y - big * 0.05f, big, NORD6);
    text_c(font_ui, plat_touch() ? "Spin the ring to set" : "Drag around the ring", c.x, c.y + big * 0.62f, 13 * S, MUTED);
    if (m >= 60) {
        snprintf(buf, sizeof buf, "+%d h", (int)m / 60);
        text_c(font_bold, buf, c.x, c.y - big * 0.82f, 14 * S, YELLOW);
    }

    static const int presets[] = {1, 3, 5, 10, 25, 60};
    float cw = fminf(60 * S, (below.width - 5 * 8 * S) / 6), gap = 8 * S;
    float x = below.x + (below.width - (6 * cw + 5 * gap)) / 2;
    for (int i = 0; i < 6; i++, x += cw + gap) {
        char l[8];
        snprintf(l, sizeof l, presets[i] == 60 ? "1 h" : "%d m", presets[i]);
        if (chip((Rectangle){x, below.y, cw, 34 * S}, l, (int)m == presets[i], ORANGE)) set_min = (float)presets[i];
    }
    /* one sound for all timers: the choice stays for the next ones */
    if (sound_row((Rectangle){below.x, below.y + 48 * S, below.width, 42 * S}, M.timer_sound_name))
        sound_list_show("Timer sound", "For every timer · Tap to hear it", M.timer_sound, ORANGE);
    if (pill_button((Rectangle){below.x, below.y + 104 * S, below.width, 52 * S}, "Start", IC_PLAY, NORD0, ORANGE)) {
        human(buf, sizeof buf, (int64_t)m * 60000);
        if (timer_add((int64_t)m * 60000, buf)) modal = MODAL_NONE;
    }
}

static const char *status(const Timer *t, char *buf, int n)
{
    if (t->state == T_RUN) {
        struct tm e = local_tm(t->end_ms);
        char hm[16];
        fmt_clock(hm, sizeof hm, e.tm_hour, e.tm_min);
        snprintf(buf, n, "Ends at %s", hm);
        return buf;
    }
    return t->state == T_RING ? "Time's up" : t->state == T_PAUSE ? "Paused" : "Ready";
}

static IconId main_icon(const Timer *t)
{
    return t->state == T_RUN ? IC_PAUSE : t->state == T_RING ? IC_CHECK : IC_PLAY;
}

/* every timer is a card with its own controls, however many there are */
static bool timer_card(Rectangle r, int i)
{
    Timer *t = &M.timer[i];
    bool ring_now = t->state == T_RING;
    panel(r, 20 * S, ring_now ? fade(RED, 0.18f) : fade(NORD1, 0.8f));
    float s = 32 * S, b = 40 * S, m = 10 * S;
    Rectangle rst = {r.x + m, r.y + m, s, s};
    Rectangle del = {r.x + r.width - m - s, r.y + m, s, s};

    /* the ring shader's stroke and glow are sized for the big setter ring and wash out at card size */
    float rs = fminf(r.width * 0.30f, 56 * S), th = 6 * S;
    Vector2 rc = {r.x + r.width / 2, r.y + 18 * S + rs};
    /* +1 min can leave more than the timer was set for: the ring stays full until it is back under */
    float prog = ring_now ? 1 : t->dur_ms ? fminf(1, (float)timer_left(t) / t->dur_ms) : 0;
    DrawRing(rc, rs - th, rs, 0, 360, 72, fade(NORD3, 0.7f));
    Color arc = ring_now ? RED : t->state == T_RUN ? ORANGE : fade(ORANGE, 0.55f);
    if (prog > 0) DrawRing(rc, rs - th, rs, -90, -90 + 360 * prog, 72, arc);

    char buf[48];
    int64_t left = timer_left(t);
    fmt_dur(buf, sizeof buf, left + 999, false);
    text_c(font_mono, ring_now ? "00:00" : buf, rc.x, rc.y, (left >= 3600000 ? 17 : 23) * S,
           t->state == T_PAUSE ? fade(NORD6, 0.6f) : NORD6);
    float ty = rc.y + rs + 16 * S;
    text_c(font_bold, t->label, rc.x, ty, 14 * S, NORD6);
    text_c(font_ui, status(t, buf, sizeof buf), rc.x, ty + 19 * S, 12 * S,
           ring_now ? RED : t->state == T_RUN ? ORANGE : MUTED);

    float y = r.y + r.height - m - b;
    bool plus = t->state != T_IDLE;
    float pw = 70 * S, row = plus ? pw + 10 * S + b : b, x = r.x + (r.width - row) / 2;
    Rectangle main = {plus ? x + pw + 10 * S : x, y, b, b};
    if (plus && pill_button((Rectangle){x, y + (b - s) / 2, pw, s}, "+1:00", (IconId)-1, ORANGE, fade(NORD2, 0.9f)))
        timer_extend(t, 60000);
    if (icon_button(main, main_icon(t), NORD0, ring_now ? RED : ORANGE)) timer_toggle(t);
    if (icon_button(rst, IC_RESET, NORD4, fade(NORD2, 0.9f))) timer_reset(t);
    if (icon_button(del, IC_TRASH, NORD4, fade(NORD2, 0.9f))) {
        timer_remove(i);
        return false;
    }
    return true;
}

/* ringing first, then running or paused, then the ones not started: what needs you before what can wait */
static int rank(const Timer *t) { return t->state == T_RING ? 0 : t->state == T_IDLE ? 2 : 1; }

void view_timer(Rectangle r)
{
    float pad = 16 * S;
    /* a wide window keeps the page one phone-like column */
    float cw = fminf(r.width - 2 * pad, 560 * S);
    Rectangle col = {r.x + (r.width - cw) / 2, r.y, cw, r.height};
    Rectangle fr = fab_rect(col, r);
    bool can_add = M.ntimer < MAX_TIMERS;

    if (M.ntimer == 0) {
        text_c(font_ui, "No timers yet", col.x + col.width / 2, r.y + r.height * 0.4f, 15 * S, MUTED);
    } else {
        int order[MAX_TIMERS], n = 0;
        for (int g = 0; g < 3; g++)
            for (int i = 0; i < M.ntimer; i++)
                if (rank(&M.timer[i]) == g) order[n++] = i;

        /* two per row; an odd last card sits centred under the pair above it */
        float gap = 10 * S, cwid = (col.width - gap) / 2, rh = 232 * S;
        int rows = (n + 1) / 2;
        Rectangle area = {col.x, r.y + 4 * S, col.width, r.height - 4 * S};
        float off = scroll_area(3, area, rows * (rh + gap) - gap + (can_add ? fr.height + 16 * S : 0));
        int layer = ui_layer;
        if (can_add && over_fab(fr)) ui_layer = -1;
        int ids[MAX_TIMERS];
        Vector2 pos[MAX_TIMERS];
        for (int k = 0; k < n; k++) {
            bool alone = k == n - 1 && n % 2;
            ids[k] = M.timer[order[k]].id;
            pos[k] = (Vector2){alone ? (area.width - cwid) / 2 : (k % 2) * (cwid + gap), (float)(k / 2) * (rh + gap)};
        }
        int mover = glide(GLIDE_TIMERS, ids, pos, n);
        clip(area);
        bool removed = false;
        for (int pass = 0; pass < 2 && !removed; pass++)
            for (int k = 0; k < n; k++) {
                if ((k == mover) != (pass == 1)) continue;
                Rectangle card = {area.x + pos[k].x, area.y + pos[k].y - off, cwid, rh};
                if (card.y + rh > area.y && card.y < area.y + area.height && !timer_card(card, order[k])) {
                    removed = true; /* order[] is stale once one is gone */
                    break;
                }
            }
        unclip();
        ui_layer = layer;
    }
    if (can_add && icon_button(fr, IC_PLUS, NORD0, ORANGE)) modal = MODAL_TIMER;
}

void timer_sheet(Rectangle screen)
{
    DrawRectangleRec((Rectangle){0, 0, (float)GetScreenWidth(), (float)GetScreenHeight()}, fade(BLACK, 0.5f));
    float w = fminf(screen.width, 520 * S), h = fminf(screen.height * 0.85f, 614 * S);
    Rectangle c = {screen.x + (screen.width - w) / 2, screen.y + screen.height - h, w, h};
    /* rounded only at the top: the panel runs on under the screen's bottom edge */
    panel((Rectangle){c.x, c.y, c.width, GetScreenHeight() - c.y + 40 * S}, 28 * S, (Color){46, 52, 64, 252});
    panel((Rectangle){c.x + c.width / 2 - 20 * S, c.y + 10 * S, 40 * S, 4 * S}, 2 * S, NORD3);
    text(font_bold, "New timer", c.x + 24 * S, c.y + 30 * S, 19 * S, NORD6);
    if (icon_button((Rectangle){c.x + c.width - 54 * S, c.y + 22 * S, 36 * S, 36 * S}, IC_X, NORD4, fade(NORD3, 0.5f))) {
        modal = MODAL_NONE;
        return;
    }
    float size = fminf(c.width * 0.62f, c.height - 304 * S);
    Rectangle ring = {c.x + (c.width - size) / 2, c.y + 76 * S, size, size};
    setter(ring, (Rectangle){c.x + 24 * S, ring.y + size + 22 * S, c.width - 48 * S, 156 * S});
    if (ui_layer == ui_top_layer && IN.released && !IN.dragging && !CheckCollisionPointRec(IN.pos, c) &&
        !CheckCollisionPointRec(IN.press_pos, c))
        modal = MODAL_NONE;
}
