/* The menu on the device: what each option of dsmenu_core.h is and does. Included at the end of SDL_video_mmiyoo.c.
   It takes the place of DraStic's menu() (same thread, at the same point: between two frames), so states, cheats and the
   rest use DraStic's own functions. DraStic r2.5.0.4 only, as every address in detour.h. */
#include <sys/stat.h>
#include <spawn.h>
#include <errno.h>
#include <sys/wait.h>
#include "dsmenu_core.h"

#define DS_SYS          0x083f4000u
#define DS_CFG          (DS_SYS + 0x85328u)
#define DS_C(off)       (*(volatile uint32_t *)(DS_CFG + (off)))
#define C_LANG 0x2c
#define C_COLOR 0x30
#define C_BMONTH 0x34
#define C_BDAY 0x38
#define C_SKIPTYPE 0x440
#define C_SKIPVAL 0x444
#define C_SHOWFPS 0x448
#define C_SWAP 0x454
#define C_SLOT 0x458
#define C_SOUND 0x460
#define C_THREAD3D 0x468
#define C_MIRROR 0x46c
#define C_COMPRESS 0x470
#define C_SNAPSHOT 0x474
#define C_CHEATS 0x478
#define C_UNZIP 0x47c
#define C_BACKUP 0x480
#define C_INTERVAL 0x488
#define C_FIX2D 0x494
#define C_NOEDGES 0x498
#define C_HIRES 0x49c
#define C_KEYS 0x4b4
#define DS_NAME         ((const char *)VAR_SYSTEM_GAMECARD_NAME)
#define DS_ROOT         ((const char *)(DS_SYS + 0x8a0e8u))
static int dm_cheat_fresh;                 /* the codes are to be written anew: see dm_process_cheats */
#define DS_CARD         (DS_SYS + 0x1a0u)
#define FUN_MENU        0x080a0a18u

extern void mmiyoo_keys_clear(void);
extern uint32_t mmiyoo_keys(void);
extern uint32_t mmiyoo_press(void);
extern int mmiyoo_exit_wanted(void);
extern int dtr_fastforward(uint8_t v);

#define DSM_VERSION "1.1.1"

/* ---- new versions over Wi-Fi: libs/dsfast_update.sh does it and answers in a file (see there) */
#define UPD_W "/tmp/dsfast_upd"
enum { UP_NONE, UP_CHECKING, UP_NEWEST, UP_NEWER, UP_GOT, UP_DONE, UP_ERROR };
static int dm_up, dm_up_pct, dm_up_asked;      /* asked: by the player, not by itself */
static char dm_up_ver[24], dm_up_line[64];
static int dm_wifi(void)                       /* Mini Plus and Mini Flip; the Mini (v1 to v4) has none */
{
    static int w = -1;
    FILE *f;
    int m = 0;
    if (w >= 0) return w;
    f = fopen("/tmp/deviceModel", "r");
    if (f) {
        if (fscanf(f, "%d", &m) != 1) m = 0;
        fclose(f);
    }
    w = m == 354 || m == 285 || (m == 0 && access("/sys/class/net/wlan0", F_OK) == 0);
    return w;
}
static int dm_up_file(char *o, int n)
{
    const char *d = getenv("DSFAST_DIR");
    snprintf(o, n, "%s/libs/dsfast_update.sh", d ? d : DS_ROOT);
    return access(o, R_OK) == 0;
}
static int dm_up_run(const char *args)         /* without libdsfast, which is for DraStic, and with the lowest priority */
{
    extern char **environ;
    static char *env[128];
    char p[MAX_PATH], cmd[MAX_PATH * 2], *argv[] = { "sh", "-c", cmd, NULL };
    int i, n = 0, st;
    pid_t pid;
    if (!dm_up_file(p, sizeof(p))) return 0;
    for (i = 0; environ[i] && n < 127; i++)
        if (strncmp(environ[i], "LD_PRELOAD=", 11)) env[n++] = environ[i];
    env[n] = NULL;
    mkdir(UPD_W, 0755);
    unlink(UPD_W "/state");
    snprintf(cmd, sizeof(cmd), "nice -n 19 sh '%s' %s > /dev/null 2>&1 < /dev/null &", p, args);
    if (posix_spawn(&pid, "/bin/sh", NULL, NULL, argv, env)) return 0;
    while (waitpid(pid, &st, 0) < 0 && errno == EINTR) ;
    dm_up_line[0] = 0;
    return 1;
}
static void dm_up_news(void)
{
    static char t[15000];
    FILE *f = fopen(UPD_W "/notes", "r");
    int n = 0;
    if (f) {
        n = (int)fread(t, 1, sizeof(t) - 1, f);
        fclose(f);
    }
    while (n > 0 && (t[n - 1] == '\n' || (t[n - 1] & 0xc0) == 0x80 || (t[n - 1] & 0xc0) == 0xc0)) n--;   /* no half letter at the end */
    t[n] = 0;
    dsm_news_open(t);
}
static int dm_up_poll(void)                    /* 1: something to show changed */
{
    char l[64] = { 0 }, w[16] = { 0 }, a[24] = { 0 };
    FILE *f = fopen(UPD_W "/state", "r");
    if (!f) return 0;
    if (!fgets(l, sizeof(l), f)) l[0] = 0;
    fclose(f);
    if (!l[0] || !strcmp(l, dm_up_line)) return 0;
    strcpy(dm_up_line, l);
    sscanf(l, "%15s %23s", w, a);
    if (!strcmp(w, "checking")) dm_up = UP_CHECKING;
    else if (!strcmp(w, "got")) { dm_up = UP_GOT; dm_up_pct = atoi(a); if (dm_up_pct > 99) dm_up_pct = 99; }
    else if (!strcmp(w, "newest")) { dm_up = UP_NEWEST; if (dm_up_asked) dsm_say(dsm_v_tr("This is the newest version.")); }
    else if (!strcmp(w, "newer")) {
        dm_up = UP_NEWER;
        strcpy(dm_up_ver, a);
        if (dm_up_asked && !dsm_sub) dm_up_news();
        else if (!dm_up_asked) dsm_say(dsm_v_tr("There is a new version: System page, Check for updates."));
    } else if (!strcmp(w, "done")) { dm_up = UP_DONE; dsm_say(dsm_v_tr("Installed. It is used from the next time a game opens.")); }
    else {
        dm_up = dm_up == UP_GOT ? UP_NEWER : UP_ERROR;
        if (dm_up_asked)
            dsm_say(dsm_v_tr(!strcmp(a, "net") ? "There is no Wi-Fi connection." : !strcmp(a, "server") ? "GitHub did not answer. Try again later." :
                             !strcmp(a, "space") ? "There is not enough room on the card." : "It did not work. The version you had stays."));
    }
    return 1;
}

static uint16_t *dm_game[2], *dm_shot[2];      /* the picture of the game now; of a state */
static int dm_shot_slot = -1, dm_shot_ok, dm_cfg_dirty, dm_local, dm_reset, dm_cheat_dirty;
static uint32_t dm_clock, dm_clock0;
/* the automatic clock is in libdsfast (clock.h). what 0: to the highest clock now (the menu shows that one), 1: on or off, 2: set;
   -1 when it is not there */
extern int dsfast_clock(int what, int v) __attribute__((weak));
static int dm_autoclk(void) { return dsfast_clock ? dsfast_clock(1, 0) : -1; }
static int dm_shot_want, dm_shot_go;           /* a picture is read from the card only when the player stops on it */

static int dm_exists(const char *p) { struct stat st; return stat(p, &st) == 0; }
static void dm_local_path(char *o, int n) { snprintf(o, n, "%s/config/%s.cfg", DS_ROOT, DS_NAME); }
static int dm_saving = -1;                 /* the slot saved last: the file is written behind (3 s when compressed) */
#define DM_WRITING(slot) ((slot) == dm_saving && *(volatile uint32_t *)0x083e52f0)     /* (AS_BUSY) */
static time_t dm_state_time(int slot)
{
    char b[MAX_PATH * 2];
    struct stat st;
    if (DM_WRITING(slot)) return time(NULL);
    if (nds.states.path[0]) snprintf(b, sizeof(b), "%s/%s_%d.dss", nds.states.path, DS_NAME, slot);
    else snprintf(b, sizeof(b), "%s/savestates/%s_%d.dss", DS_ROOT, DS_NAME, slot);
    return stat(b, &st) == 0 ? st.st_mtime : 0;
}
static const char *dsm_v_tr(const char *s) { return s[0] ? to_lang(s) : s; }

static const char *DM_LAYOUT[] = {
    "Small on big", "Medium on big", "One, 2x", "One, full", "Stacked", "Stacked, bigger", "Side by side", "Side, bigger",
    "Small + big", "Medium + big", "Medium over big", "Medium, big", "Book", "Book, turned", "One, 2x", "One, full"
};
static const char *DM_SKIP[] = { "Off", "Manual", "Automatic" };
static const char *DM_LANG[] = { "Japanese", "English", "French", "German", "Italian", "Spanish" };
static const char *DM_MONTH[] = { "January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December" };
static const char *DM_COLOR[] = { "Grey blue", "Brown", "Red", "Pink", "Orange", "Yellow", "Lime", "Green", "Dark green", "Sea green",
                                  "Turquoise", "Blue", "Dark blue", "Violet", "Purple", "Fuchsia" };
static int dm_no_cheats(void);
static const uint8_t DM_MIN[] = { 0, 5, 10, 15, 30 };       /* save by itself: minutes */
static const uint16_t DM_PCT[] = { 0, 50, 150, 200, 250, 300, 350, 400 };
/* DraStic's codes for the keys this layer sends, in the order of dsm_btn */
/* DraStic's codes of the buttons of the console (dsm_keyn) */
static const uint16_t DM_CODE[N_BTN] = { 338, 337, 336, 335, 32, 480, 481, 482, 101, 116, 13, 484, 9, 8 };
/* The stylus is turned on and off here, not by DraStic (SDL_event_mmiyoo.c), but its button is kept with the others, in DraStic's
   options, so that a game with its own options has its own buttons. Those of one game only have the first 18 controls, without the
   swap of the screens: both are kept in the places of two controls nobody uses (touch cursor, right and press). There 65535 is
   "never chosen": L2 and R2, as always; 65534, none; if not, the code + 0x8000, which is no key for DraStic. */
#define DM_NOKEY 0xffffu
#define K_KEPT(i) ((i) == BTN_STYLUS ? 17 : 16)
#define K_SWAP 22
static uint16_t dm_key_get(int i)
{
    const uint16_t *k = (const uint16_t *)(DS_CFG + C_KEYS);
    uint16_t v;
    if (i < N_DSBTN) return k[i];
    v = k[K_KEPT(i)];
    return v == 0xffff ? DM_CODE[i] : v & 0x8000 ? (v == 0xfffe ? DM_NOKEY : v & 0x7fff) : DM_CODE[i];
}
static void dm_key_set(int i, uint16_t v)
{
    uint16_t *k = (uint16_t *)(DS_CFG + C_KEYS);
    if (i < N_DSBTN) { k[i] = v; return; }
    k[K_KEPT(i)] = v == DM_CODE[i] ? 0xffff : v == DM_NOKEY ? 0xfffe : v | 0x8000;
    if (i == BTN_SWAP) k[K_SWAP] = v;
}
static int dm_key_at(uint16_t c)               /* which button of the console; -1: none */
{
    int i;
    for (i = 0; i < N_BTN; i++) if (DM_CODE[i] == c) return i;
    return -1;
}
/* not for the stylus nor the swap: the D-pad moves the stylus and A touches; nor SELECT when it is the button of the shortcuts */
#define DM_KEPT(row, at) ((row) >= N_DSBTN && (((at) >= 0 && (at) <= 4) || ((at) == 11 && nds.hotkey == HOTKEY_BIND_SELECT)))
/* for SDL_event_mmiyoo.c: the button (MYKEY_...) of the stylus (0) or of the swap (1), -1 for none */
int mmiyoo_bound_key(int swap)
{
    static const signed char my[N_BTN] = { MYKEY_UP, MYKEY_DOWN, MYKEY_LEFT, MYKEY_RIGHT, MYKEY_A, MYKEY_B, MYKEY_X, MYKEY_Y, MYKEY_L1, MYKEY_R1, MYKEY_START, MYKEY_SELECT, MYKEY_L2, MYKEY_R2 };
    uint16_t *k = (uint16_t *)(DS_CFG + C_KEYS);
    int at = dm_key_at(dm_key_get(swap ? BTN_SWAP : BTN_STYLUS));
    if (k[K_SWAP] != dm_key_get(BTN_SWAP)) k[K_SWAP] = dm_key_get(BTN_SWAP);         /* (the options of the game were just read) */
    return at < 0 || DM_KEPT(BTN_STYLUS, at) ? -1 : my[at];
}

static uint32_t dm_cfg_off(int id)             /* the options that are a plain 0/1 of DraStic */
{
    switch (id) {
    case MI_SWAP: return C_SWAP;
    case MI_SHOWSPEED: return C_SHOWFPS;
    case MI_HIRES: return C_HIRES;
    case MI_EDGES: return C_NOEDGES;
    case MI_THREAD3D: return C_THREAD3D;
    case MI_FIX2D: return C_FIX2D;
    case MI_MIRROR: return C_MIRROR;
    case MI_SOUND: return C_SOUND;
    case MI_COMPRESS: return C_COMPRESS;
    case MI_SNAPSHOT: return C_SNAPSHOT;
    case MI_BACKUP: return C_BACKUP;
    case MI_CHEATSON: return C_CHEATS;
    case MI_UNZIP: return C_UNZIP;
    }
    return 0;
}
static int dm_speed(void)
{
    uint32_t v = DS_C(C_INTERVAL);
    int i;
    for (i = 1; i < 8; i++)
        if (v == 5000000u / DM_PCT[i]) return i;
    return 0;
}
/* the value of an option as a number, and its limits */
static int dm_get(int id, int *lo, int *hi)
{
    uint32_t off = dm_cfg_off(id);
    *lo = 0;
    *hi = 1;
    if (off) return DS_C(off) ? 1 : 0;
    switch (id) {
    case MI_SAVE: case MI_LOAD: *hi = 9; return (int)DS_C(C_SLOT);
    case MI_LAYOUT:
        if (nds.hres_mode) { *lo = NDS_DIS_MODE_HRES0; *hi = NDS_DIS_MODE_HRES1; } else *hi = NDS_DIS_MODE_LAST;
        return nds.dis_mode;
    case MI_ALT: *hi = NDS_DIS_MODE_LAST; return nds.alt_mode;
    case MI_FILTER: return down_scale ? 1 : 0;
    case MI_ALPHA: *hi = NDS_ALPHA_MAX; return NDS_ALPHA_MAX - nds.alpha.val;
    case MI_SMALLHI: return nds.small_hires;
    case MI_SMALLSIZE: *hi = 3; return nds.small_size;
    case MI_BORDER: *hi = NDS_BORDER_MAX - 1; return nds.alpha.border;
    case MI_POSITION: *hi = 3; return nds.alpha.pos;
    case MI_OVERLAY: *hi = nds.overlay.max; return nds.overlay.sel >= nds.overlay.max ? 0 : nds.overlay.sel + 1;
    case MI_WALL: *hi = nds.theme.max; return nds.theme.sel >= nds.theme.max ? 0 : nds.theme.sel + 1;
    case MI_SKIPTYPE: *hi = 2; return (int)DS_C(C_SKIPTYPE);
    case MI_SKIPVAL: *lo = 1; *hi = 9; return (int)DS_C(C_SKIPVAL);
    case MI_CPU: *lo = nds.mincpu / 50; *hi = nds.maxcpu / 50; return (int)((dm_clock + 25) / 50);
    case MI_AUTOCLK: return dm_autoclk() > 0;
    case MI_FF: *lo = 1; *hi = 20; return nds.fast_forward;
    case MI_SPEED: *hi = 7; return dm_speed();
    case MI_ROTATE: *hi = 2; return nds.keys_rotate;
    case MI_HOTKEY: return nds.hotkey;
    case MI_SWAPL: return nds.swap_l1l2;
    case MI_SWAPR: return nds.swap_r1r2;
    case MI_PENSCREEN: return nds.pen.pos;
    /* (kept as the original layer does: less is faster) */
    case MI_PENX: *lo = 1; *hi = 20; return 21 - (nds.pen.xv + 2500) / 5000;
    case MI_PENY: *lo = 1; *hi = 20; return 21 - (nds.pen.yv + 2500) / 5000;
    case MI_PENSLOW: *lo = 1; *hi = 18; return (nds.pen.slow + 2) / 5;
    case MI_PENACC: *hi = PEN_ACCEL_MAX; return nds.pen.accel;
    case MI_PENIMG: *hi = nds.pen.max - 1; return nds.pen.sel;
    case MI_APPLY: return dm_local;
    case MI_AUTOSAVE: *hi = 4; for (*lo = 4; *lo && DM_MIN[*lo] > nds.auto_save; --*lo) ; off = *lo; *lo = 0; return (int)off;
    case MI_DSLANG: *hi = 5; return (int)DS_C(C_LANG);
    case MI_COLOR: *hi = 15; return (int)DS_C(C_COLOR);
    case MI_BMONTH: *lo = 1; *hi = 12; return (int)DS_C(C_BMONTH);
    case MI_BDAY: *lo = 1; *hi = 31; return (int)DS_C(C_BDAY);
    }
    *hi = 0;
    return 0;
}
static void dm_cfg_set(uint32_t off, uint32_t v) { DS_C(off) = v; dm_cfg_dirty = 1; }
static void dm_set(int id, int v)
{
    uint32_t off = dm_cfg_off(id);
    if (off) {
        dm_cfg_set(off, (uint32_t)v);
        return;
    }
    switch (id) {
    case MI_SAVE: case MI_LOAD: DS_C(C_SLOT) = (uint32_t)v; break;
    case MI_LAYOUT: nds.dis_mode = v; break;
    case MI_ALT: nds.alt_mode = v; break;
    case MI_FILTER: down_scale = v; break;
    case MI_ALPHA: nds.alpha.val = NDS_ALPHA_MAX - v; break;
    case MI_SMALLHI: nds.small_hires = v; break;
    case MI_SMALLSIZE: nds.small_size = v; break;
    case MI_BORDER: nds.alpha.border = v; break;
    case MI_POSITION: nds.alpha.pos = v; break;
    case MI_OVERLAY: nds.overlay.sel = v ? v - 1 : nds.overlay.max; reload_overlay(); break;
    case MI_WALL: nds.theme.sel = v ? v - 1 : nds.theme.max; break;
    case MI_SKIPTYPE: dm_cfg_set(C_SKIPTYPE, (uint32_t)v); break;
    case MI_SKIPVAL: dm_cfg_set(C_SKIPVAL, (uint32_t)v); break;
    case MI_CPU: dm_clock = (uint32_t)v * 50; break;
    case MI_AUTOCLK: if (dsfast_clock) dsfast_clock(2, v); break;
    case MI_FF: nds.fast_forward = (uint8_t)v; dtr_fastforward(nds.fast_forward); break;
    case MI_SPEED: dm_cfg_set(C_INTERVAL, v ? 5000000u / DM_PCT[v] : 0); break;
    case MI_ROTATE: nds.keys_rotate = v; break;
    case MI_HOTKEY: nds.hotkey = v; break;
    case MI_SWAPL:
        nds.swap_l1l2 = v;
        /* launch.sh leaves it for Onion's keymon, which closes DraStic with MENU and the button that is L1 here */
        if (v) {
            int fd = open("/tmp/drastic_swap_l1l2", O_WRONLY | O_CREAT | O_CLOEXEC, 0644);

            if (fd >= 0) close(fd);
        }
        else unlink("/tmp/drastic_swap_l1l2");
        break;
    case MI_SWAPR: nds.swap_r1r2 = v; break;
    case MI_PENSCREEN: nds.pen.pos = v; break;
    case MI_PENX: nds.pen.xv = (21 - v) * 5000; break;
    case MI_PENY: nds.pen.yv = (21 - v) * 5000; break;
    case MI_PENSLOW: nds.pen.slow = v * 5; break;
    case MI_PENACC: nds.pen.accel = v; break;
    case MI_PENIMG: nds.pen.sel = v; reload_pen(); break;
    case MI_APPLY: dm_local = v; dm_cfg_dirty = 1; break;
    case MI_AUTOSAVE: nds.auto_save = DM_MIN[v]; break;
    case MI_DSLANG: dm_cfg_set(C_LANG, (uint32_t)v); break;
    case MI_COLOR: dm_cfg_set(C_COLOR, (uint32_t)v); break;
    case MI_BMONTH: dm_cfg_set(C_BMONTH, (uint32_t)v); break;
    case MI_BDAY: dm_cfg_set(C_BDAY, (uint32_t)v); break;
    }
}
static int dsm_v_hidden(int id)
{
    char b[MAX_PATH * 2];
    if (id == MI_AUTOCLK) return dm_autoclk() < 0;
    switch (id) {
    case MI_OVERLAY: return nds.overlay.max <= 0;
    case MI_WALL: return nds.theme.max <= 0;
    case MI_PENIMG: return nds.pen.max <= 1;
    case MI_AUTOSAVE: return nds.auto_state <= 0;
    case MI_UPDATE: return !dm_wifi() || !dm_up_file(b, sizeof(b));
    case MI_DELLOCAL: dm_local_path(b, sizeof(b)); return !dm_exists(b);
    }
    return 0;
}
static int dsm_v_disabled(int id)
{
    int t = nds.dis_mode == NDS_DIS_MODE_VH_T0 || nds.dis_mode == NDS_DIS_MODE_VH_T1 || (nds.hres_mode && nds.small_hires);
    switch (id) {
    case MI_LOAD: return 0;
    case MI_CHEATS: return dm_no_cheats();
    case MI_ALT: return nds.hres_mode != 0;
    case MI_SMALLHI: return !DS_C(C_HIRES);
    case MI_ALPHA: case MI_POSITION: return !t;
    case MI_SMALLSIZE: return !t || (!nds.hres_mode && nds.dis_mode != NDS_DIS_MODE_VH_T0);
    case MI_BORDER: return !t || nds.alpha.val <= 0;
    case MI_SKIPVAL: return !DS_C(C_SKIPTYPE);
    case MI_THREAD3D: return 0;
    }
    return 0;
}
static void dsm_v_text(int id, char *o, int n)
{
    int lo, hi, v, i;
    const char *s = NULL;
    o[0] = 0;
    if (id >= MI_BTN0 && id < MI_BTN0 + N_BTN) {
        i = dm_key_at(dm_key_get(id - MI_BTN0));
        snprintf(o, n, "%s", dsm_v_tr(i >= 0 ? dsm_keyn[i] : "None"));
        return;
    }
    if (id == MI_USER) {
        const uint32_t *w = (const uint32_t *)DS_CFG;
        for (i = 0; i < 10 && i < n - 1 && w[i]; i++) o[i] = w[i] >= 0x20 && w[i] < 0x7f ? (char)w[i] : '?';
        o[i] = 0;
        return;
    }
    if (id == MI_CHEATS) { if (dm_no_cheats()) snprintf(o, n, "%s", dsm_v_tr("None")); return; }
    if (id == MI_UPDATE) {
        if (dm_up == UP_CHECKING) snprintf(o, n, "...");
        else if (dm_up == UP_GOT) snprintf(o, n, "%d%%", dm_up_pct);
        else if (dm_up == UP_NEWER || dm_up == UP_DONE) snprintf(o, n, "%s", dm_up_ver);
        return;
    }
    if (id == MI_VERSION) { snprintf(o, n, "%s", DSM_VERSION); return; }
    if (id == MI_LANG) {
        snprintf(o, n, "%s", nds.lang.trans[DEF_LANG_SLOT]);
        if (o[0] >= 'a' && o[0] <= 'z') o[0] -= 32;
        s = dsm_v_tr(o);                       /* a language file may have its own name in it */
        if (s != o) {
            char t[64];
            snprintf(t, sizeof(t), "%s", s);
            snprintf(o, n, "%s", t);
        }
        return;
    }
    v = dm_get(id, &lo, &hi);
    if (!hi && !dm_cfg_off(id))
        return;
    switch (id) {
    case MI_SAVE: case MI_LOAD: snprintf(o, n, v > 9 ? "%s" : "%s %d", dsm_v_tr(v > 9 ? "Last exit" : "Slot"), v); return;
    case MI_LAYOUT: case MI_ALT: s = DM_LAYOUT[v & 15]; break;
    case MI_SWAP: case MI_SWAPL: case MI_SWAPR: s = v ? "Yes" : "No"; break;
    case MI_FILTER: s = v ? "Pixel" : "Blur"; break;
    case MI_ALPHA: snprintf(o, n, "%d%%", 100 - 10 * nds.alpha.val); return;
    case MI_SMALLHI: s = v ? "Yes" : "No"; break;
    case MI_SMALLSIZE: snprintf(o, n, "%dx%d", SMALL_W[v], SMALL_H[v]); return;
    case MI_BORDER: s = BORDER[v]; break;
    case MI_POSITION: s = POS[v]; break;
    case MI_OVERLAY: case MI_WALL:
        if (!v) { s = "None"; break; }
        {
            char b[MAX_PATH * 2] = {0}, *p;
            if (id == MI_OVERLAY) get_file_path(nds.overlay.path, v - 1, b, 0);
            else get_dir_path(nds.theme.path, v - 1, b);
            p = strrchr(b, '/');
            snprintf(o, n, "%s", p ? p + 1 : b);
            p = strrchr(o, '.');
            if (p) *p = 0;
        }
        return;
    case MI_EDGES: s = v ? "Off" : "On"; break;
    case MI_SKIPTYPE: s = DM_SKIP[v % 3]; break;
    case MI_CPU: snprintf(o, n, "%u MHz", (unsigned)dm_clock); return;
    case MI_SPEED: snprintf(o, n, v ? "%d%%" : "%s", v ? DM_PCT[v] : 0); if (!v) snprintf(o, n, "%s", dsm_v_tr("Normal")); return;
    case MI_AUTOSAVE: if (!v) { s = "Off"; break; } snprintf(o, n, "%d min", DM_MIN[v]); return;
    case MI_ROTATE: s = v == 0 ? "No" : v == 1 ? "Left" : "Right"; break;
    case MI_HOTKEY: s = v ? "SELECT" : "MENU"; break;
    case MI_PENSCREEN: s = v ? "Touch screen" : "Upper screen"; break;
    case MI_APPLY: s = v ? "This game" : "All games"; break;
    case MI_DSLANG: s = DM_LANG[v % 6]; break;
    case MI_COLOR: s = DM_COLOR[v & 15]; break;
    case MI_BMONTH: s = DM_MONTH[(v + 11) % 12]; break;
    case MI_SKIPVAL: case MI_FF: case MI_PENX: case MI_PENY: case MI_BDAY: snprintf(o, n, "%d", v); return;
    case MI_PENSLOW: snprintf(o, n, "%d%%", v * 5); return;
    case MI_PENACC: if (!v) { s = "Off"; break; } snprintf(o, n, "%d", v); return;
    case MI_PENIMG: snprintf(o, n, "%d", v + 1); return;
    default: s = v ? "On" : "Off";
    }
    snprintf(o, n, "%s", dsm_v_tr(s));
}
static int dsm_v_ends(int id)
{
    int lo, hi, v;
    if (id == MI_LANG || (id >= MI_BTN0 && id < MI_BTN0 + N_BTN)) return 0;
    if (id == MI_VERSION || id == MI_UPDATE) return 3;
    v = dm_get(id, &lo, &hi);
    if (id == MI_EDGES) v = !v;
    return (v <= lo ? 1 : 0) | (v >= hi ? 2 : 0);
}
static int dsm_v_step(int id, int dir)
{
    int lo, hi, v;
    if (id >= MI_BTN0 && id < MI_BTN0 + N_BTN) {      /* the button that had this key gets the one this had */
        static uint16_t base[N_BTN], last[N_BTN];     /* as they were before this one was changed: the ones passed on the way stay */
        static int whose = -1;
        uint16_t now[N_BTN], old;
        int i, j, row = id - MI_BTN0, at, n = row < N_DSBTN ? N_BTN : N_BTN + 1;      /* (the last one: none) */
        for (i = 0; i < N_BTN; i++) now[i] = dm_key_get(i);
        if (whose != id || memcmp(now, last, sizeof(last))) {
            memcpy(base, now, sizeof(base));
            whose = id;
        }
        at = dm_key_at(now[row]);
        if (at < 0) at = row < N_DSBTN ? 0 : N_BTN;
        do at = (at + dir + n) % n; while (DM_KEPT(row, at));
        memcpy(now, base, sizeof(now));
        old = base[row];
        now[row] = at < N_BTN ? DM_CODE[at] : DM_NOKEY;
        for (i = 0; i < N_BTN; i++)
            if (i != row && at < N_BTN && base[i] == DM_CODE[at]) {
                now[i] = DM_KEPT(i, dm_key_at(old)) ? DM_NOKEY : old;
                if (now[i] == DM_NOKEY && i < N_DSBTN)           /* a DS button is never left without one: the one nobody has */
                    for (at = 0; at < N_BTN; at++) {
                        for (j = 0; j < N_BTN && (j == i || now[j] != DM_CODE[at]); j++) ;
                        if (j == N_BTN) { now[i] = DM_CODE[at]; break; }
                    }
                break;
            }
        for (i = 0; i < N_BTN; i++) dm_key_set(i, now[i]);
        for (i = 0; i < N_BTN; i++) last[i] = dm_key_get(i);
        dm_cfg_dirty = 1;
        return 1;
    }
    if (id == MI_LANG) {
        char was[LANG_FILE_LEN];
        strcpy(was, nds.lang.trans[DEF_LANG_SLOT]);
        if (dir < 0) lang_prev(); else lang_next();
        if (!strcmp(was, nds.lang.trans[DEF_LANG_SLOT])) return 0;
        lang_unload();
        lang_load(nds.lang.trans[DEF_LANG_SLOT]);
        return 1;
    }
    v = dm_get(id, &lo, &hi);
    if (id == MI_EDGES) dir = -dir;            /* DraStic keeps "no outlines" */
    if (v + dir < lo || v + dir > hi) return 0;
    dm_set(id, v + dir);
    return 1;
}
/* every option as the release sets it (settings.json, and drastic.cfg as launch.sh leaves it at the first start) */
static void dm_defaults(void)
{
    static const struct { short id, v; } D[] = {
        { MI_ALT, NDS_DIS_MODE_S0 }, { MI_SWAP, 1 }, { MI_FILTER, 1 }, { MI_ALPHA, NDS_ALPHA_MAX - 3 }, { MI_BORDER, 1 }, { MI_POSITION, 0 },
        { MI_OVERLAY, 0 }, { MI_WALL, 1 }, { MI_SHOWSPEED, 0 }, { MI_HIRES, 0 }, { MI_SMALLHI, 0 }, { MI_SMALLSIZE, 0 }, { MI_EDGES, 0 }, { MI_THREAD3D, 1 }, { MI_FIX2D, 0 },
        { MI_SKIPTYPE, 2 }, { MI_SKIPVAL, 1 }, { MI_AUTOCLK, 0 }, { MI_FF, 6 }, { MI_SPEED, 0 }, { MI_ROTATE, 0 }, { MI_HOTKEY, 0 }, { MI_SWAPL, 0 }, { MI_SWAPR, 0 },
        { MI_PENSCREEN, 0 }, { MI_PENX, 15 }, { MI_PENY, 14 }, { MI_PENSLOW, PEN_SLOW_DEF / 5 }, { MI_PENACC, PEN_ACCEL_DEF }, { MI_PENIMG, 3 }, { MI_MIRROR, 0 }, { MI_AUTOSAVE, 0 }, { MI_SOUND, 1 },
        { MI_COMPRESS, 0 }, { MI_SNAPSHOT, 1 }, { MI_BACKUP, 0 }, { MI_CHEATSON, 1 }, { MI_UNZIP, 1 }
    };
    int i, lo, hi;
    for (i = 0; i < (int)(sizeof(D) / sizeof(D[0])); i++) {
        dm_get(D[i].id, &lo, &hi);
        if (hi >= lo && hi >= 0) dm_set(D[i].id, D[i].v > hi ? hi : D[i].v);
    }
    if (nds.hres_mode) pre_dis_mode = NDS_DIS_MODE_VH_S0;       /* the layout comes back with the low resolution */
    else nds.dis_mode = NDS_DIS_MODE_VH_S0;
    dm_clock = nds.maxcpu >= 1800 ? 1800 : 1600;
    for (i = 0; i < N_BTN; i++) dm_key_set(i, DM_CODE[i]);
    dm_cfg_dirty = 1;
}
static int dm_cheat_flip(int k);
static int dm_can_load(int slot) { return dm_state_time(slot) != 0; }
static int dsm_v_action(int id)
{
    int slot = (int)DS_C(C_SLOT), i, n;
    char b[MAX_PATH * 2];
    if (id >= MI_CHEAT0) {
        dm_cheat_flip(id - MI_CHEAT0);
        return DR_STAY;
    }
    switch (id) {
    case MI_CONTINUE: return DR_CLOSE;
    case MI_SAVE:
        ((nds_save_state_index)FUN_SAVE_STATE_INDEX)((void *)VAR_SYSTEM, slot, dm_game[0], dm_game[1]);
        dm_saving = slot;
        if (dm_shot[0] && dm_shot[1]) {
            memcpy(dm_shot[0], dm_game[0], 0x18000);
            memcpy(dm_shot[1], dm_game[1], 0x18000);
            dm_shot_slot = slot;
            dm_shot_ok = 1;
        }
        snprintf(b, sizeof(b), "%s %d.", dsm_v_tr("Saved in slot"), slot);
        dsm_say(b);
        return DR_STAY;
    case MI_LOAD:
        if (!dm_can_load(slot)) { dsm_say(dsm_v_tr("There is nothing in this slot.")); return DR_STAY; }
        for (i = 0; i < 300 && (savestate_busy || DM_WRITING(slot)); i++) usleep(50000);
        dm_cheat_fresh = 1;
        ((nds_load_state_index)FUN_LOAD_STATE_INDEX)((void *)VAR_SYSTEM, slot, 0, 0, 0);
        return DR_CLOSE;
    case MI_RESTART: dm_reset = 1; return DR_CLOSE;
    case MI_EXIT: dm_reset = 2; return DR_CLOSE;
    case MI_DELLOCAL:
        dm_local_path(b, sizeof(b));
        unlink(b);
        dm_local = 0;
        dm_cfg_dirty = 0;
        dsm_say(dsm_v_tr("Done. The game uses the options of all games next time."));
        return DR_STAY;
    case MI_UPDATE:
        dm_up_asked = 1;
        if (dm_up == UP_CHECKING || dm_up == UP_GOT) return DR_STAY;
        if (dm_up == UP_DONE) { dsm_say(dsm_v_tr("Installed. It is used from the next time a game opens.")); return DR_STAY; }
        if (dm_up == UP_NEWER) { dm_up_news(); return DR_STAY; }
        if (dm_up_run("check " DSM_VERSION)) dm_up = UP_CHECKING;
        return DR_STAY;
    case MI_INSTALL:
        if (dm_up == UP_NEWER && dm_up_run("get")) { dm_up = UP_GOT; dm_up_pct = 0; }
        return DR_STAY;
    case MI_DEFAULTS:
        dm_defaults();
        dsm_say(dsm_v_tr("Done. All the options are as they came."));
        return DR_STAY;
    case MI_USER: {
        uint32_t *w = (uint32_t *)DS_CFG;
        n = (int)strlen(dsm_name);
        for (i = 0; i < 11; i++) w[i] = i < n && i < 10 ? (uint8_t)dsm_name[i] : 0;
        dm_cfg_dirty = 1;
        return DR_STAY;
    }
    case MI_BTN_RESET:
        for (i = 0; i < N_BTN; i++) dm_key_set(i, DM_CODE[i]);
        dm_cfg_dirty = 1;
        return DR_STAY;
    }
    return -1;
}

/* ---- cheats of a game that is not in the list as it is. DraStic looks for the game's code and a sum of the ROM's header; a
   translated or changed ROM has another sum, and it found nothing. Here the ones of the same game are taken then (the same
   region: it is in the code), and the menu says so. They all come turned off.
   load_cheat_listing (dir, code, sum) is called with the sum of the ones found. */
#define FUN_CHEAT_LISTING 0x080a2270u
static uint32_t dm_cheat_tramp[1024] __attribute__((aligned(4096)));
typedef struct { uint32_t code, sum, at, size; } dm_cheat_game;
static int dm_cheat_other;
/* Many codes change the game's own program. DraStic writes them in the memory but goes on running what it had translated
   before (it only looks at the parts it marked), so they worked only from the next start of the game. After the menu changes
   the codes, and after a state is loaded, all is translated again, once, right before the codes are written: the same calls
   DraStic does here when it sees that a code changed a marked part. */
#define FUN_PROCESS_CHEATS 0x080a1b9cu
static uint32_t dm_codes_tramp[1024] __attribute__((aligned(4096)));
static void dm_process_cheats(uint8_t *sys, uint8_t *set, uint32_t frame)
{
    if (dm_cheat_fresh) {
        uint8_t *cpu = sys + 0x1dad188u;
        dm_cheat_fresh = 0;
        if (*(uint32_t *)(set + 0x418)) {
            ((void (*)(uint8_t *, uint32_t))0x08027344)(cpu, ~0u);                                   /* cpu_block_flush */
            if (*(uint32_t *)(cpu + 0x2370)) {
                ((void (*)(uint8_t *))0x08027324)(cpu);                                              /* cpu_block_load_pc */
                *(uint32_t *)(cpu + 0x2370) =
                    ((uint32_t (*)(uint8_t *, uint32_t))0x08026940)(cpu, *(uint32_t *)(cpu + 0x2324)) + 8;   /* cpu_block_lookup_base */
            }
        }
    }
    ((void (*)(uint8_t *, uint8_t *, uint32_t))dm_codes_tramp)(sys, set, frame);
}
static int dm_rom_version(void)                /* the byte of the header; a zipped game: 0 */
{
    char cmd[2048] = {0};
    unsigned char h[32] = {0};
    int fd = open("/proc/self/cmdline", O_RDONLY), n, i, v = 0;
    if (fd < 0) return 0;
    n = read(fd, cmd, sizeof(cmd) - 1);
    close(fd);
    if (n < 2) return 0;
    for (i = n - 2; i > 0 && cmd[i - 1]; i--) ;                /* the last argument */
    n = (int)strlen(cmd + i);
    if (n < 4 || strcasecmp(cmd + i + n - 4, ".nds")) return 0;
    fd = open(cmd + i, O_RDONLY);
    if (fd < 0) return 0;
    if (read(fd, h, 32) == 32) v = h[0x1e];
    close(fd);
    return v;
}
static dm_cheat_game *dm_lookup_cheat(uint8_t *dir, uint32_t code, uint32_t sum)
{
    dm_cheat_game *g = *(dm_cheat_game **)(dir + 1024), *best = NULL;
    uint32_t n = *(uint32_t *)(dir + 1028), i;
    int top = -1, ver;
    FILE *f;
    dm_cheat_other = 0;
    if (!g) return NULL;
    for (i = 0; i < n; i++) if (g[i].code == code && g[i].sum == sum) return &g[i];
    f = fopen((const char *)dir, "rb");
    ver = dm_rom_version();
    for (i = 0; i < n; i++)
        if (g[i].code == code) {               /* more than one: by the name, the plain one of the ROM's version */
            char t[128] = {0};
            int s = 0;
            if (f && fseek(f, g[i].at, SEEK_SET) == 0 && fread(t, 1, sizeof(t) - 1, f)) {
                const char *v = strstr(t, "[v1.");
                s = (v ? v[4] - '0' : 0) == ver ? 4 : 0;
                if (v || !strchr(t, '[')) s += 2;
                if (strstr(t, "(U)")) s += 1;
            }
            if (s > top) { top = s; best = &g[i]; }
        }
    if (f) fclose(f);
    if (best) {
        dm_cheat_other = 1;
        printf(PREFIX"cheats: %08x is not in the list, the ones of the same game are used (%08x)\n", (unsigned)sum, (unsigned)best->sum);
    }
    return best;
}
static int dm_cheat_listing(uint8_t *dir, uint32_t code, uint32_t sum)
{
    dm_cheat_game *g = dm_lookup_cheat(dir, code, sum);
    return ((int (*)(uint8_t *, uint32_t, uint32_t))dm_cheat_tramp)(dir, code, g ? g->sum : sum);
}
static void dm_cheat_hook(void)
{
    uint32_t *at = (uint32_t *)FUN_CHEAT_LISTING;
    if (at[0] != 0xe16d42f4u || at[1] != 0xe3a0c000u) return;
    dm_cheat_tramp[0] = at[0];                 /* strd r4, r5, [sp, #-36]!; mov ip, #0 */
    dm_cheat_tramp[1] = at[1];
    dm_cheat_tramp[2] = 0xe51ff004u;           /* ldr pc, [pc, #-4] */
    dm_cheat_tramp[3] = FUN_CHEAT_LISTING + 8;
    if (mprotect(dm_cheat_tramp, 4096, PROT_READ | PROT_WRITE | PROT_EXEC)) return;
    __builtin___clear_cache((char *)dm_cheat_tramp, (char *)(dm_cheat_tramp + 4));
    detour_hook(FUN_CHEAT_LISTING, (intptr_t)dm_cheat_listing);
    at = (uint32_t *)FUN_PROCESS_CHEATS;
    if (at[0] != 0xe591c418u || at[1] != 0xe35c0000u) return;
    dm_codes_tramp[0] = at[0];                 /* ldr ip, [r1, #1048]; cmp ip, #0 */
    dm_codes_tramp[1] = at[1];
    dm_codes_tramp[2] = 0xe51ff004u;
    dm_codes_tramp[3] = FUN_PROCESS_CHEATS + 8;
    if (mprotect(dm_codes_tramp, 4096, PROT_READ | PROT_WRITE | PROT_EXEC)) return;
    __builtin___clear_cache((char *)dm_codes_tramp, (char *)(dm_codes_tramp + 4));
    detour_hook(FUN_PROCESS_CHEATS, (intptr_t)dm_process_cheats);
}
/* the ones of the list (usrcheat.dat) and the player's own (cheats/NAME.cht) */
static uint32_t dm_list_cheats(void) { return *(uint32_t *)(DS_SYS + 0x5d0) && *(uint32_t *)(DS_SYS + 0x5d4) ? *(uint32_t *)(DS_SYS + 0x5f0) : 0; }
static uint32_t dm_own_cheats(void) { return *(uint32_t *)(DS_SYS + 0x5bc) ? *(uint32_t *)(DS_SYS + 0x5c4) : 0; }
static int dm_no_cheats(void) { return !dm_list_cheats() && !dm_own_cheats(); }

/* ---- cheats: DraStic's list (cheats sorted by folder; a closed folder hides its cheats) */
typedef struct { const char *name, *note; uint32_t entries; uint8_t *open; uint8_t type; } dm_folder;
typedef struct { uint32_t *data; const char *name, *note; uint32_t len, folder; uint8_t *on; } dm_cheat;
static struct { void *p; int folder; } *dm_line;
static int dm_lines, dm_room;
static void dm_line_add(void *p, int folder)
{
    if (dm_lines < dm_room) {
        dm_line[dm_lines].p = p;
        dm_line[dm_lines++].folder = folder;
    }
}
static int dsm_v_other_cheats(void) { return dm_cheat_other; }
static int dsm_v_cheats(void)
{
    dm_cheat *c = *(dm_cheat **)(DS_SYS + 0x5e4), *own = *(dm_cheat **)(DS_SYS + 0x5bc);
    dm_folder *f = *(dm_folder **)(DS_SYS + 0x5e8);
    uint32_t nf = *(uint32_t *)(DS_SYS + 0x5ec), n = dm_list_cheats(), no = dm_own_cheats(), i, last = ~0u;
    if (!dm_line) {
        dm_room = (int)(n + nf + no + 1);
        dm_line = calloc(dm_room, sizeof(*dm_line));
    }
    dm_lines = 0;
    if (!dm_line) return 0;
    for (i = 0; i < no; i++) dm_line_add(&own[i], 0);
    for (i = 0; i < n; i++) {
        uint32_t k = c[i].folder;
        if (k != ~0u && k != last && k < nf) dm_line_add(&f[k], 1);
        last = k;
        if (k == ~0u || k >= nf || *f[k].open) dm_line_add(&c[i], 0);
    }
    return dm_lines;
}
static int dsm_v_cheat(int n, const char **name, const char **note, int *folder)
{
    if (n < 0 || n >= dm_lines) { *name = *note = ""; *folder = 0; return 0; }
    *folder = dm_line[n].folder;
    if (*folder) {
        dm_folder *f = dm_line[n].p;
        *name = f->name; *note = f->note;
        return *f->open;
    }
    *name = ((dm_cheat *)dm_line[n].p)->name; *note = ((dm_cheat *)dm_line[n].p)->note;
    if (!*note) *note = "";
    return *((dm_cheat *)dm_line[n].p)->on;
}
static int dm_cheat_flip(int k)
{
    if (k < 0 || k >= dm_lines) return 0;
    if (dm_line[k].folder) *((dm_folder *)dm_line[k].p)->open ^= 1;
    else { *((dm_cheat *)dm_line[k].p)->on ^= 1; dm_cheat_dirty |= k < (int)dm_own_cheats() ? 2 : 1; }
    return 1;
}

/* ---- pictures and the rest */
static const unsigned short *dsm_v_shot(int slot, int i)
{
    int n;
    if (slot < 0) return dm_game[i];
    if (slot != dm_shot_slot && (!dm_shot_go || DM_WRITING(slot))) {
        dm_shot_want = 1;
        return NULL;
    }
    if (slot != dm_shot_slot) {                /* once per slot */
        dm_shot_slot = slot;
        dm_shot_ok = 0;
        for (n = 0; n < 60 && savestate_busy; n++) usleep(50000);
        if (dm_shot[0] && dm_shot[1] && dm_state_time(slot)) {
            memset(dm_shot[0], 0, 0x18000);
            memset(dm_shot[1], 0, 0x18000);
            ((nds_load_state_index)FUN_LOAD_STATE_INDEX)((void *)VAR_SYSTEM, slot, dm_shot[0], dm_shot[1], 1);
            dm_shot_ok = 1;
        }
    }
    return dm_shot_ok ? dm_shot[i] : NULL;
}
static int dsm_v_wait(void) { return dm_shot_want; }
static void dsm_v_slot(int slot, char *o, int n)
{
    time_t t = dm_state_time(slot);
    struct tm *m;
    o[0] = 0;
    if (t && (m = localtime(&t))) snprintf(o, n, "%02d/%02d/%02d  %02d:%02d", m->tm_mday, m->tm_mon + 1, m->tm_year % 100, m->tm_hour, m->tm_min);
}
static int dsm_v_num(int id) { int lo, hi; return dm_get(id, &lo, &hi); }
static void dsm_v_status(char *l, int ls, char *c, int cs, int *bat)
{
    time_t t = time(NULL);
    struct tm *m = localtime(&t);
    FILE *f = fopen("/tmp/percBat", "r");
    snprintf(l, ls, "%s", DS_NAME);
    snprintf(c, cs, "%02d:%02d", m ? m->tm_hour : 0, m ? m->tm_min : 0);
    *bat = -1;
    if (f) {
        if (fscanf(f, "%d", bat) != 1 || *bat > 100) *bat = *bat == 500 ? 100 : -1;     /* 500: OnionOS's "charging" */
        fclose(f);
    }
}
/* letters outside the ones that come made (Chinese...): the layer's font, kept once drawn */
static int dsm_v_other(unsigned int cp, int font, const unsigned char **px, int *w, int *h, int *l, int *t, int *adv, int *stride)
{
    static struct { unsigned int cp; int w, h; unsigned char *px; } tab[256];
    unsigned int k = (cp * 2654435761u) >> 24, i;
    char s[5] = {0};
    if (!nds.font || cp < 0x80) return 0;
    for (i = 0; i < 256 && tab[(k + i) & 255].cp && tab[(k + i) & 255].cp != cp; i++) ;
    if (i == 256) return 0;
    k = (k + i) & 255;
    if (!tab[k].cp) {
        SDL_Color col = { 255, 255, 255, 255 };
        SDL_Surface *g;
        int x, y;
        if (cp < 0x800) { s[0] = 0xc0 | cp >> 6; s[1] = 0x80 | (cp & 63); }
        else if (cp < 0x10000) { s[0] = 0xe0 | cp >> 12; s[1] = 0x80 | (cp >> 6 & 63); s[2] = 0x80 | (cp & 63); }
        else return 0;
        g = TTF_RenderUTF8_Blended(nds.font, s, col);
        if (!g) return 0;
        tab[k].px = malloc(g->w * g->h);
        if (!tab[k].px) { SDL_FreeSurface(g); return 0; }
        for (y = 0; y < g->h; y++)
            for (x = 0; x < g->w; x++) tab[k].px[y * g->w + x] = ((uint8_t *)g->pixels)[y * g->pitch + x * 4 + 3];
        tab[k].w = g->w; tab[k].h = g->h; tab[k].cp = cp;
        SDL_FreeSurface(g);
    }
    *px = tab[k].px; *w = tab[k].w; *h = tab[k].h; *l = 0; *stride = tab[k].w; *adv = tab[k].w * 16;
    *t = (dsm_font[font].h - tab[k].h) / 2;
    return 1;
}
static uint32_t dm_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint32_t)(ts.tv_sec * 1000 + ts.tv_nsec / 1000000);
}
static void dm_show(void)
{
    SDL_Rect r = { 0, 0, FB_W, FB_H };
    dsm_draw();
    GFX_Copy(dsm_px, r, r, FB_W * 4, 0, E_MI_GFX_ROTATE_180);
    GFX_Flip();
}
static uint8_t dm_orig[8];
static void dm_drastic_menu(void *system, uint32_t file_dialog);
static void dm_hook(int on)
{
    if (on) {
        memcpy(dm_orig, (void *)FUN_MENU, 8);
        detour_hook(FUN_MENU, (intptr_t)dm_drastic_menu);
    } else {
        memcpy((void *)FUN_MENU, dm_orig, 8);
    }
    __builtin___clear_cache((char *)FUN_MENU, (char *)FUN_MENU + 8);
}
/* in the place of DraStic's menu() */
static void dm_drastic_menu(void *system, uint32_t file_dialog)
{
    static const struct { uint8_t bit, key; } K[] = {
        { MYKEY_UP, DK_UP }, { MYKEY_DOWN, DK_DOWN }, { MYKEY_LEFT, DK_LEFT }, { MYKEY_RIGHT, DK_RIGHT }, { MYKEY_A, DK_A }, { MYKEY_B, DK_B },
        { MYKEY_X, DK_X }, { MYKEY_L1, DK_L }, { MYKEY_R1, DK_R }, { MYKEY_L2, DK_L }, { MYKEY_R2, DK_R }
    };
    uint32_t prev, now, t0, rep = 0, rep_key = 0, last, m, idle, polled = 0, draws = 0, spent = 0;
    int i, r = DR_STAY, dirty = 1, menu_down = 0;
    char b[MAX_PATH * 2];

    if (file_dialog || !DS_NAME[0]) {          /* no game: DraStic's own, to choose one */
        dm_hook(0);
        ((void (*)(void *, uint32_t))FUN_MENU)(system, file_dialog);
        dm_hook(1);
        return;
    }
    for (i = 0; i < 100 && nds.update_screen; i++) usleep(1000);
    nds.menu.enable = 1;
    dsm_w = FB_W;
    dsm_h = FB_H;
    if (!dsm_px) dsm_px = malloc(FB_W * FB_H * 4);
    for (i = 0; i < 2; i++) {
        dm_game[i] = malloc(0x18000);
        dm_shot[i] = malloc(0x18000);
        if (dm_game[i]) ((nds_screen_copy16)FUN_SCREEN_COPY16)(dm_game[i], i);
    }
    dm_shot_slot = -1;
    dm_cfg_dirty = dm_cheat_dirty = dm_reset = 0;
    dm_local_path(b, sizeof(b));
    dm_local = dm_exists(b);
    if (dsfast_clock) dsfast_clock(0, 0);
    dm_clock = dm_clock0 = get_cpuclock();
    if (DS_C(C_SLOT) > 9) DS_C(C_SLOT) = 0;
    dsm_pg = dsm_sub = dsm_ask = 0;
    dsm_sel[0] = 0;
    dsm_msg[0] = 0;
    while (mmiyoo_press()) ;
    prev = mmiyoo_keys();
    idle = last = dm_ms();
    if (dm_up == UP_NONE && dm_wifi() && access(UPD_W "/asked", F_OK)) dm_up_run("check " DSM_VERSION " auto");   /* once each time the console is on */
    while (r == DR_STAY && dsm_px) {
        if (dirty) {
            t0 = dm_ms();
            dm_shot_want = 0;
            dm_show();
            dm_shot_go = dirty = 0;
            draws++;
            spent += dm_ms() - t0;
        }
        usleep(3000);
        now = mmiyoo_keys();
        t0 = dm_ms();
        while (r == DR_STAY && (m = mmiyoo_press())) {           /* every press counts, also the ones that came while drawing */
            for (i = 0; i < (int)(sizeof(K) / sizeof(K[0])) && r == DR_STAY; i++)
                if (m & (1u << K[i].bit)) {
                    r = dsm_key(K[i].key);
                    rep_key = 1u << K[i].bit;
                    rep = t0 + 320;
                }
            if (m & (1u << MYKEY_MENU)) menu_down = 1;
            idle = t0;
            dirty = 1;
        }
        for (i = 0; i < (int)(sizeof(K) / sizeof(K[0])) && r == DR_STAY; i++) {
            m = 1u << K[i].bit;
            if ((now & m) && rep_key == m && K[i].key <= DK_RIGHT && (int32_t)(t0 - rep) >= 0) {
                rep = t0 + 65;
                r = dsm_key(K[i].key);
                idle = t0;
                dirty = 1;
            }
        }
        if (menu_down && ((prev & ~now) & (1u << MYKEY_MENU))) r = DR_CLOSE;   /* a click on MENU (not the one that opened it) */
        if ((prev & ~now) & rep_key) rep_key = 0;
        if (dm_shot_want && !dirty && t0 - idle > 200 && !DM_WRITING(dm_saving)) dm_shot_go = dirty = 1;
        if (t0 - polled > 250) {                                 /* the update */
            polled = t0;
            if (dm_up_poll()) dirty = 1;
        }
        if (prev == now && t0 - last > 5000) {                   /* the clock */
            last = t0;
            dirty = 1;
        }
        prev = now;
        if (mmiyoo_exit_wanted()) {                              /* the system (MENU, GameSwitcher) asks to close */
            dm_reset = 2;
            r = DR_CLOSE;
        }
    }
    printf(PREFIX"menu: %u pictures, %u ms in all\n", (unsigned)draws, (unsigned)spent);
    if (dm_clock != dm_clock0) set_cpuclock(dm_clock);
    if (dm_cheat_dirty) {
        if (dm_cheat_dirty & 1) ((void (*)(uint32_t))0x080a3290)(DS_CARD + 0x14);                    /* update_cheat_listing */
        if (dm_cheat_dirty & 2) ((void (*)(uint32_t, uint32_t))0x080a2d10)(DS_CARD + 0x14, DS_SYS);  /* save_custom_cheats */
        ((void (*)(uint32_t))0x080a2120)(DS_CARD + 0x14);        /* set_active_cheats */
        dm_cheat_fresh = 1;
    }
    if (dm_cfg_dirty) {
        if (dm_local) snprintf(b, sizeof(b), "%s.cfg", DS_NAME);
        ((void (*)(uint32_t, const char *, uint32_t))0x08097d48)(DS_SYS, dm_local ? b : "drastic.cfg", dm_local);   /* save_config_file */
    }
    free(dm_line);
    dm_line = NULL;
    for (i = 0; i < 2; i++) {
        free(dm_shot[i]);
        dm_shot[i] = NULL;
    }
    /* as DraStic does when its menu closes */
    ((void (*)(uint32_t, uint32_t))0x080a65d0)(DS_SYS + 0x1566000, 0);     /* audio_revert_pause_state */
    ((void (*)(void))0x080a9328)();                                        /* clear_gui_actions */
    ((void (*)(uint32_t))0x08097320)(DS_CFG);                              /* config_update_settings */
    ((nds_set_screen_menu_off)FUN_SET_SCREEN_MENU_OFF)();
    mmiyoo_keys_clear();
    need_reload_bg = RELOAD_BG_COUNT;
    nds.menu.enable = 0;
    if (dm_reset == 2) ((void (*)(uint32_t))FUN_QUIT)(DS_SYS);             /* does not come back */
    if (dm_reset == 1) ((void (*)(uint32_t))0x08007798)(DS_SYS);           /* reset_system */
    for (i = 0; i < 2; i++) {
        free(dm_game[i]);
        dm_game[i] = NULL;
    }
    if (dm_reset == 1) ((void (*)(uint32_t, int))0x08003dbc)(DS_SYS + 0x2aeacc0, 0);   /* longjmp to its main loop */
}
