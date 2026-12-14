#include "ui.h"
#include <math.h>
#include <stdio.h>
#include <time.h>

static void section(const char *name, float x, float y) { text(font_bold, name, x, y, 11.5f * S, MUTED); }

/* a label (and a line under it) with a switch at the right; returns the switch's new state */
static bool switch_row(const char *label, const char *sub, float x, float y, float w, bool on)
{
    text(font_ui, label, x, y, 16 * S, NORD6);
    if (sub) text(font_ui, sub, x, y + 22 * S, 12 * S, MUTED);
    return toggle((Rectangle){x + w - 48 * S, y - 4 * S, 48 * S, 28 * S}, on) ? !on : on;
}

static void updates(float x, float y, float w)
{
    char buf[128], line[160];
    int st = plat_update_state(buf, sizeof buf);
    Color col = NORD4;
    const char *action = "Check for updates";
    bool busy = st == UP_CHECKING || st == UP_DOWNLOADING;
    if (st == UP_CHECKING) snprintf(line, sizeof line, "Checking...");
    else if (st == UP_DOWNLOADING) snprintf(line, sizeof line, "Downloading the update...");
    else if (st == UP_READY) snprintf(line, sizeof line, "Updated: restart cicada to use it"), action = "Restart";
    else if (st == UP_FAILED) snprintf(line, sizeof line, "%s", buf), col = ORANGE;
    else if (update_newer()) snprintf(line, sizeof line, "cicada %s is out", buf + (buf[0] == 'v')), col = YELLOW,
                             action = "Update";
    else if (st == UP_CHECKED) snprintf(line, sizeof line, "cicada %s is the latest", CICADA_VERSION);
    else if (M.checked_ms) {
        struct tm tm = local_tm(M.checked_ms);
        char hm[16];
        fmt_clock(hm, sizeof hm, tm.tm_hour, tm.tm_min);
        strftime(buf, sizeof buf, "%d %b", &tm);
        snprintf(line, sizeof line, "Last checked %s, %s", buf, hm);
    } else snprintf(line, sizeof line, "Not checked yet");
    text(font_ui, line, x, y, 13 * S, col);
    Rectangle b = {x, y + 26 * S, fminf(220 * S, w), 40 * S};
    bool primary = st == UP_READY || (st == UP_CHECKED && update_newer());
    if (busy) {
        panel(b, b.height / 2, fade(NORD3, 0.35f));
        text_c(font_bold, st == UP_CHECKING ? "Checking..." : "Downloading...", b.x + b.width / 2, b.y + b.height / 2,
               16 * S, MUTED);
    } else if (pill_button(b, action, (IconId)-1, primary ? NORD0 : NORD6, primary ? YELLOW : fade(NORD3, 0.7f))) {
        if (primary) plat_update_install();
        else plat_update_check();
    }
}

void settings_sheet(Rectangle screen)
{
    DrawRectangleRec((Rectangle){0, 0, (float)GetScreenWidth(), (float)GetScreenHeight()}, fade(BLACK, 0.5f));
    float w = fminf(screen.width, 520 * S), h = fminf(screen.height * 0.92f, 500 * S);
    Rectangle c = {screen.x + (screen.width - w) / 2, screen.y + screen.height - h, w, h};
    /* rounded only at the top: the panel runs on under the screen's bottom edge */
    panel((Rectangle){c.x, c.y, c.width, GetScreenHeight() - c.y + 40 * S}, 28 * S, (Color){46, 52, 64, 252});
    panel((Rectangle){c.x + c.width / 2 - 20 * S, c.y + 10 * S, 40 * S, 4 * S}, 2 * S, NORD3);
    text(font_bold, "Settings", c.x + 24 * S, c.y + 30 * S, 19 * S, NORD6);
    if (icon_button((Rectangle){c.x + c.width - 54 * S, c.y + 22 * S, 36 * S, 36 * S}, IC_X, NORD4, fade(NORD3, 0.5f))) {
        modal = MODAL_NONE;
        return;
    }
    float x = c.x + 24 * S, cw = c.width - 48 * S, y = c.y + 88 * S;
    bool h24 = switch_row("24-hour clock", NULL, x, y, cw, M.h24);
    if (h24 != M.h24) M.h24 = h24, M.dirty = true;

    y += 52 * S;
    section("UPDATES", x, y);
    y += 26 * S;
    bool up = switch_row("Check automatically", "Once a day, from GitHub", x, y, cw, M.updates);
    if (up != M.updates) M.updates = up, M.dirty = true;
    updates(x, y + 56 * S, cw);

    y += 150 * S;
    section("ABOUT", x, y);
    y += 26 * S;
    text(font_bold, "cicada " CICADA_VERSION, x, y, 16 * S, NORD6);
    text(font_ui, "Clocks, timers, a stopwatch and reminders.", x, y + 24 * S, 13 * S, MUTED);
    if (pill_button((Rectangle){x, y + 54 * S, fminf(220 * S, cw), 40 * S}, "Source on GitHub", IC_LINK, NORD6,
                    fade(NORD3, 0.7f)))
        OpenURL("https://github.com/vamsikalagaturu/cicada");
    text(font_ui, "MIT licence. Made with raylib, Inter and Lucide.", x, y + 108 * S, 12 * S, MUTED);

    if (ui_layer == ui_top_layer && IN.released && !IN.dragging && !CheckCollisionPointRec(IN.pos, c) &&
        !CheckCollisionPointRec(IN.press_pos, c))
        modal = MODAL_NONE;
}
