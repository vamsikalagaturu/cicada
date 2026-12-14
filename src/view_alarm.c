#include "ui.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static Alarm edit;
static float drag_h, drag_m;
static const char *day_letter[7] = {"M", "T", "W", "T", "F", "S", "S"};

void alarm_open(const Alarm *a)
{
    if (a) edit = *a;
    else {
        struct tm tm = local_tm(now_ms());
        edit = (Alarm){.hour = (tm.tm_hour + 1) % 24, .snooze_min = 10, .sound = SOUND_DAWN, .sound_name = "Dawn"};
    }
    drag_h = drag_m = 0;
    modal = MODAL_ALARM;
}

void alarm_text(const char *s) { snprintf(edit.label, sizeof edit.label, "%s", s); }

void alarm_sound(const char *uri, const char *name)
{
    snprintf(edit.sound, sizeof edit.sound, "%s", uri);
    snprintf(edit.sound_name, sizeof edit.sound_name, "%s", uri[0] && name[0] ? name : "");
}

static void rel(char *out, int n, int64_t when)
{
    int mins = (int)((when - now_ms() + 59999) / 60000);
    if (mins >= 24 * 60) snprintf(out, n, "rings in %d d %d h", mins / 1440, mins % 1440 / 60);
    else if (mins >= 60) snprintf(out, n, "rings in %d h %d min", mins / 60, mins % 60);
    else snprintf(out, n, "rings in %d min", mins);
}

static bool alarm_card(Rectangle r, int i)
{
    Alarm *a = &M.alarm[i];
    panel(r, 20 * S, fade(NORD1, a->on ? 0.85f : 0.5f));
    char buf[48];
    fmt_clock(buf, sizeof buf, a->hour, a->min);
    text(font_mono, buf, r.x + 18 * S, r.y + 12 * S, 44 * S, fade(NORD6, a->on ? 1 : 0.45f));
    text(font_ui, a->label[0] ? a->label : "Alarm", r.x + 20 * S, r.y + 64 * S, 14 * S, a->on ? NORD4 : MUTED);
    if (a->snooze_min) snprintf(buf, sizeof buf, "Snooze %d min", a->snooze_min);
    else snprintf(buf, sizeof buf, "No snooze");
    text(font_ui, buf, r.x + 20 * S, r.y + 86 * S, 12 * S, MUTED);

    float rx = r.x + r.width - 18 * S;
    if (a->days) {
        for (int d = 6; d >= 0; d--, rx -= 18 * S)
            text_c(font_bold, day_letter[d], rx - 6 * S, r.y + 72 * S, 12 * S,
                   a->days & 1 << d ? (a->on ? FROST1 : fade(FROST1, 0.5f)) : fade(NORD3, 0.9f));
    } else {
        int64_t next = alarm_next(a, now_ms());
        if (a->on && next) {
            struct tm tm = local_tm(next);
            strftime(buf, sizeof buf, "Once · %a %-d %b", &tm);
        } else {
            snprintf(buf, sizeof buf, "Once");
        }
        text_r(font_ui, buf, rx, r.y + 64 * S, 12 * S, MUTED);
    }
    if (a->snooze_ms > now_ms()) {
        struct tm tm = local_tm(a->snooze_ms);
        char hm[16];
        fmt_clock(hm, sizeof hm, tm.tm_hour, tm.tm_min);
        snprintf(buf, sizeof buf, "Snoozed until %s", hm);
        text_r(font_ui, buf, r.x + r.width - 18 * S, r.y + 86 * S, 12 * S, FROST1);
    }

    Rectangle sw = {r.x + r.width - 18 * S - 48 * S, r.y + 20 * S, 48 * S, 28 * S};
    if (toggle(sw, a->on)) {
        alarm_switch(a, !a->on);
        return true;
    }
    if (clicked(r)) alarm_open(a);
    return true;
}

void view_alarm(Rectangle r)
{
    float pad = 16 * S;
    float cw = fminf(r.width - 2 * pad, 560 * S);
    Rectangle col = {r.x + (r.width - cw) / 2, r.y, cw, r.height};
    Rectangle fr = fab_rect(col, r);
    bool can_add = M.nalarm < MAX_ALARMS;
    if (!M.nalarm) {
        text_c(font_ui, "No alarms yet", col.x + col.width / 2, r.y + r.height * 0.4f, 15 * S, MUTED);
    } else {
        /* the ones that will ring first, each group in time order (the model keeps them by time) */
        int order[MAX_ALARMS], n = 0;
        for (int pass = 1; pass >= 0; pass--)
            for (int i = 0; i < M.nalarm; i++)
                if (M.alarm[i].on == pass) order[n++] = i;
        float rh = 112 * S, gap = 10 * S;
        Rectangle area = {col.x, r.y + 4 * S, col.width, r.height - 4 * S};
        /* room after the last card, so it can scroll clear of the floating button */
        float off = scroll_area(4, area, n * (rh + gap) - gap + (can_add ? fr.height + 16 * S : 0));
        int layer = ui_layer;
        if (can_add && over_fab(fr)) ui_layer = -1;
        int ids[MAX_ALARMS];
        Vector2 pos[MAX_ALARMS];
        for (int k = 0; k < n; k++) {
            ids[k] = M.alarm[order[k]].id;
            pos[k] = (Vector2){0, k * (rh + gap)};
        }
        int mover = glide(GLIDE_ALARMS, ids, pos, n);
        clip(area);
        /* the one travelling furthest goes over the others it passes */
        for (int pass = 0; pass < 2; pass++)
            for (int k = 0; k < n; k++) {
                if ((k == mover) != (pass == 1)) continue;
                Rectangle card = {area.x, area.y + pos[k].y - off, area.width, rh};
                if (card.y + rh > area.y && card.y < area.y + area.height) alarm_card(card, order[k]);
            }
        unclip();
        ui_layer = layer;
    }
    if (can_add && icon_button(fr, IC_PLUS, NORD0, FROST1)) alarm_open(NULL);
}

/* a value with its neighbours above and below: drag it, scroll it, or tap a neighbour */
static int wheel(Rectangle r, int v, int span, float *drag)
{
    float row = r.height / 3;
    bool mine = ui_layer == ui_top_layer;
    if (mine && CheckCollisionPointRec(IN.pos, r) && IN.wheel) v += IN.wheel > 0 ? -1 : 1;
    if (mine && IN.down && CheckCollisionPointRec(IN.press_pos, r)) {
        *drag -= IN.delta.y;
        while (*drag > row * 0.5f) v++, *drag -= row * 0.5f;
        while (*drag < -row * 0.5f) v--, *drag += row * 0.5f;
    } else {
        *drag = 0;
        if (clicked((Rectangle){r.x, r.y, r.width, row})) v--;
        else if (clicked((Rectangle){r.x, r.y + 2 * row, r.width, row})) v++;
    }
    v = (v % span + span) % span;
    char b[8];
    float cx = r.x + r.width / 2;
    snprintf(b, sizeof b, "%02d", (v + span - 1) % span);
    text_c(font_mono, b, cx, r.y + row / 2, row * 0.45f, fade(NORD3, 0.9f));
    snprintf(b, sizeof b, "%02d", v);
    text_c(font_mono, b, cx, r.y + row * 1.5f, row * 0.8f, NORD6);
    snprintf(b, sizeof b, "%02d", (v + 1) % span);
    text_c(font_mono, b, cx, r.y + row * 2.5f, row * 0.45f, fade(NORD3, 0.9f));
    return v;
}

void alarm_sheet(Rectangle screen)
{
    DrawRectangleRec((Rectangle){0, 0, (float)GetScreenWidth(), (float)GetScreenHeight()}, fade(BLACK, 0.5f));
    float w = fminf(screen.width, 520 * S), h = fminf(screen.height * 0.9f, (edit.id ? 696 : 656) * S);
    Rectangle c = {screen.x + (screen.width - w) / 2, screen.y + screen.height - h, w, h};
    /* rounded only at the top: the panel runs on under the screen's bottom edge */
    panel((Rectangle){c.x, c.y, c.width, GetScreenHeight() - c.y + 40 * S}, 28 * S, (Color){46, 52, 64, 252});
    panel((Rectangle){c.x + c.width / 2 - 20 * S, c.y + 10 * S, 40 * S, 4 * S}, 2 * S, NORD3);
    float x = c.x + 24 * S, iw = c.width - 48 * S, y = c.y + 30 * S;
    text(font_bold, edit.id ? "Edit alarm" : "New alarm", x, y, 19 * S, NORD6);
    if (icon_button((Rectangle){c.x + c.width - 54 * S, c.y + 22 * S, 36 * S, 36 * S}, IC_X, NORD4, fade(NORD3, 0.5f))) {
        modal = MODAL_NONE;
        return;
    }
    y += 44 * S;

    float wh = 150 * S, ww = 100 * S, cx = c.x + c.width / 2;
    panel((Rectangle){cx - ww - 30 * S, y + wh / 3, 2 * ww + 60 * S, wh / 3}, 14 * S, fade(FROST1, 0.12f));
    edit.hour = wheel((Rectangle){cx - ww - 16 * S, y, ww, wh}, edit.hour, 24, &drag_h);
    edit.min = wheel((Rectangle){cx + 16 * S, y, ww, wh}, edit.min, 60, &drag_m);
    text_c(font_mono, ":", cx, y + wh / 2 - 3 * S, 40 * S, FROST1);
    y += wh + 8 * S;
    Alarm probe = edit;
    probe.on = true;
    probe.snooze_ms = 0;
    char buf[96];
    rel(buf, sizeof buf, alarm_next(&probe, now_ms()));
    text_c(font_ui, buf, cx, y + 6 * S, 12 * S, MUTED);
    y += 28 * S;

    text(font_ui, "Repeat", x, y, 13 * S, NORD4);
    text_r(font_ui, edit.days ? (edit.days == 0x7F ? "Every day" : "") : "Once", x + iw, y, 12 * S, MUTED);
    y += 24 * S;
    float d = 36 * S, dg = (iw - 7 * d) / 6;
    for (int i = 0; i < 7; i++) {
        Rectangle dr = {x + i * (d + dg), y, d, d};
        bool on = edit.days & 1 << i;
        DrawCircleV((Vector2){dr.x + d / 2, dr.y + d / 2}, d / 2, on ? FROST1 : (hovered(dr) ? NORD3 : NORD2));
        text_c(font_bold, day_letter[i], dr.x + d / 2, dr.y + d / 2, 13 * S, on ? NORD0 : NORD4);
        if (clicked(dr)) edit.days ^= 1 << i;
    }
    y += d + 16 * S;

    Rectangle field = {x, y, iw, 42 * S};
    panel(field, 12 * S, NORD1);
    if (plat_touch() && clicked(field)) plat_ask_text("Alarm label", edit.label);
    bool enter = text_edit(edit.label, sizeof edit.label);
    if (edit.label[0]) text(font_ui, edit.label, field.x + 14 * S, field.y + 12 * S, 15 * S, NORD6);
    else text(font_ui, plat_touch() ? "Tap to add a label" : "Label (type to add)", field.x + 14 * S, field.y + 12 * S, 15 * S, MUTED);
    if ((!plat_touch() || plat_keyboard() > 0) && fmodf(T, 1.0f) < 0.5f) {
        float tw = edit.label[0] ? measure(font_ui, edit.label, 15 * S).x : 0;
        DrawRectangle((int)(field.x + 15 * S + tw), (int)(field.y + 11 * S), (int)fmaxf(1, 1.5f * S), (int)(20 * S), FROST1);
    }
    y += 42 * S + 16 * S;

    text(font_ui, "Snooze", x, y + 8 * S, 13 * S, NORD4);
    const int opts[] = {5, 10, 15, 0};
    float chw = 56 * S, chg = 8 * S, chx = x + iw - 4 * chw - 3 * chg;
    for (int i = 0; i < 4; i++) {
        char l[8];
        snprintf(l, sizeof l, opts[i] ? "%d m" : "Off", opts[i]);
        if (chip((Rectangle){chx + i * (chw + chg), y, chw, 32 * S}, l, edit.snooze_min == opts[i], FROST1))
            edit.snooze_min = opts[i];
    }
    y += 32 * S + 14 * S;

    if (sound_row((Rectangle){x, y, iw, 42 * S}, edit.sound_name)) sound_list_show("Alarm sound", "Tap to hear it · Use to keep it", edit.sound, FROST1);
    y += 42 * S + 14 * S;

    const Alarm *clash = alarm_clash(&edit);
    if (clash) {
        char hm[16];
        fmt_clock(hm, sizeof hm, clash->hour, clash->min);
        snprintf(buf, sizeof buf, "\"%s\" already rings at %s on these days", clash->label[0] ? clash->label : "Alarm", hm);
        panel((Rectangle){x, y, iw, 32 * S}, 12 * S, fade(RED, 0.18f));
        text_c(font_ui, buf, cx, y + 16 * S, 12 * S, RED);
    }
    y += 32 * S + 12 * S;

    Rectangle save = {x, y, iw, 52 * S};
    if ((pill_button(save, "Save", IC_CHECK, NORD0, clash ? fade(FROST1, 0.35f) : FROST1) || enter) && !clash &&
        alarm_save(&edit))
        modal = MODAL_NONE;
    y += 52 * S + 14 * S;
    if (edit.id) {
        Rectangle del = {cx - 80 * S, y, 160 * S, 34 * S};
        text_c(font_bold, "Delete alarm", cx, y + 17 * S, 14 * S, hovered(del) ? mixc(RED, WHITE, 0.2f) : RED);
        if (clicked(del)) {
            for (int i = 0; i < M.nalarm; i++)
                if (M.alarm[i].id == edit.id) alarm_remove(i);
            modal = MODAL_NONE;
        }
    }
    if (ui_layer == ui_top_layer && IN.released && !IN.dragging && !CheckCollisionPointRec(IN.pos, c) &&
        !CheckCollisionPointRec(IN.press_pos, c))
        modal = MODAL_NONE;
}
