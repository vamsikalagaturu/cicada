#include "ui.h"
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static char filter[48];

void world_text(const char *s) { snprintf(filter, sizeof filter, "%s", s); }

/* subsolar point, NOAA's approximation: declination from the day of the year, longitude from UTC time corrected by
 * the equation of time (https://gml.noaa.gov/grad/solcalc/solareqns.PDF) */
static void sun_position(int64_t ms, float *lon, float *lat)
{
    time_t t = (time_t)(ms / 1000);
    struct tm u;
    gmtime_r(&t, &u);
    float hours = u.tm_hour + u.tm_min / 60.0f + u.tm_sec / 3600.0f;
    float g = 2 * PI / 365.0f * (u.tm_yday + (hours - 12) / 24);
    float eot = 229.18f * (0.000075f + 0.001868f * cosf(g) - 0.032077f * sinf(g) - 0.014615f * cosf(2 * g) -
                           0.040849f * sinf(2 * g));
    float decl = 0.006918f - 0.399912f * cosf(g) + 0.070257f * sinf(g) - 0.006758f * cosf(2 * g) +
                 0.000907f * sinf(2 * g) - 0.002697f * cosf(3 * g) + 0.00148f * sinf(3 * g);
    float deg = -15.0f * (hours - 12 + eot / 60.0f);
    *lon = deg * DEG2RAD;
    *lat = decl;
}

static void offset_label(char *out, int n, int diff_s, int day_diff)
{
    const char *day = day_diff > 0 ? "Tomorrow" : day_diff < 0 ? "Yesterday" : "Today";
    if (!diff_s) {
        snprintf(out, n, "%s  ·  same time", day);
        return;
    }
    int a = diff_s < 0 ? -diff_s : diff_s;
    if (a % 3600) snprintf(out, n, "%s  ·  %s%d:%02d h", day, diff_s < 0 ? "−" : "+", a / 3600, a % 3600 / 60);
    else snprintf(out, n, "%s  ·  %s%d h", day, diff_s < 0 ? "−" : "+", a / 3600);
}

static void city_card(Rectangle c, int idx, int64_t now, struct tm *here)
{
    const City *ct = &cities[M.city[idx]];
    struct tm tm = zone_tm(ct->tz, now);
    bool day = tm.tm_hour >= 7 && tm.tm_hour < 19;
    panel(c, 18 * S, fade(day ? NORD2 : NORD1, day ? 0.72f : 0.78f));

    float ic = c.height * 0.56f;
    panel((Rectangle){c.x + 12 * S, c.y + (c.height - ic) / 2, ic, ic}, ic / 2, fade(day ? YELLOW : FROST2, 0.16f));
    icon(day ? IC_SUN : IC_MOON, c.x + 12 * S + ic / 2, c.y + c.height / 2, ic * 0.52f, day ? YELLOW : FROST1);

    float tx = c.x + 24 * S + ic;
    text(font_bold, ct->name, tx, c.y + c.height * 0.2f, 17 * S, NORD6);
    char buf[64];
    int here_off = (int)here->tm_gmtoff, diff = tz_offset_s(ct->tz, now) - here_off;
    int dd = (tm.tm_year - here->tm_year) * 400 + tm.tm_yday - here->tm_yday;
    offset_label(buf, sizeof buf, diff, dd > 0 ? 1 : dd < 0 ? -1 : 0);
    text(font_ui, buf, tx, c.y + c.height * 0.56f, 13 * S, MUTED);

    Rectangle del = {c.x + c.width - 40 * S, c.y + (c.height - 30 * S) / 2, 30 * S, 30 * S};
    fmt_clock(buf, sizeof buf, tm.tm_hour, tm.tm_min);
    float big = 32 * S;
    float right = del.x - 8 * S;
    if (!M.h24) {
        const char *ap = tm.tm_hour < 12 ? "AM" : "PM";
        text_r(font_bold, ap, right, c.y + c.height / 2 - 2 * S, 11 * S, MUTED);
        right -= measure(font_bold, ap, 11 * S).x + 5 * S;
    }
    text_r(font_mono, buf, right, c.y + (c.height - big) / 2, big, NORD6);
    if (icon_button(del, IC_X, MUTED, fade(NORD3, 0.0f))) city_remove(idx);
}

void view_world(Rectangle r)
{
    int64_t now = now_ms();
    struct tm here = local_tm(now);
    bool wide = r.width > r.height * 1.05f;
    float pad = 16 * S;

    Rectangle map, list;
    if (wide) {
        float mw = r.width * 0.58f;
        map = (Rectangle){r.x + pad, r.y + pad, mw - 2 * pad, (mw - 2 * pad) / 2};
        list = (Rectangle){r.x + mw, r.y + pad, r.width - mw - pad, r.height - 2 * pad};
    } else {
        float mw = r.width - 2 * pad;
        map = (Rectangle){r.x + pad, r.y + 4 * S, mw, mw / 2};
        list = (Rectangle){r.x + pad, map.y + map.height + pad, mw, r.y + r.height - map.y - map.height - pad};
    }

    panel(map, 18 * S, fade(NORD0, 0.55f));
    float inset = 10 * S;
    map = (Rectangle){map.x + inset, map.y + inset * 0.5f, map.width - 2 * inset, (map.width - 2 * inset) / 2};
    float slon, slat;
    sun_position(now, &slon, &slat);
    draw_map(map, slon, slat, accent);
    for (int i = 0; i < M.ncity; i++) {
        const City *ct = &cities[M.city[i]];
        Vector2 p = {map.x + (ct->lon + 180) / 360 * map.width, map.y + (90 - ct->lat) / 180 * map.height};
        float ph = fmodf(T * 0.8f + i * 0.37f, 1.0f);
        DrawCircleLinesV(p, (4 + ph * 14) * S, fade(accent, 1 - ph));
        DrawCircleV(p, 4 * S, accent);
        DrawCircleV(p, 1.8f * S, NORD0);
    }
    if (wide) {
        float y = map.y + map.height + 20 * S;
        text(font_bold, "Sunlight", map.x, y, 15 * S, NORD5);
        text(font_ui, "Live day and night across the globe. Twinkling dots are cities after dark.", map.x, y + 22 * S,
             13 * S, MUTED);
    }

    float ch = 66 * S, gap = 10 * S;
    Rectangle fr = fab_rect(list, r);
    bool can_add = M.ncity < MAX_CITIES;
    /* room after the last card, so it can scroll clear of the floating button */
    float content = M.ncity * (ch + gap) - gap + (can_add ? fr.height + 16 * S : 0);
    float off = scroll_area(1, list, content);
    int layer = ui_layer;
    if (can_add && over_fab(fr)) ui_layer = -1;
    clip(list);
    float y = list.y - off;
    for (int i = 0; i < M.ncity; i++, y += ch + gap)
        if (y + ch > list.y && y < list.y + list.height) city_card((Rectangle){list.x, y, list.width, ch}, i, now, &here);
    unclip();
    ui_layer = layer;
    if (can_add && icon_button(fr, IC_PLUS, NORD0, accent)) {
        modal = MODAL_CITY;
        filter[0] = 0;
    }
}

static bool matches(const City *c)
{
    if (!filter[0]) return true;
    char a[64], b[64];
    snprintf(a, sizeof a, "%s %s", c->name, c->region);
    for (int i = 0; a[i]; i++) a[i] = (char)tolower((unsigned char)a[i]);
    snprintf(b, sizeof b, "%s", filter);
    for (int i = 0; b[i]; i++) b[i] = (char)tolower((unsigned char)b[i]);
    return strstr(a, b) != NULL;
}

void world_picker(Rectangle screen)
{
    Rectangle c = modal_card(screen, 420 * S, fminf(screen.height - 80 * S, 620 * S));
    text(font_bold, "Add a city", c.x + 20 * S, c.y + 20 * S, 20 * S, NORD6);
    if (icon_button((Rectangle){c.x + c.width - 48 * S, c.y + 14 * S, 34 * S, 34 * S}, IC_X, NORD4, fade(NORD3, 0.5f)))
        modal = MODAL_NONE;

    Rectangle field = {c.x + 16 * S, c.y + 60 * S, c.width - 32 * S, 42 * S};
    panel(field, 12 * S, fade(NORD0, 0.7f));
    if (plat_touch() && clicked(field)) plat_ask_text("Search cities", filter);
    text_edit(filter, sizeof filter);
    bool caret = fmodf(T, 1.0f) < 0.5f && (!plat_touch() || plat_keyboard() > 0);
    if (filter[0]) {
        text(font_ui, filter, field.x + 14 * S, field.y + 12 * S, 16 * S, NORD6);
        if (caret) {
            float w = measure(font_ui, filter, 16 * S).x;
            DrawRectangle((int)(field.x + 15 * S + w), (int)(field.y + 11 * S), (int)fmaxf(1, 1.5f * S), (int)(20 * S), accent);
        }
    } else {
        text(font_ui, plat_touch() ? "Tap to search" : "Type to search", field.x + 14 * S, field.y + 12 * S, 16 * S, MUTED);
    }

    Rectangle list = {c.x + 8 * S, field.y + field.height + 10 * S, c.width - 16 * S, c.y + c.height - field.y - field.height - 18 * S};
    int shown[64], n = 0;
    for (int i = 0; i < ncities_all; i++) {
        bool have = false;
        for (int k = 0; k < M.ncity; k++) have |= M.city[k] == i;
        if (!have && matches(&cities[i])) shown[n++] = i;
    }
    float rh = 50 * S;
    float off = scroll_area(2, list, n * rh);
    clip(list);
    int64_t now = now_ms();
    for (int k = 0; k < n; k++) {
        Rectangle row = {list.x, list.y + k * rh - off, list.width, rh};
        if (row.y + rh < list.y || row.y > list.y + list.height) continue;
        const City *ct = &cities[shown[k]];
        if (hovered(row) || pressing(row)) panel(row, 12 * S, fade(NORD3, 0.45f));
        text(font_bold, ct->name, row.x + 12 * S, row.y + 7 * S, 16 * S, NORD6);
        text(font_ui, ct->region, row.x + 12 * S, row.y + 27 * S, 12 * S, MUTED);
        struct tm tm = zone_tm(ct->tz, now);
        char buf[16];
        fmt_clock(buf, sizeof buf, tm.tm_hour, tm.tm_min);
        text_r(font_mono, buf, row.x + row.width - 12 * S, row.y + 12 * S, 24 * S, NORD4);
        if (clicked(row)) {
            city_add(shown[k]);
            modal = MODAL_NONE;
        }
    }
    unclip();
}
