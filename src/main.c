#include "ui.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int modal;

static const char *tab_name[TAB_COUNT] = {"Alarms", "World", "Timer", "Stopwatch", "Reminders"};
static const IconId tab_icon[TAB_COUNT] = {IC_ALARM, IC_GLOBE, IC_HOURGLASS, IC_TIMER, IC_BELL};

static Color tab_a(int t)
{
    const Color c[TAB_COUNT] = {FROST1, GREEN, ORANGE, PURPLE, YELLOW};
    return c[t];
}

static Color tab_b(int t)
{
    const Color c[TAB_COUNT] = {PURPLE, FROST1, RED, FROST3, GREEN};
    return c[t];
}

bool text_edit(char *buf, int n)
{
    if (plat_touch() || ui_layer != ui_top_layer) return false;
    int c;
    while ((c = GetCharPressed())) {
        int len;
        const char *u = CodepointToUTF8(c, &len);
        size_t l = strlen(buf);
        if ((int)l + len < n) {
            memcpy(buf + l, u, len);
            buf[l + len] = 0;
        }
    }
    if (IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE)) {
        size_t l = strlen(buf);
        if (l) {
            l--;
            while (l > 0 && (buf[l] & 0xC0) == 0x80) l--;
            buf[l] = 0;
        }
    }
    return IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER);
}

void modal_text(const char *s)
{
    if (modal == MODAL_CITY) world_text(s);
    else if (modal == MODAL_REMIND) remind_text(s);
    else if (modal == MODAL_ALARM) alarm_text(s);
}

void modal_sound(const char *uri, const char *name)
{
    if (modal == MODAL_ALARM) alarm_sound(uri, name);
    else if (modal == MODAL_TIMER) timer_sound_set(uri, name);
}

Rectangle modal_card(Rectangle screen, float w, float h)
{
    DrawRectangleRec(screen, fade(BLACK, 0.5f));
    w = fminf(w, screen.width - 24 * S);
    h = fminf(h, screen.height - 24 * S);
    Rectangle c = {screen.x + (screen.width - w) / 2, screen.y + (screen.height - h) / 2, w, h};
    panel((Rectangle){c.x, c.y + 6 * S, c.width, c.height}, 24 * S, fade(BLACK, 0.3f));
    panel(c, 24 * S, (Color){52, 58, 72, 250});
    DrawRectangleRoundedLinesEx(c, fminf(1, 48 * S / fminf(c.width, c.height)), 16, 1 * S, fade(NORD3, 0.8f));
    if (ui_layer == ui_top_layer && IN.released && !IN.dragging && !CheckCollisionPointRec(IN.pos, c) &&
        !CheckCollisionPointRec(IN.press_pos, c))
        modal = MODAL_NONE;
    return c;
}

static void nav(Rectangle bar, bool vertical, int *tab)
{
    if (vertical) {
        panel((Rectangle){bar.x - 30 * S, bar.y, bar.width + 30 * S, bar.height}, 0, fade(NORD0, 0.55f));
        DrawRectangle((int)(bar.x + bar.width), (int)bar.y, (int)fmaxf(1, S), (int)bar.height, fade(NORD3, 0.5f));
        text_c(font_bold, "cicada", bar.x + bar.width / 2, bar.y + 34 * S, 16 * S, fade(NORD6, 0.9f));
    } else {
        /* on down under the system's gesture bar, so the two read as one strip */
        DrawRectangleRec((Rectangle){0, bar.y, (float)GetScreenWidth(), GetScreenHeight() - bar.y}, fade(NORD0, 0.82f));
    }
    float step = vertical ? fminf(84 * S, (bar.height - 80 * S) / TAB_COUNT) : bar.width / TAB_COUNT;
    for (int i = 0; i < TAB_COUNT; i++) {
        Rectangle it = vertical ? (Rectangle){bar.x, bar.y + 70 * S + i * step, bar.width, step}
                                : (Rectangle){bar.x + i * step, bar.y, step, bar.height};
        bool on = *tab == i;
        Color c = on ? tab_a(i) : fade(NORD4, 0.7f);
        float cx = it.x + it.width / 2, cy = it.y + it.height * 0.40f;
        if (on) panel((Rectangle){cx - 30 * S, cy - 16 * S, 60 * S, 32 * S}, 16 * S, fade(tab_a(i), 0.2f));
        else if (hovered(it)) panel((Rectangle){cx - 30 * S, cy - 16 * S, 60 * S, 32 * S}, 16 * S, fade(NORD3, 0.35f));
        icon(tab_icon[i], cx, cy, 22 * S, c);
        bool busy = (i == TAB_STOPWATCH && M.sw.running);
        for (int k = 0; i == TAB_TIMER && k < M.ntimer; k++) busy |= M.timer[k].state == T_RUN;
        if (busy) DrawCircleV((Vector2){cx + 16 * S, cy - 12 * S}, 3.5f * S, tab_a(i));
        text_c(on ? font_bold : font_ui, tab_name[i], cx, cy + 29 * S, 11.5f * S, c);
        if (clicked(it)) {
            *tab = i;
            modal = MODAL_NONE;
        }
    }
}

static void header(Rectangle r, int tab)
{
    text(font_bold, tab_name[tab], r.x, r.y, 28 * S, NORD6);
    char sub[96] = "";
    int64_t now = now_ms();
    struct tm tm = local_tm(now);
    int n = 0;
    switch (tab) {
    case TAB_ALARM: {
        int64_t next = 0;
        for (int i = 0; i < M.nalarm; i++) {
            int64_t d = alarm_next(&M.alarm[i], now);
            if (d && (!next || d < next)) next = d;
        }
        int mins = (int)((next - now + 59999) / 60000);
        if (!next) snprintf(sub, sizeof sub, "No alarms on");
        else if (mins >= 24 * 60) snprintf(sub, sizeof sub, "Next in %d d %d h", mins / 1440, mins % 1440 / 60);
        else if (mins >= 60) snprintf(sub, sizeof sub, "Next in %d h %d min", mins / 60, mins % 60);
        else snprintf(sub, sizeof sub, "Next in %d min", mins);
        break;
    }
    case TAB_WORLD: snprintf(sub, sizeof sub, M.ncity == 1 ? "1 city" : "%d cities", M.ncity); break;
    case TAB_TIMER:
        for (int i = 0; i < M.ntimer; i++) n += M.timer[i].state == T_RUN;
        snprintf(sub, sizeof sub, "%d running  ·  %d total", n, M.ntimer);
        break;
    case TAB_STOPWATCH: snprintf(sub, sizeof sub, M.sw.nlaps == 1 ? "1 lap" : "%d laps", M.sw.nlaps); break;
    case TAB_REMIND:
        for (int i = 0; i < M.nrem; i++) n += !M.rem[i].done;
        snprintf(sub, sizeof sub, n == 1 ? "1 upcoming" : "%d upcoming", n);
        break;
    }
    text(font_ui, sub, r.x + 1 * S, r.y + 36 * S, 13 * S, MUTED);
    char hm[16];
    fmt_clock(hm, sizeof hm, tm.tm_hour, tm.tm_min);
    text_r(font_mono, hm, r.x + r.width, r.y + 4 * S, 26 * S, fade(NORD4, 0.85f));
    float tw = measure(font_mono, hm, 26 * S).x;
    Rectangle g = {r.x + r.width - tw - 52 * S, r.y, 40 * S, 40 * S};
    if (icon_button(g, IC_GEAR, fade(NORD4, 0.85f), fade(NORD3, hovered(g) ? 0.5f : 0))) modal = MODAL_SETTINGS;
    if (update_newer()) DrawCircleV((Vector2){g.x + g.width - 8 * S, g.y + 8 * S}, 4 * S, YELLOW);
}

/* a ringing alarm or timer takes the whole screen: it is what the phone woke up to show */
static void ringing(Rectangle screen, const Alert *al)
{
    Alarm *a = NULL;
    Timer *t = NULL;
    for (int i = 0; i < M.nalarm; i++)
        if (al->kind == ALERT_ALARM && M.alarm[i].id == al->id) a = &M.alarm[i];
    for (int i = 0; i < M.ntimer; i++)
        if (al->kind == ALERT_TIMER && M.timer[i].id == al->id) t = &M.timer[i];
    if (!a && !t) return;
    float W = (float)GetScreenWidth(), H = (float)GetScreenHeight();
    DrawRectangleGradientV(0, 0, (int)W, (int)H, a ? (Color){72, 98, 138, 255} : (Color){120, 76, 64, 255}, NORD0);
    int64_t now = now_ms();
    struct tm tm = local_tm(now);
    char buf[112];
    float cx = screen.x + screen.width / 2, w = fminf(screen.width - 48 * S, 340 * S);
    if (a) strftime(buf, sizeof buf, "%A, %-d %B", &tm);
    else snprintf(buf, sizeof buf, "%s timer", al->body);
    text_c(font_ui, buf, cx, screen.y + screen.height * 0.10f, 16 * S, NORD4);
    float rs = fminf(w, screen.height * 0.34f);
    Rectangle ring = {cx - rs / 2, screen.y + screen.height * 0.16f, rs, rs};
    if (a) {
        draw_ring(ring, 1, FROST1, FROST3, false, 0, 1);
        fmt_clock(buf, sizeof buf, tm.tm_hour, tm.tm_min);
    } else {
        draw_ring(ring, 1, RED, ORANGE, false, 0, 1);
        buf[0] = '-';
        fmt_dur(buf + 1, sizeof buf - 1, now > t->end_ms ? now - t->end_ms : 0, false);
    }
    text_c(font_mono, buf, cx, ring.y + rs / 2, rs * 0.24f, NORD6);
    text_c(font_bold, al->title, cx, ring.y + rs + 40 * S, 24 * S, NORD6);
    Rectangle stop = {cx - w / 2, screen.y + screen.height - 44 * S - 96 * S, w, 96 * S};
    Rectangle more = {stop.x, stop.y - 14 * S - 76 * S, w, 76 * S};
    if (a && a->snooze_min) {
        snprintf(buf, sizeof buf, "Snooze %d min", a->snooze_min);
        if (pill_button(more, buf, (IconId)-1, NORD6, NORD3)) alarm_snooze(a, now);
    }
    if (t && pill_button(more, "+1 min", (IconId)-1, NORD6, NORD3)) timer_snooze(t, now);
    if (pill_button(stop, "Stop", (IconId)-1, NORD0, a ? FROST1 : ORANGE)) {
        if (a) alarm_stop(a);
        else model_dismiss(al->id);
    }
}

static void alerts(Rectangle screen)
{
    Alert a[4];
    int n = model_alerts(a, 4);
    if (!n) return;
    ui_layer = 3;
    Alert *al = &a[0];
    if (al->kind == ALERT_ALARM || al->kind == ALERT_TIMER) {
        ringing(screen, al);
        return;
    }
    DrawRectangleRec(screen, fade(BLACK, 0.55f));
    float w = fminf(screen.width - 32 * S, 380 * S), h = 400 * S;
    Rectangle c = {screen.x + (screen.width - w) / 2, screen.y + (screen.height - h) / 2, w, h};
    panel(c, 28 * S, (Color){52, 58, 72, 252});
    float rs = 190 * S;
    Rectangle ring = {c.x + (w - rs) / 2, c.y + 20 * S, rs, rs};
    draw_ring(ring, 1, YELLOW, GREEN, false, 0, 1);
    float wob = sinf(T * 14) * 12 * fmaxf(0, sinf(T * 2.5f));
    icon(IC_BELL, ring.x + rs / 2 + wob * S * 0.3f, ring.y + rs / 2, 56 * S, YELLOW);
    text_c(font_bold, al->title, c.x + w / 2, ring.y + rs + 24 * S, 22 * S, NORD6);
    text_c(font_ui, al->body, c.x + w / 2, ring.y + rs + 54 * S, 16 * S, NORD4);
    float by = c.y + h - 70 * S;
    if (pill_button((Rectangle){c.x + 20 * S, by, w - 40 * S, 48 * S}, "Got it", IC_CHECK, NORD0, YELLOW))
        model_dismiss(al->id);
    if (n > 1) {
        char more[32];
        snprintf(more, sizeof more, "+%d more", n - 1);
        text_c(font_ui, more, c.x + w / 2, c.y + h + 18 * S, 13 * S, NORD4);
    }
}

static float scale_for(float w, float h)
{
    if (plat_touch()) return fminf(w, h) / 400.0f;
    return fmaxf(0.75f, fminf(w / 1100.0f, h / 720.0f));
}

int main(void)
{
    const char *shot = getenv("CICADA_SHOT"), *env;
    int tab = (env = getenv("CICADA_TAB")) ? atoi(env) % TAB_COUNT : TAB_ALARM;
#if defined(PLATFORM_ANDROID)
    int w = 0, h = 0;
    /* not every EGL offers a multisampled window config (the emulator's does not) */
    SetConfigFlags(FLAG_VSYNC_HINT);
#else
    int w = 1180, h = 760;
    SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_VSYNC_HINT | FLAG_WINDOW_RESIZABLE);
#endif
    if ((env = getenv("CICADA_SIZE"))) sscanf(env, "%dx%d", &w, &h);

    InitWindow(w, h, "cicada");
    SetExitKey(KEY_NULL);
    SetTargetFPS(60);
    plat_init();
    model_load();
    char demo_path[512];
    snprintf(demo_path, sizeof demo_path, "%s/demo", plat_data_dir());
    if (((env = getenv("CICADA_DEMO")) && *env == '1') || FileExists(demo_path)) model_demo();
    if ((env = getenv("CICADA_MODAL"))) {
        if (!strcmp(env, "city")) modal = MODAL_CITY;
        if (!strcmp(env, "remind")) remind_open();
        if (!strcmp(env, "timer")) modal = MODAL_TIMER;
        if (!strcmp(env, "alarm")) alarm_open(NULL);
        if (!strcmp(env, "settings")) modal = MODAL_SETTINGS;
    }
    if ((env = getenv("CICADA_ALERT")) && !strcmp(env, "alarm") && M.nalarm) M.alarm[0].ringing = true;
    else if (env) M.timer[0].state = T_RING;
    /* an update or a force-stop drops scheduled alarms, and the widget may predate this version */
    if (!M.demo) {
        model_commands();
        plat_sync();
    }
    double polled = 0;
    bool ready = false;

    S = scale_for((float)GetScreenWidth(), (float)GetScreenHeight());
    gfx_init();
    sound_init();
    Color ca = tab_a(tab), cb = tab_b(tab);
    double last_input = 0;
    int frame = 0;
    char typed[128];
    /* screenshots render offscreen at the requested size: a tiling window manager decides the window's own */
    RenderTexture2D target = shot ? LoadRenderTexture(w, h) : (RenderTexture2D){0};

    while (!WindowShouldClose()) {
        T = (float)GetTime();
        float sw = shot ? (float)w : (float)GetScreenWidth(), sh = shot ? (float)h : (float)GetScreenHeight();
        S = scale_for(sw, sh);
        input_update();
        if (IN.down || IN.wheel) last_input = T;
        /* from the queue, not IsKeyPressed: gesture navigation sends back's down and up together, so the key is
         * never seen held */
        bool back = false;
        for (int k; (k = GetKeyPressed());) {
            last_input = T;
            back |= k == KEY_BACK || k == KEY_ESCAPE;
        }
        if (plat_take_text(typed, sizeof typed)) modal_text(typed);
        if (back) {
            if (sound_list_open()) sound_list_close();
            else if (modal) modal = MODAL_NONE;
            else plat_background();
        }
        if (!modal && !plat_touch() && IsKeyPressed(KEY_TAB)) tab = (tab + 1) % TAB_COUNT;
        /* the loop sleeps while cicada is in the background, so the first frame back is already past due */
        if (T - polled > 0.25) {
            polled = T;
            bool new_rem;
            int want = plat_take_launch(&new_rem);
            if (want >= 0 && want < TAB_COUNT) {
                tab = want;
                modal = MODAL_NONE;
                if (new_rem) remind_open();
            }
            if (!M.demo) model_commands();
        }
        model_tick();
        if (!shot) update_tick();

        float k = 1 - expf(-GetFrameTime() * 5);
        ca = mixc(ca, tab_a(tab), k);
        cb = mixc(cb, tab_b(tab), k);
        accent = tab_a(tab);
        accent2 = tab_b(tab);
        Alert tmp[1];
        ui_top_layer = model_alerts(tmp, 1) ? 3 : sound_list_open() ? 2 : modal ? 1 : 0;
        ui_layer = 0;

        aurora_bake(sw, sh, ca, cb);
        BeginDrawing();
        if (shot) BeginTextureMode(target);
        ClearBackground(NORD0);
        draw_aurora(sw, sh);
        Rectangle safe = plat_safe_area(sw, sh);
        bool wide = safe.width > safe.height * 1.05f;
        Rectangle content, bar, hit;
        if (wide) {
            float rail = 96 * S;
            bar = (Rectangle){safe.x, safe.y, rail, safe.height};
            hit = (Rectangle){0, 0, safe.x + rail, (float)sh};
            Rectangle hr = {safe.x + rail + 28 * S, safe.y + 22 * S, safe.width - rail - 56 * S, 60 * S};
            header(hr, tab);
            content = (Rectangle){safe.x + rail + 12 * S, hr.y + 70 * S, safe.width - rail - 24 * S, 0};
            content.height = safe.y + safe.height - content.y - 12 * S;
        } else {
            float nh = 70 * S;
            bar = (Rectangle){safe.x, safe.y + safe.height - nh, safe.width, nh};
            hit = (Rectangle){0, bar.y, (float)sw, sh - bar.y};
            Rectangle hr = {safe.x + 20 * S, safe.y + 16 * S, safe.width - 40 * S, 60 * S};
            header(hr, tab);
            content = (Rectangle){safe.x, hr.y + 66 * S, safe.width, 0};
            /* every tab's page ends at the tab bar; its lists scroll right up to it */
            content.height = bar.y - content.y;
        }
        /* The tab bar is a layer of its own over the page: drawn after it, and a touch that starts on it never
         * reaches the page. One that starts on the page and ends on the bar is kept by the page's clip(), and still
         * scrolls the page as it passes over. */
        int page_layer = ui_layer;
        if ((IN.down || IN.released) && CheckCollisionPointRec(IN.press_pos, hit)) ui_layer = -1;
        switch (tab) {
        case TAB_ALARM: view_alarm(content); break;
        case TAB_WORLD: view_world(content); break;
        case TAB_TIMER: view_timer(content); break;
        case TAB_STOPWATCH: view_stopwatch(content); break;
        case TAB_REMIND: view_remind(content); break;
        }
        ui_layer = page_layer;
        nav(bar, wide, &tab);
        ui_layer = 1;
        /* sheets and cards sit above the on-screen keyboard; the page behind stays where it is */
        Rectangle above = safe;
        float kb = plat_keyboard();
        if (kb > 0) above.height = fminf(safe.height, sh - kb - safe.y);
        if (modal == MODAL_CITY) world_picker(above);
        else if (modal == MODAL_REMIND) remind_editor(above);
        else if (modal == MODAL_TIMER) timer_sheet(above);
        else if (modal == MODAL_ALARM) alarm_sheet(above);
        else if (modal == MODAL_SETTINGS) settings_sheet(above);
        static int was_modal;
        if (modal != was_modal) {
            if (was_modal) plat_end_text();
            sound_list_close();
            was_modal = modal;
        }
        ui_layer = 2;
        if (sound_list_open()) sound_list(above);
        alerts(safe);

        if (shot) {
            EndTextureMode();
            if (++frame == 45) {
                Image img = LoadImageFromTexture(target.texture);
                ImageFlipVertical(&img);
                ExportImage(img, shot);
                UnloadImage(img);
                EndDrawing();
                break;
            }
        }
        EndDrawing();
        if (!ready) {
            plat_ready();
            ready = true;
        }
        model_save();
#if !defined(PLATFORM_ANDROID)
        /* Android rings through its alarm service (Ringer.java), cicada open or not */
        sound_update(model_ringing() && !shot);
#endif
        SetTargetFPS(T - last_input < 4 || M.sw.running ? 60 : 30);
    }
    CloseWindow();
    return 0;
}
