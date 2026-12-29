/* SDL_autosave_mmiyoo.h: "Save by itself": every few minutes of play, the state that DraStic opens next time (auto_slot,
   the one written on exit) is written again, so a battery that ends suddenly costs minutes and not the whole session.
   - Called from PumpEvents: the emulation thread, at the point where DraStic itself saves when a key asks for it.
   - Written under another name and only then put in the place of the old one: a power cut in the middle keeps the old.
   - Only the time with the game running counts, and nothing is written if no button was pressed since the last one. */
#include <sys/resource.h>
#define AS_BUSY (*(volatile uint32_t *)0x083e52f0)     /* DraStic's own: a state is being written */
static char as_new[MAX_PATH * 2], as_old[MAX_PATH * 2];
static time_t as_mtime;
static volatile int as_run;

static void as_path(char *o, int n, const char *ext)
{
    if (nds.states.path[0]) snprintf(o, n, "%s/%s_%d.%s", nds.states.path, DS_NAME, nds.auto_slot, ext);
    else snprintf(o, n, "%s/savestates/%s_%d.%s", DS_ROOT, DS_NAME, nds.auto_slot, ext);
}
static void *as_finish(void *arg)              /* waits for the file, for the card, and changes the names */
{
    struct stat st;
    int fd, ok = 0;

    (void)arg;
    while (AS_BUSY) usleep(20000);
    fd = open(as_new, O_RDONLY);
    if (fd >= 0) {
        ok = fstat(fd, &st) == 0 && st.st_size > 100000 && fsync(fd) == 0;
        close(fd);
    }
    /* the state of the exit was written meanwhile: that one is newer */
    if (ok && (stat(as_old, &st) == 0 ? st.st_mtime : 0) == as_mtime) ok = rename(as_new, as_old) == 0;
    else { ok = 0; unlink(as_new); }
    printf(PREFIX"autosave: %s\n", ok ? "done" : "not kept");
    as_run = 0;
    return NULL;
}
void mmiyoo_autosave_tick(uint32_t keys)
{
    static uint32_t last, played;
    static int pressed, cleaned;
    struct timespec ts;
    uint32_t now, t;
    struct stat st;
    pthread_t th;
    char dir[MAX_PATH * 2], *name;
    int nice0;

    clock_gettime(CLOCK_MONOTONIC, &ts);
    now = (uint32_t)(ts.tv_sec * 1000 + ts.tv_nsec / 1000000);
    t = now - last;
    last = now;
    if (nds.auto_save <= 0 || nds.auto_state <= 0 || nds.menu.enable || !DS_NAME[0]) return;
    if (!cleaned) {                            /* one that a power cut left half written */
        cleaned = 1;
        as_path(as_new, sizeof(as_new), "new");
        unlink(as_new);
    }
    if (keys) pressed = 1;
    if (t < 1000) played += t;
    if (played < (uint32_t)nds.auto_save * 60000u || !pressed || as_run || AS_BUSY || savestate_busy) return;
    as_path(as_old, sizeof(as_old), "dss");
    as_path(as_new, sizeof(as_new), "new");
    as_mtime = stat(as_old, &st) == 0 ? st.st_mtime : 0;
    snprintf(dir, sizeof(dir), "%s", as_new);
    name = strrchr(dir, '/');
    *name++ = 0;
    played = 0;
    pressed = 0;
    /* DraStic writes the file in a thread of its own, which is born with the priority of this one: the lowest, so that
       it only takes what the game leaves (a heavy game fell to 76% of the speed for a quarter of a second) */
    nice0 = getpriority(PRIO_PROCESS, 0);
    setpriority(PRIO_PROCESS, 0, 19);
    t = (uint32_t)((nds_save_state)FUN_SAVE_STATE)((void *)VAR_SYSTEM, dir, name, NULL, NULL);
    if (t == 0) {
        as_run = 1;
        if (pthread_create(&th, NULL, as_finish, NULL) == 0) pthread_detach(th);
        else as_run = 0;
    }
    setpriority(PRIO_PROCESS, 0, nice0);
    if (t != 0) return;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    printf(PREFIX"autosave: the game waited %u ms\n", (unsigned)(ts.tv_sec * 1000 + ts.tv_nsec / 1000000) - now);
    nds.state |= NDS_STATE_ASAVE;
}
