/* The menu: one for everything (it replaces DraStic's own, MENU+SELECT, and the SDL layer's, MENU+START).
   Drawing and navigation only, with no library: the values and what each option does come from the functions dsm_v_*
   (SDL_dsmenu_mmiyoo.h on the device; onion/bench/dsmenu_sim.c draws it to a picture on a computer).
   It is drawn only when something changes, on normal memory with letters made beforehand, so it answers at once.
   Looks: squared paper, two screens on the right and the player's favourite colour, as the DS's own menu has it. */
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include "dsmenu_font.h"

enum { DK_UP, DK_DOWN, DK_LEFT, DK_RIGHT, DK_A, DK_B, DK_X, DK_L, DK_R };
enum { DR_STAY, DR_CLOSE };
enum {
    MI_NONE, MI_CONTINUE, MI_SAVE, MI_LOAD, MI_RESTART, MI_CHEATS, MI_KEYS, MI_EXIT,
    MI_LAYOUT, MI_ALT, MI_SWAP, MI_FILTER, MI_SMALLSIZE, MI_ALPHA, MI_BORDER, MI_POSITION, MI_OVERLAY, MI_WALL, MI_SHOWSPEED,
    MI_HIRES, MI_SMALLHI, MI_EDGES, MI_THREAD3D, MI_FIX2D,
    MI_SKIPTYPE, MI_SKIPVAL, MI_CPU, MI_AUTOCLK, MI_FF, MI_SPEED,
    MI_ROTATE, MI_HOTKEY, MI_SWAPL, MI_SWAPR, MI_PENSCREEN, MI_PENX, MI_PENY, MI_PENSLOW, MI_PENACC, MI_PENIMG, MI_MIRROR, MI_BUTTONS,
    MI_APPLY, MI_DELLOCAL, MI_LANG, MI_SOUND, MI_COMPRESS, MI_SNAPSHOT, MI_BACKUP, MI_CHEATSON, MI_UNZIP,
    MI_AUTOSAVE, MI_DEFAULTS, MI_UPDATE, MI_INSTALL, MI_VERSION, MI_USER, MI_DSLANG, MI_COLOR, MI_BMONTH, MI_BDAY,
    MI_BTN_RESET, MI_BTN0,                      /* MI_BTN0 + n: button n */
    MI_CHEAT0 = 1000                            /* + n: line n of the cheats */
};
typedef struct { short id; const char *label, *help; } dsm_item;

/* ---- given by the platform */
static const char *dsm_v_tr(const char *s);               /* translation */
static int dsm_v_hidden(int id);                          /* not shown now */
static int dsm_v_disabled(int id);                        /* shown in grey: does nothing now */
static void dsm_v_text(int id, char *out, int size);      /* the value ("" = none) */
static int dsm_v_step(int id, int dir);                   /* left / right: 1 = changed */
static int dsm_v_ends(int id);                            /* bit 0: no more to the left, bit 1: to the right */
static int dsm_v_action(int id);                          /* A: DR_* or -1 = nothing to do */
static int dsm_v_cheats(void);                            /* how many lines */
static int dsm_v_other_cheats(void);                      /* they are of another version of the game */
static int dsm_v_cheat(int n, const char **name, const char **note, int *folder);   /* 1 on, 0 off */
static const unsigned short *dsm_v_shot(int slot, int screen);    /* 256x192 RGB565 or 0 */
static int dsm_v_wait(void);                              /* the picture is still to be read */
static void dsm_v_slot(int slot, char *out, int size);    /* date of the state, "" = empty */
static int dsm_v_num(int id);                             /* the value as a number (layout, slot, colour...) */
static void dsm_v_status(char *left, int ls, char *clock, int cs, int *battery);
static int dsm_v_other(unsigned int cp, int font, const unsigned char **px, int *w, int *h, int *l, int *t, int *adv, int *stride);

/* ---- the picture */
static unsigned int *dsm_px;
static int dsm_w, dsm_h;
#define RGB(r, g, b) (0xff000000u | (unsigned)(r) << 16 | (unsigned)(g) << 8 | (unsigned)(b))
static unsigned int dsm_mix(unsigned int a, unsigned int b, int k)      /* k/16 of b */
{
    unsigned int rb = ((a & 0xff00ff) * (16 - k) + (b & 0xff00ff) * k) >> 4, g = ((a & 0xff00) * (16 - k) + (b & 0xff00) * k) >> 4;
    return 0xff000000u | (rb & 0xff00ff) | (g & 0xff00);
}
static void dsm_fill(int x, int y, int w, int h, unsigned int c)
{
    int i, j;
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > dsm_w) w = dsm_w - x;
    if (y + h > dsm_h) h = dsm_h - y;
    for (j = 0; j < h; j++) {
        unsigned int *p = dsm_px + (y + j) * dsm_w + x;
        for (i = 0; i < w; i++) p[i] = c;
    }
}
static void dsm_dot(int x, int y, unsigned int c, int k)
{
    if (k > 0 && x >= 0 && y >= 0 && x < dsm_w && y < dsm_h) {
        unsigned int *p = dsm_px + y * dsm_w + x;
        *p = k >= 16 ? c : dsm_mix(*p, c, k);
    }
}
/* how much of the pixel is inside a circle of radius r (in 1/16), dx and dy from its middle to the pixel's, in halves */
static int dsm_in(int dx, int dy, int r)
{
    int d = dx * dx + dy * dy, a = 2 * r - 1, b = 2 * r + 1;     /* half pixels */
    return d <= a * a ? 16 : d >= b * b ? 0 : 16 * (b * b - d) / (b * b - a * a);
}
static void dsm_round(int x, int y, int w, int h, int r, unsigned int c)
{
    int i, j;
    dsm_fill(x + r, y, w - 2 * r, h, c);
    dsm_fill(x, y + r, r, h - 2 * r, c);
    dsm_fill(x + w - r, y + r, r, h - 2 * r, c);
    for (j = 0; j < r; j++)
        for (i = 0; i < r; i++) {
            int k = dsm_in(2 * (r - i) - 1, 2 * (r - j) - 1, r);
            dsm_dot(x + i, y + j, c, k);
            dsm_dot(x + w - 1 - i, y + j, c, k);
            dsm_dot(x + i, y + h - 1 - j, c, k);
            dsm_dot(x + w - 1 - i, y + h - 1 - j, c, k);
        }
}
static void dsm_box(int x, int y, int w, int h, int r, unsigned int edge, unsigned int in)
{
    dsm_round(x, y, w, h, r, edge);
    dsm_round(x + 2, y + 2, w - 4, h - 4, r - 2, in);
}
/* a triangle pointing left (-1) or right (1) */
static void dsm_arrow(int x, int cy, int s, int dir, unsigned int c)
{
    int i;
    for (i = 0; i < s; i++) {
        int half = dir > 0 ? s - 1 - i : i;
        dsm_fill(x + i, cy - half, 1, 2 * half + 1, c);
    }
}
enum { DF_S, DF_M, DF_B };
static const struct { const unsigned char *px; const dsm_glyph *g; int h; } dsm_font[3] = {
    { dsm_s_px, dsm_s_g, DSM_S_H }, { dsm_m_px, dsm_m_g, DSM_M_H }, { dsm_b_px, dsm_b_g, DSM_B_H }
};
static unsigned int dsm_utf8(const char **s)
{
    const unsigned char *p = (const unsigned char *)*s;
    unsigned int c = *p++;
    int n = c >= 0xf0 ? 3 : c >= 0xe0 ? 2 : c >= 0xc0 ? 1 : 0;
    if (n) {
        c &= 0x3f >> n;
        while (n-- && (*p & 0xc0) == 0x80) c = c << 6 | (*p++ & 0x3f);
    }
    *s = (const char *)p;
    return c;
}
static int dsm_index(unsigned int c)
{
    return c >= 0x20 && c < 0x7f ? (int)c - 0x20 : c >= 0xa0 && c < 0x100 ? (int)c - 0xa0 + 95 : c == 0x2026 ? 191 : -1;
}
/* draws (or only measures, c = 0) up to max pixels wide (0 = no limit; what does not fit ends in "..."); the width */
static int dsm_text(int f, int x, int y, const char *s, unsigned int c, int max)
{
    int adv = 0, total = 0;     /* 1/16 */
    if (max) {
        total = dsm_text(f, 0, 0, s, 0, 0);
        max = total <= max ? 0 : max * 16 - dsm_font[f].g[191].adv;
    }
    while (*s) {
        unsigned int cp = dsm_utf8(&s);
        int k = dsm_index(cp), w, h, l, t, a, st = 0, i, j;
        const unsigned char *p;
        if (k < 0) {
            if (!dsm_v_other(cp, f, &p, &w, &h, &l, &t, &a, &st)) {
                k = '?' - 0x20;
                st = 0;
            }
        }
        if (k >= 0) {
            const dsm_glyph *g = &dsm_font[f].g[k];
            p = dsm_font[f].px + g->off; w = g->w; h = g->h; l = g->l; t = g->t; a = g->adv;
        }
        if (max && adv + a > max) {
            s = "\xe2\x80\xa6";
            max = 0;
            continue;
        }
        if (c)
            for (j = 0; j < h; j++)
                for (i = 0; i < w; i++) {
                    int v = st ? p[j * st + i] >> 4 : p[j * ((w + 1) >> 1) + (i >> 1)] >> ((i & 1) * 4) & 15;
                    if (v) dsm_dot(x + (adv >> 4) + l + i, y + t + j, c, v + (v > 7));
                }
        adv += a;
    }
    return (adv + 15) >> 4;
}
static int dsm_tw(int f, const char *s) { return dsm_text(f, 0, 0, s, 0, 0); }
static void dsm_shot(const unsigned short *s, int x, int y, int w, int h)
{
    int i, j;
    for (j = 0; j < h; j++) {
        const unsigned short *q = s + (j * 192 / h) * 256;
        unsigned int *p = dsm_px + (y + j) * dsm_w + x;
        for (i = 0; i < w; i++) {
            unsigned int v = q[i * 256 / w];
            p[i] = RGB((v >> 11) << 3 | (v >> 13), (v >> 5 & 63) << 2 | (v >> 9 & 3), (v & 31) << 3 | (v >> 2 & 7));
        }
    }
}

/* ---- the options */
#define N_PAGES 6
static const dsm_item pg_game[] = {
    { MI_CONTINUE, "Continue", "Back to the game." },
    { MI_SAVE, "Save state", "Left and right choose the slot, A saves the game as it is now." },
    { MI_LOAD, "Load state", "Left and right choose the slot, A goes back to that moment." },
    { MI_RESTART, "Restart game", "Starts the game from the beginning. What was not saved is lost." },
    { MI_CHEATS, "Cheats", "Save a state first: they can cause faults in the game. Put your own in Emu/NDS/cheats/ROM name.cht" },
    { MI_KEYS, "Shortcuts", "Everything that can be done with the buttons during the game." },
    { MI_EXIT, "Exit", "Closes DraStic. The game continues from here next time." }, { 0, 0, 0 } };
static const dsm_item pg_screen[] = {
    { MI_LAYOUT, "Layout", "How the two screens are placed. MENU+Left and MENU+Right change it in the game." },
    { MI_ALT, "Second layout", "MENU+A switches between this layout and the one above." },
    { MI_SWAP, "Swap screens", "Which of the two screens takes the main place. In the game: R2, or the button chosen in Controls, Buttons." },
    { MI_FILTER, "Filter", "For 3D in low resolution: Blur is soft, Pixel shows sharp squares. In high resolution it is always soft. Also MENU+B." },
    { MI_SMALLSIZE, "Small screen size", "For the layouts with the small screen over the big one." },
    { MI_ALPHA, "Small screen opacity", "For the layouts with the small screen over the big one." },
    { MI_BORDER, "Small screen border", "For the layouts with the small screen over the big one." },
    { MI_POSITION, "Small screen corner", "For the layouts with the small screen over the big one." },
    { MI_OVERLAY, "Overlay", "A picture over the screens, like a grid. It takes a lot of speed." },
    { MI_WALL, "Wallpaper", "The picture around the screens. Also MENU+Y." },
    { MI_SHOWSPEED, "Show speed", "Speed and frames per second in the corner." }, { 0, 0, 0 } };
static const dsm_item pg_3d[] = {
    { MI_HIRES, "High-resolution 3D", "3D drawn with 4 times the pixels: much sharper. A few scenes may slow down a little." },
    { MI_SMALLHI, "Second screen", "In high resolution, the other screen in a corner. It takes some speed: only for the lighter games." },
    { MI_EDGES, "Outlines", "The dark lines some games draw around objects. Off is a little faster." },
    { MI_THREAD3D, "3D on both cores", "Keep it on: without it the 3D is much slower." },
    { MI_FIX2D, "Keep the 3D screen", "Only for games whose 3D flickers from one screen to the other. Leave it off in the others." }, { 0, 0, 0 } };
static const dsm_item pg_speed[] = {
    { MI_SKIPTYPE, "Frameskip", "Automatic is the best for most games: it skips a frame only when the game falls behind." },
    { MI_SKIPVAL, "Frames to skip", "Automatic: never skips more than this in a row. Manual: always skips this many." },
    { MI_CPU, "CPU clock", "Higher is faster and uses more battery. Too high can freeze some consoles." },
    { MI_AUTOCLK, "Automatic clock", "Goes below the CPU clock above when the game has time to spare: less heat and battery use." },
    { MI_FF, "Fast forward", "How many frames are skipped during fast forward (MENU+R): more is faster." },
    { MI_SPEED, "Speed limit", "Normal is the speed of the real DS. The others make the whole game slower or faster." }, { 0, 0, 0 } };
static const dsm_item pg_ctrl[] = {
    { MI_BUTTONS, "Buttons", "Choose the button of the console for each DS button, for the stylus and to swap the screens." },
    { MI_HOTKEY, "Shortcut button", "The button to hold for the shortcuts: this menu, layout, fast forward..." },
    { MI_ROTATE, "Turn the buttons", "For the layouts with the console held on its side." },
    { MI_SWAPL, "Swap L and L2", "L does the job of L2, and L2 the job of L." },
    { MI_SWAPR, "Swap R and R2", "R does the job of R2, and R2 the job of R." },
    { MI_PENSCREEN, "Stylus on", "The screen that the stylus touches. L2, or the button chosen in Buttons, turns it on and off." },
    { MI_PENX, "Stylus speed, sideways", "The normal speed, without R." },
    { MI_PENY, "Stylus speed, up and down", "The normal speed, without R." },
    { MI_PENSLOW, "Stylus slow speed", "While R is held, to aim at small things: how much of the normal speed." },
    { MI_PENACC, "Stylus acceleration", "How soon it reaches the normal speed: low is better to aim, high answers at once. No effect with R." },
    { MI_PENIMG, "Stylus picture", "Also MENU+Y with the stylus in use." },
    { MI_MIRROR, "Mirror the touch", "Left becomes right on the touch screen." }, { 0, 0, 0 } };
static const dsm_item pg_sys[] = {
    { MI_APPLY, "Keep changes for", "Changes in the 3D, Speed and System pages: for all games, or only for this one." },
    { MI_DELLOCAL, "Forget this game's own", "Erases the options kept only for this game. Next time it uses those of all games." },
    { MI_DEFAULTS, "All options as they came", "Every option of this menu and the buttons go back. Your saves, the menu language and the DS user stay." },
    { MI_AUTOSAVE, "Save by itself", "Saves as you play, in the state that opens next time: if the battery ends, little is lost." },
    { MI_LANG, "Menu language", "" },
    { MI_SOUND, "Sound", "" },
    { MI_CHEATSON, "Cheats", "Turns all the cheats on or off." },
    { MI_COMPRESS, "Compress states", "Smaller files, a little slower to save." },
    { MI_SNAPSHOT, "Pictures in states", "Keeps the picture shown in Save state and Load state." },
    { MI_BACKUP, "Game save in states", "Loading a state also puts back the game's own save of that moment, over the newer one." },
    { MI_UNZIP, "Unzip games", "Keeps zipped games unzipped on the card: they open faster and take more room." },
    { MI_USER, "DS: user name", "The name the games see. A to change it." },
    { MI_DSLANG, "DS: language", "The language the games start in. Restart the game to see it." },
    { MI_COLOR, "DS: favourite colour", "The games see it, and it is the colour of this menu." },
    { MI_BMONTH, "DS: birthday, month", "" },
    { MI_BDAY, "DS: birthday, day", "" },
    { MI_UPDATE, "Check for updates", "Looks for a new version over Wi-Fi. Nothing is installed before you say so." },
    { MI_VERSION, "Version", "github.com/cacuracaptors/drastic-onion" }, { 0, 0, 0 } };
static const struct { const char *name; const dsm_item *it; } dsm_page[N_PAGES] = {
    { "Game", pg_game }, { "Screen", pg_screen }, { "3D", pg_3d }, { "Speed", pg_speed }, { "Controls", pg_ctrl }, { "System", pg_sys }
};
/* the lines of Controls, Buttons: the 12 buttons of the DS and 2 things of the emulator; and the buttons of the console they can be on */
static const char *dsm_btn[] = { "Up", "Down", "Left", "Right", "A", "B", "X", "Y", "L", "R", "Start", "Select", "Stylus", "Swap screens" };
static const char *dsm_keyn[] = { "Up", "Down", "Left", "Right", "A", "B", "X", "Y", "L", "R", "Start", "Select", "L2", "R2" };
#define N_DSBTN 12
#define N_BTN 14
#define BTN_STYLUS 12
#define BTN_SWAP 13

/* ---- where we are */
enum { SUB_NONE, SUB_CHEATS, SUB_BUTTONS, SUB_NAME, SUB_NEWS, SUB_KEYS };
static int dsm_pg, dsm_sel[N_PAGES], dsm_top[N_PAGES], dsm_sub, dsm_ssel, dsm_stop, dsm_ask, dsm_npos;
static char dsm_msg[200], dsm_name[11];
static int dsm_list(dsm_item *o)         /* the lines of what is on the screen */
{
    int n = 0, i;
    if (dsm_sub == SUB_CHEATS)
        return dsm_v_cheats();
    if (dsm_sub == SUB_BUTTONS) {
        for (i = 0; i <= N_BTN; i++)
            if (o) {
                o[i].id = (short)(i < N_BTN ? MI_BTN0 + i : MI_BTN_RESET);
                o[i].label = i < N_BTN ? dsm_btn[i] : "Back to the usual ones";
                o[i].help = i < N_DSBTN ? "Left and right choose the button of the console." : i == BTN_STYLUS ? "Turns the stylus on and off. Any button but the D-pad and A, which the stylus uses." :
                            i == BTN_SWAP ? "Changes which screen takes the main place. Any button but the D-pad and A, which the stylus uses." : "";
            }
        return N_BTN + 1;
    }
    for (i = 0; dsm_page[dsm_pg].it[i].id; i++)
        if (!dsm_v_hidden(dsm_page[dsm_pg].it[i].id)) {
            if (o) o[n] = dsm_page[dsm_pg].it[i];
            n++;
        }
    return n;
}
/* what is new in the version found: the text of the release, cut in lines of the width of the window */
static char dsm_news[24000];
static int dsm_nline, dsm_ntop, dsm_line[600];
/* the shortcuts: # is the shortcut button (MENU or SELECT), < > are L and L2, { } R and R2 (they can be swapped); a line
   without buttons is a title */
static const struct { const char *keys, *what; } dsm_short[] = {
    { "# + START", "This menu" }, { "# + Left, Right", "Changes the layout" }, { "# + A", "The second layout" },
    { "# + B", "Filter: Blur or Pixel" }, { "# + Y", "Wallpaper, if there is no overlay" }, { "# + {", "Fast forward, on and off" },
    { "# + }", "Saves, in the slot chosen" }, { "# + >", "Loads, from the slot chosen" }, { "# + <", "Closes DraStic" },
    { "}", "Swaps the two screens" }, { ">", "Stylus, on and off" },
    { "", "With the stylus" },
    { "D-pad", "Moves it" }, { "A", "Touches the screen" }, { "{", "Held: moves it slowly" },
    { "# + Up, Down", "The screen it touches" }, { "# + Y", "Changes its picture" }
};
#define N_SHORT ((int)(sizeof dsm_short / sizeof dsm_short[0]))
static void dsm_short_keys(int i, char *o, int n)
{
    int sl = dsm_v_num(MI_SWAPL), sr = dsm_v_num(MI_SWAPR), k = 0;
    const char *p = dsm_short[i].keys;
    if (!p[1] && (*p == '}' || *p == '>')) {           /* these two can be on any button */
        char b[32];
        dsm_v_text(MI_BTN0 + (*p == '}' ? BTN_SWAP : BTN_STYLUS), b, sizeof b);
        snprintf(o, n, "%s", !strcmp(b, "L2") ? (sl ? "L" : "L2") : !strcmp(b, "R2") ? (sr ? "R" : "R2") : !strcmp(b, "L") ? (sl ? "L2" : "L") : !strcmp(b, "R") ? (sr ? "R2" : "R") : b);
        return;
    }
    if (*p == '#') {
        k = snprintf(o, n, "%s + ", dsm_v_num(MI_HOTKEY) ? "SELECT" : i ? "MENU" : "MENU + SELECT, MENU");
        p += 4;
    }
    snprintf(o + k, n - k, "%s", *p == '<' ? (sl ? "L2" : "L") : *p == '>' ? (sl ? "L" : "L2") : *p == '{' ? (sr ? "R2" : "R") :
             *p == '}' ? (sr ? "R" : "R2") : dsm_v_tr(p));
}
static int dsm_nvis(void) { return (dsm_h - 72 - 8 - 92 - 46) / 30; }
static void dsm_news_open(const char *text)
{
    int max = dsm_w - 28 - 44, i = 0, start = 0, cut = -1;
    snprintf(dsm_news, sizeof dsm_news, "%s", text);
    dsm_nline = dsm_ntop = 0;
    while (dsm_nline < 600) {
        char c = dsm_news[i];
        if (c == ' ' || c == '\n' || !c) {
            dsm_news[i] = 0;
            if (dsm_tw(DF_M, dsm_news + start) > max && cut >= 0) {     /* the last space that fits ends the line */
                dsm_news[i] = c;
                dsm_news[cut] = 0;
                dsm_line[dsm_nline++] = start;
                i = start = cut + 1;
                cut = -1;
                continue;
            }
            if (c != ' ') {
                dsm_line[dsm_nline++] = start;
                start = i + 1;
                cut = -1;
                if (!c) break;
            } else {
                dsm_news[i] = c;
                cut = i;
            }
        }
        i++;
    }
    dsm_sub = SUB_NEWS;
}
static void dsm_say(const char *s) { snprintf(dsm_msg, sizeof dsm_msg, "%s", s); }

/* the DS's 16 favourite colours, in its order, dark enough for white letters */
static unsigned int dsm_accent(void)
{
    static const unsigned int c[16] = {
        RGB(86, 112, 138), RGB(150, 82, 40), RGB(208, 48, 56), RGB(206, 84, 142), RGB(214, 106, 24), RGB(176, 138, 0),
        RGB(112, 142, 16), RGB(36, 140, 40), RGB(24, 122, 66), RGB(22, 142, 108), RGB(18, 132, 184), RGB(30, 92, 200),
        RGB(30, 52, 138), RGB(112, 60, 176), RGB(160, 56, 178), RGB(188, 36, 110)
    };
    return c[dsm_v_num(MI_COLOR) & 15];
}
#define INK RGB(44, 52, 62)
#define SOFT RGB(108, 120, 134)
#define PALE RGB(168, 178, 190)
#define WHITE RGB(255, 255, 255)

/* a key drawn as a small round badge; its width */
static int dsm_badge(int x, int cy, const char *s, unsigned int c)
{
    int w = dsm_tw(DF_S, s), b = w + 12 < 22 ? 22 : w + 12;
    dsm_round(x, cy - 11, b, 22, 11, c);
    dsm_text(DF_S, x + (b - w) / 2, cy - 12, s, WHITE, 0);
    return b;
}
/* the two screens on the right */
static void dsm_screens(int x, int y, int w, int id, unsigned int acc)
{
    int sw = 184, sh = 138, sx = x + (w - sw) / 2, y0 = y + 6, y1 = y + 6 + sh + 12, i;
    unsigned int shell = RGB(206, 214, 222), dark = RGB(38, 44, 52);
    char b[48];
    dsm_box(x, y, w, 2 * sh + 24, 14, RGB(178, 188, 198), shell);
    dsm_fill(x + 2, y + sh + 9, w - 4, 2, RGB(178, 188, 198));             /* the hinge */
    dsm_fill(x + 2, y + sh + 13, w - 4, 2, RGB(236, 240, 244));
    dsm_round(sx - 3, y0 - 3 + 3, sw + 6, sh, 4, dark);
    dsm_round(sx - 3, y1 - 3 + 3, sw + 6, sh, 4, dark);
    if (id == MI_SAVE || id == MI_LOAD || id == MI_CONTINUE) {
        int slot = id == MI_CONTINUE ? -1 : dsm_v_num(id);
        for (i = 0; i < 2; i++) {
            const unsigned short *s = dsm_v_shot(slot, i);
            if (s)
                dsm_shot(s, sx, (i ? y1 : y0) + 1, sw, sh - 2);
        }
        if (slot >= 0) {
            dsm_v_slot(slot, b, sizeof b);
            if (!b[0] || !dsm_v_shot(slot, 0)) {
                const char *e = dsm_v_tr(!b[0] ? "Empty" : dsm_v_wait() ? "\xe2\x80\xa6" : "No picture");
                dsm_text(DF_M, sx + (sw - dsm_tw(DF_M, e)) / 2, y0 + 56, e, PALE, 0);
            }
            if (b[0]) {
                int tw = dsm_tw(DF_S, b);
                dsm_round(sx + (sw - tw) / 2 - 8, y1 + sh - 30, tw + 16, 24, 12, dark);
                dsm_text(DF_S, sx + (sw - tw) / 2, y1 + sh - 30, b, WHITE, 0);
            }
        }
        return;
    }
    if (id == MI_LAYOUT || id == MI_ALT || (id >= MI_SWAP && id <= MI_WALL)) {    /* the layout, small, on the upper screen */
        int m = dsm_v_num(id == MI_ALT ? MI_ALT : MI_LAYOUT);
        /* x, y, w, h of the two DS screens, in 1/160 of the width of the console's screen (160 x 120) */
        static const unsigned char L[16][8] = {
            { 120, 0, 40, 30, 0, 0, 160, 120 }, { 96, 0, 64, 48, 0, 0, 160, 120 }, { 0, 0, 0, 0, 16, 12, 128, 96 }, { 0, 0, 0, 0, 0, 0, 160, 120 },
            { 48, 12, 64, 48, 48, 60, 64, 48 }, { 40, 0, 80, 60, 40, 60, 80, 60 }, { 16, 36, 64, 48, 80, 36, 64, 48 }, { 0, 30, 80, 60, 80, 30, 80, 60 },
            { 0, 0, 40, 30, 40, 30, 120, 90 }, { 0, 0, 64, 48, 64, 48, 96, 72 }, { 48, 0, 64, 48, 32, 48, 96, 72 }, { 0, 36, 64, 48, 64, 24, 96, 72 },
            { 0, 6, 80, 107, 80, 6, 80, 107 }, { 0, 6, 80, 107, 80, 6, 80, 107 }, { 0, 0, 0, 0, 16, 12, 128, 96 }, { 0, 0, 0, 0, 0, 0, 160, 120 } };
        int ox = sx + 16, oy = y0 + 12, sm = m < 2;
        const unsigned char *q;
        if (m < 0 || m > 15) m = 3;
        q = L[m];
        dsm_fill(ox - 2, oy - 2, 164, 124, PALE);
        dsm_fill(ox, oy, 160, 120, RGB(24, 28, 34));
        for (i = 0; i < 2; i++) {
            const unsigned char *r = q + 4 * (sm ? !i : i);
            int big = sm ? !i : i, rx = r[0], ry = r[1];
            if (!r[2]) continue;
            if (sm && !big) {
                int pos = dsm_v_num(MI_POSITION);
                rx = pos == 1 || pos == 2 ? 0 : 160 - r[2];
                ry = pos >= 2 ? 120 - r[3] : 0;
            }
            dsm_fill(ox + rx + 1, oy + ry + 1, r[2] - 2, r[3] - 2, big ? acc : dsm_mix(acc, WHITE, 9));
            if (sm && !big) {
                dsm_fill(ox + rx, oy + ry, r[2], 1, WHITE); dsm_fill(ox + rx, oy + ry + r[3] - 1, r[2], 1, WHITE);
                dsm_fill(ox + rx, oy + ry, 1, r[3], WHITE); dsm_fill(ox + rx + r[2] - 1, oy + ry, 1, r[3], WHITE);
            }
            dsm_text(DF_B, ox + rx + r[2] / 2 - 5, oy + ry + r[3] / 2 - 15, big ? "2" : "1", big ? WHITE : INK, 0);
        }
        dsm_v_text(id == MI_ALT ? MI_ALT : MI_LAYOUT, b, sizeof b);
        dsm_text(DF_M, sx + (sw - dsm_tw(DF_M, b)) / 2, y1 + 56, b, WHITE, 0);
        return;
    }
    {                                          /* everything else: the page's name and the clock */
        const char *n = dsm_v_tr(dsm_sub == SUB_CHEATS ? "Cheats" : dsm_sub == SUB_BUTTONS ? "Buttons" : dsm_page[dsm_pg].name);
        char ck[16] = "", l[4];
        int bat;
        dsm_v_status(l, sizeof l, ck, sizeof ck, &bat);
        for (i = 0; i < 9; i++)
            dsm_fill(sx, y0 + 8 + i * 16, sw, 1, dsm_mix(dark, WHITE, 1));
        for (i = 0; i < 12; i++)
            dsm_fill(sx + 8 + i * 16, y0 + 1, 1, sh - 2, dsm_mix(dark, WHITE, 1));
        dsm_round(sx + 20, y0 + 50, sw - 40, 44, 10, acc);
        dsm_text(DF_B, sx + (sw - dsm_tw(DF_B, n)) / 2, y0 + 57, n, WHITE, 0);
        dsm_text(DF_B, sx + (sw - dsm_tw(DF_B, ck)) / 2, y1 + 56, ck, WHITE, 0);
    }
}
static void dsm_draw(void)
{
    static const char *hint_n[2][2] = { { "A", "OK" }, { "B", "Back" } };
    unsigned int acc = dsm_accent(), pap = RGB(236, 240, 244), lin = RGB(222, 229, 236);
    int W = dsm_w, H = dsm_h, x, y, i, n, vis, rh = 36, lx = 14, ly = 92, lw, lh, px, pw = 212, sel, *top, fy = H - 72, bat = -1;
    static dsm_item it[64];
    char b[96], c[16];
    dsm_fill(0, 0, W, H, pap);
    for (y = 8; y < H; y += 16) dsm_fill(0, y, W, 1, lin);
    for (x = 8; x < W; x += 16) dsm_fill(x, 0, 1, H, lin);
    /* top: the game, the time, the battery */
    dsm_fill(0, 0, W, 36, WHITE);
    dsm_fill(0, 36, W, 2, RGB(196, 206, 216));
    dsm_v_status(b, sizeof b, c, sizeof c, &bat);
    x = W - 14;
    if (bat >= 0) {
        x -= 30;
        dsm_round(x, 11, 28, 15, 3, SOFT); dsm_fill(x + 28, 15, 2, 7, SOFT);
        dsm_fill(x + 2, 13, 24, 11, WHITE); dsm_fill(x + 3, 14, 22 * (bat > 100 ? 100 : bat) / 100, 9, bat <= 15 ? RGB(208, 48, 56) : SOFT);
        x -= 10;
    }
    x -= dsm_tw(DF_B, c);
    dsm_text(DF_B, x, 4, c, INK, 0);
    dsm_text(DF_B, 16, 4, b, INK, x - 36);
    /* the pages */
    {
        int tot = 0, gap = 8, w[N_PAGES];
        for (i = 0; i < N_PAGES; i++) tot += w[i] = dsm_tw(DF_M, dsm_v_tr(dsm_page[i].name)) + 24;
        gap = (W - 2 * 52 - tot) / (N_PAGES - 1);
        if (gap > 16) gap = 16;
        x = (W - tot - gap * (N_PAGES - 1)) / 2;
        dsm_badge(14, 64, "L", SOFT);
        dsm_badge(W - 14 - 22, 64, "R", SOFT);
        for (i = 0; i < N_PAGES; i++) {
            int on = i == dsm_pg;
            dsm_box(x, 48, w[i], 34, 12, on ? acc : RGB(196, 206, 216), on ? acc : WHITE);
            dsm_text(on ? DF_B : DF_M, x + (w[i] - dsm_tw(on ? DF_B : DF_M, dsm_v_tr(dsm_page[i].name))) / 2, 50, dsm_v_tr(dsm_page[i].name), on ? WHITE : INK, 0);
            x += w[i] + gap;
        }
    }
    /* the list */
    px = W - 14 - pw;
    lw = px - 12 - lx;
    lh = fy - 8 - ly;
    vis = (lh - 12) / rh;
    lh = vis * rh + 12;
    n = dsm_list(it);
    i = dsm_sub == SUB_CHEATS || dsm_sub == SUB_BUTTONS;       /* (the name is typed below its own page) */
    sel = i ? dsm_ssel : dsm_sel[dsm_pg];
    top = i ? &dsm_stop : &dsm_top[dsm_pg];
    if (sel < *top) *top = sel;
    if (sel >= *top + vis) *top = sel - vis + 1;
    if (*top > n - vis) *top = n > vis ? n - vis : 0;
    if (*top < 0) *top = 0;
    dsm_box(lx, ly, lw, lh, 12, RGB(196, 206, 216), WHITE);
    for (i = 0; i < vis && i + *top < n; i++) {
        int k = i + *top, on = k == sel, ry = ly + 6 + i * rh, vx = lx + lw - 16, ends = 3, dis, id = 0, right = 0;
        const char *lab, *note = 0;
        unsigned int fg;
        b[0] = 0;
        if (dsm_sub == SUB_CHEATS) {
            int f = 0, e = dsm_v_cheat(k, &lab, &note, &f);
            dis = 0;
            if (on) dsm_round(lx + 6, ry, lw - 12, rh, 9, acc);
            fg = on ? WHITE : INK;
            /* a square with a tick; a folder has an arrow */
            if (f)
                dsm_arrow(lx + 18, ry + rh / 2, 9, 1, on ? WHITE : acc);
            else {
                dsm_box(lx + 16, ry + 9, 18, 18, 4, on ? WHITE : SOFT, on ? acc : WHITE);
                if (e) dsm_round(lx + 20, ry + 13, 10, 10, 2, on ? WHITE : acc);
            }
            dsm_text(f ? DF_B : DF_M, lx + 44, ry + 3, lab ? lab : "", fg, lw - 64);
            continue;
        }
        id = it[k].id;
        lab = dsm_v_tr(it[k].label);
        dis = dsm_v_disabled(id);
        if (on) dsm_round(lx + 6, ry, lw - 12, rh, 9, dis ? PALE : acc);
        fg = on ? WHITE : dis ? PALE : INK;
        dsm_v_text(id, b, sizeof b);
        if (dsm_ask == id && id && on) {
            lab = dsm_v_tr("Press A again to confirm");
            b[0] = 0;
        }
        if (b[0]) {
            ends = dsm_v_ends(id);
            if (on && !dis && ends != 3) {
                vx -= 10;
                if (!(ends & 2)) dsm_arrow(vx, ry + rh / 2, 8, 1, WHITE);
                vx -= 8;
            }
            right = dsm_text(DF_M, 0, 0, b, 0, 0);
            if (right > lw / 2 - 20) right = lw / 2 - 20;
            dsm_text(DF_M, vx - right, ry + 3, b, on ? WHITE : dis ? PALE : dsm_mix(acc, INK, 3), right);
            vx -= right;
            if (on && !dis && ends != 3) {
                vx -= 16;
                if (!(ends & 1)) dsm_arrow(vx, ry + rh / 2, 8, -1, WHITE);
            }
        } else if (id == MI_CHEATS || id == MI_BUTTONS || id == MI_KEYS) {
            dsm_arrow(vx - 10, ry + rh / 2, 8, 1, fg);
            vx -= 14;
        }
        dsm_text(on ? DF_B : DF_M, lx + 18, ry + 3, lab, fg, vx - 12 - (lx + 18));
    }
    if (!n)
        dsm_text(DF_M, lx + 24, ly + 16, dsm_v_tr("Nothing here"), SOFT, 0);
    if (n > vis) {                             /* how far down the list we are */
        int t = lh - 24, s = t * vis / n;
        dsm_round(lx + lw - 6, ly + 12 + (t - s) * *top / (n - vis), 4, s, 2, SOFT);
    }
    if (dsm_sub == SUB_KEYS) {
        int w = W - 2 * lx, m = (fy - 8 - ly - 12) / 32, kw = 0;
        dsm_box(lx, ly, w, fy - 8 - ly, 12, RGB(196, 206, 216), WHITE);
        for (i = 1; i < N_SHORT; i++) {
            dsm_short_keys(i, b, sizeof b);
            x = dsm_tw(DF_B, b);
            if (x > kw) kw = x;
        }
        for (i = 0; i < m && dsm_ntop + i < N_SHORT; i++) {
            int k = dsm_ntop + i, ry = ly + 8 + i * 32;
            const char *s = dsm_v_tr(dsm_short[k].what);
            if (!dsm_short[k].keys[0]) {
                dsm_fill(lx + 18, ry + 30, w - 44, 2, lin);
                dsm_text(DF_B, lx + 18, ry + 1, s, SOFT, w - 44);
                continue;
            }
            dsm_short_keys(k, b, sizeof b);
            x = dsm_text(DF_B, lx + 18, ry + 1, b, dsm_mix(acc, INK, 3), w - 44);
            if (x < kw) x = kw;
            dsm_text(DF_M, lx + 18 + x + 22, ry + 1, s, INK, w - 44 - x - 22);
        }
        {
            int t = fy - 8 - ly - 24, s = t * m / N_SHORT;
            dsm_round(lx + w - 8, ly + 12 + (t - s) * dsm_ntop / (N_SHORT - m), 4, s, 2, SOFT);
        }
    } else if (dsm_sub == SUB_NEWS) {
        int w = W - 2 * lx, m = dsm_nvis();
        dsm_box(lx, ly, w, fy - 8 - ly, 12, RGB(196, 206, 216), WHITE);
        dsm_v_text(MI_UPDATE, c, sizeof c);
        snprintf(b, sizeof b, "%s %s", dsm_v_tr("New in version"), c);
        dsm_text(DF_B, lx + 18, ly + 8, b, acc, w - 36);
        for (i = 0; i < m && dsm_ntop + i < dsm_nline; i++)
            dsm_text(DF_M, lx + 18, ly + 42 + i * 30, dsm_news + dsm_line[dsm_ntop + i], INK, w - 40);
        if (dsm_nline > m) {
            int t = fy - 8 - ly - 24, s = t * m / dsm_nline;
            if (s < 12) s = 12;
            dsm_round(lx + w - 8, ly + 12 + (t - s) * dsm_ntop / (dsm_nline - m), 4, s, 2, SOFT);
        }
    } else
        dsm_screens(px, ly, pw, n && !dsm_sub ? it[sel].id : 0, acc);
    /* foot: what the option does, in the letters of the list (smaller ones are hard to read on the smaller devices): the first
       line has the whole width, the second one shares it with the buttons */
    dsm_fill(0, fy, W, H - fy, WHITE);
    dsm_fill(0, fy, W, 2, RGB(196, 206, 216));
    if (dsm_sub == SUB_NAME) {
        x = 16;
        for (i = 0; i < 10; i++) {
            char s[2] = { dsm_name[i] ? dsm_name[i] : ' ', 0 };
            dsm_box(x, fy + 10, 28, 34, 6, i == dsm_npos ? acc : PALE, i == dsm_npos ? acc : WHITE);
            dsm_text(DF_B, x + (28 - dsm_tw(DF_B, s)) / 2, fy + 12, s, i == dsm_npos ? WHITE : INK, 0);
            x += 32;
        }
    } else {
        const char *h = dsm_msg[0] ? dsm_msg : 0, *note = 0;
        if (!h && n && dsm_sub == SUB_CHEATS) {
            int f; const char *nm;
            dsm_v_cheat(sel, &nm, &note, &f);
            h = note && note[0] ? note : nm;
        } else if (!h && dsm_sub == SUB_KEYS)
            h = dsm_v_tr("Up and down show the others. The button held is chosen in Controls, Shortcut button.");
        else if (!h && dsm_sub == SUB_NEWS)
            h = dsm_v_tr("A downloads and installs it. Your games, saves and options stay.");
        else if (!h && n)
            h = dsm_v_tr(it[sel].help);
        if (h) {                               /* two lines at most */
            char l1[240];
            unsigned int fg = dsm_msg[0] ? acc : dsm_mix(SOFT, INK, 6);
            int max = W - 32, max2 = max, k, cut = 0;
            for (i = 0; i < 2; i++) max2 -= dsm_tw(DF_M, dsm_v_tr(hint_n[i][1])) + 42;
            snprintf(l1, sizeof l1, "%s", h);
            if (dsm_tw(DF_M, l1) > max)
                for (k = 0; l1[k]; k++)
                    if (l1[k] == ' ') {
                        l1[k] = 0;
                        if (dsm_tw(DF_M, l1) <= max) cut = k;
                        l1[k] = ' ';
                        if (cut < k) break;
                    }
            if (cut) l1[cut] = 0;
            dsm_text(DF_M, 16, fy + 7, l1, fg, max);
            if (cut) dsm_text(DF_M, 16, fy + 37, l1 + cut + 1, fg, max2);
        }
    }
    x = W - 14;
    for (i = 1; i >= 0; i--) {
        const char *s = dsm_v_tr(hint_n[i][1]);
        x -= dsm_tw(DF_M, s);
        dsm_text(DF_M, x, fy + 37, s, SOFT, 0);
        x -= 28;
        dsm_badge(x, fy + 52, hint_n[i][0], i ? SOFT : acc);
        x -= 14;
    }
}
/* one key; DR_CLOSE = back to the game */
static int dsm_key(int k)
{
    static dsm_item it[64];
    int n, *sel = dsm_sub ? &dsm_ssel : &dsm_sel[dsm_pg], ask = dsm_ask, id;
    dsm_msg[0] = 0;
    dsm_ask = 0;
    if (dsm_sub == SUB_NAME) {
        char *p = &dsm_name[dsm_npos];
        int len = (int)strlen(dsm_name);
        if (k == DK_LEFT && dsm_npos) dsm_npos--;
        if (k == DK_RIGHT && dsm_npos < 9 && dsm_npos < len) dsm_npos++;
        if (k == DK_UP) *p = *p <= ' ' ? 'A' : *p >= '~' ? ' ' : (char)(*p + 1);
        if (k == DK_DOWN) *p = *p <= ' ' ? 'z' : (char)(*p - 1);
        if (k == DK_X) *p = 0;
        if (k == DK_A || k == DK_B) {
            for (n = (int)strlen(dsm_name); n && dsm_name[n - 1] == ' '; n--) dsm_name[n - 1] = 0;
            if (k == DK_A && dsm_name[0]) dsm_v_action(MI_USER);
            dsm_sub = SUB_NONE;
        }
        return DR_STAY;
    }
    if (dsm_sub == SUB_NEWS || dsm_sub == SUB_KEYS) {
        int keys = dsm_sub == SUB_KEYS, m = keys ? (dsm_h - 72 - 8 - 92 - 12) / 32 : dsm_nvis(), all = keys ? N_SHORT : dsm_nline, end = all > m ? all - m : 0;
        dsm_ntop += k == DK_UP ? -1 : k == DK_DOWN ? 1 : k == DK_L || k == DK_LEFT ? 1 - m : k == DK_R || k == DK_RIGHT ? m - 1 : 0;
        dsm_ntop = dsm_ntop < 0 ? 0 : dsm_ntop > end ? end : dsm_ntop;
        if (k == DK_A || k == DK_B) {
            dsm_sub = SUB_NONE;
            if (k == DK_A && !keys) dsm_v_action(MI_INSTALL);
        }
        return DR_STAY;
    }
    n = dsm_list(it);
    if (*sel >= n) *sel = n ? n - 1 : 0;
    if (dsm_sub != SUB_CHEATS)
        id = n ? it[*sel].id : 0;
    else
        id = MI_CHEAT0 + *sel;
    switch (k) {
    case DK_UP:   if (n) *sel = *sel ? *sel - 1 : n - 1; break;
    case DK_DOWN: if (n) *sel = *sel < n - 1 ? *sel + 1 : 0; break;
    case DK_L: case DK_R:
        if (dsm_sub == SUB_CHEATS) {
            *sel += k == DK_L ? -8 : 8;
            *sel = *sel < 0 ? 0 : *sel >= n ? n - 1 : *sel;
            break;
        }
        dsm_sub = SUB_NONE;
        dsm_pg = (dsm_pg + (k == DK_L ? N_PAGES - 1 : 1)) % N_PAGES;
        n = dsm_list(0);
        if (dsm_sel[dsm_pg] >= n) dsm_sel[dsm_pg] = 0;
        break;
    case DK_LEFT: case DK_RIGHT:
        if (n && !dsm_v_disabled(id)) dsm_v_step(id, k == DK_LEFT ? -1 : 1);
        break;
    case DK_A:
        if (!n || dsm_v_disabled(id)) break;
        if (id == MI_CHEATS) {
            dsm_sub = SUB_CHEATS;
            dsm_ssel = dsm_stop = 0;
            if (dsm_v_other_cheats()) dsm_say(dsm_v_tr("This ROM is translated or changed: these are of the original game, and some may not work."));
            break;
        }
        if (id == MI_KEYS) { dsm_sub = SUB_KEYS; dsm_ntop = 0; break; }
        if (id == MI_BUTTONS) { dsm_sub = SUB_BUTTONS; dsm_ssel = dsm_stop = 0; break; }
        if (id == MI_USER) { dsm_sub = SUB_NAME; dsm_npos = 0; memset(dsm_name, 0, sizeof dsm_name); dsm_v_text(MI_USER, dsm_name, sizeof dsm_name); break; }
        if ((id == MI_RESTART || id == MI_DELLOCAL || id == MI_DEFAULTS) && ask != id) { dsm_ask = id; break; }
        {
            int r = dsm_v_action(id);
            if (r >= 0) return r;
            if (dsm_v_ends(id) != 3 && !dsm_v_step(id, 1))      /* A goes round the values */
                while (dsm_v_step(id, -1))
                    ;
        }
        break;
    case DK_B:
        if (dsm_sub) { dsm_sub = SUB_NONE; break; }
        return DR_CLOSE;
    }
    return DR_STAY;
}
