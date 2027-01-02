/*
  Customized version for Miyoo-Mini handheld.
  Only tested under Miyoo-Mini stock OS (original firmware) with Parasyte compatible layer.

  Copyright (C) 1997-2022 Sam Lantinga <slouken@libsdl.org>
  Copyright (C) 2022-2022 Steward Fu <steward.fu@gmail.com>

  This software is provided 'as-is', without any express or implied
  warranty.  In no event will the authors be held liable for any damages
  arising from the use of this software.

  Permission is granted to anyone to use this software for any purpose,
  including commercial applications, and to alter it and redistribute it
  freely, subject to the following restrictions:

  1. The origin of this software must not be misrepresented; you must not
     claim that you wrote the original software. If you use this software
     in a product, an acknowledgment in the product documentation would be
     appreciated but is not required.
  2. Altered source versions must be plainly marked as such, and must not be
     misrepresented as being the original software.
  3. This notice may not be removed or altered from any source distribution.
*/
#include "../../SDL_internal.h"

#if SDL_VIDEO_DRIVER_MMIYOO

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <dirent.h>
#include <signal.h>
#include <time.h>
#include <sys/ioctl.h>
#include <linux/input.h>

#include "../../events/SDL_events_c.h"
#include "../../core/linux/SDL_evdev.h"
#include "../../thread/SDL_systhread.h"

#include "SDL_video_mmiyoo.h"
#include "SDL_event_mmiyoo.h"

#if defined(PANDORA)
    #define INPUT_DEV "/dev/input/event4"
#elif defined(QX1000)
    #define INPUT_DEV "/dev/input/event3"
#else
    #define INPUT_DEV "/dev/input/event0"
#endif

#ifdef MMIYOO
    #define UP      103
    #define DOWN    108
    #define LEFT    105
    #define RIGHT   106
    #define A       57
    #define B       29
    #define X       42
    #define Y       56
    #define L1      18
    #define L2      15
    #define R1      20
    #define R2      14
    #define START   28
    #define SELECT  97
    #define MENU    1
    #define POWER   116
    #define VOLUP   115
    #define VOLDOWN 114
#endif

#ifdef TRIMUI
    #define UP      103
    #define DOWN    108
    #define LEFT    105
    #define RIGHT   106
    #define A       57
    #define B       29
    #define X       42
    #define Y       56
    #define L1      15
    #define R1      14
    #define START   28
    #define SELECT  97
    #define MENU    1
#endif

#ifdef FUNKEYS
    #define UP      22
    #define DOWN    32
    #define LEFT    38
    #define RIGHT   19
    #define A       30
    #define B       48
    #define X       45
    #define Y       21
    #define L1      50
    #define R1      49
    #define START   31
    #define SELECT  37
    #define MENU    16
#endif

#ifdef PANDORA
    #define UP      103
    #define DOWN    108
    #define LEFT    105
    #define RIGHT   106
    #define A       107
    #define B       109
    #define X       104
    #define Y       102
    #define L1      54
    #define R1      97
    #define START   56
    #define SELECT  29
    #define MENU    139
#endif

#ifdef QX1000
    #define UP      16 // 'Q'
    #define DOWN    30 // 'A'
    #define LEFT    43 // '\'
    #define RIGHT   31 // 'S'
    #define A       38 // 'L'
    #define B       37 // 'K'
    #define X       25 // 'P'
    #define Y       24 // 'O'
    #define R1      17 // 'W'
    #define R10     51 // ','
    #define R2      28 // 'Enter'
    #define L1      41 // '`'
    #define L10     50 // 'M'
    #define L2      15 // 'Tab'
    #define SELECT  53 // '/'
    #define START   29 // 'RCTRL'
    #define MENU    57 // ' '
    #define QSAVE   46 // 'C'
    #define QLOAD   49 // 'N'
    #define EXIT    1  // 'ESC'
#endif

MMIYOO_EventInfo evt = {0};

extern GFX gfx;
extern NDS nds;
extern MMIYOO_VideoInfo vid;
extern int down_scale;

static int running = 0;
static int event_fd = -1;
static int lower_speed = 0;
#ifdef MMIYOO
static int is_stock_os = 0;
#endif
static SDL_sem *event_sem = NULL;
static SDL_Thread *thread = NULL;
static uint32_t hotkey = 0;
static uint32_t pre_keypad_bitmaps = 0;
#ifdef MMIYOO
static int show_both = 0;       /* MENU is down: the menu may open, and it shows both screens (libdsfast then draws the hidden one too) */
__attribute__((visibility("default"))) int *mmiyoo_get_show_both(void) { return &show_both; }
static volatile uint32_t menu_q[32], menu_w = 0, menu_r = 0;    /* presses while the menu is open */
/* Asked to close with MENU+L1. Onion's keymon closes DraStic like this (one press with sendkeys, and then it waits up
   to 30 s without trying again), so it must not be lost: it is kept until DraStic closes. */
static volatile uint32_t exit_want = 0;                         /* the time it was asked for (ms), 0: no */
/* MinUI (DSFAST_MINUI, set by its NDS.pak): nothing of the system answers to MENU, so a click on it opens the menu */
static int on_minui = 0;
static int menu_alone = 0;                                      /* MENU is down and nothing was pressed with it */
int mmiyoo_exit_wanted(void) { return exit_want != 0; }
static uint32_t now_ms(void)
{
    struct timespec ts;

    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint32_t)(ts.tv_sec * 1000 + ts.tv_nsec / 1000000) | 1;
}
/* MENU is down for the kernel (it drops a press of a button that is down already, sendkeys' too: we may not have seen it) */
static int menu_is_down(void)
{
    uint8_t k[(KEY_MAX >> 3) + 1] = {0};

    return (event_fd > 0) && (ioctl(event_fd, EVIOCGKEY(sizeof(k)), k) >= 0) && (k[MENU >> 3] & (1 << (MENU & 7)));
}
#endif

extern int FB_W;
extern int FB_H;

#ifdef TRIMUI
typedef struct _cust_key_t {
    int fd;
    uint8_t *mem;
    uint32_t *gpio;
    uint32_t pre_cfg;
} cust_key_t;

static cust_key_t cust_key = {0};
#endif

const SDL_Scancode code[]={
    SDLK_UP,            // UP
    SDLK_DOWN,          // DOWN
    SDLK_LEFT,          // LEFT
    SDLK_RIGHT,         // RIGHT
    SDLK_SPACE,         // A
    SDLK_LCTRL,         // B
    SDLK_LSHIFT,        // X
    SDLK_LALT,          // Y
    SDLK_e,             // L1
    SDLK_t,             // R1
    SDLK_TAB,           // L2
    SDLK_BACKSPACE,     // R2
    SDLK_RCTRL,         // SELECT
    SDLK_RETURN,        // START
    SDLK_HOME,          // MENU
    SDLK_0,             // QUICK SAVE
    SDLK_1,             // QUICK LOAD
    SDLK_2,             // FAST FORWARD
    SDLK_3,             // EXIT
    SDLK_HOME,          // MENU (Onion system)
};

int volume_inc(void);
int volume_dec(void);
static volatile int sync_mouse_pos = 0;

/* Map virtual 256x192 DS coordinates into the actual SDL window rectangle used by SDL_RenderSetLogicalSize(256, 384) */
static void send_mouse_pos(void)
{
    int w = 640;
    int h = 480;
    int sh = 0;
    int sw = 0;
    int xoff = 0;
    int mx = 0;
    int my = 0;

    if (vid.window) {
        SDL_GetWindowSize(vid.window, &w, &h);
    }
    if (w <= 0) {
        w = 640;
    }
    if (h <= 0) {
        h = 480;
    }
    sh = h / 2;
    sw = (256 * h) / 384;
    xoff = (w - sw) / 2;
    mx = xoff + (evt.mouse.x * sw) / evt.mouse.maxx;
    my = (nds.pen.pos ? sh : 0) + (evt.mouse.y * sh) / evt.mouse.maxy;
    SDL_SendMouseMotion(vid.window, 0, 0, mx, my);
}

static void check_mouse_pos(void)
{
    if (evt.mouse.x < 0) {
        evt.mouse.x = 0;
    }
    if (evt.mouse.x >= evt.mouse.maxx) {
        evt.mouse.x = evt.mouse.maxx;
    }
    if (evt.mouse.y < 0) {
        evt.mouse.y = 0;
    }
    if (evt.mouse.y > evt.mouse.maxy) {
        evt.mouse.y = evt.mouse.maxy;
    }
}

/* The stylus moved by the D-pad. Each axis goes up to its speed (nds.pen.xv / yv) in the time given by nds.pen.accel. It is real
   time: it was clock(), the processor time of all of DraStic's threads, so the same setting was up to twice as fast in a
   heavy game as in a light one; and the stylus went faster and faster while the D-pad was held, with no limit.
   The values that come set feel as RC1 did, measured there (pixels, light and heavy game): D-pad held 0.1 s 10-20, 0.2 s 44-50,
   0.3 s 99-149; with R, 0.1 s 7-8, 0.2 s 22-34, 0.3 s 41-60. Here: 9, 43, 101; 14, 31, 47.
   A press moves one pixel at once, to aim; the parts of a pixel are kept. dx, dy: -1, 0 or 1. */
static int pen_axis(int k, int dir, float speed, float dt)
{
    static const float ramp[PEN_ACCEL_MAX + 1] = { 0.0f, 1.2f, 0.95f, 0.75f, 0.58f, 0.44f, 0.34f, 0.26f, 0.18f, 0.12f, 0.07f };
    static float held[2], part[2];
    static int was[2];
    float t0, t1, r = ramp[nds.pen.accel], a;
    int px;

    if (dir != was[k]) {
        was[k] = dir;
        held[k] = part[k] = 0.0f;
        return dir;
    }
    if (dir == 0) {
        return 0;
    }
    if (lower_speed) {                          /* R: always the same speed, to aim; without R it goes on from there */
        part[k] += speed * nds.pen.slow / 100.0f * dt;
        held[k] = r * nds.pen.slow / 100.0f;
        px = (int)part[k];
        part[k] -= px;
        return dir * px;
    }
    t0 = held[k];
    t1 = held[k] = t0 + dt;
    if (r <= 0.0f || t0 >= r) {
        a = dt;
    }
    else if (t1 <= r) {
        a = (t1 * t1 - t0 * t0) / (2.0f * r);
    }
    else {
        a = (r * r - t0 * t0) / (2.0f * r) + (t1 - r);
    }
    part[k] += speed * a;
    px = (int)part[k];
    part[k] -= px;
    return dir * px;
}

static float pen_speed(int v)                   /* DS pixels per second: xv 100000 -> 25, 30000 -> 1100, 5000 -> 1940 */
{
    float n = 21.0f - v / 5000.0f;

    if (n < 1.0f) {
        n = 1.0f;
    }
    return 20.0f + 4.8f * n * n;
}

static int pen_move(int dx, int dy)
{
    static uint32_t last;
    struct timespec ts;
    uint32_t now;
    float dt;
    int mx, my;

    clock_gettime(CLOCK_MONOTONIC, &ts);
    now = (uint32_t)(ts.tv_sec * 1000000u + ts.tv_nsec / 1000);
    dt = (now - last) / 1000000.0f;
    last = now;
    if (dt > 0.05f) {                           /* the menu, a load: not a leap */
        dt = 0.05f;
    }
    mx = pen_axis(0, dx, pen_speed(nds.pen.xv), dt);
    my = pen_axis(1, dy, pen_speed(nds.pen.yv), dt);
    evt.mouse.x += mx;
    evt.mouse.y += my;
    return dx || dy;
}

#ifdef MMIYOO
extern int mmiyoo_bound_key(int swap);          /* SDL_dsmenu_mmiyoo.h */
#endif
static void release_all_keys(void)
{
    int cc = 0;

    for (cc=0; cc<=MYKEY_LAST_BITS; cc++) {
        if (evt.keypad.bitmaps & 1) {
            SDL_SendKeyboardKey(SDL_RELEASED, SDL_GetScancodeFromKey(code[cc]));
        }
        evt.keypad.bitmaps>>= 1;
    }
}

static int hit_hotkey(uint32_t bit)
{
#ifdef MMIYOO
    uint32_t mask = (1 << bit) | (1 << ((nds.hotkey == HOTKEY_BIND_SELECT) ? MYKEY_SELECT : MYKEY_MENU));
#endif

#if defined(TRIMUI) || defined(PANDORA)
    uint32_t mask = (1 << bit) | (1 << MYKEY_MENU);
#endif

#ifdef FUNKEYS
    uint32_t mask = (1 << bit) | (1 << MYKEY_START);
#endif

#ifdef QX1000
    uint32_t mask = (1 << bit) | (1 << MYKEY_MENU);
#endif

    return (hotkey ^ mask) ? 0 : 1;
}

static void set_key(uint32_t bit, int val)
{
    if (val) {
        hotkey|= (1 << bit);
        evt.keypad.bitmaps|= (1 << bit);

#if defined(TRIMUI) || defined(PANDORA) || defined(QX1000)
        if (bit == MYKEY_MENU) {
            hotkey = (1 << MYKEY_MENU);
        }
#endif

#ifdef FUNKEYS
        if (bit == MYKEY_START) {
            hotkey = (1 << MYKEY_START);
        }
#endif

#ifdef MMIYOO
        if (nds.hotkey == HOTKEY_BIND_SELECT) {
            if (bit == MYKEY_SELECT) {
                hotkey = (1 << MYKEY_SELECT);
            }
        }
        else {
            if (bit == MYKEY_MENU) {
                hotkey = (1 << MYKEY_MENU);
            }
        }
#endif
    }
    else {
        hotkey&= ~(1 << bit);
        evt.keypad.bitmaps&= ~(1 << bit);
    }
}

int EventUpdate(void *data)
{
    struct input_event ev = {0};

    uint32_t l1 = L1;
    uint32_t r1 = R1;
#if defined(MMIYOO) || defined(QX1000)
    uint32_t l2 = L2;
    uint32_t r2 = R2;
#endif

    uint32_t a = A;
    uint32_t b = B;
    uint32_t x = X;
    uint32_t y = Y;

    uint32_t up = UP;
    uint32_t down = DOWN;
    uint32_t left = LEFT;
    uint32_t right = RIGHT;

    int hotkey_mask = 0;
#ifdef TRIMUI
    char buf[MAX_PATH << 1] = {0};
#endif

    while (running) {
        SDL_SemWait(event_sem);

        if ((nds.menu.enable == 0) && (nds.menu.drastic.enable == 0) && nds.keys_rotate) {
            if (nds.keys_rotate == 1) {
                up = LEFT;
                down = RIGHT;
                left = DOWN;
                right = UP;

                a = X;
                b = A;
                x = Y;
                y = B;
            }
            else {
                up = RIGHT;
                down = LEFT;
                left = UP;
                right = DOWN;

                a = B;
                b = Y;
                x = A;
                y = X;
            }
        }
        else {
            up = UP;
            down = DOWN;
            left = LEFT;
            right = RIGHT;

            a = A;
            b = B;
            x = X;
            y = Y;
        }

#if defined(MMIYOO) || defined(QX1000)
        if (nds.swap_l1l2) {
            l1 = L2;
            l2 = L1;
        }
        else {
            l1 = L1;
            l2 = L2;
        }

        if (nds.swap_r1r2) {
            r1 = R2;
            r2 = R1;
        }
        else {
            r1 = R1;
            r2 = R2;
        }
#endif

#ifdef TRIMUI
        if (cust_key.gpio != NULL) {
            static uint32_t pre_value = 0;
            uint32_t v = *cust_key.gpio & 0x800;

            if (v != pre_value) {
                pre_value = v;
                set_key(MYKEY_R2, !v);
            }
        }
#endif

        if (event_fd > 0) {
            /* everything that came since the last time, not one event per 1/60 s (a press is two events: two buttons
               pressed together arrived 2 frames apart). The same key twice waits for the next time, so that no press is lost. */
            static struct input_event held;
            static int has_held = 0;
            uint16_t seen[16];
            int seen_n = 0, seen_i = 0;

            uint32_t was = 0;

            while (has_held || (read(event_fd, &ev, sizeof(struct input_event)) == sizeof(struct input_event))) {
                if (has_held) {
                    ev = held;
                    has_held = 0;
                }
                if ((ev.type == EV_KEY) && (ev.value != 2)) {
                    for (seen_i = 0; (seen_i < seen_n) && (seen[seen_i] != ev.code); seen_i++) {
                    }
                    if ((seen_i < seen_n) || (seen_n == 16)) {
                        held = ev;
                        has_held = 1;
                        break;
                    }
                    seen[seen_n++] = ev.code;
                }
                was = evt.keypad.bitmaps;
#ifdef MMIYOO
                if (on_minui && (ev.type == EV_KEY) && (ev.value == 1)) {
                    menu_alone = (ev.code == MENU) && !nds.menu.enable && !nds.menu.drastic.enable;
                }
#endif
                if ((ev.type == EV_KEY) && (ev.value != 2)) {
                    //printf(PREFIX"code:%d, value:%d\n", ev.code, ev.value);
                    if (ev.code == l1)      { set_key(MYKEY_L1,    ev.value); }
                    if (ev.code == r1)      { set_key(MYKEY_R1,    ev.value); }
                    if (ev.code == up)      { set_key(MYKEY_UP,    ev.value); }
                    if (ev.code == down)    { set_key(MYKEY_DOWN,  ev.value); }
                    if (ev.code == left)    { set_key(MYKEY_LEFT,  ev.value); }
                    if (ev.code == right)   { set_key(MYKEY_RIGHT, ev.value); }
                    if (ev.code == a)       { set_key(MYKEY_A,     ev.value); }
                    if (ev.code == b)       { set_key(MYKEY_B,     ev.value); }
                    if (ev.code == x)       { set_key(MYKEY_X,     ev.value); }
                    if (ev.code == y)       { set_key(MYKEY_Y,     ev.value); }
#if defined(MMIYOO) || defined(QX1000)
                    if (ev.code == l2)      { set_key(MYKEY_L2,    ev.value); }
                    if (ev.code == r2)      { set_key(MYKEY_R2,    ev.value); }
#endif
#ifdef QX1000
                    if (ev.code == L10)     { set_key(MYKEY_L1,    ev.value); }
                    if (ev.code == R10)     { set_key(MYKEY_R1,    ev.value); }
#endif
                    switch (ev.code) {
                    case START:  set_key(MYKEY_START, ev.value);  break;
                    case SELECT: set_key(MYKEY_SELECT, ev.value); break;
                    case MENU:   set_key(MYKEY_MENU, ev.value);   break;
#ifdef QX1000
                    case QSAVE:  set_key(MYKEY_QSAVE, ev.value);  break;
                    case QLOAD:  set_key(MYKEY_QLOAD, ev.value);  break;
                    case EXIT:   set_key(MYKEY_EXIT, ev.value);   break;
#endif
#ifdef MMIYOO
                    case POWER:  set_key(MYKEY_POWER, ev.value);  break;
                    case VOLUP:
                        set_key(MYKEY_VOLUP, ev.value);
                        if (is_stock_os) {
                            if (ev.value == 0) {
                                nds.volume = volume_inc();
                            }
                        }
                        else {
                            nds.defer_update_bg = 60;
                        }
                        break;
                    case VOLDOWN:
                        set_key(MYKEY_VOLDOWN, ev.value);
                        if (is_stock_os) {
                            if (ev.value == 0) {
                                nds.volume = volume_dec();
                            }
                        }
                        else {
                            nds.defer_update_bg = 60;
                        }
                        break;
#endif
                    }

                    hotkey_mask = 1;
#ifdef MMIYOO
                    if (menu_alone && (ev.code == MENU) && (ev.value == 0)) {
                        menu_alone = 0;
                        set_key(MYKEY_MENU_ONION, 1);
                    }
                    show_both = !!(evt.keypad.bitmaps & (1u << MYKEY_MENU));
#endif
                    if (nds.menu.enable || nds.menu.drastic.enable) {
                        hotkey_mask = 0;
#ifdef MMIYOO
                        if (evt.keypad.bitmaps & ~was) {
                            menu_q[menu_w & 31] = evt.keypad.bitmaps & ~was;
                            __sync_synchronize();
                            menu_w++;
                        }
#endif
                    }

#ifdef MMIYOO
                    /* to close: also in the menu, with the shortcuts on SELECT, and with any other button down */
                    if ((evt.keypad.bitmaps & ~was & (1u << MYKEY_L1)) && ((evt.keypad.bitmaps & (1u << MYKEY_MENU)) || menu_is_down())) {
                        if (!exit_want) {
                            exit_want = now_ms();
                        }
                        set_key(MYKEY_L1, 0);
                        set_key(MYKEY_MENU, 0);
                        if (hotkey_mask) {
                            set_key(MYKEY_EXIT, 1);
                        }
                    }
#endif
                    if (hotkey_mask && hit_hotkey(MYKEY_UP)) {
#if defined(MMIYOO) || defined(QX1000)
                        if (evt.mode == MMIYOO_MOUSE_MODE) {
                            switch (nds.dis_mode) {
                            case NDS_DIS_MODE_VH_T0:
                            case NDS_DIS_MODE_VH_T1:
                            case NDS_DIS_MODE_S0:
                            case NDS_DIS_MODE_S1:
                                break;
                            default:
                                nds.pen.pos = 1;
                                sync_mouse_pos = 1;
                                break;
                            }
                        }
#endif
                        set_key(MYKEY_UP, 0);
                    }

                    if (hotkey_mask && hit_hotkey(MYKEY_DOWN)) {
#if defined(MMIYOO) || defined(QX1000)
                        if (evt.mode == MMIYOO_MOUSE_MODE) {
                            switch (nds.dis_mode) {
                            case NDS_DIS_MODE_VH_T0:
                            case NDS_DIS_MODE_VH_T1:
                            case NDS_DIS_MODE_S0:
                            case NDS_DIS_MODE_S1:
                                break;
                            default:
                                nds.pen.pos = 0;
                                sync_mouse_pos = 1;
                                break;
                            }
                        }
#endif
                        set_key(MYKEY_DOWN, 0);
                    }

                    if (hotkey_mask && hit_hotkey(MYKEY_LEFT)) {
#ifdef MMIYOO
                        if (nds.hres_mode == 0) {
                            if (nds.dis_mode > 0) {
                                nds.dis_mode-= 1;
                            }
                        }
                        else {
                            nds.dis_mode = NDS_DIS_MODE_HRES0;
                        }
#endif

#if defined(TRIMUI) || defined(FUNKEYS) || defined(PANDORA)
                        if ((nds.menu.enable == 0) && (nds.menu.drastic.enable == 0)) {
                            evt.mode = (evt.mode == MMIYOO_KEYPAD_MODE) ? MMIYOO_MOUSE_MODE : MMIYOO_KEYPAD_MODE;

                            if (evt.mode == MMIYOO_MOUSE_MODE) {
                                release_all_keys();
                                sync_mouse_pos = 1;
                            }
                            lower_speed = 0;
                        }
#endif
                        set_key(MYKEY_LEFT, 0);
                    }

                    if (hotkey_mask && hit_hotkey(MYKEY_RIGHT)) {
#ifdef MMIYOO
                        if (nds.hres_mode == 0) {
                            if (nds.dis_mode < NDS_DIS_MODE_LAST) {
                                nds.dis_mode+= 1;
                            }
                        }
                        else {
                            nds.dis_mode = NDS_DIS_MODE_HRES1;
                        }
#endif

#if defined(TRIMUI) || defined(FUNKEYS) || defined(PANDORA)
                        set_key(MYKEY_R2, 1);
#endif
                        set_key(MYKEY_RIGHT, 0);
                    }

                    if (hotkey_mask && hit_hotkey(MYKEY_A)) {
#ifdef MMIYOO
                        if ((evt.mode == MMIYOO_KEYPAD_MODE) && (nds.hres_mode == 0)) {
                            uint32_t tmp = nds.alt_mode;
                            nds.alt_mode = nds.dis_mode;
                            nds.dis_mode = tmp;
                        }
#endif

#ifdef TRIMUI
                        switch (nds.dis_mode) {
                        case NDS_DIS_MODE_S0:
                            if (down_scale == 1) {
                                down_scale = 0;
                            }
                            else {
                                nds.dis_mode = NDS_DIS_MODE_S1;
                            }
                            break;
                        case NDS_DIS_MODE_S1:
                            down_scale = 1;
                            nds.dis_mode = NDS_DIS_MODE_S0;
                            break;
                        }
                        disp_resize();
#endif
                        set_key(MYKEY_A, 0);
                    }

                    if (hotkey_mask && hit_hotkey(MYKEY_B)) {
#ifdef MMIYOO
                        down_scale = down_scale ? 0 : 1;
#endif
                        set_key(MYKEY_B, 0);
                    }

                    if (hit_hotkey(MYKEY_X)) {
#ifdef MMIYOO
#endif

#ifdef TRIMUI
                        int w = FB_W;
                        int h = FB_H;
                        int pitch = FB_W * FB_BPP;
                        uint32_t *dst = NULL;
                        SDL_Surface *p = NULL;
                        time_t t = time(NULL);
                        struct tm tm = *localtime(&t);

                        // for MMIYOO
                        // dst = (uint32_t *)gfx.fb.virAddr + (w * (gfx.vinfo.yoffset ? 0 : h));
                        dst = (uint32_t *)gfx.hw.ion.vadd + (w * h * (gfx.fb.flip ? 0 : 1));

                        if (nds.dis_mode == NDS_DIS_MODE_S0) {
                            w = down_scale ? FB_H : (FB_H - (BLUR_OFFSET << 1));
                            h = down_scale ? FB_W : (FB_W - (BLUR_OFFSET << 1));
                        }
                        else {
                            w = 192;
                            h = 256;
                        }
                        pitch = FB_H * FB_BPP;

                        if (dst) {
                            p = SDL_CreateRGBSurfaceFrom(dst, w, h, 32, pitch, 0, 0, 0, 0);
                            if (p) {
                                sprintf(buf, "%s/%02d%02d%02d.png", nds.shot.path, tm.tm_hour, tm.tm_min, tm.tm_sec);
                                IMG_SavePNG(p, buf);
                                SDL_FreeSurface(p);
                                printf(PREFIX"Saved \'%s\'\n", buf);
                            }
                        }
                        nds.shot.take = 1;
#endif
                        set_key(MYKEY_X, 0);
                    }

                    if (hit_hotkey(MYKEY_Y)) {
                        if (hotkey_mask) {
                            if (evt.mode == MMIYOO_KEYPAD_MODE) {
                                if ((nds.overlay.sel >= nds.overlay.max) &&
                                    (nds.dis_mode != NDS_DIS_MODE_VH_T0) &&
                                    (nds.dis_mode != NDS_DIS_MODE_VH_T1) &&
                                    (nds.dis_mode != NDS_DIS_MODE_S1) &&
                                    (nds.dis_mode != NDS_DIS_MODE_HRES1))
                                {
                                    nds.theme.sel+= 1;
                                    if (nds.theme.sel > nds.theme.max) {
                                        nds.theme.sel = 0;
                                    }
                                }
                            }
                            else {
                                nds.pen.sel+= 1;
                                if (nds.pen.sel >= nds.pen.max) {
                                    nds.pen.sel = 0;
                                }
                                reload_pen();
                            }
                        }
#ifndef MMIYOO
                        else {
                            nds.menu.sel+= 1;
                            if (nds.menu.sel >= nds.menu.max) {
                                nds.menu.sel = 0;
                            }
                            reload_menu();

                            if (nds.menu.drastic.enable) {
                                SDL_SendKeyboardKey(SDL_PRESSED, SDLK_e);
                                usleep(100000);
                                SDL_SendKeyboardKey(SDL_RELEASED, SDLK_e);
                            }
                        }
#endif
                        set_key(MYKEY_Y, 0);
                    }

#ifndef FUNKEYS
                    if (hotkey_mask && hit_hotkey(MYKEY_START)) {
#if defined(MMIYOO) || defined(QX1000)
#ifdef MMIYOO
                        /* one menu for everything (SDL_dsmenu_mmiyoo.h), opened as MENU+SELECT does */
                        set_key(MYKEY_MENU_ONION, 1);
#else
                        if (nds.menu.enable == 0) {
#ifdef QX1000
                            update_wayland_res(640, 480);
#endif
                            nds.menu.enable = 1;
                            usleep(100000);
                            handle_menu(-1);
                            hotkey = 0;
                            pre_keypad_bitmaps = evt.keypad.bitmaps = 0;
                        }
#endif
#endif

#if defined(TRIMUI) || defined(PANDORA) || defined(QX1000)
                        set_key(MYKEY_EXIT, 1);
#endif
                        set_key(MYKEY_START, 0);
                    }
#endif

#ifdef MMIYOO
                    if (nds.hotkey == HOTKEY_BIND_MENU) {
                        if (hotkey_mask && hit_hotkey(MYKEY_SELECT)) {
                            set_key(MYKEY_MENU_ONION, 1);
                            set_key(MYKEY_SELECT, 0);
                        }
                    }
#endif

#if defined(TRIMUI) || defined(PANDORA) || defined(QX1000)
                    if (hotkey_mask && hit_hotkey(MYKEY_SELECT)) {
                        set_key(MYKEY_MENU_ONION, 1);
                        set_key(MYKEY_SELECT, 0);
                    }
#endif

#ifdef FUNKEYS
                    if (hotkey_mask && hit_hotkey(MYKEY_SELECT)) {
                        set_key(MYKEY_EXIT, 1);
                        set_key(MYKEY_SELECT, 0);
                    }
#endif

                    if (hotkey_mask && hit_hotkey(MYKEY_R1)) {
#ifdef MMIYOO
                        static int pre_ff = 0;

                        if (pre_ff != nds.fast_forward) {
                            pre_ff = nds.fast_forward;
                            dtr_fastforward(nds.fast_forward);
                        }
                        set_key(MYKEY_FF, 1);
#endif

#if defined(TRIMUI) || defined(FUNKEYS) || defined(PANDORA)
                        set_key(MYKEY_QSAVE, 1);
#endif
                        set_key(MYKEY_R1, 0);
                    }

                    if (hotkey_mask && hit_hotkey(MYKEY_L1)) {
#ifdef MMIYOO
                        set_key(MYKEY_EXIT, 1);
#endif

#if defined(TRIMUI) || defined(FUNKEYS) || defined(PANDORA)
                        set_key(MYKEY_QLOAD, 1);
#endif
                        set_key(MYKEY_L1, 0);
                    }

#if defined(MMIYOO) || defined(QX1000)
                    if (hotkey_mask && hit_hotkey(MYKEY_R2)) {
                        set_key(MYKEY_QSAVE, 1);
                        set_key(MYKEY_R2, 0);
                    }

                    if (hotkey_mask && hit_hotkey(MYKEY_L2)) {
                        set_key(MYKEY_QLOAD, 1);
                        set_key(MYKEY_L2, 0);
                    }
#ifdef MMIYOO
                    {
                        /* the button of the stylus (L2, or the one chosen in Controls, Buttons): after the shortcuts, which took
                           theirs */
                        int pen = mmiyoo_bound_key(0);

                        if ((pen >= 0) && (evt.keypad.bitmaps & ~was & (1 << pen)) && (nds.menu.enable == 0) && (nds.menu.drastic.enable == 0)) {
                            evt.mode = (evt.mode == MMIYOO_KEYPAD_MODE) ? MMIYOO_MOUSE_MODE : MMIYOO_KEYPAD_MODE;
                            set_key(pen, 0);

                            if (evt.mode == MMIYOO_MOUSE_MODE) {
                                release_all_keys();
                                sync_mouse_pos = 1;
                            }
                            lower_speed = 0;
                        }
                    }
#else
                    else if (evt.keypad.bitmaps & (1 << MYKEY_L2)) {
                        if ((nds.menu.enable == 0) && (nds.menu.drastic.enable == 0)) {
                            evt.mode = (evt.mode == MMIYOO_KEYPAD_MODE) ? MMIYOO_MOUSE_MODE : MMIYOO_KEYPAD_MODE;
                            set_key(MYKEY_L2, 0);

                            if (evt.mode == MMIYOO_MOUSE_MODE) {
                                release_all_keys();
                                sync_mouse_pos = 1;
                            }
                            lower_speed = 0;
                        }
                    }
#endif
#endif
                }
            }
        }
        SDL_SemPost(event_sem);
        usleep(1000000 / 60);
    }
    
    return 0;
}

#ifdef MMIYOO
/* for the menu, which reads the buttons itself */
uint32_t mmiyoo_keys(void)
{
    return evt.keypad.bitmaps;
}

uint32_t mmiyoo_press(void)
{
    if (menu_w - menu_r > 32) {
        menu_r = menu_w - 32;
    }
    return (menu_r == menu_w) ? 0 : menu_q[menu_r++ & 31];
}

void mmiyoo_keys_clear(void)
{
    int cc = 0;

    SDL_SemWait(event_sem);
    for (cc=0; cc<=MYKEY_LAST_BITS; cc++) {
        SDL_SendKeyboardKey(SDL_RELEASED, SDL_GetScancodeFromKey(code[cc]));
    }
    hotkey = 0;
    pre_keypad_bitmaps = evt.keypad.bitmaps = 0;
    show_both = 0;
    SDL_SemPost(event_sem);
}
#endif

void MMIYOO_EventInit(void)
{
#ifdef MMIYOO
    DIR *dir = NULL;
#endif

    pre_keypad_bitmaps = 0;
    memset(&evt, 0, sizeof(evt));
    evt.mouse.maxx = 256;
    evt.mouse.maxy = 192;
    evt.mouse.x = evt.mouse.maxx >> 1;
    evt.mouse.y = evt.mouse.maxy >> 1;

#ifdef TRIMUI
    cust_key.gpio = NULL;
    cust_key.fd = open("/dev/mem", O_RDWR);
    if (cust_key.fd > 0) {
        cust_key.mem = mmap(0, 4096, PROT_READ | PROT_WRITE, MAP_SHARED, cust_key.fd, 0x01c20000);
        if (cust_key.mem != MAP_FAILED) {
            uint32_t *p = NULL;

            p = (uint32_t *)(cust_key.mem + 0x800 + (0x24 * 6) + 0x04);
            cust_key.pre_cfg = *p;
            *p &= 0xfff000ff;

            p = (uint32_t *)(cust_key.mem + 0x800 + (0x24 * 6) + 0x1c);
            *p |= 0x01500000;

            cust_key.gpio = (uint32_t *)(cust_key.mem + 0x800 + (0x24 * 6) + 0x10);
        }
    }
#endif
    evt.mode = MMIYOO_KEYPAD_MODE;

    event_fd = open(INPUT_DEV, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
    if(event_fd < 0){
        printf(PREFIX"Failed to open event0\n");
    }

    if((event_sem =  SDL_CreateSemaphore(1)) == NULL) {
        SDL_SetError("Can't create input semaphore");
        return;
    }

    running = 1;
    if((thread = SDL_CreateThreadInternal(EventUpdate, "MMIYOOInputThread", 4096, NULL)) == NULL) {
        SDL_SetError("Can't create input thread");
        return;
    }

#ifdef MMIYOO
    on_minui = getenv("DSFAST_MINUI") != NULL;
    dir = opendir("/mnt/SDCARD/.tmp_update");
    if (on_minui) {                             /* its keymon changes the volume */
        if (dir) {
            closedir(dir);
        }
    }
    else if (dir) {
        closedir(dir);
    }
    else {
        is_stock_os = 1;
        printf(PREFIX"Run on Stock OS\n");
    }
#endif
}

void MMIYOO_EventDeinit(void)
{
    running = 0;
    SDL_WaitThread(thread, NULL);
    SDL_DestroySemaphore(event_sem);
    if(event_fd > 0) {
        close(event_fd);
        event_fd = -1;
    }

#ifdef TRIMUI
    if (cust_key.fd > 0) {
        uint32_t *p = NULL;

        p = (uint32_t *)(cust_key.mem + 0x800 + (0x24 * 6) + 0x04);
        *p = cust_key.pre_cfg;
        munmap(cust_key.mem, 4096);
        close(cust_key.fd);

        cust_key.gpio = NULL;
        cust_key.fd = -1;
    }
#endif
}

#ifdef MMIYOO
extern void mmiyoo_autosave_tick(uint32_t keys);
#endif
void MMIYOO_PumpEvents(_THIS)
{
    SDL_SemWait(event_sem);
    if (nds.menu.enable) {
#if defined(MMIYOO) || defined(QX1000)
        int cc = 0;
        uint32_t bit = 0;
        uint32_t changed = pre_keypad_bitmaps ^ evt.keypad.bitmaps;

        for (cc=0; cc<=MYKEY_LAST_BITS; cc++) {
            bit = 1 << cc;
            if (changed & bit) {
                if ((evt.keypad.bitmaps & bit) == 0) {
                    handle_menu(cc);
                }
            }
        }
        pre_keypad_bitmaps = evt.keypad.bitmaps;
#endif
    }
    else {
        if (evt.mode == MMIYOO_KEYPAD_MODE) {
            if (pre_keypad_bitmaps != evt.keypad.bitmaps) {
                int cc = 0;
                uint32_t bit = 0;
                uint32_t changed = pre_keypad_bitmaps ^ evt.keypad.bitmaps;

                for (cc=0; cc<=MYKEY_LAST_BITS; cc++) {
                    bit = 1 << cc;

#ifdef MMIYOO
                    if ((nds.hotkey == HOTKEY_BIND_MENU) && (cc == MYKEY_MENU)) {
                        continue;
                    }
#endif

#if defined(TRIMUI) || defined(PANDORA) || defined(QX1000)
                    if (cc == MYKEY_MENU) {
                        continue;
                    }
#endif

                    if (changed & bit) {
                        SDL_SendKeyboardKey((evt.keypad.bitmaps & bit) ? SDL_PRESSED : SDL_RELEASED, SDL_GetScancodeFromKey(code[cc]));
                    }
                }

#if defined(TRIMUI) || defined(FUNKEYS) || defined(PANDORA)
                if (pre_keypad_bitmaps & (1 << MYKEY_R2)) {
                    set_key(MYKEY_R2, 0);
                }
                if (pre_keypad_bitmaps & (1 << MYKEY_L2)) {
                    set_key(MYKEY_L2, 0);
                }
#endif
                if (pre_keypad_bitmaps & (1 << MYKEY_QSAVE)) {
                    nds.state|= NDS_STATE_QSAVE;
                    set_key(MYKEY_QSAVE, 0);
                }
                if (pre_keypad_bitmaps & (1 << MYKEY_QLOAD)) {
                    nds.state|= NDS_STATE_QLOAD;
                    set_key(MYKEY_QLOAD, 0);
                }
                if (pre_keypad_bitmaps & (1 << MYKEY_FF)) {
                    nds.state|= NDS_STATE_FF;
                    set_key(MYKEY_FF, 0);
                }
                if (pre_keypad_bitmaps & (1 << MYKEY_MENU_ONION)) {
                    set_key(MYKEY_MENU_ONION, 0);
                }
                if (pre_keypad_bitmaps & (1 << MYKEY_EXIT)) {
                    release_all_keys();
                }
                pre_keypad_bitmaps = evt.keypad.bitmaps;
            }
        }
        else {
            int updated = 0;
            
            if (pre_keypad_bitmaps != evt.keypad.bitmaps) {
                uint32_t cc = 0;
                uint32_t bit = 0;
                uint32_t changed = pre_keypad_bitmaps ^ evt.keypad.bitmaps;
#ifdef MMIYOO
                int swap = mmiyoo_bound_key(1);
                int slow = ((mmiyoo_bound_key(0) == MYKEY_R1) || (swap == MYKEY_R1)) ? MYKEY_L2 : MYKEY_R1;
#else
                int swap = MYKEY_R2, slow = MYKEY_R1;
#endif

                if (changed & (1 << MYKEY_A)) {
                    SDL_SendMouseButton(vid.window, 0, (evt.keypad.bitmaps & (1 << MYKEY_A)) ? SDL_PRESSED : SDL_RELEASED, SDL_BUTTON_LEFT);
                }

                for (cc=0; cc<=MYKEY_LAST_BITS; cc++) {
                    bit = 1 << cc;
#ifdef MMIYOO
                    /* the menu opens with the stylus in use too; what it was touching is let go of */
                    if ((cc == MYKEY_MENU_ONION) || ((cc == MYKEY_MENU) && (nds.hotkey != HOTKEY_BIND_MENU))) {
                        if (changed & bit) {
                            SDL_SendMouseButton(vid.window, 0, SDL_RELEASED, SDL_BUTTON_LEFT);
                            SDL_SendKeyboardKey((evt.keypad.bitmaps & bit) ? SDL_PRESSED : SDL_RELEASED, SDL_GetScancodeFromKey(code[cc]));
                        }
                    }
#endif
                    if ((cc == MYKEY_FF) || (cc == MYKEY_QSAVE) || (cc == MYKEY_QLOAD) || (cc == MYKEY_EXIT) || ((int)cc == swap)) {
                        if (changed & bit) {
                            SDL_SendKeyboardKey((evt.keypad.bitmaps & bit) ? SDL_PRESSED : SDL_RELEASED, SDL_GetScancodeFromKey(code[cc]));
                        }
                    }
                    if ((int)cc == slow) {
                        if (changed & bit) {
                            lower_speed = (evt.keypad.bitmaps & bit);
                        }
                    }
                }
            }

            {
                uint32_t b = evt.keypad.bitmaps;
                int h = ((b >> MYKEY_RIGHT) & 1) - ((b >> MYKEY_LEFT) & 1);
                int v = ((b >> MYKEY_DOWN) & 1) - ((b >> MYKEY_UP) & 1);

                if (((nds.dis_mode == NDS_DIS_MODE_HH0) || (nds.dis_mode == NDS_DIS_MODE_HH1)) && (nds.keys_rotate == 0)) {
                    updated = pen_move(-v, h);  /* the console held on its side */
                }
                else {
                    updated = pen_move(h, v);
                }
            }
            check_mouse_pos();

            if (updated || sync_mouse_pos) {
                sync_mouse_pos = 0;
                send_mouse_pos();
            }

#if defined(TRIMUI) || defined(FUNKEYS) || defined(PANDORA)
                if (pre_keypad_bitmaps & (1 << MYKEY_R2)) {
                    set_key(MYKEY_R2, 0);
                }
                if (pre_keypad_bitmaps & (1 << MYKEY_L2)) {
                    set_key(MYKEY_L2, 0);
                }
#endif
            if (pre_keypad_bitmaps & (1 << MYKEY_QSAVE)) {
                set_key(MYKEY_QSAVE, 0);
            }
            if (pre_keypad_bitmaps & (1 << MYKEY_QLOAD)) {
                set_key(MYKEY_QLOAD, 0);
            }
            if (pre_keypad_bitmaps & (1 << MYKEY_FF)) {
                set_key(MYKEY_FF, 0);
            }
#ifdef MMIYOO
            if (pre_keypad_bitmaps & (1 << MYKEY_MENU_ONION)) {
                set_key(MYKEY_MENU_ONION, 0);
            }
#endif
            if (pre_keypad_bitmaps & (1 << MYKEY_EXIT)) {
                release_all_keys();
            }
            pre_keypad_bitmaps = evt.keypad.bitmaps;
        }
    }
    SDL_SemPost(event_sem);
#ifdef MMIYOO
    /* still here a second after it: the key did not get to DraStic. The way the system's SIGTERM goes */
    if (exit_want && !nds.menu.enable && ((now_ms() - exit_want) > 1000)) {
        static int sent = 0;

        if (!sent) {
            sent = 1;
            printf(PREFIX"exit: asked again\n");
            kill(getpid(), SIGTERM);
        }
    }
    mmiyoo_autosave_tick(evt.keypad.bitmaps);
#endif
}

#endif

#ifdef UNITTEST
    #include "unity_fixture.h"

TEST_GROUP(sdl2_event_mmiyoo);

TEST_SETUP(sdl2_event_mmiyoo)
{
}

TEST_TEAR_DOWN(sdl2_event_mmiyoo)
{
}

TEST(sdl2_event_mmiyoo, hit_hotkey)
{
    TEST_ASSERT_EQUAL(hit_hotkey(0), 0);
}

TEST_GROUP_RUNNER(sdl2_event_mmiyoo)
{
    RUN_TEST_CASE(sdl2_event_mmiyoo, hit_hotkey);
}
#endif

