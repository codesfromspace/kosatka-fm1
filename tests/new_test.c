/* SPDX-License-Identifier: MPL-2.0
 * What 0.2 added: the new sounds' pitch and level, keys, chords, the commands of $, and 0.1's saved data. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "../app/core/kosatka.h"
static int fails, got[64], ngot;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)
static void midi(uint8_t st, uint8_t a, uint8_t b) { (void)b; if ((st & 0xF0) == 0x90 && ngot < 64) got[ngot++] = a; }
static float pcm[44100 * 8];
static kos_settings_t set = {.magic = KOS_SET_MAGIC, .tone = 4, .follow = 1};
static kos_slots_t slots;
static void grid(int i, const char *s, int bpm)      /* text into the player's place i */
{
    orca_t *o = kos_grid(); static char keep[KOS_CELLS];
    memcpy(keep, o->g, KOS_CELLS); orca_load(o, s);
    slots.magic = KOS_SLOT_MAGIC; slots.s[i].used = 1; slots.s[i].bpm = (uint8_t)bpm; memcpy(slots.s[i].g, o->g, KOS_CELLS);
}
static void start(int i) { kos_panic(); set.preset = (uint8_t)kos_own(i); kos_init(&set, &slots); ngot = 0; }
static void run(double sec) { static float b[512]; int n = (int)(sec * 44100) / 256, i, j; for (i = 0; i < n; i++) { kos_render(b, 256); for (j = 0; j < 256 && i * 256 + j < 44100 * 8; j++) pcm[i * 256 + j] = b[2 * j]; for (j = 0; j < 512; j++) if (!(fabsf(b[j]) <= 1.01f)) { CHECK(!"sample in range"); return; } } }
static double power(double hz, int a, int n) { double re = 0, im = 0; int i; for (i = 0; i < n; i++) { double w = 0.5 - 0.5 * cos(2 * M_PI * i / n); re += w * pcm[a + i] * cos(2 * M_PI * hz * i / 44100); im += w * pcm[a + i] * sin(2 * M_PI * hz * i / 44100); } return re * re + im * im; }
static double peak_near(double hz, int a, int n) { double best = 0, at = 0, c; for (c = -120; c <= 120; c += 2) { double p = power(hz * pow(2, c / 1200), a, n); if (p > best) { best = p; at = c; } } return at; }
static int cell_is(const char *msg) { kos_cell_t c[KOS_ROWS][KOS_W]; int z, i; kos_screen(c, &z); for (i = 0; msg[i]; i++) if (c[22][i].glyph != (uint8_t)(msg[i] - 32)) return 0; return 1; }
int main(void)
{
    int i; char t[200];
    kos_midi = midi;
    for (i = 0; i < 4; i++) {                            /* the new sounds, low to high */
        static const char CH[] = "89ab"; static const char *N[] = {"plocha 8", "vítr 9", "struna a", "hlubina b"}; int oc;
        for (oc = 1; oc <= 5; oc += 2) {
            double hz = 440 * pow(2, (oc * 12 + 24 + 9 - 69) / 12.0), q = 0, off; int j, a = i == 2 ? 11025 : 44100 * 3 / 2, n = i == 2 ? 44100 : 44100 * 3 / 2;   /* a string fades */
            sprintf(t, ".Dw\n.*:%c%dAgw", CH[i], oc); grid(0, t, 60); start(0); kos_button(K_PLAY); run(4);
            for (j = a; j < a + n; j++) q += pcm[j] * pcm[j];
            off = peak_near(hz, a, n);
            printf("%-10s A%d: rms %.3f, %+.0f cents\n", N[i], oc, sqrt(q / n), off);
            CHECK(sqrt(q / n) > 0.01 && sqrt(q / n) < 0.45); CHECK(fabs(off) <= (i == 1 ? 60 : 12));
        }
    }
    /* keys: C minor takes E down to d#, leaves drums alone; a chord from the key, and an open one without it */
    grid(0, ".Dw\n.*$KC2\n......\n.D4\n.*:04E\n......\n.D4\n.*:64E", 120); start(0); kos_button(K_PLAY); run(0.9);
    CHECK(ngot >= 4 && got[2] == 75 && got[3] == 76);
    grid(0, ".Dw\n.*$kD2\n......\n.Dw\n.*=33F", 120); start(0); kos_button(K_PLAY); run(0.3);
    CHECK(ngot == 3 && got[0] == 65 && got[1] == 69 && got[2] == 72);             /* F a C, in D minor */
    grid(0, ".Dw\n.*=33D", 120); start(0); kos_button(K_PLAY); run(0.3);
    CHECK(ngot == 3 && got[0] == 62 && got[1] == 69 && got[2] == 74);
    /* the commands */
    grid(0, ".Dw\n.*$bpm:140.\n....\n.Dw\n.*$T9\n....\n.Dw\n.*$ra", 60); start(0); kos_button(K_PLAY); run(0.2);
    CHECK(kos_settings()->tone == 9 && kos_settings()->rev == 10);
    { kos_cell_t c[KOS_ROWS][KOS_W]; int z; kos_screen(c, &z); CHECK(c[0][26].glyph == '1' - 32 && c[0][27].glyph == '4' - 32 && c[0][28].glyph == '0' - 32); }
    grid(0, ".D4\n.*$F100", 240); start(0); kos_button(K_PLAY); run(0.04); CHECK(kos_grid()->frame < 5); run(0.28); CHECK(kos_grid()->frame >= 100 && kos_grid()->frame <= 104);
    grid(0, ".D4\n.*$stop", 120); start(0); kos_button(K_PLAY); run(0.3); CHECK(kos_playing()); run(0.4); CHECK(!kos_playing());
    grid(0, ".D4\n.*$Q1", 120); start(0); kos_tick_ui(0); kos_button(K_PLAY); run(0.1); kos_tick_ui(5000); CHECK(cell_is("$: tomu"));
    /* $m: to another grid and back, never over unsaved work, not to an empty place */
    grid(0, "........\n.D4\n.*:03C\n..\n.D8\n......\n4D4\n..$M2", 240); grid(1, "........\n.D4\n.*:04G\n..\n4D4\n..$M1", 200);
    start(0); kos_button(K_PLAY);
    { int s = 0, was = -1;  for (i = 0; i < 400; i++) { run(0.02); if (kos_settings()->preset != was) { was = kos_settings()->preset; s++; } } printf("$m: %d changes of grid in 8 s\n", s); CHECK(s >= 6 && s <= 9); }
    grid(2, ".Dg....\n.*$M4..\n.D4....\n.*:03C.", 240); grid(3, ".D4....\n.*:03D.", 240);   /* the beat goes on across the change */
    start(2); kos_button(K_PLAY); run(1.9); CHECK(ngot == 8 && got[3] == 60 && got[4] == 62);
    start(0); kos_tick_ui(0); kos_button(K_FX); kos_button(K_PLAY); run(1.2); kos_tick_ui(9000); CHECK(kos_settings()->preset == kos_own(0) && cell_is("$m: nej"));
    grid(0, ".D4\n.*$M5", 120); start(0); kos_tick_ui(0); kos_button(K_PLAY); run(0.7); kos_tick_ui(5000); CHECK(kos_settings()->preset == kos_own(0) && cell_is("$m: tam"));
    /* 0.1's settings: its first own grid was preset 6 */
    { kos_settings_t old = {.magic = KOS_SET_MAGIC_01, .preset = 6, .tone = 7, .rev = 3, .zoom = 1}; char was[KOS_CELLS];
      grid(0, "..\n..:03C\n..D4", 133); memcpy(was, slots.s[0].g, KOS_CELLS); kos_init(&old, &slots);
      CHECK(kos_settings()->preset == kos_own(0) && kos_settings()->tone == 7 && kos_settings()->rev == 3 && kos_settings()->zoom == 1);
      was[2 * KOS_W + KOS_W + 2] = kos_grid()->g[2 * KOS_W + KOS_W + 2]; CHECK(!memcmp(was, kos_grid()->g, KOS_CELLS) && !memcmp(kos_slots()->s[0].g, slots.s[0].g, KOS_CELLS));
      old.preset = 3; kos_init(&old, &slots); CHECK(kos_settings()->preset == 3); }
    printf(fails ? "%d FAILED\n" : "new: all passed\n", fails);
    return fails != 0;
}
