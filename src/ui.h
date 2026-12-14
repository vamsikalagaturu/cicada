#pragma once
#include "app.h"

/* Nord replaces raylib's palette of the same names */
#undef RED
#undef ORANGE
#undef YELLOW
#undef GREEN
#undef PURPLE

#define NORD0 (Color){46, 52, 64, 255}
#define NORD1 (Color){59, 66, 82, 255}
#define NORD2 (Color){67, 76, 94, 255}
#define NORD3 (Color){76, 86, 106, 255}
#define NORD4 (Color){216, 222, 233, 255}
#define NORD5 (Color){229, 233, 240, 255}
#define NORD6 (Color){236, 239, 244, 255}
#define FROST0 (Color){143, 188, 187, 255}
#define FROST1 (Color){136, 192, 208, 255}
#define FROST2 (Color){129, 161, 193, 255}
#define FROST3 (Color){94, 129, 172, 255}
#define RED (Color){191, 97, 106, 255}
#define ORANGE (Color){208, 135, 112, 255}
#define YELLOW (Color){235, 203, 139, 255}
#define GREEN (Color){163, 190, 140, 255}
#define PURPLE (Color){180, 142, 173, 255}
#define MUTED (Color){140, 151, 172, 255}

typedef enum {
    IC_CLOCK, IC_GLOBE, IC_HOURGLASS, IC_TIMER, IC_BELL, IC_PLUS, IC_X, IC_PLAY, IC_PAUSE, IC_RESET, IC_FLAG, IC_TRASH,
    IC_CHECK, IC_MINUS, IC_LEFT, IC_RIGHT, IC_SUN, IC_MOON, IC_ALARM, IC_GEAR, IC_LINK, IC_COUNT
} IconId;

typedef struct {
    Vector2 pos, press_pos;
    bool down, pressed, released, dragging;
    float wheel;
    Vector2 delta;
} Input;

extern float S;
extern Font font_ui, font_bold, font_mono;
extern Input IN;
extern Color accent, accent2;
extern float T;
extern int ui_layer, ui_top_layer;

void gfx_init(void);
void input_update(void);

Vector2 measure(Font f, const char *s, float size);
void text(Font f, const char *s, float x, float y, float size, Color c);
void text_c(Font f, const char *s, float cx, float cy, float size, Color c);
void text_r(Font f, const char *s, float rx, float y, float size, Color c);
void icon(IconId id, float cx, float cy, float size, Color c);
Color fade(Color c, float a);
Color mixc(Color a, Color b, float t);

bool hovered(Rectangle r);
bool clicked(Rectangle r);
bool pressing(Rectangle r);
void panel(Rectangle r, float radius, Color c);
bool icon_button(Rectangle r, IconId id, Color fg, Color bg);
bool pill_button(Rectangle r, const char *label, IconId id, Color fg, Color bg);
bool toggle(Rectangle r, bool on);
bool chip(Rectangle r, const char *label, bool on, Color on_col);
bool sound_row(Rectangle r, const char *name);
Rectangle fab_rect(Rectangle col, Rectangle page);
bool over_fab(Rectangle fab);
enum { GLIDE_ALARMS, GLIDE_TIMERS };
int glide(int list, const int *ids, Vector2 *pos, int n);
void clip(Rectangle r);
void unclip(void);
float scroll_area(int id, Rectangle r, float content_h);

void aurora_bake(float w, float h, Color a, Color b); /* before BeginDrawing: it renders to its own texture */
void draw_aurora(float w, float h);
void draw_dial(Rectangle r, float hh, float mm, float ss, Color c);
void draw_ring(Rectangle r, float prog, Color a, Color b, bool ticks, float tickprog, float pulse);
void draw_map(Rectangle r, float sun_lon, float sun_lat, Color c);

void view_clock(Rectangle r);
void view_world(Rectangle r);
void view_timer(Rectangle r);
void view_stopwatch(Rectangle r);
void view_remind(Rectangle r);
enum { MODAL_NONE, MODAL_CITY, MODAL_REMIND, MODAL_TIMER, MODAL_ALARM, MODAL_SETTINGS };
void settings_sheet(Rectangle screen);
void view_alarm(Rectangle r);
void alarm_sheet(Rectangle screen);
void alarm_text(const char *s);
void alarm_open(const Alarm *a);
void timer_sheet(Rectangle screen);
extern int modal;
void world_picker(Rectangle screen);
void remind_editor(Rectangle screen);
void remind_open(void);
void world_text(const char *s);
void remind_text(const char *s);
void modal_text(const char *s);
void alarm_sound(const char *uri, const char *name);
void modal_sound(const char *uri, const char *name);
/* view_sound.c: the list of sounds over a sheet; Use hands the choice to modal_sound */
void sound_list_show(const char *title, const char *hint, const char *current, Color col);
bool sound_list_open(void);
void sound_list_close(void);
void sound_list(Rectangle screen);
bool text_edit(char *buf, int n);
Rectangle modal_card(Rectangle screen, float w, float h);
