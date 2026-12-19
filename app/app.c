/* SPDX-License-Identifier: MPL-2.0
 * Kosatka on the FM-1: the instrument (core/, no hardware in it) wired to fm1-base's screen, panel, sound, flash and
 * USB-MIDI. Part of the unity build, after the platform: gfx.c is in scope. */
#include "core/kosatka.h"

/* the core's panel names are in plat.h's order */
typedef char same_buttons[(int)K_NB == (int)NB && (int)K_PLAY == (int)B_PLAY && (int)K_OCTUP == (int)B_OCTUP ? 1 : -1];
typedef char same_encoders[(int)KE_N == (int)NE && (int)KE_K4 == (int)EN_K4 ? 1 : -1];
typedef char same_keys[KOS_NKEYS == NKEYS ? 1 : -1];
typedef char slots_fit[sizeof(kos_slots_t) <= 3900u ? 1 : -1];   /* one 4 KiB sector with its header */

static void send_midi(uint8_t st, uint8_t a, uint8_t b)
{
    plat_midi_send((uint32_t)st >> 4 | (uint32_t)st << 8 | (uint32_t)a << 16 | (uint32_t)b << 24, TO_USB);
}

void app_init(void)
{
    static kos_settings_t set;
    static kos_slots_t slots PLAT_POOL;
    int a = plat_store_load(OBJ_SETTINGS, &set, sizeof set) >= (int)KOS_SET_SIZE_OLD;   /* what is not there stays 0 */
    int b = plat_store_load(OBJ_SLOTS, &slots, sizeof slots) == (int)sizeof slots;
    kos_midi = send_midi;
    kos_init(a ? &set : 0, b ? &slots : 0);
}

void app_render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    static float buf[2u * APP_BLOCK];
    static float gain;                       /* glides to MASTER, so turning it does not click */
    float want = (float)master_q12 * (8300000.0f / 4096.0f);
    uint32_t i, pkt;
    int port;
    while (plat_midi_in(&pkt, &port))        /* nothing listens to MIDI yet: the queue is kept empty */
        ;
    while (n) {
        uint32_t m = n < APP_BLOCK ? n : APP_BLOCK;
        kos_render(buf, m);
        for (i = 0; i < m; i++) {
            gain += (want - gain) * 0.004f;
            lr[2u * i] = (int32_t)(buf[2u * i] * gain);
            lr[2u * i + 1u] = (int32_t)(buf[2u * i + 1u] * gain);
        }
        lr += 2u * m;
        n -= m;
    }
}

void app_panic(void) { kos_panic(); }
void app_say(const char *a, const char *b) { kos_say(a ? a : "", b ? b : ""); }

/* ----------------------------------------------------------------- input --- */
static struct { uint32_t keys, buttons; } held;
static void input(void)
{
    uint32_t keys = plat_keys(), btn = plat_buttons(), i;
    for (i = 0; i < NB; i++)                 /* the buttons first: a layer chosen with a key counts for it */
        if (btn & ~held.buttons & 1u << i)
            kos_button((int)i);
    for (i = 0; i < NKEYS; i++)
        if (keys & ~held.keys & 1u << i)
            kos_key((int)i);
    for (i = 0; i < NE; i++)
        kos_enc((int)i, (int)plat_enc((int)i));
    held.keys = keys;
    held.buttons = btn;
    if (kos_want_save())
        kos_saved(plat_store_save(OBJ_SLOTS, kos_slots(), sizeof(kos_slots_t)) == 0
                  && plat_store_save(OBJ_SETTINGS, kos_settings(), sizeof(kos_settings_t)) == 0);
    if (kos_want_theme() && plat_store_save(OBJ_SETTINGS, kos_settings(), sizeof(kos_settings_t)))
        kos_say("BARVY SE NEULOŽILY", "");
    plat_glow(1);
    plat_leds(btn | kos_lit_buttons(), keys | kos_lit_keys());
}
void app_input_only(void) { input(); }

/* ---------------------------------------------------------------- screen --- */
static kos_cell_t cells[KOS_ROWS][KOS_W] PLAT_POOL, shown[KOS_ROWS][KOS_W] PLAT_POOL;
static int shown_zoom = -1;
static uint32_t shown_look;

static int same(const kos_cell_t *a, const kos_cell_t *b) { return a->glyph == b->glyph && a->fg == b->fg && a->bg == b->bg; }
static uint16_t colour(uint32_t i)
{
    uint32_t c = kos_rgb[i < PC_N ? i : 0u];
    return RGB(c >> 16 & 255u, c >> 8 & 255u, c & 255u);
}

/* row y's cells x0 .. x1-1, in one transfer */
static void draw_run(int y, int x0, int x1, int big)
{
    int s = big ? 2 : 1, head = y == 0, grid = y > 0 && y <= KOS_H;
    int top = head ? 0 : grid ? 16 + (y - 1) * 10 * s : 216 + (y - 1 - KOS_H) * 12;
    int h = head ? 14 : grid ? 10 * s : 12, pad = head ? 2 : grid ? 0 : 1, x, i, j;
    cv_begin((uint32_t)((x1 - x0) * 8 * s), (uint32_t)h, C_BLACK);
    for (x = x0; x < x1; x++) {
        const kos_cell_t *c = &cells[y][x];
        uint16_t fg = colour(c->fg);
        uint8_t r[10];
        kos_glyph(c->glyph, r);
        cv_rect((x - x0) * 8 * s, 0, 8 * s, h, colour(c->bg));
        for (j = 0; j < 10 * s && pad + j < h; j++)
            for (i = 0; i < 8 * s; i++)
                if (r[j / s] >> (7 - i / s) & 1)
                    cv_pset((x - x0) * 8 * s + i, pad + j, fg);
    }
    cv_blit((uint32_t)(x0 * 8 * s), (uint32_t)top);
}

static void draw(void)                       /* only what changed since the last time */
{
    int zoom, y, x, x0;
    kos_screen(cells, &zoom);
    if (kos_look() != shown_look) {          /* other colours: all of it, and the strip between the header and the grid */
        shown_look = kos_look();
        shown_zoom = -1;
        lcd_fill(0, 14, 240, 2, colour(PC_BG));
    }
    for (y = 0; y < KOS_ROWS; y++) {
        int grid = y > 0 && y <= KOS_H, big = grid && zoom, all = shown_zoom < 0 || (grid && zoom != shown_zoom);
        int cols = big ? KOS_W / 2 : KOS_W;
        if (big && y > KOS_H / 2)
            continue;
        for (x = 0; x < cols;) {
            if (!all && same(&cells[y][x], &shown[y][x])) {
                x++;
                continue;
            }
            for (x0 = x; x < cols && (all || !same(&cells[y][x], &shown[y][x])); x++)
                shown[y][x] = cells[y][x];
            draw_run(y, x0, x, big);
        }
    }
    shown_zoom = zoom;
}

void app_ui_init(void)
{
    lcd_fill(0, 0, 240, 240, colour(PC_BG));
    shown_look = kos_look();
    shown_zoom = -1;
}

void app_frame(void)
{
    input();
    kos_tick_ui(plat_ms());
    draw();
}

#ifdef PLAT_HOST
int app_expect(const char *what, int *got)   /* the simulator's checks */
{
    if (!strcmp(what, "preset"))
        *got = kos_settings()->preset;
    else if (!strcmp(what, "playing"))
        *got = kos_playing();
    else if (!strncmp(what, "cell", 4))      /* cellN: the character in cell N, row by row */
        *got = kos_grid()->g[atoi(what + 4) % KOS_CELLS];
    else if (!strcmp(what, "view"))
        *got = kos_view();
    else if (!strcmp(what, "lesson"))
        *got = kos_lesson();
    else if (!strcmp(what, "theme"))
        *got = kos_settings()->theme;
    else if (!strcmp(what, "dirty"))
        *got = (int)(kos_lit_buttons() >> K_SAVE & 1u);
    else
        return 0;
    return 1;
}
#endif
