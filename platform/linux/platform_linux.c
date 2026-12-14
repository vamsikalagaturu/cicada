#include "app.h"
#include <pthread.h>
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;

const char *plat_data_dir(void)
{
    static char dir[512];
    if (dir[0]) return dir;
    const char *xdg = getenv("XDG_DATA_HOME"), *home = getenv("HOME");
    if (xdg && *xdg) snprintf(dir, sizeof dir, "%s/cicada", xdg);
    else snprintf(dir, sizeof dir, "%s/.local/share/cicada", home ? home : ".");
    for (char *p = dir + 1; *p; p++)
        if (*p == '/') {
            *p = 0;
            mkdir(dir, 0755);
            *p = '/';
        }
    mkdir(dir, 0755);
    return dir;
}

/* notify-send children are never waited for */
void plat_init(void) { signal(SIGCHLD, SIG_IGN); }

void plat_sync(void) {}

void plat_notify(const char *title, const char *body)
{
    char *argv[] = {"notify-send", "-a", "cicada", "-u", "critical", (char *)title, (char *)body, NULL};
    pid_t pid;
    posix_spawnp(&pid, "notify-send", NULL, NULL, argv, environ);
}

void plat_dismiss(int id) { (void)id; }

bool plat_ask_text(const char *title, const char *initial)
{
    (void)title;
    (void)initial;
    return false;
}

bool plat_take_text(char *out, int n)
{
    (void)out;
    (void)n;
    return false;
}

Rectangle plat_safe_area(float w, float h) { return (Rectangle){0, 0, w, h}; }

bool plat_touch(void) { return false; }

void plat_background(void) {}

int plat_take_launch(bool *new_reminder)
{
    *new_reminder = false;
    return -1;
}

void plat_end_text(void) {}

void plat_ready(void) {}

float plat_keyboard(void) { return 0; }

int plat_sounds(char *out, int n)
{
    if (n > 0) out[0] = 0;
    return 0;
}

void plat_preview(const char *uri) { (void)uri; }

static pthread_mutex_t up_lock = PTHREAD_MUTEX_INITIALIZER;
static int up_state;
static char up_text[128], up_exe[1024];

static void up_set(int state, const char *s)
{
    pthread_mutex_lock(&up_lock);
    up_state = state;
    snprintf(up_text, sizeof up_text, "%s", s);
    pthread_mutex_unlock(&up_lock);
}

int plat_update_state(char *out, int n)
{
    pthread_mutex_lock(&up_lock);
    int s = up_state;
    snprintf(out, n, "%s", up_text);
    pthread_mutex_unlock(&up_lock);
    return s;
}

static void *up_check(void *arg)
{
    (void)arg;
    FILE *p = popen("curl -fsSL --max-time 30 https://api.github.com/repos/vamsikalagaturu/cicada/releases/latest "
                    "2>/dev/null", "r");
    char line[1024], tag[32] = "";
    while (p && fgets(line, sizeof line, p)) {
        char *t = strstr(line, "\"tag_name\"");
        if (t && !tag[0]) sscanf(t, "\"tag_name\" : \"%31[^\"]", tag);
    }
    if (p) pclose(p);
    if (tag[0]) up_set(UP_CHECKED, tag);
    else up_set(UP_FAILED, p ? "Could not reach GitHub" : "Checking needs curl");
    return NULL;
}

/* Downloads next to the running binary, checks it is one, and renames it over it: the running process keeps the old
 * file open, and a restart runs the new one. SIGCHLD is ignored (plat_init), so curl's exit status is lost: the
 * file is what tells. */
static void *up_fetch(void *arg)
{
    (void)arg;
#if defined(__x86_64__)
    const char *url = RELEASES "/latest/download/cicada-linux-x86_64";
#else
    up_set(UP_FAILED, "No release build for this machine");
    return NULL;
#endif
    ssize_t len = readlink("/proc/self/exe", up_exe, sizeof up_exe - 1);
    if (len <= 0) {
        up_set(UP_FAILED, "Could not find cicada's binary");
        return NULL;
    }
    up_exe[len] = 0;
    char tmp[1100];
    snprintf(tmp, sizeof tmp, "%s.new", up_exe);
    char *argv[] = {"curl", "-fsSL", "--max-time", "300", "-o", tmp, (char *)url, NULL};
    pid_t pid;
    if (posix_spawnp(&pid, "curl", NULL, NULL, argv, environ) != 0) {
        up_set(UP_FAILED, "Updating needs curl");
        return NULL;
    }
    waitpid(pid, NULL, 0);
    char magic[4] = {0};
    FILE *f = fopen(tmp, "rb");
    if (f) {
        if (fread(magic, 1, 4, f) != 4) magic[0] = 0;
        fclose(f);
    }
    if (memcmp(magic, "\x7f" "ELF", 4) != 0 || chmod(tmp, 0755) != 0 || rename(tmp, up_exe) != 0) {
        unlink(tmp);
        up_set(UP_FAILED, "Could not download the update");
        return NULL;
    }
    up_set(UP_READY, "");
    return NULL;
}

static void up_start(int state, void *(*fn)(void *))
{
    pthread_mutex_lock(&up_lock);
    bool busy = up_state == UP_CHECKING || up_state == UP_DOWNLOADING;
    if (!busy) up_state = state;
    pthread_mutex_unlock(&up_lock);
    pthread_t t;
    if (!busy && pthread_create(&t, NULL, fn, NULL) == 0) pthread_detach(t);
}

void plat_update_check(void) { up_start(UP_CHECKING, up_check); }

void plat_update_install(void)
{
    if (up_state == UP_READY) {
        char *argv[] = {up_exe, NULL};
        execv(up_exe, argv);
        up_set(UP_FAILED, "Could not restart: open cicada again");
        return;
    }
    up_start(UP_DOWNLOADING, up_fetch);
}
