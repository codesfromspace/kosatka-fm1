/* SPDX-License-Identifier: MPL-2.0
 * What 0.3 added: the songs, the manual, the lessons, the colours. Every text fits and can be drawn, every example that
 * has a note plays, a lesson gives the player's grid back, the colours are kept and can be read. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../app/core/kosatka.h"
#include "../app/core/kos_book.h"
#include "../app/core/kos_examples.h"
#include "../app/core/kos_font.h"
static int fails, ons;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)
static void midi(uint8_t st, uint8_t a, uint8_t b) { (void)a; (void)b; ons += (st & 0xF0) == 0x90; }
static double loud;
static void run(double sec) { static float b[512]; int n = (int)(sec * 44100 / 256) + 1, i, j; loud = 0; for (i = 0; i < n; i++) { kos_render(b, 256); for (j = 0; j < 512; j++) { if (!(fabsf(b[j]) <= 1.01f)) { CHECK(!"sample in range"); return; } if (fabs(b[j]) > loud) loud = fabs(b[j]); } } }
static int drawable(const char *s)                       /* every character has a glyph */
{
    for (; *s; s++) {
        uint32_t c = (uint8_t)*s, i;
        if (c == '\n' || (c >= 32 && c < 127)) continue;
        c = (c & 31u) << 6 | ((uint8_t)*++s & 63u);
        for (i = 0; i < KOS_EXTRA && kos_extra[i] != c; i++) ;
        if (i == KOS_EXTRA) { printf("no glyph U+%04X\n", c); return 0; }
    }
    return 1;
}
static int rows(const char *s, int most, const char *who)   /* at most 30 characters a row, at most so many rows */
{
    int n = 1, w = 0, ok = 1, mark = 1;
    for (; *s; s++) {
        if (*s == '\n') { n++; w = 0; mark = 1; continue; }
        if (mark && *s == '^') { mark = 0; continue; }
        mark = 0;
        if (((uint8_t)*s & 0xC0) != 0x80 && ++w > 30) ok = 0;
    }
    if (!ok || n > most) printf("%s: too long\n", who);
    return ok && n <= most;
}
static int text_at(int y, int x, const char *s)           /* ASCII only */
{
    kos_cell_t c[KOS_ROWS][KOS_W]; int z, i;
    kos_screen(c, &z);
    for (i = 0; s[i]; i++) if (c[y][x + i].glyph != (uint8_t)(s[i] - 32)) return 0;
    return 1;
}
static const char KEYS[] = "KALBMCNODPEQRFSGTHUVIWJXY@Z";  /* key 0..26, @ the layer key */
static void key(char c) { int i; for (i = 0; KEYS[i] != c; i++) ; kos_key(i); }
static void digits(void) { kos_button(K_OCTUP); key('@'); }
static double lum(uint32_t c) { double s = 0; int i; static const double W[3] = {0.0722, 0.7152, 0.2126}; for (i = 0; i < 3; i++) { double v = (c >> 8 * i & 255) / 255.0; s += W[i] * (v <= 0.03928 ? v / 12.92 : pow((v + 0.055) / 1.055, 2.4)); } return s; }
static double contrast(uint32_t a, uint32_t b) { double x = lum(a) + 0.05, y = lum(b) + 0.05; return x > y ? x / y : y / x; }
static void preset(int p) { while (kos_settings()->preset != p) kos_enc(KE_PRESET, 1); }

int main(void)
{
    static const char OPS[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ*#:%!?=$";
    uint32_t i, j; char *src; long n; FILE *f;
    kos_midi = midi;
    f = fopen("app/core/kosatka.c", "rb"); fseek(f, 0, SEEK_END); n = ftell(f); rewind(f); src = calloc(1, (size_t)n + 1); CHECK(fread(src, 1, (size_t)n, f) == (size_t)n); fclose(f);
    CHECK(drawable(src)); free(src);                       /* the messages of the instrument itself */
    /* the manual: one page for every sign; every example goes into the grid and, if it has a note, is heard */
    for (i = 0; OPS[i]; i++) { int k = 0; for (j = 0; j < KOS_NPAGE; j++) k += kos_pages[j].op == OPS[i]; if (k != 1) printf("%c: %d pages\n", OPS[i], k); CHECK(k == 1); }
    for (i = 0; i < KOS_NPAGE; i++) {
        const kos_page_t *p = &kos_pages[i]; char who[3] = {p->op ? p->op : '-', 0, 0}; const char *s; int ex = 0, note = 0;
        CHECK(rows(p->text, 18, p->title ? p->title : who) && drawable(p->text) && (p->title || p->op) && (!p->title || drawable(p->title)));
        for (s = p->text; *s; s = strchr(s, '\n') ? strchr(s, '\n') + 1 : s + strlen(s)) if (*s == '>') { const char *e = s + strcspn(s, "\n"); ex = 1; for (; s < e; s++) note |= strchr(":%=", *s) != 0; }
        kos_init(0, 0); kos_panic(); preset(kos_own(5)); digits(); key('T'); CHECK(kos_view() == 1);
        kos_enc(KE_K1, (int)i); if (p->title && p->title[0] == 'T' && p->title[1] == 'l') CHECK(text_at(1, 0, "Tla"));
        if (p->op && !p->title) CHECK(text_at(1, 0, who));
        kos_tick_ui(1); kos_button(K_EDIT); kos_button(K_HOME); CHECK(kos_view() == 0); kos_enc(KE_K1, -9); kos_enc(KE_K2, 1 - 3); kos_button(K_GLO);
        if (!ex) continue;
        ons = 0; kos_enc(KE_SELECT, 60); kos_button(K_PLAY); run(18); kos_button(K_PLAY);
        if (note ? (p->op == 'H' ? ons != 0 : ons == 0 || loud < 0.01) : ons != 0) { printf("page %u %s: %d notes, %.3f\n", i, p->title ? p->title : who, ons, loud); CHECK(!"its example plays"); }
        if (p->op == 'H') { kos_enc(KE_K1, -9); kos_enc(KE_K2, -20); kos_enc(KE_K2, 1); for (j = 0; j < 4; j++) { kos_button(K_ENV); kos_enc(KE_K1, 1); } kos_button(K_PLAY); run(3); CHECK(ons > 3); }
    }
    printf("manual: %u pages\n", (unsigned)KOS_NPAGE);
    /* the page of what the cursor is on; keys look signs up; nothing is typed under it */
    kos_init(0, 0); preset(0); digits(); key('T'); CHECK(text_at(1, 0, "Prvn")); kos_button(K_HOME);
    kos_enc(KE_K2, 3); digits(); key('T'); CHECK(text_at(1, 0, "D ")); kos_button(K_OCTUP); key('R'); CHECK(text_at(1, 0, "R ")); kos_button(K_OCTDN); key('C'); CHECK(text_at(1, 0, "C "));
    digits(); key('S'); CHECK(text_at(1, 0, "P")); key('Z'); CHECK(text_at(1, 0, "Akord")); { char was[KOS_CELLS]; memcpy(was, kos_grid()->g, KOS_CELLS); kos_button(K_FX); kos_button(K_ENV); kos_button(K_GLO); kos_button(K_LFO); kos_enc(KE_K3, 1); key('A'); CHECK(!memcmp(was, kos_grid()->g, KOS_CELLS)); }
    key('T'); CHECK(kos_view() == 0);
    /* the songs: T on each one's heading tells what is done in it */
    for (i = 0; i < KOS_NEX; i++) { char t[3] = {0, 0, 0}; kos_init(0, 0); preset((int)i); digits(); key('T'); CHECK(text_at(0, 0, "N")); t[0] = kos_examples[i].name[0]; CHECK((uint8_t)t[0] >= 128 || text_at(1, 0, t)); CHECK(kos_grid()->g[1] != '#' || !text_at(1, 2, "pozn")); CHECK(text_at(22, 0, "KNOB 1") || text_at(22, 0, "Kosatka")); }
    for (i = 0; i < KOS_NEX; i++) { CHECK(rows(kos_examples[i].how, 18, kos_examples[i].name) && drawable(kos_examples[i].how) && drawable(kos_examples[i].name)); }
    /* the lessons: each is heard, its text fits, the cursor is on something; afterwards the grid is as it was */
    kos_init(0, 0); kos_enc(KE_K2, 10); kos_button(K_FX); kos_enc(KE_SELECT, 7); kos_enc(KE_ALGO, 2);
    { static char was[KOS_CELLS]; int tone = kos_settings()->tone, rev = kos_settings()->rev;
      memcpy(was, kos_grid()->g, KOS_CELLS); digits(); key('U');
      for (i = 0; i < KOS_NLESSON; i++) {
        const kos_lesson_t *L = &kos_lessons[i]; const char *s; int r = 0, w = 0, big = 0; char at;
        CHECK(kos_lesson() == (int)i + 1 && rows(L->text, 7, L->name) && drawable(L->text) && drawable(L->name));
        for (s = L->grid; *s; s++) { if (*s == '\n') { r++; w = 0; } else if (++w > big) big = w; }
        CHECK(r <= KOS_LROWS && big <= KOS_W); at = orca_at(kos_grid(), L->x, L->y); if (at == '.') printf("%s: cursor on nothing\n", L->name); CHECK(at != '.');
        { kos_cell_t c[KOS_ROWS][KOS_W]; int z; kos_screen(c, &z); CHECK(!z && c[1 + L->y][L->x].bg == PC_CUR); }
        ons = 0; kos_button(K_PLAY); run(20); kos_button(K_PLAY); printf("lesson %2u: %3d notes, peak %.2f\n", i + 1, ons, loud); CHECK(ons >= 3 && loud > 0.02);
        kos_button(K_SAVE); CHECK(!kos_want_save());
        if (i + 1 < KOS_NLESSON) kos_enc(KE_PRESET, 1);
      }
      kos_enc(KE_PRESET, 1); CHECK(kos_lesson() == (int)KOS_NLESSON);
      key('V'); CHECK(kos_view() == 2); kos_button(K_HOME); CHECK(kos_view() == 0 && kos_lesson()); kos_button(K_HOME); CHECK(!kos_lesson());
      CHECK(!memcmp(was, kos_grid()->g, KOS_CELLS) && (kos_lit_buttons() >> K_SAVE & 1) && kos_settings()->tone == tone && kos_settings()->rev == rev && text_at(0, 27, "98 ")); }
    { const kos_lesson_t *L = &kos_lessons[KOS_NLESSON - 1]; preset(kos_own(0)); digits(); key('U'); while (kos_lesson() < (int)KOS_NLESSON) kos_enc(KE_PRESET, 1); kos_button(K_SAVE); kos_button(K_HOME);
      kos_enc(KE_K1, -9); kos_enc(KE_K2, -9); kos_button(K_GLO); CHECK(!strncmp(kos_grid()->g + 2 * KOS_W, L->grid + 14, 6)); CHECK(orca_at(kos_grid(), 2, 2) == '$'); kos_button(K_PLAY); ons = 0; run(8); CHECK(ons > 5); kos_button(K_PLAY); }
    /* the colours: the ready ones can be read; mixing one's own; kept over a power cycle; old settings */
    for (i = 0; i < KOS_NREADY; i++) { const uint32_t *c = kos_themes[i].c; double t = contrast(c[PC_TXT], c[PC_BG]), b = contrast(c[PC_TXT], c[PC_BAR]), w = 99; for (j = PC_OP; j <= PC_REM; j++) if (contrast(c[j], c[PC_BG]) < w) w = contrast(c[j], c[PC_BG]);
        printf("%-8s text %.1f, on the bar %.1f, the faintest sign %.1f, cursor %.1f, op on the bar %.1f\n", kos_themes[i].name, t, b, w, contrast(c[PC_CUR], c[PC_BG]), contrast(c[PC_OP], c[PC_BAR])); CHECK(t >= 6 && b >= 4.5 && w >= 2.9 && contrast(c[PC_CUR], c[PC_BG]) >= 3 && contrast(c[PC_OP], c[PC_BAR]) >= 3 && drawable(kos_themes[i].name)); }
    kos_init(0, 0); digits(); key('V'); { uint32_t l = kos_look(); kos_enc(KE_K1, 1); CHECK(kos_look() != l && kos_rgb[PC_BG] == kos_themes[1].c[PC_BG]); }
    kos_enc(KE_K3, 5); CHECK(kos_rgb[PC_BG] == kos_themes[1].c[PC_BG]);       /* a ready one stays */
    kos_enc(KE_K1, 1); kos_button(K_EDIT); CHECK(kos_settings()->theme == KOS_NREADY && contrast(kos_rgb[PC_TXT], kos_themes[2].c[PC_TXT]) < 1.2);
    kos_enc(KE_K2, 2); kos_enc(KE_K3, 20); kos_enc(KE_K4, 20); kos_enc(KE_ALGO, 20); { uint32_t c = kos_rgb[PC_OP]; kos_settings_t s; CHECK((c >> 8 & 255) == 255 || (c & 255) == 255); CHECK(!kos_want_theme()); key('V'); CHECK(kos_want_theme() && !kos_want_theme());
      s = *kos_settings(); kos_init(&s, 0); CHECK(kos_rgb[PC_OP] == c && kos_settings()->theme == KOS_NREADY); s.mix[3][0] = 99; kos_init(&s, 0); CHECK(kos_settings()->mix[3][0] < 72);
      memset(&s, 0, sizeof s); s.magic = KOS_SET_MAGIC_02; s.preset = 9; s.tone = 5; s.rev = 2; kos_init(&s, 0); CHECK(kos_settings()->preset == kos_own(1) && kos_settings()->theme == 0 && kos_rgb[PC_BG] == kos_themes[0].c[PC_BG]); s.preset = 7; kos_init(&s, 0); CHECK(kos_settings()->preset == 7); }
    printf(fails ? "%d FAILED\n" : "book: all passed\n", fails);
    return fails != 0;
}
