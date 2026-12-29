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
