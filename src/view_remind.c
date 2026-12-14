#include "ui.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static char etext[96];
static int day_off, eh, em;
static float drag_h, drag_m;

void remind_text(const char *s) { snprintf(etext, sizeof etext, "%s", s); }

static int64_t editor_when(void)
{
    struct tm tm = local_tm(now_ms());
    tm.tm_mday += day_off;
    tm.tm_hour = eh;
    tm.tm_min = em;
    tm.tm_sec = 0;
    tm.tm_isdst = -1;
    return (int64_t)mktime(&tm) * 1000;
}

static void set_from(int64_t ms)
{
    struct tm now = local_tm(now_ms()), t = local_tm(ms);
    day_off = (t.tm_year - now.tm_year) * 366 + t.tm_yday - now.tm_yday;
    if (day_off < 0) day_off = 0;
    eh = t.tm_hour;
    em = t.tm_min;
}

void remind_open(void)
{
    etext[0] = 0;
    int64_t t = now_ms() + 3600000;
    set_from(t - t % 300000 + 300000);
    modal = MODAL_REMIND;
}

static void day_label(char *out, int n, int64_t ms)
{
    struct tm now = local_tm(now_ms()), t = local_tm(ms);
    int dd = (t.tm_year - now.tm_year) * 366 + t.tm_yday - now.tm_yday;
    if (dd == 0) snprintf(out, n, "Today");
    else if (dd == 1) snprintf(out, n, "Tomorrow");
    else if (dd == -1) snprintf(out, n, "Yesterday");
    else if (dd > 1 && dd < 7) strftime(out, n, "%A", &t);
    else strftime(out, n, "%a %-d %b", &t);
}

static void relative(char *out, int n, int64_t ms)
{
    int64_t d = ms - now_ms();
    bool past = d < 0;
    int64_t m = (past ? -d : d) / 60000;
    if (m < 1) snprintf(out, n, past ? "just now" : "in a moment");
    else if (m < 60) snprintf(out, n, past ? "%lld min ago" : "in %lld min", (long long)m);
    else if (m < 48 * 60) snprintf(out, n, past ? "%lld h ago" : "in %lld h %lld min", (long long)(m / 60), (long long)(m % 60));
    else snprintf(out, n, past ? "%lld days ago" : "in %lld days", (long long)(m / 1440));
}

static void rem_card(Rectangle r, int idx)
{
    Reminder *rm = &M.rem[idx];
    float a = rm->done ? 0.5f : 1;
    panel(r, 16 * S, fade(NORD1, rm->done ? 0.45f : 0.78f));
    struct tm t = local_tm(rm->when_ms);
    char hm[16], dl[32], rel[48];
    fmt_clock(hm, sizeof hm, t.tm_hour, t.tm_min);
    day_label(dl, sizeof dl, rm->when_ms);
    relative(rel, sizeof rel, rm->when_ms);
    float bw = 84 * S;
    panel((Rectangle){r.x + 8 * S, r.y + 8 * S, bw, r.height - 16 * S}, 12 * S, fade(YELLOW, rm->done ? 0.06f : 0.13f));
    text_c(font_mono, hm, r.x + 8 * S + bw / 2, r.y + r.height / 2 - 7 * S, 24 * S, fade(rm->done ? NORD4 : YELLOW, a));
    text_c(font_ui, dl, r.x + 8 * S + bw / 2, r.y + r.height / 2 + 15 * S, 11 * S, fade(NORD4, 0.8f * a));
    float tx = r.x + bw + 22 * S;
    Rectangle del = {r.x + r.width - 44 * S, r.y + (r.height - 34 * S) / 2, 34 * S, 34 * S};
    char line[96];
    snprintf(line, sizeof line, "%s", rm->text);
    float maxw = del.x - tx - 8 * S;
    while (strlen(line) > 3 && measure(font_bold, line, 16 * S).x > maxw) {
        size_t l = strlen(line);
        while (l > 1 && (line[l - 1] & 0xC0) == 0x80) l--;
        line[l - 1] = 0;
        if (measure(font_bold, line, 16 * S).x + measure(font_bold, "…", 16 * S).x <= maxw) {
            strcat(line, "…");
            break;
        }
    }
    text(font_bold, line, tx, r.y + r.height * 0.24f, 16 * S, fade(NORD6, a));
    if (rm->done) {
        icon(IC_CHECK, tx + 7 * S, r.y + r.height * 0.66f, 14 * S, fade(GREEN, 0.8f));
        text(font_ui, rel, tx + 20 * S, r.y + r.height * 0.58f, 13 * S, fade(MUTED, 0.9f));
    } else {
        text(font_ui, rel, tx, r.y + r.height * 0.58f, 13 * S, MUTED);
    }
    if (icon_button(del, IC_TRASH, fade(NORD4, 0.75f), fade(NORD3, 0.0f))) rem_remove(idx);
}

void view_remind(Rectangle r)
{
    float pad = 16 * S;
    bool wide = r.width > r.height * 1.05f;
    float w = wide ? fminf(r.width - 2 * pad, 640 * S) : r.width - 2 * pad;
    Rectangle col = {r.x + (r.width - w) / 2, r.y + 4 * S, w, r.height - 4 * S};

    int upcoming = 0, past = 0;
    for (int i = 0; i < M.nrem; i++) M.rem[i].done ? past++ : upcoming++;
    text(font_bold, "Upcoming", col.x + 4 * S, col.y + 8 * S, 15 * S, NORD5);
    Rectangle fr = fab_rect(col, r);
    bool can_add = M.nrem < MAX_REM || past; /* a full list makes room by clearing the done ones (rem_add) */

    Rectangle area = {col.x, col.y + 36 * S, col.width, col.height - 36 * S};
    float ch = 70 * S, gap = 9 * S, sec = 42 * S;
    float content = (upcoming + past) * (ch + gap) + (past ? sec : 0) + (upcoming ? 0 : 120 * S);
    /* room after the last card, so it can scroll clear of the floating button */
    float off = scroll_area(5, area, content + (can_add ? fr.height + 16 * S : 0));
    int layer = ui_layer;
    if (can_add && over_fab(fr)) ui_layer = -1;
    clip(area);
    float y = area.y - off;
    if (!upcoming) {
        icon(IC_BELL, area.x + area.width / 2, y + 40 * S, 44 * S, fade(YELLOW, 0.35f + 0.1f * sinf(T * 2)));
        text_c(font_ui, "Nothing scheduled", area.x + area.width / 2, y + 86 * S, 15 * S, MUTED);
        y += 120 * S;
    }
    for (int i = 0; i < M.nrem; i++)
        if (!M.rem[i].done) {
            if (y + ch > area.y && y < area.y + area.height) rem_card((Rectangle){area.x, y, area.width, ch}, i);
            y += ch + gap;
        }
    if (past) {
        text(font_bold, "Earlier", area.x + 4 * S, y + 14 * S, 15 * S, NORD5);
        if (pill_button((Rectangle){area.x + area.width - 90 * S, y + 6 * S, 90 * S, 30 * S}, "Clear", (IconId)-1, NORD4,
                        fade(NORD2, 0.9f)))
            rem_clear_done();
        y += sec;
        for (int i = M.nrem - 1; i >= 0 && i < M.nrem; i--)
            if (M.rem[i].done) {
                if (y + ch > area.y && y < area.y + area.height) rem_card((Rectangle){area.x, y, area.width, ch}, i);
                y += ch + gap;
            }
    }
    unclip();
    ui_layer = layer;
    if (can_add && icon_button(fr, IC_PLUS, NORD0, YELLOW)) remind_open();
}

static int spin(Rectangle r, int v, int lo, int hi, int step, float *drag)
{
    float cx = r.x + r.width / 2;
    if (icon_button((Rectangle){cx - 20 * S, r.y, 40 * S, 40 * S}, IC_PLUS, NORD4, fade(NORD2, 0.8f))) v += step;
    if (icon_button((Rectangle){cx - 20 * S, r.y + r.height - 40 * S, 40 * S, 40 * S}, IC_MINUS, NORD4, fade(NORD2, 0.8f))) v -= step;
    Rectangle num = {r.x, r.y + 44 * S, r.width, r.height - 88 * S};
    if (ui_layer == ui_top_layer && CheckCollisionPointRec(IN.pos, num) && IN.wheel) v += IN.wheel > 0 ? step : -step;
    if (ui_layer == ui_top_layer && IN.down && CheckCollisionPointRec(IN.press_pos, num)) {
        *drag -= IN.delta.y;
        while (*drag > 18 * S) v += step, *drag -= 18 * S;
        while (*drag < -18 * S) v -= step, *drag += 18 * S;
    } else {
        *drag = 0;
    }
    int span = hi - lo + 1;
    v = ((v - lo) % span + span) % span + lo;
    char b[8];
    snprintf(b, sizeof b, "%02d", v);
    text_c(font_mono, b, cx, num.y + num.height / 2, 64 * S, NORD6);
    return v;
}

void remind_editor(Rectangle screen)
{
    Rectangle c = modal_card(screen, 440 * S, 512 * S);
    float x = c.x + 20 * S, w = c.width - 40 * S, y = c.y + 20 * S;
    text(font_bold, "New reminder", x, y, 20 * S, NORD6);
    if (icon_button((Rectangle){c.x + c.width - 48 * S, c.y + 14 * S, 34 * S, 34 * S}, IC_X, NORD4, fade(NORD3, 0.5f)))
        modal = MODAL_NONE;
    y += 44 * S;

    Rectangle field = {x, y, w, 46 * S};
    panel(field, 12 * S, fade(NORD0, 0.7f));
    DrawRectangleRoundedLinesEx(field, fminf(1, 24 * S / field.height), 16, 1.2f * S, fade(YELLOW, 0.5f));
    if (plat_touch() && clicked(field)) plat_ask_text("Remind me to…", etext);
    bool enter = text_edit(etext, sizeof etext);
    if (etext[0]) text(font_ui, etext, field.x + 14 * S, field.y + 13 * S, 17 * S, NORD6);
    else text(font_ui, plat_touch() ? "Tap to write what to remember" : "What should I remind you of?", field.x + 14 * S,
              field.y + 13 * S, 17 * S, MUTED);
    if ((!plat_touch() || plat_keyboard() > 0) && fmodf(T, 1.0f) < 0.5f) {
        float tw = measure(font_ui, etext, 17 * S).x;
        DrawRectangle((int)(field.x + 15 * S + tw), (int)(field.y + 12 * S), (int)fmaxf(1, 1.5f * S), (int)(22 * S), YELLOW);
    }
    y += 62 * S;

    const char *quick[] = {"+10 min", "+1 hour", "Tonight", "Tomorrow"};
    float qw = (w - 3 * 8 * S) / 4;
    for (int i = 0; i < 4; i++) {
        if (!chip((Rectangle){x + i * (qw + 8 * S), y, qw, 34 * S}, quick[i], false, YELLOW)) continue;
        int64_t now = now_ms();
        if (i == 0) set_from(now + 600000);
        else if (i == 1) set_from(now + 3600000);
        else {
            day_off = i == 3 || local_tm(now).tm_hour >= 20;
            eh = i == 2 ? 20 : 9;
            em = 0;
        }
    }
    y += 52 * S;

    char dl[32];
    day_label(dl, sizeof dl, editor_when());
    if (icon_button((Rectangle){x, y, 40 * S, 40 * S}, IC_LEFT, NORD4, fade(NORD2, 0.8f)) && day_off > 0) day_off--;
    if (icon_button((Rectangle){x + w - 40 * S, y, 40 * S, 40 * S}, IC_RIGHT, NORD4, fade(NORD2, 0.8f)) && day_off < 365) day_off++;
    text_c(font_bold, dl, x + w / 2, y + 20 * S, 18 * S, YELLOW);
    y += 54 * S;

    float sw = 110 * S, th = 196 * S;
    eh = spin((Rectangle){x + w / 2 - sw - 16 * S, y, sw, th}, eh, 0, 23, 1, &drag_h);
    em = spin((Rectangle){x + w / 2 + 16 * S, y, sw, th}, em, 0, 59, 5, &drag_m);
    text_c(font_mono, ":", x + w / 2, y + th / 2 - 4 * S, 56 * S, fade(YELLOW, 0.8f));
    y += th + 14 * S;

    int64_t when = editor_when();
    bool ok = when > now_ms();
    char rel[48];
    relative(rel, sizeof rel, when);
    text(font_ui, ok ? rel : "That time has passed", x, y + 14 * S, 14 * S, ok ? MUTED : RED);
    Rectangle save = {x + w - 130 * S, y, 130 * S, 44 * S};
    if ((pill_button(save, "Save", IC_CHECK, NORD0, ok ? YELLOW : fade(NORD3, 0.8f)) || enter) && ok) {
        rem_add(when, etext);
        modal = MODAL_NONE;
    }
}
