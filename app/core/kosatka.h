/* SPDX-License-Identifier: MPL-2.0
 * Kosatka: an ORCA grid for a small synth. The whole instrument (language, sound, panel logic, screen) without any
 * hardware: the FM-1 layer (fm1/app.c) and the tests call the same functions.
 * The language is ORCA by Hundred Rabbits (https://100r.co); this interpreter is written from its documentation. */
#pragma once
#include <stdint.h>

#define KOS_W 30
#define KOS_H 20
#define KOS_CELLS (KOS_W * KOS_H)
#define KOS_SR 44100.0f
#define KOS_MAXEV 64u
#define KOS_SLOTS 6u                    /* the player's own grids */

/* ---------------------------------------------------------------- the language --- */
enum { EV_NOTE, EV_MONO, EV_CC, EV_BEND, EV_CHORD, EV_CMD };
/* note, velocity | knob, value | lsb, msb | EV_CMD: the text's first cell is ch * 256 + a, b characters long */
typedef struct { uint8_t kind, ch, a, b, len; } kos_ev_t;
typedef struct { uint8_t op, name, out; } kos_port_t;       /* op 0: no port here */
typedef struct {
    char g[KOS_CELLS];
    uint8_t lock[KOS_CELLS];
    kos_port_t port[KOS_CELLS];
    char var[128];
    uint16_t run[KOS_CELLS];
    kos_ev_t ev[KOS_MAXEV];
    uint32_t nev, frame, rng;
} orca_t;
void orca_clear(orca_t *o);
void orca_load(orca_t *o, const char *text);   /* rows ended by \n; short rows and missing ones are dots */
void orca_step(orca_t *o);
char orca_at(const orca_t *o, int x, int y);
int orca_semitone(char c);              /* a note's letter in semitones above C, -1: none */

/* --------------------------------------------------------------- the instrument --- */
/* the panel, in the order of the FM-1's own names */
enum { K_FX, K_SEL, K_ENV, K_LFO, K_EDIT, K_GLO, K_HOME, K_SAVE, K_ARP, K_SEQ, K_PLAY, K_REC, K_OCTDN, K_OCTUP, K_NB };
enum { KE_SELECT, KE_ALGO, KE_PRESET, KE_K1, KE_K2, KE_K3, KE_K4, KE_N };
#define KOS_NKEYS 27

#define KOS_SLOT_MAGIC 0x4B4F5331u      /* "KOS1" */
typedef struct { uint8_t used, bpm, rsv[2]; char g[KOS_CELLS]; } kos_slot_t;
typedef struct { uint32_t magic; kos_slot_t s[KOS_SLOTS]; } kos_slots_t;
#define KOS_SET_MAGIC 0x4B4F5334u       /* "KOS4". Each version had more songs in front of the player's own: */
#define KOS_SET_MAGIC_02 0x4B4F5333u    /* 0.2 eight */
#define KOS_SET_MAGIC_01 0x4B4F5332u    /* 0.1 six */
#define KOS_NEX_02 8u
#define KOS_NEX_01 6u
#define KOS_VERSION "0.3"
#define KOS_MIX 6u                      /* the player's own theme: so many colours mixed, the rest follow from them */
typedef struct {
    uint32_t magic;
    uint8_t preset, tone, rev, zoom, follow, theme, rsv[2];
    uint8_t mix[KOS_MIX][3], rsv2[2];   /* since 0.3: hue 0..71, saturation 0..20, light 0..20 */
} kos_settings_t;
#define KOS_SET_SIZE_OLD 12u            /* 0.1 and 0.2 stored this much of it */

/* a character cell of the screen: 23 rows of 30 (the header, the grid's 20, the two lines at the foot) */
#define KOS_ROWS 23
typedef struct { uint8_t glyph, fg, bg, rsv; } kos_cell_t;
enum { PC_BG, PC_DOT, PC_TXT, PC_OP, PC_IN, PC_OUT, PC_REM, PC_CUR, PC_SEL, PC_BAR, PC_BLACK, PC_WHITE, PC_GREY, PC_N };
                                        /* the last three stay as they are: mixing colours must not hide itself */
extern uint32_t kos_rgb[PC_N];          /* 0xRRGGBB, the theme's */
uint32_t kos_look(void);                /* another number after every change of kos_rgb */
#define GL_DOT 253u                     /* an empty cell's dot, and the same where an operator reads or writes */
#define GL_PORT 254u

void kos_init(const kos_settings_t *set, const kos_slots_t *slots);   /* NULL, or a wrong magic: the defaults */
void kos_button(int b);                 /* a button went down */
void kos_key(int k);                    /* a key went down: 0 is the leftmost (F3) */
void kos_enc(int e, int d);             /* detents, + clockwise */
void kos_tick_ui(uint32_t ms);          /* the clock of the messages; call it before kos_screen */
void kos_screen(kos_cell_t c[KOS_ROWS][KOS_W], int *zoomed);   /* zoomed: the grid is 15 x 10 cells, twice as big */
void kos_glyph(uint8_t glyph, uint8_t rows[10]);
uint32_t kos_lit_buttons(void);         /* bit K_* */
uint32_t kos_lit_keys(void);            /* the keys that type something in this layer */
const kos_settings_t *kos_settings(void);
const kos_slots_t *kos_slots(void);
int kos_want_save(void);                /* 1 once after SAVE: store kos_slots and kos_settings, then kos_saved */
void kos_saved(int ok);
int kos_want_theme(void);               /* 1 once after the colours changed: store kos_settings alone */
void kos_say(const char *a, const char *b);   /* the platform's messages, at the foot of the screen */
void kos_render(float *lr, uint32_t n); /* n stereo frames, about -1..1; the audio interrupt */
void kos_panic(void);                   /* stop and be silent at once */
extern void (*kos_midi)(uint8_t st, uint8_t d1, uint8_t d2);   /* MIDI out, called from kos_render; may be NULL */

/* for the tests */
orca_t *kos_grid(void);
int kos_playing(void);
int kos_lesson(void);                   /* 1 .. in a lesson, else 0 */
int kos_view(void);                     /* 0 the grid, 1 the manual, 2 the colours */
int kos_own(int i);                     /* the preset number of the player's place i, 0 .. */
