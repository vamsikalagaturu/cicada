#include "ui.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

#define MAX_SOUNDS 96

/* cicada's own sounds first, then the phone's alarm sound (following its setting), then the phone's list */
static struct {
    char uri[SOUND_URI], name[SOUND_NAME];
} sounds[MAX_SOUNDS];
static const struct {
    const char *uri, *name;
} fixed[] = {{SOUND_DAWN, "Dawn"}, {SOUND_KALIMBA, "Kalimba"}, {SOUND_PHONE, "Phone's alarm sound"}};
enum { NFIXED = sizeof fixed / sizeof fixed[0], PHONE = NFIXED - 1 };
static int nsounds, sel;
static bool open, playing;
static const char *title, *hint;
static Color col;

void sound_list_show(const char *t, const char *h, const char *current, Color c)
{
    static char buf[MAX_SOUNDS * (SOUND_URI + SOUND_NAME)];
    plat_sounds(buf, sizeof buf);
    for (nsounds = 0; nsounds < NFIXED; nsounds++) {
        snprintf(sounds[nsounds].uri, SOUND_URI, "%s", fixed[nsounds].uri);
        snprintf(sounds[nsounds].name, SOUND_NAME, "%s", fixed[nsounds].name);
    }
    sel = PHONE;
    for (int i = 0; i < NFIXED; i++)
        if (!strcmp(current, fixed[i].uri)) sel = i;
    for (char *line = buf; *line && nsounds < MAX_SOUNDS;) {
        char *end = strchr(line, '\n'), *tab = strchr(line, '\t');
        if (!end) break;
        *end = 0;
        if (tab && tab < end && tab - line < SOUND_URI) {
            *tab = 0;
            snprintf(sounds[nsounds].uri, SOUND_URI, "%.*s", SOUND_URI - 1, line);
            snprintf(sounds[nsounds].name, SOUND_NAME, "%.*s", SOUND_NAME - 1, tab + 1);
            if (current[0] && !strcmp(current, line)) sel = nsounds;
            nsounds++;
        }
        line = end + 1;
    }
    title = t;
    hint = h;
    col = c;
    playing = false;
    open = true;
}

bool sound_list_open(void) { return open; }

void sound_list_close(void)
{
    if (!open) return;
    if (playing) plat_preview(NULL);
    playing = false;
    open = false;
}

static void sound_row_item(Rectangle r, int i)
{
    bool on = i == sel;
    bool p = pressing(r);
    Color bg = on ? fade(col, 0.22f) : fade(NORD1, 0.75f);
    if (hovered(r) || p) bg = mixc(bg, WHITE, p ? 0.15f : 0.06f);
    panel(r, 12 * S, bg);
    if (on) DrawRectangleRoundedLinesEx(r, fminf(1, 24 * S / r.height), 16, 1.2f * S, fade(col, 0.8f));
    float tx = r.x + 14 * S;
    if (on && playing) {
        /* a small level meter while it plays */
        for (int b = 0; b < 3; b++) {
            float h = (5 + 7 * (0.5f + 0.5f * sinf(T * 9 + b * 2.1f))) * S;
            DrawRectangleRec((Rectangle){tx + b * 5 * S, r.y + r.height / 2 + 7 * S - h, 3 * S, h}, col);
        }
        tx += 24 * S;
    }
    text(font_ui, sounds[i].name, tx, r.y + (r.height - 15 * S) / 2, 15 * S, on ? col : NORD4);
    if (on) {
        float d = 28 * S;
        Vector2 c = {r.x + r.width - 14 * S - d / 2, r.y + r.height / 2};
        DrawCircleV(c, d / 2, col);
        if (playing) DrawRectangleRec((Rectangle){c.x - 4.5f * S, c.y - 4.5f * S, 9 * S, 9 * S}, NORD0);
        else icon(IC_PLAY, c.x + 1 * S, c.y, 13 * S, NORD0);
    }
    if (clicked(r)) {
        if (on && playing) {
            plat_preview(NULL);
            playing = false;
        } else {
            sel = i;
            plat_preview(sounds[i].uri);
            playing = true;
        }
    }
}

void sound_list(Rectangle screen)
{
    DrawRectangleRec((Rectangle){0, 0, (float)GetScreenWidth(), (float)GetScreenHeight()}, fade(BLACK, 0.5f));
    float rh = 48 * S, gap = 6 * S, top = 92 * S, bottom = 84 * S;
    float w = fminf(screen.width, 520 * S);
    float h = fminf(screen.height * 0.9f, top + nsounds * (rh + gap) - gap + bottom);
    Rectangle c = {screen.x + (screen.width - w) / 2, screen.y + screen.height - h, w, h};
    /* rounded only at the top: the panel runs on under the screen's bottom edge */
    panel((Rectangle){c.x, c.y, c.width, GetScreenHeight() - c.y + 40 * S}, 28 * S, (Color){46, 52, 64, 252});
    panel((Rectangle){c.x + c.width / 2 - 20 * S, c.y + 10 * S, 40 * S, 4 * S}, 2 * S, NORD3);
    float x = c.x + 24 * S, iw = c.width - 48 * S;
    text(font_bold, title, x, c.y + 30 * S, 19 * S, NORD6);
    text(font_ui, hint, x, c.y + 56 * S, 12 * S, MUTED);
    if (icon_button((Rectangle){c.x + c.width - 54 * S, c.y + 22 * S, 36 * S, 36 * S}, IC_X, NORD4, fade(NORD3, 0.5f))) {
        sound_list_close();
        return;
    }

    Rectangle area = {x, c.y + top, iw, h - top - bottom};
    float off = scroll_area(6, area, nsounds * (rh + gap) - gap);
    clip(area);
    for (int i = 0; i < nsounds; i++) {
        Rectangle r = {area.x, area.y + i * (rh + gap) - off, area.width, rh};
        if (r.y + rh > area.y && r.y < area.y + area.height) sound_row_item(r, i);
    }
    unclip();

    char label[64];
    snprintf(label, sizeof label, "Use %s", sounds[sel].name);
    if (pill_button((Rectangle){x, c.y + h - bottom + 16 * S, iw, 52 * S}, label, IC_CHECK, NORD0, col)) {
        modal_sound(sounds[sel].uri, sounds[sel].name);
        sound_list_close();
        return;
    }
    if (ui_layer == ui_top_layer && IN.released && !IN.dragging && !CheckCollisionPointRec(IN.pos, c) &&
        !CheckCollisionPointRec(IN.press_pos, c))
        sound_list_close();
}
