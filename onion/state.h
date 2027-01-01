/* ------------------------------------------------------------------ 27. savestates written over an older one
   DraStic writes each state (5.5 MB) to a new file (_savestate_temp.dss) and renames it over the old state, which is erased:
   every save asks the card for 5.5 MB of new space. On a card that is nearly full (97%) Linux looks for it by reading the
   FAT 512 bytes at a time: 12 and 44 s stopped, measured, when it crosses the full part (110 MB read), 0.43 s normally.
   Here the old state is not erased: it becomes the next temporary file, and that one is written over, without asking for
   space (0.07 s). The old state stays whole until the new one is complete, as before; if the power goes off between the
   renames it is still there as <state>.old, and is taken from there when it is loaded. DSFAST_STREUSE=0 turns it off. */
extern unsigned int strlen(const char *s);
extern int fflush(void *f);
extern long ftell(void *f);
extern int fileno(void *f);
extern int ftruncate(int fd, long len);
extern long lseek(int fd, long off, int whence);
extern int rename(const char *a, const char *b);
#define ST_NEXT(name) dlsym((void *)-1, name)
static int st_mode = -1;
static void *st_file;              /* the temporary file being written over */

static int st_on(void)
{
    if (st_mode < 0) {
        const char *e = getenv("DSFAST_STREUSE");
        st_mode = !(e && e[0] == '0');
    }
    return st_mode;
}
static int st_ends(const char *p, const char *end)
{
    u32 n = strlen(p), m = strlen(end), i;
    if (n < m)
        return 0;
    for (i = 0; i < m; i++)
        if (p[n - m + i] != end[i])
            return 0;
    return 1;
}
static int st_old(char *to, const char *p)   /* <p>.old */
{
    u32 n = strlen(p);
    if (n > 1000)
        return 0;
    memcpy(to, p, n);
    memcpy(to + n, ".old", 5);
    return 1;
}
#define ST_TEMP "_savestate_temp.dss"

__attribute__((visibility("default"))) void *log_fopen(const char *path, const char *mode)   /* fopen */
{
    static void *(*real)(const char *, const char *);
    void *f;
    if (!real)
        real = (void *(*)(const char *, const char *))ST_NEXT("fopen");
    if (!path || !mode || !st_ends(path, ".dss") || !st_on())
        return real(path, mode);
    if (mode[0] == 'w' && st_ends(path, ST_TEMP)) {
        f = real(path, "r+b");
        st_file = f;
        return f ? f : real(path, mode);
    }
    f = real(path, mode);
    if (!f && mode[0] == 'r') {
        char old[1008];
        if (st_old(old, path) && !access(old, 0) && !rename(old, path))
            f = real(path, mode);
    }
    return f;
}

__attribute__((visibility("default"))) int log_fclose(void *f)   /* fclose */
{
    static int (*real)(void *);
    if (!real)
        real = (int (*)(void *))ST_NEXT("fclose");
    if (f && f == st_file) {       /* the older state was longer (compressed, or with the backup inside): cut the rest */
        long n;
        st_file = 0;
        fflush(f);
        n = ftell(f);
        if (n > 0 && lseek(fileno(f), 0, 2) > n)
            ftruncate(fileno(f), n);
    }
    return real(f);
}

__attribute__((visibility("default"))) int rename(const char *a, const char *b)
{
    static int (*real)(const char *, const char *);
    char old[1008];
    if (!real)
        real = (int (*)(const char *, const char *))ST_NEXT("rename");
    if (!a || !b || !st_ends(a, ST_TEMP) || !st_on() || !st_old(old, b) || access(b, 0) || real(b, old))
        return real(a, b);
    if (real(a, b)) {              /* as it was, and the usual way */
        real(old, b);
        return real(a, b);
    }
    real(old, a);
    return 0;
}

/* A state saved in the middle of a frame (RC1 closed with SIGTERM: see term_handler) cannot be used. DraStic saves and
   loads where neither the next scanline (event 1) nor the horizontal blank (event 0) is in the list of events, and then
   adds event 0, which adds event 1: with one there already, it points to itself and the emulation goes round the list for
   ever. The screen is black at every start of that game, until the state is removed. Taking the event out is not enough
   (tried): the picture is there, but the game stands still, and is saved like that when it is closed.
   Here such a state is not loaded: at the start, the game begins from the beginning, with its own saves.
   The list is the last part of a state: how many, 16 ids, 16 times, then 18 bytes. Something that is not a list is left
   to DraStic, as before. */
#define FN_SYSTEM_LOAD_SAVESTATE 0x08007aa0u
#define ST_VERSION 13u
#define ST_EVENTS 5362195u                   /* from the first byte after the two small pictures */
static u32 st_t_load[4] __attribute__((aligned(16)));
static u32 st_n_bad;

static int st_mid_frame(const u8 *list)
{
    u32 i, seen = 0;
    if (list[0] > 16)
        return 0;
    for (i = 1; i <= list[0]; i++) {
        if (list[i] > 15 || (seen >> list[i] & 1))
            return 0;
        seen |= 1u << list[i];
    }
    return (seen & 3) != 0;
}
static void dsfast_system_load_savestate(void *sys, u8 **state, u32 version)
{
    if (version == ST_VERSION && st_mid_frame(state[4] + ST_EVENTS)) {
        st_n_bad++;
        return;
    }
    ((void (*)(void *, void *, u32))(void *)st_t_load)(sys, state, version);
}
static void state_setup(void)
{
    /* the first two instructions (none uses the pc) */
    if (*(u32 *)FN_SYSTEM_LOAD_SAVESTATE != 0xe16d42f4u || *(u32 *)(FN_SYSTEM_LOAD_SAVESTATE + 4) != 0xe1a05001u)
        return;
    ar_hook(FN_SYSTEM_LOAD_SAVESTATE, st_t_load, (void *)dsfast_system_load_savestate);
}
static void st_write(void *f)
{
    if (st_n_bad)
        log_printf(f, "savestates not loaded: %u (saved in the middle of a frame, the game would not go on)\n", st_n_bad);
}
