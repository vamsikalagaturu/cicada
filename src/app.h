#pragma once
#include "raylib.h"
#include <stdbool.h>
#include <stdint.h>
#include <time.h>

#define MAX_CITIES 12
#define MAX_TIMERS 12
#define MAX_LAPS 99
#define MAX_REM 64
#define MAX_ALARMS 16
#define SOUND_URI 200
#define SOUND_NAME 40
/* cicada's own sounds (platform/android/res/raw), and the phone's alarm sound as a URI that follows its setting.
 * An empty sound, from before there was a choice, is the phone's too. */
#define SOUND_DAWN "android.resource://io.github.vamsikalagaturu.cicada/raw/cicada_dawn"
#define SOUND_KALIMBA "android.resource://io.github.vamsikalagaturu.cicada/raw/cicada_kalimba"
#define SOUND_PHONE "content://settings/system/alarm_alert"

enum { TAB_ALARM, TAB_WORLD, TAB_TIMER, TAB_STOPWATCH, TAB_REMIND, TAB_COUNT };
enum { T_IDLE, T_RUN, T_PAUSE, T_RING };
enum { ALERT_TIMER, ALERT_REMINDER, ALERT_ALARM };

/* days: bit 0 Monday .. bit 6 Sunday; none rings once and then turns itself off */
typedef struct {
    int id, hour, min, days, snooze_min;
    bool on, ringing;
    int64_t snooze_ms; /* a snoozed ring due then, 0 if none */
    int64_t last_ms;   /* the ring time already handled: the next one is looked for after it */
    char label[32];
    char sound[SOUND_URI], sound_name[SOUND_NAME]; /* a ringtone's URI and title; empty is the phone's alarm sound */
} Alarm;

typedef struct {
    const char *name, *region, *tz;
    float lat, lon;
    const char *code; /* where a widget has no room for the name */
} City;
extern const City cities[];
extern const int ncities_all;

typedef struct {
    int id, state;
    char label[32];
    int64_t dur_ms, end_ms, remain_ms;
} Timer;

typedef struct {
    bool running;
    int64_t start_ms, acc_ms;
    int nlaps;
    int64_t laps[MAX_LAPS];
} Stopwatch;

typedef struct {
    int id;
    bool done;
    int64_t when_ms;
    char text[96];
} Reminder;

typedef struct {
    int city[MAX_CITIES], ncity;
    Timer timer[MAX_TIMERS];
    int ntimer;
    Stopwatch sw;
    Reminder rem[MAX_REM];
    int nrem;
    Alarm alarm[MAX_ALARMS];
    int nalarm;
    char timer_sound[SOUND_URI], timer_sound_name[SOUND_NAME]; /* one for every timer; empty as for an alarm */
    int next_id;
    bool h24, dirty, demo;
    bool updates;       /* look for a new release once a day */
    int64_t checked_ms; /* when it last looked */
} State;
extern State M;

typedef struct {
    int id, kind;
    char title[48], body[96];
} Alert;

/* model.c */
int64_t now_ms(void);
struct tm local_tm(int64_t ms);
int tz_offset_s(const char *tz, int64_t ms);
struct tm zone_tm(const char *tz, int64_t ms);
void model_load(void);
void model_demo(void);
void model_save(void);
void model_tick(void);
int model_alerts(Alert *out, int max);
void model_dismiss(int id);
bool model_ringing(void);
int64_t timer_left(const Timer *t);
Timer *timer_add(int64_t dur_ms, const char *label);
void timer_toggle(Timer *t);
void timer_reset(Timer *t);
void timer_extend(Timer *t, int64_t ms);
void timer_snooze(Timer *t, int64_t at);
void timer_remove(int idx);
int64_t sw_elapsed(void);
void sw_toggle(void);
void sw_lap(void);
void sw_reset(void);
void rem_add(int64_t when_ms, const char *text);
void rem_remove(int idx);
void rem_clear_done(void);
int64_t alarm_next(const Alarm *a, int64_t after);
int64_t alarm_due(const Alarm *a);
Alarm *alarm_save(const Alarm *edit);
const Alarm *alarm_clash(const Alarm *edit);
void alarm_switch(Alarm *a, bool on);
void alarm_stop(Alarm *a);
void alarm_snooze(Alarm *a, int64_t at);
void alarm_remove(int idx);
void timer_sound_set(const char *uri, const char *name);
void city_add(int ci);
void city_remove(int idx);
void fmt_clock(char *out, int n, int hour, int min);
void fmt_dur(char *out, int n, int64_t ms, bool cs);
void export_alarms(const char *path);
void export_widget(const char *path);
void model_commands(void);

/* platform_*.c */
const char *plat_data_dir(void);
void plat_init(void);
void plat_sync(void);
void plat_notify(const char *title, const char *body);
void plat_dismiss(int id);
/* opens the keyboard to type into the field holding initial (title is its hint); each change comes back through
 * plat_take_text, so the field shows it as it is typed. false where there is a physical keyboard instead. */
bool plat_ask_text(const char *title, const char *initial);
bool plat_take_text(char *out, int n);
void plat_end_text(void);
void plat_ready(void); /* the first frame is drawn: the launch splash may go */
float plat_keyboard(void); /* pixels the on-screen keyboard covers at the bottom, 0 if none */
Rectangle plat_safe_area(float w, float h);
bool plat_touch(void);
void plat_background(void);
/* what a widget asked to open: tab, or -1; *new_reminder when its + was tapped */
int plat_take_launch(bool *new_reminder);
/* the phone's alarm sounds as "uri\ttitle\n" lines; returns how many, 0 where there are none */
int plat_sounds(char *out, int n);
/* plays a sound to hear it (empty uri: the phone's alarm sound); NULL stops it */
void plat_preview(const char *uri);
/* The latest GitHub release, in the background. plat_update_check asks for its tag; plat_update_install fetches its
 * build and installs it (Android: hands the APK to the system installer; Linux: swaps the running binary, then, once
 * UP_READY, a second call restarts into it). plat_update_state copies the tag (UP_CHECKED) or why it failed. */
enum { UP_IDLE, UP_CHECKING, UP_CHECKED, UP_DOWNLOADING, UP_READY, UP_FAILED };
void plat_update_check(void);
int plat_update_state(char *out, int n);
void plat_update_install(void);

/* update.c */
#define RELEASES "https://github.com/vamsikalagaturu/cicada/releases"
void update_tick(void);
bool update_newer(void); /* the last check found a release newer than this build */

/* sound.c */
void sound_init(void);
void sound_update(bool ringing);
void sound_chime(void);
