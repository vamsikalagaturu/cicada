#include "app.h"
#include <stdio.h>

#define DAY_MS (24 * 3600 * 1000LL)
#define RETRY_MS (3600 * 1000LL)

static char latest[32];
static int last_state;
static int64_t tried_ms;

static long version_of(const char *s)
{
    int a = 0, b = 0, c = 0;
    sscanf(*s == 'v' ? s + 1 : s, "%d.%d.%d", &a, &b, &c);
    return a * 1000000L + b * 1000L + c;
}

bool update_newer(void) { return latest[0] && version_of(latest) > version_of(CICADA_VERSION); }

/* keeps what any check found (the daily one, or one from Settings), and starts the daily one when it is due */
void update_tick(void)
{
    char buf[128];
    int st = plat_update_state(buf, sizeof buf);
    int64_t now = now_ms();
    if (st != last_state) {
        last_state = st;
        if (st == UP_CHECKED) {
            snprintf(latest, sizeof latest, "%.31s", buf);
            M.checked_ms = now;
            M.dirty = true;
        }
    }
    if (M.demo || !M.updates || st == UP_CHECKING || st == UP_DOWNLOADING || st == UP_READY) return;
    /* a failed check (offline) is tried again an hour later, not every frame */
    if (now - M.checked_ms < DAY_MS || now - tried_ms < RETRY_MS) return;
    tried_ms = now;
    plat_update_check();
}
