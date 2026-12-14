#include "ui.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#define NANOSVG_IMPLEMENTATION
#define NANOSVGRAST_IMPLEMENTATION
#include "nanosvg.h"
#include "nanosvgrast.h"

#define ASSET(n) extern const unsigned char n[]; extern const int n##_size;
ASSET(a_inter_regular)
ASSET(a_inter_semibold)
ASSET(a_mono_light)
ASSET(a_worldmask)
ASSET(a_sh_aurora)
ASSET(a_sh_dial)
ASSET(a_sh_ring)
ASSET(a_sh_map)
ASSET(a_icon_clock)
ASSET(a_icon_earth)
ASSET(a_icon_hourglass)
ASSET(a_icon_timer)
ASSET(a_icon_bell)
ASSET(a_icon_plus)
ASSET(a_icon_x)
ASSET(a_icon_play)
ASSET(a_icon_pause)
ASSET(a_icon_rotate_ccw)
ASSET(a_icon_flag)
ASSET(a_icon_trash_2)
ASSET(a_icon_check)
ASSET(a_icon_minus)
ASSET(a_icon_chevron_left)
ASSET(a_icon_chevron_right)
ASSET(a_icon_sun)
ASSET(a_icon_moon)
ASSET(a_icon_alarm_clock)
ASSET(a_icon_settings)
ASSET(a_icon_external_link)

static const unsigned char *const icon_src[IC_COUNT] = {
    a_icon_clock, a_icon_earth, a_icon_hourglass, a_icon_timer, a_icon_bell, a_icon_plus, a_icon_x, a_icon_play,
    a_icon_pause, a_icon_rotate_ccw, a_icon_flag, a_icon_trash_2, a_icon_check, a_icon_minus, a_icon_chevron_left,
    a_icon_chevron_right, a_icon_sun, a_icon_moon, a_icon_alarm_clock, a_icon_settings, a_icon_external_link,
};

#if defined(PLATFORM_ANDROID)
static const char *glsl_header = "#version 100\nprecision highp float;\n#define IN varying\n#define TEX texture2D\n"
                                 "#define OUT gl_FragColor\n";
#else
static const char *glsl_header = "#version 330\n#define IN in\n#define TEX texture\nout vec4 cicadaOut;\n"
                                 "#define OUT cicadaOut\n";
#endif

float S = 1;
float T;
Font font_ui, font_bold, font_mono;
Input IN;
Color accent, accent2;
int ui_layer, ui_top_layer;

static Texture2D icons[IC_COUNT], white, worldmask;
static Shader sh_aurora, sh_dial, sh_ring, sh_map;

static Shader load_shader(const unsigned char *src)
{
    char *full = malloc(strlen(glsl_header) + strlen((const char *)src) + 1);
    strcpy(full, glsl_header);
    strcat(full, (const char *)src);
    Shader s = LoadShaderFromMemory(NULL, full);
    free(full);
    return s;
}

static Texture2D raster_icon(const unsigned char *svg, int px)
{
    char *copy = strdup((const char *)svg);
    NSVGimage *img = nsvgParse(copy, "px", 96);
    unsigned char *rgba = calloc(px * px, 4);
    NSVGrasterizer *ras = nsvgCreateRasterizer();
    nsvgRasterize(ras, img, 0, 0, px / 24.0f, rgba, px, px, px * 4);
    nsvgDeleteRasterizer(ras);
    nsvgDelete(img);
    free(copy);
    for (int i = 0; i < px * px; i++) rgba[i * 4] = rgba[i * 4 + 1] = rgba[i * 4 + 2] = 255;
    Image im = {.data = rgba, .width = px, .height = px, .mipmaps = 1, .format = PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
    Texture2D t = LoadTextureFromImage(im);
    free(rgba);
    GenTextureMipmaps(&t);
    SetTextureFilter(t, TEXTURE_FILTER_TRILINEAR);
    return t;
}

static Font load_font(const unsigned char *data, int size, int px, const int *cps, int ncp)
{
    Font f = LoadFontFromMemory(".ttf", data, size, px, (int *)cps, ncp);
    GenTextureMipmaps(&f.texture);
    SetTextureFilter(f.texture, TEXTURE_FILTER_TRILINEAR);
    return f;
}

void gfx_init(void)
{
    static int cps[256];
    int n = 0;
    for (int c = 32; c < 127; c++) cps[n++] = c;
    for (int c = 160; c < 256; c++) cps[n++] = c;
    const int extra[] = {0x2013, 0x2014, 0x2022, 0x2026, 0x2192, 0x2212, 0x2009, 0x2018, 0x2019};
    for (unsigned i = 0; i < sizeof extra / sizeof extra[0]; i++) cps[n++] = extra[i];
    int ui_px = (int)(30 * S), mono_px = (int)(130 * S);
    font_ui = load_font(a_inter_regular, a_inter_regular_size, ui_px, cps, n);
    font_bold = load_font(a_inter_semibold, a_inter_semibold_size, ui_px, cps, n);
    static const int digits[] = {'0', '1', '2', '3', '4', '5', '6', '7', '8', '9', ':', '.', ' ', '+', '-', 'A', 'P', 'M', 'h', 'm', 's'};
    font_mono = load_font(a_mono_light, a_mono_light_size, mono_px, digits, sizeof digits / sizeof digits[0]);

    int icon_px = S > 1.6f ? 128 : 64;
    for (int i = 0; i < IC_COUNT; i++) icons[i] = raster_icon(icon_src[i], icon_px);

    Image w = GenImageColor(1, 1, WHITE);
    white = LoadTextureFromImage(w);
    UnloadImage(w);
    Image m = {.data = (void *)a_worldmask, .width = 512, .height = 256, .mipmaps = 1,
               .format = PIXELFORMAT_UNCOMPRESSED_GRAYSCALE};
    worldmask = LoadTextureFromImage(m);
    SetTextureFilter(worldmask, TEXTURE_FILTER_BILINEAR);
    SetTextureWrap(worldmask, TEXTURE_WRAP_REPEAT);

    sh_aurora = load_shader(a_sh_aurora);
    sh_dial = load_shader(a_sh_dial);
    sh_ring = load_shader(a_sh_ring);
    sh_map = load_shader(a_sh_map);
}

void input_update(void)
{
    static Vector2 prev;
    IN.pos = GetMousePosition();
    IN.pressed = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
    IN.released = IsMouseButtonReleased(MOUSE_BUTTON_LEFT);
    bool was_down = IN.down;
    IN.down = IsMouseButtonDown(MOUSE_BUTTON_LEFT);
    if (IN.pressed) {
        IN.press_pos = IN.pos;
        IN.dragging = false;
        prev = IN.pos;
    }
    IN.delta = (IN.down && was_down) ? (Vector2){IN.pos.x - prev.x, IN.pos.y - prev.y} : (Vector2){0};
    prev = IN.pos;
    float dx = IN.pos.x - IN.press_pos.x, dy = IN.pos.y - IN.press_pos.y;
    if (IN.down && !IN.dragging && dx * dx + dy * dy > 100 * S * S) IN.dragging = true;
    IN.wheel = GetMouseWheelMove();
}

Color fade(Color c, float a) { return (Color){c.r, c.g, c.b, (unsigned char)(c.a * fminf(fmaxf(a, 0), 1))}; }

Color mixc(Color a, Color b, float t)
{
    return (Color){(unsigned char)(a.r + (b.r - a.r) * t), (unsigned char)(a.g + (b.g - a.g) * t),
                   (unsigned char)(a.b + (b.b - a.b) * t), (unsigned char)(a.a + (b.a - a.a) * t)};
}

Vector2 measure(Font f, const char *s, float size) { return MeasureTextEx(f, s, size, 0); }

void text(Font f, const char *s, float x, float y, float size, Color c)
{
    DrawTextEx(f, s, (Vector2){roundf(x), roundf(y)}, size, 0, c);
}

void text_c(Font f, const char *s, float cx, float cy, float size, Color c)
{
    Vector2 m = measure(f, s, size);
    text(f, s, cx - m.x / 2, cy - m.y / 2, size, c);
}

void text_r(Font f, const char *s, float rx, float y, float size, Color c)
{
    text(f, s, rx - measure(f, s, size).x, y, size, c);
}

void icon(IconId id, float cx, float cy, float size, Color c)
{
    Texture2D t = icons[id];
    DrawTexturePro(t, (Rectangle){0, 0, (float)t.width, (float)t.height},
                   (Rectangle){roundf(cx - size / 2), roundf(cy - size / 2), size, size}, (Vector2){0}, 0, c);
}

/* inside clip(): only the visible part of a control takes touches, not what is scrolled out of sight under the
 * header or the tab bar */
static Rectangle hit_clip;
static bool hit_clipped;

/* the last list scroll_area() moved; unclip() draws its bar over the rows once they are drawn */
static struct {
    Rectangle r;
    float off, content;
} last_scroll;

static bool in(Vector2 p, Rectangle r) { return CheckCollisionPointRec(p, r) && (!hit_clipped || CheckCollisionPointRec(p, hit_clip)); }

bool hovered(Rectangle r) { return ui_layer == ui_top_layer && !plat_touch() && in(IN.pos, r); }

bool pressing(Rectangle r)
{
    return ui_layer == ui_top_layer && IN.down && !IN.dragging && in(IN.press_pos, r) && in(IN.pos, r);
}

bool clicked(Rectangle r)
{
    return ui_layer == ui_top_layer && IN.released && !IN.dragging && in(IN.pos, r) && in(IN.press_pos, r);
}

void panel(Rectangle r, float radius, Color c)
{
    float m = fminf(r.width, r.height);
    if (m <= 0) return;
    DrawRectangleRounded(r, fminf(1.0f, radius * 2 / m), 16, c);
}

bool icon_button(Rectangle r, IconId id, Color fg, Color bg)
{
    bool p = pressing(r);
    Color b = hovered(r) || p ? mixc(bg, WHITE, p ? 0.18f : 0.08f) : bg;
    float inset = p ? r.width * 0.04f : 0;
    panel((Rectangle){r.x + inset, r.y + inset, r.width - 2 * inset, r.height - 2 * inset}, fminf(r.width, r.height) / 2, b);
    icon(id, r.x + r.width / 2, r.y + r.height / 2, fminf(r.width, r.height) * 0.46f, fg);
    return clicked(r);
}

bool toggle(Rectangle r, bool on)
{
    panel(r, r.height / 2, on ? FROST1 : NORD3);
    float k = r.height - 6 * S;
    DrawCircleV((Vector2){on ? r.x + r.width - 3 * S - k / 2 : r.x + 3 * S + k / 2, r.y + r.height / 2}, k / 2,
                on ? NORD0 : NORD4);
    /* a little larger than drawn: it is a thumb's target */
    return clicked((Rectangle){r.x - 10 * S, r.y - 10 * S, r.width + 20 * S, r.height + 20 * S});
}

bool pill_button(Rectangle r, const char *label, IconId id, Color fg, Color bg)
{
    bool p = pressing(r);
    Color b = hovered(r) || p ? mixc(bg, WHITE, p ? 0.18f : 0.08f) : bg;
    panel(r, r.height / 2, b);
    float fs = r.height * 0.40f, is = r.height * 0.46f;
    float tw = measure(font_bold, label, fs).x;
    float total = tw + ((int)id >= 0 ? is + 8 * S : 0);
    float x = r.x + (r.width - total) / 2;
    if ((int)id >= 0) {
        icon(id, x + is / 2, r.y + r.height / 2, is, fg);
        x += is + 8 * S;
    }
    text(font_bold, label, x, r.y + (r.height - fs) / 2, fs, fg);
    return clicked(r);
}

bool chip(Rectangle r, const char *label, bool on, Color on_col)
{
    bool p = pressing(r);
    Color bg = on ? fade(on_col, 0.22f) : fade(NORD1, 0.75f);
    if (hovered(r) || p) bg = mixc(bg, WHITE, p ? 0.15f : 0.06f);
    panel(r, r.height / 2, bg);
    if (on) DrawRectangleRoundedLinesEx(r, 1.0f, 16, 1.2f * S, fade(on_col, 0.8f));
    text_c(font_bold, label, r.x + r.width / 2, r.y + r.height / 2, r.height * 0.42f, on ? on_col : NORD4);
    return clicked(r);
}

/* the round "new" button floating at a page's bottom right, over its list */
Rectangle fab_rect(Rectangle col, Rectangle page)
{
    float d = 60 * S;
    return (Rectangle){col.x + col.width - d - 4 * S, page.y + page.height - d - 8 * S, d, d};
}

/* a touch that starts on the floating button is not also one on what lies under it */
bool over_fab(Rectangle fab)
{
    Vector2 c = {fab.x + fab.width / 2, fab.y + fab.height / 2};
    return (IN.down || IN.released) && CheckCollisionPointCircle(IN.press_pos, c, fab.width / 2);
}

/* Cards that change places (a timer started, an alarm switched on) slide there instead of jumping. pos holds each
 * card's place in its list on the way in and where to draw it on the way out; ids say which card is which, as the
 * order is rebuilt every frame. Returns the card travelling furthest, to draw over the others, or -1. */
#define GLIDE_LISTS 2
#define GLIDE_MAX 32
int glide(int list, const int *ids, Vector2 *pos, int n)
{
    static int prev_id[GLIDE_LISTS][GLIDE_MAX], nprev[GLIDE_LISTS];
    static Vector2 prev_pos[GLIDE_LISTS][GLIDE_MAX];
    static double drawn_at[GLIDE_LISTS];
    if (n > GLIDE_MAX) n = GLIDE_MAX;
    bool snap = T - drawn_at[list] > 0.2; /* first frame back on the page: no sliding in from old places */
    drawn_at[list] = T;
    float ease = 1 - expf(-GetFrameTime() * 12), most = 0.5f * S;
    int mover = -1;
    for (int k = 0; k < n; k++) {
        Vector2 target = pos[k], p = target;
        for (int s = 0; s < nprev[list] && !snap; s++)
            if (prev_id[list][s] == ids[k]) p = prev_pos[list][s];
        p.x += (target.x - p.x) * ease;
        p.y += (target.y - p.y) * ease;
        float d = hypotf(target.x - p.x, target.y - p.y);
        if (d < 0.5f) p = target;
        else if (d > most) most = d, mover = k;
        pos[k] = p;
        prev_id[list][k] = ids[k];
        prev_pos[list][k] = p;
    }
    nprev[list] = n;
    return mover;
}

/* A scrolling list's window: drawing and touches both stop at its edges. Its edges are rounded outward: truncated,
 * it stopped a pixel short and left a seam of background. Ended by unclip(). */
void clip(Rectangle r)
{
    int x = (int)floorf(r.x), y = (int)floorf(r.y);
    BeginScissorMode(x, y, (int)ceilf(r.x + r.width) - x, (int)ceilf(r.y + r.height) - y);
    hit_clip = r;
    hit_clipped = true;
}

void unclip(void)
{
    EndScissorMode();
    hit_clipped = false;
    Rectangle r = last_scroll.r;
    float max = last_scroll.content - r.height;
    if (max <= 0 || memcmp(&r, &hit_clip, sizeof r) != 0) return;
    /* just right of the list, in the page's margin, so it never covers a card */
    float track = r.height - 4 * S, th = fmaxf(24 * S, track * r.height / last_scroll.content);
    Rectangle bar = {r.x + r.width + 4 * S, r.y + 2 * S + (track - th) * last_scroll.off / max, 3 * S, th};
    panel(bar, bar.width / 2, fade(NORD4, 0.35f));
}

/* "Sound" and the chosen sound's title, as one tappable row; an empty name is the phone's alarm sound */
bool sound_row(Rectangle r, const char *name)
{
    bool p = pressing(r);
    Color bg = fade(NORD1, 0.75f);
    if (hovered(r) || p) bg = mixc(bg, WHITE, p ? 0.15f : 0.06f);
    panel(r, 12 * S, bg);
    text(font_ui, "Sound", r.x + 14 * S, r.y + (r.height - 14 * S) / 2, 14 * S, NORD4);
    float ic = 16 * S;
    icon(IC_RIGHT, r.x + r.width - 12 * S - ic / 2, r.y + r.height / 2, ic, MUTED);
    text_r(font_ui, name[0] ? name : "Phone's alarm sound", r.x + r.width - 18 * S - ic, r.y + (r.height - 14 * S) / 2, 14 * S, NORD6);
    return clicked(r);
}

float scroll_area(int id, Rectangle r, float content_h)
{
    static float off[8], vel[8];
    float max = fmaxf(0, content_h - r.height);
    bool mine = ui_layer == ui_top_layer && CheckCollisionPointRec(IN.press_pos, r);
    if (IN.down && IN.dragging && mine) {
        off[id] -= IN.delta.y;
        vel[id] = -IN.delta.y / fmaxf(GetFrameTime(), 0.001f);
    } else {
        off[id] += vel[id] * GetFrameTime();
        vel[id] *= expf(-5.0f * GetFrameTime());
        if (fabsf(vel[id]) < 5) vel[id] = 0;
    }
    if (ui_layer == ui_top_layer && CheckCollisionPointRec(IN.pos, r) && IN.wheel) {
        off[id] -= IN.wheel * 70 * S;
        vel[id] = 0;
    }
    if (off[id] < 0) off[id] = 0, vel[id] = 0;
    if (off[id] > max) off[id] = max, vel[id] = 0;
    last_scroll.r = r;
    last_scroll.off = off[id];
    last_scroll.content = content_h;
    return off[id];
}

static void quad(Texture2D t, Rectangle r)
{
    DrawTexturePro(t, (Rectangle){0, 0, (float)t.width, (float)t.height}, r, (Vector2){0}, 0, WHITE);
}

static void set_f(Shader s, const char *name, float v) { SetShaderValue(s, GetShaderLocation(s, name), &v, SHADER_UNIFORM_FLOAT); }

static void set_v2(Shader s, const char *name, float x, float y)
{
    float v[2] = {x, y};
    SetShaderValue(s, GetShaderLocation(s, name), v, SHADER_UNIFORM_VEC2);
}

static void set_col(Shader s, const char *name, Color c)
{
    float v[3] = {c.r / 255.0f, c.g / 255.0f, c.b / 255.0f};
    SetShaderValue(s, GetShaderLocation(s, name), v, SHADER_UNIFORM_VEC3);
}

/* The aurora is soft and drifts slowly, but a phone spent ~20 ms of GPU per frame shading it at full resolution:
 * it is shaded at half size, 20 times a second, and stretched with bilinear filtering. */
static RenderTexture2D aurora_rt;
static float aurora_at = -1;

void aurora_bake(float w, float h, Color a, Color b)
{
    int rw = (int)ceilf(w * 0.5f), rh = (int)ceilf(h * 0.5f);
    if (rw < 1 || rh < 1) return;
    if (!aurora_rt.id || aurora_rt.texture.width != rw || aurora_rt.texture.height != rh) {
        if (aurora_rt.id) UnloadRenderTexture(aurora_rt);
        aurora_rt = LoadRenderTexture(rw, rh);
        SetTextureFilter(aurora_rt.texture, TEXTURE_FILTER_BILINEAR);
        aurora_at = -1;
    }
    if (aurora_at >= 0 && T >= aurora_at && T - aurora_at < 1.0f / 20) return;
    aurora_at = T;
    BeginTextureMode(aurora_rt);
    BeginShaderMode(sh_aurora);
    set_f(sh_aurora, "uTime", T);
    set_v2(sh_aurora, "uRes", (float)rw, (float)rh);
    set_col(sh_aurora, "uA", a);
    set_col(sh_aurora, "uB", b);
    quad(white, (Rectangle){0, 0, (float)rw, (float)rh});
    EndShaderMode();
    EndTextureMode();
}

void draw_aurora(float w, float h)
{
    if (!aurora_rt.id) return;
    Texture2D t = aurora_rt.texture;
    DrawTexturePro(t, (Rectangle){0, 0, (float)t.width, -(float)t.height}, (Rectangle){0, 0, w, h}, (Vector2){0}, 0, WHITE);
}

void draw_dial(Rectangle r, float hh, float mm, float ss, Color c)
{
    BeginShaderMode(sh_dial);
    set_f(sh_dial, "uSize", r.width);
    set_f(sh_dial, "uH", hh);
    set_f(sh_dial, "uM", mm);
    set_f(sh_dial, "uS", ss);
    set_f(sh_dial, "uTime", T);
    set_col(sh_dial, "uAccent", c);
    quad(white, r);
    EndShaderMode();
}

void draw_ring(Rectangle r, float prog, Color a, Color b, bool ticks, float tickprog, float pulse)
{
    BeginShaderMode(sh_ring);
    set_f(sh_ring, "uSize", r.width);
    set_f(sh_ring, "uProg", prog);
    set_f(sh_ring, "uTime", T);
    set_f(sh_ring, "uTicks", ticks ? 1 : 0);
    set_f(sh_ring, "uTickProg", tickprog);
    set_f(sh_ring, "uPulse", pulse);
    set_col(sh_ring, "uA", a);
    set_col(sh_ring, "uB", b);
    quad(white, r);
    EndShaderMode();
}

void draw_map(Rectangle r, float sun_lon, float sun_lat, Color c)
{
    BeginShaderMode(sh_map);
    set_v2(sh_map, "uSize", r.width, r.height);
    set_v2(sh_map, "uSun", sun_lon, sun_lat);
    set_f(sh_map, "uTime", T);
    set_f(sh_map, "uDots", fmaxf(60, fminf(150, r.width / (6.5f * S))));
    set_col(sh_map, "uAccent", c);
    quad(worldmask, r);
    EndShaderMode();
}
