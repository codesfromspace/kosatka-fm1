/* SPDX-License-Identifier: MPL-2.0
 * The instrument without hardware: types on the keys, saves, reloads, plays, checks; writes screens (PPM) and sound (WAV). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include "../app/core/kosatka.h"
static int fails, ons, offs, midi_notes[16][128];
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)
static void midi(uint8_t st, uint8_t a, uint8_t b)
{
    (void)b;
    if ((st & 0xF0) == 0x90) { ons++; midi_notes[st & 15][a]++; }
    if ((st & 0xF0) == 0x80) { offs++; midi_notes[st & 15][a]--; }
}
static const char *dir;
static void shot(const char *name)
{
    kos_cell_t c[KOS_ROWS][KOS_W];
    static uint8_t px[240][240][3];
    char path[512];
    int z, x, y, i, j;
    FILE *f;
    memset(px, 0, sizeof px);
    kos_screen(c, &z);
    for (y = 0; y < KOS_ROWS; y++)
        for (x = 0; x < KOS_W; x++) {
            int grid = y > 0 && y <= KOS_H, s = grid && z ? 2 : 1, top = y == 0 ? 0 : grid ? 16 + (y - 1) * 10 * s : 216 + (y - 21) * 12;
            int h = y == 0 ? 14 : grid ? 10 * s : 12, pad = y == 0 ? 2 : grid ? 0 : 1;
            uint8_t r[10];
            if (grid && z && (x >= KOS_W / 2 || y > KOS_H / 2)) continue;
            kos_glyph(c[y][x].glyph, r);
            for (j = 0; j < h; j++)
                for (i = 0; i < 8 * s; i++) {
                    int gy = (j - pad) / s, on = j >= pad && gy < 10 && (r[gy] >> (7 - i / s) & 1);
                    uint32_t rgb = kos_rgb[on ? c[y][x].fg : c[y][x].bg];
                    uint8_t *p = px[top + j][x * 8 * s + i];
                    p[0] = (uint8_t)(rgb >> 16); p[1] = (uint8_t)(rgb >> 8); p[2] = (uint8_t)rgb;
                }
        }
    snprintf(path, sizeof path, "%s/%s.ppm", dir, name);
    f = fopen(path, "wb"); fprintf(f, "P6 240 240 255\n"); fwrite(px, 1, sizeof px, f); fclose(f);
}
static void play(double sec, const char *wav, double *peak, double *rms)
{
    static float b[512];
    int n = (int)(sec * 44100) / 256, i, j; double p = 0, q = 0, jump = 0, last = 0; FILE *f = 0; char path[512];
    if (wav) { uint32_t len = (uint32_t)n * 256 * 4; uint32_t h[11] = {0x46464952, len + 36, 0x45564157, 0x20746D66, 16, 0x00020001, 44100, 176400, 0x00100004, 0x61746164, len};
        snprintf(path, sizeof path, "%s/%s.wav", dir, wav); f = fopen(path, "wb"); fwrite(h, 4, 11, f); }
    for (i = 0; i < n; i++) {
        kos_render(b, 256);
        for (j = 0; j < 512; j++) { double s = b[j]; int16_t t = (int16_t)lrint(s * 32000); if (!(fabs(s) <= 1.01)) { printf("bad sample %f\n", s); fails++; return; }
            if (fabs(s) > p) p = fabs(s); q += s * s; if (!(j & 1)) { if (fabs(s - last) > jump) jump = fabs(s - last); last = s; } if (f) fwrite(&t, 2, 1, f); }
    }
    if (f) fclose(f);
    *peak = p; *rms = sqrt(q / (n * 512.0));
}
static const char KEYS_UP[] = "KALBMCNODPEQRFSGTHUVIWJXY#Z";    /* key 0..26 in the capital layer, # the layer key */
static void type(const char *s)
{
    for (; *s; s++) { int i; for (i = 0; i < 27 && KEYS_UP[i] != *s; i++); if (i < 27) kos_key(i); }
}
int main(int argc, char **argv)
{
    double p, q; int i, j; static kos_slots_t keep; static kos_settings_t kset; static const char *N[] = {"prvni", "priliv", "zahrada", "euklid", "poslicci", "dron", "akordy", "krajina"};
    dir = argc > 1 ? argv[1] : ".";
    kos_midi = midi;
    kos_init(0, 0);
    shot("01-start");
    for (i = 0; i < 8; i++) {
        kos_enc(KE_PRESET, i ? 1 : -1);
        kos_button(K_PLAY);
        play(12, N[i], &p, &q);
        printf("%-9s peak %.2f rms %.3f\n", N[i], p, q);
        CHECK(p > 0.1 && p < 1.0 && kos_playing());
        if (i == 5) shot("02-dron");
        kos_button(K_PLAY);
        play(0.1, 0, &p, &q);
    }
    for (i = 0; i < 16; i++) for (j = 0; j < 128; j++) CHECK(midi_notes[i][j] == 0);
    printf("midi: %d on, %d off\n", ons, offs); CHECK(ons == offs && ons > 100);
    play(6, 0, &p, &q); play(1, 0, &p, &q); printf("tail after stop: %.5f\n", p); CHECK(p < 0.01);
    /* an empty place: type a tone with the keys, as a player would */
    kos_enc(KE_PRESET, 1); CHECK(kos_settings()->preset == kos_own(0));
    type("D#E");                              /* D, then the digit layer: E's key is 4 */
    CHECK(orca_at(kos_grid(), 1, 3) == 'D' && orca_at(kos_grid(), 2, 3) == '4');
    kos_enc(KE_K1, -1); kos_enc(KE_K2, 1);
    type("NAD#C");                            /* N's key is ':', A and D 0 and 3, the layer back, C */
    CHECK(!strncmp(kos_grid()->g + 4 * 30 + 2, ":03C", 4));
    kos_button(K_SEQ); play(0.2, 0, &p, &q); printf("one step: peak %.2f\n", p); CHECK(p > 0.05);
    shot("03-prvni-ton"); kos_button(K_HOME); shot("04-zoom"); kos_button(K_HOME);
    /* select, copy, paste, erase, undo */
    kos_enc(KE_K1, -20); kos_enc(KE_K2, -20); kos_enc(KE_K1, 1); kos_enc(KE_K2, 3);
    kos_button(K_SEL); kos_enc(KE_K1, 4); kos_enc(KE_K2, 1); shot("05-vyber"); kos_button(K_EDIT);
    kos_enc(KE_K2, 4); kos_button(K_GLO);
    CHECK(orca_at(kos_grid(), 5, 8) == 'D'  && orca_at(kos_grid(), 9, 9) == 'C');
    kos_button(K_LFO); CHECK(orca_at(kos_grid(), 5, 8) == '.');
    kos_button(K_ENV); kos_button(K_LFO);
    CHECK(kos_lit_buttons() >> K_SAVE & 1);
    kos_enc(KE_SELECT, 5);
    kos_button(K_SAVE); CHECK(kos_want_save() && !kos_want_save()); kos_saved(1); CHECK(!(kos_lit_buttons() >> K_SAVE & 1));
    keep = *kos_slots(); kset = *kos_settings();
    { char g[600]; memcpy(g, kos_grid()->g, 600); kos_init(&kset, &keep);   /* a power cycle */
      CHECK(kos_settings()->preset == kos_own(0)); g[4 * 30 + 1] = kos_grid()->g[4 * 30 + 1]; CHECK(!memcmp(g, kos_grid()->g, 600)); }
    kos_button(K_PLAY); play(2, 0, &p, &q); CHECK(p > 0.05); shot("06-po-zapnuti"); kos_button(K_PLAY);
    /* an example saved goes into the first free place; six places, then no more */
    kos_enc(KE_PRESET, -1); for (i = 0; i < 5; i++) { kos_enc(KE_PRESET, -1 - 0); while (kos_settings()->preset >= kos_own(0)) kos_enc(KE_PRESET, -1); kos_button(K_SAVE); CHECK(kos_want_save()); CHECK(kos_settings()->preset == kos_own(1) + i); kos_saved(1); }
    while (kos_settings()->preset >= kos_own(0)) kos_enc(KE_PRESET, -1);
    kos_button(K_SAVE); CHECK(!kos_want_save());
    /* damaged saves, and a player who hits everything while it plays */
    { uint8_t *b = (uint8_t *)&keep; srand(3); for (i = 4; i < (int)sizeof keep; i++) b[i] = (uint8_t)rand(); b = (uint8_t *)&kset; for (i = 4; i < (int)sizeof kset; i++) b[i] = (uint8_t)rand(); kos_init(&kset, &keep); }
    for (i = 0; i < 60000; i++) {
        static float b[512]; kos_cell_t c[KOS_ROWS][KOS_W]; int z, r = rand() % 10;
        if (r < 5) kos_key(rand() % 27); else if (r < 7) kos_enc(rand() % KE_N, rand() % 9 - 4); else if (r < 9) kos_button(rand() % K_NB);
        if (i % 4 == 0) { kos_render(b, 256); for (j = 0; j < 512; j++) if (!(fabsf(b[j]) <= 1.01f)) { printf("bad sample\n"); return 1; } }
        kos_tick_ui((uint32_t)i * 3u); kos_screen(c, &z); (void)kos_lit_keys();
        for (j = 0; j < KOS_CELLS; j++) if (kos_grid()->g[j] < 33 || kos_grid()->g[j] > 122) { printf("bad cell\n"); return 1; }
    }
    kos_panic();
    for (i = 0; i < 16; i++) for (j = 0; j < 128; j++) if (midi_notes[i][j] != 0) { CHECK(!"hanging MIDI note"); i = 16; break; }
    { static float b[512]; clock_t t0; kos_init(0, 0); kos_button(K_PLAY); t0 = clock(); for (i = 0; i < 44100 * 60 / 256; i++) kos_render(b, 256); printf("a minute of sound in %.0f ms here\n", 1000.0 * (double)(clock() - t0) / CLOCKS_PER_SEC); }
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
