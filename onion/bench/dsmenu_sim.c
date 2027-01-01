/* dsmenu_sim: the menu (dsmenu_core.h) with made-up values, drawn to PPM pictures. gcc -O2 -o sim dsmenu_sim.c; ./sim W H keys out.ppm
   keys: u d l r A B X L R, one letter each */
#include "../../sdl2/src/video/mmiyoo/dsmenu_core.h"
static int V[1400];
static char *lang[600]; static int nl;
static const char *dsm_v_tr(const char *s) { int i, n = (int)strlen(s); for (i = 0; i < nl; i++) if (!strncmp(lang[i], s, n) && lang[i][n] == '=') return lang[i] + n + 1; return s; }
static int dsm_v_hidden(int id) { return id == MI_WALL ? 0 : 0; }
static int dsm_v_disabled(int id) { return 0; }
static const char *yn[] = { "Off", "On" };
static void dsm_v_text(int id, char *o, int n)
{
    static const char *lay[] = { "Big + small", "Big + small 2", "One, 2x", "One, full", "Stacked", "Stacked, big", "Side by side", "Side, big", "Small + big", "Medium + big", "Centred", "Middle", "Book", "Book, turned", "One, 2x", "Full" };
    o[0] = 0;
    if (id >= MI_BTN0 && id < MI_BTN0 + N_BTN) { snprintf(o, n, "%s", dsm_keyn[id - MI_BTN0]); return; }
    switch (id) {
    case MI_SAVE: case MI_LOAD: snprintf(o, n, "Slot %d", V[MI_SAVE]); break;
    case MI_LAYOUT: case MI_ALT: snprintf(o, n, "%s", lay[V[id]]); break;
    case MI_CPU: snprintf(o, n, "%d MHz", 1800); break;
    case MI_ALPHA: snprintf(o, n, "%d%%", 70); break;
    case MI_POSITION: snprintf(o, n, "Top right"); break;
    case MI_SKIPTYPE: snprintf(o, n, "Automatic"); break;
    case MI_SKIPVAL: snprintf(o, n, "1"); break;
    case MI_APPLY: snprintf(o, n, "This game"); break;
    case MI_USER: snprintf(o, n, "Regis"); break;
    case MI_COLOR: snprintf(o, n, "%d", V[id]); break;
    case MI_CONTINUE: case MI_RESTART: case MI_CHEATS: case MI_EXIT: case MI_BUTTONS: case MI_KEYS: case MI_DELLOCAL: case MI_DEFAULTS: case MI_BTN_RESET: break;
    case MI_PENSLOW: snprintf(o, n, "50%%"); break;
    case MI_PENACC: snprintf(o, n, "7"); break;
    case MI_VERSION: snprintf(o, n, "1.0"); break;
    case MI_UPDATE: snprintf(o, n, "1.1"); break;
    case MI_AUTOSAVE: snprintf(o, n, "10 min"); break;
    default: snprintf(o, n, "%s", yn[V[id] & 1]);
    }
}
static int dsm_v_ends(int id) { return id == MI_CONTINUE || id == MI_RESTART || id == MI_EXIT ? 3 : V[id] <= 0 ? 1 : 0; }
static int dsm_v_step(int id, int d) { if (id == MI_LOAD) id = MI_SAVE; V[id] += d; if (V[id] < 0) { V[id] = 0; return 0; } if (V[id] > 15) { V[id] = 15; return 0; } return 1; }
static int dsm_v_action(int id) { if (id == MI_CONTINUE) return DR_CLOSE; if (id == MI_UPDATE) { static char t[20000]; FILE *f = fopen("/tmp/notes", "r"); if (f) { t[fread(t, 1, 19999, f)] = 0; fclose(f); } dsm_news_open(t); return DR_STAY; } if (id == MI_SAVE) { dsm_say("Saved in slot 1."); return DR_STAY; } return -1; }
static int dsm_v_cheats(void) { return 14; }
static int dsm_v_other_cheats(void) { return 1; }
static int dsm_v_cheat(int n, const char **a, const char **b, int *f) { static char s[40]; *f = n % 5 == 0; snprintf(s, 40, *f ? "Folder %d" : "Infinite lives and health %d", n); *a = s; *b = ""; return n & 1; }
static unsigned short shot[2][256 * 192];
static const unsigned short *dsm_v_shot(int s, int i) { return s == 3 ? 0 : shot[i]; }
static int dsm_v_wait(void) { return 0; }
static void dsm_v_slot(int s, char *o, int n) { if (s == 3) o[0] = 0; else snprintf(o, n, "27/12  23:1%d", s % 10); }
static int dsm_v_num(int id) { return id == MI_LOAD ? V[MI_SAVE] : V[id]; }
static void dsm_v_status(char *l, int ls, char *c, int cs, int *b) { snprintf(l, ls, "Grand Theft Auto - Chinatown Wars"); snprintf(c, cs, "23:24"); *b = 72; }
static int dsm_v_other(unsigned int cp, int f, const unsigned char **p, int *w, int *h, int *l, int *t, int *a, int *s) { (void)cp;(void)f;(void)p;(void)w;(void)h;(void)l;(void)t;(void)a;(void)s; return 0; }
int main(int c, char **v)
{
    int i; FILE *f; const char *k; char b[400];
    if (c > 6 && (f = fopen(v[6], "r"))) { while (fgets(b, 400, f)) { b[strcspn(b, "\n")] = 0; lang[nl++] = strdup(b); } fclose(f); }
    dsm_w = atoi(v[1]); dsm_h = atoi(v[2]); dsm_px = malloc(dsm_w * dsm_h * 4);
    for (i = 0; i < 256 * 192; i++) { shot[0][i] = (unsigned short)((i & 255) >> 3 | (i >> 8) >> 2 << 5); shot[1][i] = (unsigned short)(((i >> 11) + (i >> 3 & 31)) & 1 ? 0x4a69 : 0x8c51); }
    V[MI_LAYOUT] = 8; V[MI_ALT] = 3; V[MI_COLOR] = c > 5 ? atoi(v[5]) : 11; V[MI_SAVE] = 1; V[MI_SOUND] = V[MI_THREAD3D] = V[MI_EDGES] = 1;
    for (k = v[3]; *k; k++) { static const char m[] = "udlrABXLR"; const char *p = strchr(m, *k); if (p) dsm_key((int)(p - m)); }
    dsm_draw();
    f = fopen(v[4], "wb"); fprintf(f, "P6 %d %d 255\n", dsm_w, dsm_h);
    for (i = 0; i < dsm_w * dsm_h; i++) { unsigned char q[3] = { dsm_px[i] >> 16, dsm_px[i] >> 8, dsm_px[i] }; fwrite(q, 1, 3, f); }
    fclose(f); return 0;
}
