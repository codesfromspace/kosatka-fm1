/* SPDX-License-Identifier: MPL-2.0
 * Kosatka, the instrument: sound, panel logic and screen. kos_render runs in the audio interrupt, everything else in
 * the main loop. What they share: the grid (single cells written whole; a whole grid replaced only under k.busy, when
 * the interrupt leaves the frame for its next block) and single volatile values. */
#include "kosatka.h"
#include "kos_font.h"
#include "kos_sin.h"
#include "kos_examples.h"
#include "kos_book.h"

#if defined(KOS_FM1) && !defined(PLAT_HOST)
#define KOS_POOL __attribute__((section(".pool")))   /* fm1-base's region for big zeroed buffers (plat.h PLAT_POOL) */
#else
#define KOS_POOL
#endif

#define NTHEME (KOS_NREADY + 1u)              /* the last one is the player's own */
#define PANEL 13                             /* a lesson's or the colours' text covers the grid from this row down */
enum { VW_GRID, VW_HELP, VW_THEME };
#define NPRESET (KOS_NEX + KOS_SLOTS)
#define NUNDO 8u
enum { LAY_UP, LAY_LOW, LAY_NUM };

void (*kos_midi)(uint8_t st, uint8_t d1, uint8_t d2);

static struct {
    orca_t o;
    kos_settings_t set;
    kos_slots_t slots;
    volatile uint8_t play, busy, hush, step;
    volatile uint32_t bpm;
    volatile uint8_t root, scale, alert, jump; /* the key (scale 0: none); a message for the main loop; $m's place + 1 */
    uint8_t hello;
    int x, y, ax, ay, vx, vy;                /* the cursor, the selection's other corner (ax < 0: none), the view */
    uint8_t sel, layer, last_layer, dirty, want_save;
    char undo[NUNDO][KOS_CELLS];
    uint32_t undo_at, undo_n;
    char clip[KOS_CELLS];
    int cw, ch;                              /* the clipboard's size, 0: empty */
    char msg[64];
    uint32_t msg_until, now;
    uint8_t view, page, lesson, pick, repaint, want_theme;   /* lesson: 0 none, 1 ..; pick: which colour is being mixed */
    uint32_t look;
    struct {                                 /* what a lesson put aside: the player's grid and all about it */
        kos_slot_t g;
        uint32_t frame;
        uint8_t dirty, root, scale, tone, rev;
        int x, y;
    } aside;
} k KOS_POOL;

orca_t *kos_grid(void) { return &k.o; }
int kos_playing(void) { return k.play; }
int kos_lesson(void) { return k.lesson; }
int kos_view(void) { return k.view; }
uint32_t kos_look(void) { return k.look; }
int kos_own(int i) { return (int)KOS_NEX + i; }
const kos_settings_t *kos_settings(void) { return &k.set; }
const kos_slots_t *kos_slots(void) { return &k.slots; }

/* ------------------------------------------------------------------ text --- */
static uint32_t slen(const char *s) { uint32_t n = 0; while (s[n]) n++; return n; }
static void cat(char *d, uint32_t max, const char *s)
{
    uint32_t n = slen(d);
    while (*s && n + 1u < max)
        d[n++] = *s++;
    d[n] = 0;
}
static void cat_num(char *d, uint32_t max, uint32_t v)
{
    char t[11];
    int i = 10;
    t[i] = 0;
    do
        t[--i] = (char)('0' + v % 10u);
    while (v /= 10u);
    cat(d, max, t + i);
}
static void say(const char *a) { k.msg[0] = 0; cat(k.msg, sizeof k.msg, a); k.msg_until = k.now + 1500u; }
void kos_say(const char *a, const char *b) { say(a); cat(k.msg, sizeof k.msg, " "); cat(k.msg, sizeof k.msg, b); }
static void say_num(const char *a, uint32_t v) { say(a); cat(k.msg, sizeof k.msg, " "); cat_num(k.msg, sizeof k.msg, v); }

static const char *const PORT_NAME[] = {
    "výstup", "a", "b", "tempo", "modulo", "x", "y", "délka", "vstup", "drží", "krok", "název", "čte", "pozice",
    "hodnota", "pole", "od", "do", "čte teď", "úderů", "z kroků", "cíl", "kanál", "oktáva", "nota", "síla", "knob",
    "jemně", "hrubě", "příkaz b t r f k m s"};
static const char *const OP_HELP[26] = {
    "sečte a + b", "rozdíl a, b", "počítá dokola", "hvězdička v rytmu", "běží doprava", "hvězdička, když a = b",
    "zapíše řádek jinam", "zastaví, co je pod ním", "přičítá krok", "přenese znak dolů", "přečte víc proměnných",
    "menší z a, b", "násobí a x b", "běží nahoru", "přečte znak odjinud", "zapíše do pole", "přečte řádek odjinud",
    "náhoda od do", "běží dolů", "vybere znak z řady", "euklidovský rytmus", "proměnná", "běží doleva",
    "zapíše znak jinam", "přenese znak doprava", "plynule dojede k cíli"};
static const char *help(char c)
{
    if (c >= 'a' && c <= 'z')
        return OP_HELP[c - 'a'];
    if (c >= 'A' && c <= 'Z')
        return OP_HELP[c - 'A'];
    return c == '*' ? "teď! spustí sousedy" : c == '#' ? "poznámka, konec je #" : c == ':' ? "nota: kanál oktáva tón"
         : c == '%' ? "nota jednohlasně" : c == '!' ? "CC: kanál knob hodnota" : c == '?' ? "ohyb tónu"
         : c == '=' ? "akord: kanál oktáva tón" : c == '$' ? "příkaz: b t r f k m s" : 0;
}

/* ----------------------------------------------------------------- sound --- */
#define NV 16u
#define SR KOS_SR
enum { V_FM, V_KICK, V_HAT, V_PAIR, V_WIND, V_STRING };
typedef struct {
    float ratio, index, attack, decay, gain;
    uint8_t held, kind;                      /* held: it sounds as long as the note */
    float second;                            /* V_PAIR: the other carrier's pitch */
} timbre_t;
static const timbre_t TIM[16] = {
    {3.51f, 2.2f, 0.004f, 1.9f, 0.20f, 0, V_FM, 0},       {1.0f, 1.8f, 0.004f, 1.1f, 0.26f, 0, V_FM, 0},
    {0.5f, 2.4f, 0.008f, 0.9f, 0.42f, 0, V_FM, 0},        {2.005f, 0.7f, 0.5f, 2.4f, 0.15f, 1, V_FM, 0},
    {7.02f, 1.1f, 0.003f, 1.5f, 0.13f, 0, V_FM, 0},       {1.003f, 0.55f, 0.9f, 3.0f, 0.17f, 1, V_FM, 0},
    {0, 0, 0, 0, 0, 0, V_KICK, 0},                        {0, 0, 0, 0, 0, 0, V_HAT, 0},
    {2.003f, 0.9f, 1.2f, 3.5f, 0.16f, 1, V_PAIR, 1.006f}, {0, 0, 0.9f, 2.5f, 0.13f, 1, V_WIND, 0},
    {0, 0, 0, 0, 0.30f, 0, V_STRING, 0},                  {1.0f, 0.8f, 0.8f, 3.0f, 0.30f, 1, V_PAIR, 0.5015f},
    {7.02f, 1.1f, 0.003f, 1.5f, 0.13f, 0, V_FM, 0},       {1.003f, 0.55f, 0.9f, 3.0f, 0.17f, 1, V_FM, 0},
    {0, 0, 0, 0, 0, 0, V_KICK, 0},                        {0, 0, 0, 0, 0, 0, V_HAT, 0}};
typedef struct {
    uint8_t on, kind, ch, stage;             /* kind V_*; stage 0 attack, 1 hold, 2 fall */
    uint32_t age;
    float pc, pm, ic, im;                    /* the phases and their steps, in cycles */
    float env, peak, up, fall, idx, idx_to, idx_k;
    int32_t hold;                            /* samples left before the fall */
    float p2, r2, lfo, lo, band;             /* V_PAIR: the other carrier and its drift; V_WIND: the filter */
    uint32_t at;                             /* V_STRING: where its line is written */
} voice_t;
#define LINE 1400u                           /* the lowest note, 32.7 Hz, is 1349 samples long */
static float line[NV][LINE] KOS_POOL;
static voice_t v[NV] KOS_POOL;
#define NOFF 48u
static struct { uint8_t on, ch, note; int32_t left; } off[NOFF] KOS_POOL;   /* MIDI note-offs owed */
static uint32_t age, noise = 1;
static float until;                          /* samples to the next frame */

static float sine(float c)                   /* c in cycles, any sign within +-64 */
{
    float f = (c + 64.0f) * 1024.0f;
    uint32_t i = (uint32_t)f;
    f -= (float)i;
    i &= 1023u;
    return kos_sin[i] + (kos_sin[i + 1u] - kos_sin[i]) * f;
}
static float note_hz(int n)
{
    static const float S[12] = {8.1757989f, 8.6619572f, 9.1770240f, 9.7227182f, 10.3008612f, 10.9133822f, 11.5623257f,
                                12.2498574f, 12.9782718f, 13.75f, 14.5676175f, 15.4338532f};
    return S[n % 12] * (float)(1u << (n / 12));
}
static void midi_out(uint8_t st, uint8_t a, uint8_t b) { if (kos_midi) kos_midi(st, a, b); }

/* the keys of $k, as semitones above the root: none, major, minor, the two pentatonics, dorian, phrygian, lydian,
 * harmonic minor, whole tones */
static const uint16_t SCALE[10] = {0xFFF, 0xAB5, 0x5AD, 0x295, 0x4A9, 0x6AD, 0x5AB, 0xAD5, 0x9AD, 0x555};
static int in_key(int n) { return SCALE[k.scale] >> ((n + 120 - k.root) % 12) & 1; }
static int snap(int n)                       /* the nearest tone of the key, the lower of two */
{
    int d;
    for (d = 0; d < 4; d++) {
        if (n - d >= 24 && in_key(n - d))
            return n - d;
        if (n + d <= 127 && in_key(n + d))
            return n + d;
    }
    return n;
}

static void note_start(const kos_ev_t *e, float frame)   /* frame: samples a grid frame lasts */
{
    const timbre_t *T = &TIM[e->ch & 15u];
    voice_t *w = &v[0];
    uint32_t i, j, kind = T->kind;
    float len = (float)e->len * frame, vel = (float)e->b / 127.0f;
    for (i = 0; i < NOFF; i++)                /* MIDI: the same note again ends the one before */
        if (off[i].on && off[i].ch == e->ch && (off[i].note == e->a || e->kind == EV_MONO)) {
            midi_out((uint8_t)(0x80u | e->ch), off[i].note, 0);
            off[i].on = 0;
        }
    if (!e->b)
        return;
    for (i = 0; i < NOFF; i++)
        if (!off[i].on) {
            off[i].on = 1;
            off[i].ch = e->ch;
            off[i].note = e->a;
            off[i].left = (int32_t)(len < 900.0f ? 900.0f : len - 200.0f);
            midi_out((uint8_t)(0x90u | e->ch), e->a, e->b);
            break;
        }
    for (i = 0; i < NV; i++) {
        if (e->kind == EV_MONO && v[i].on && v[i].ch == e->ch) {
            v[i].stage = 2;
            v[i].fall = 0.0015f;
        }
        if (!v[i].on) {                      /* a free voice, else the oldest */
            if (w->on)
                w = &v[i];
        } else if (w->on && v[i].age < w->age)
            w = &v[i];
    }
    if (len < 0.05f * SR)
        len = 0.05f * SR;
    w->on = 1;
    w->kind = (uint8_t)kind;
    w->ch = e->ch;
    w->stage = 0;
    w->age = ++age;
    w->pc = w->pm = w->p2 = w->lo = w->band = 0.0f;
    if (kind == V_KICK) {
        w->ic = 150.0f / SR;
        w->env = w->peak = 0.58f * vel;
        w->stage = 2;
        w->fall = 1.0f / (0.06f * SR);
        return;
    }
    if (kind == V_HAT) {
        w->env = w->peak = 0.28f * vel;
        w->pm = 0.0f;
        w->stage = 2;
        w->fall = 1.0f / (0.014f * SR);
        return;
    }
    w->ic = note_hz(e->a) / SR;
    w->im = w->ic * T->ratio;
    w->r2 = T->second;
    w->lfo = (float)(w->age * 37u % 64u) / 64.0f;   /* each note drifts from somewhere else */
    w->peak = T->gain * vel;
    w->env = 0.0f;
    if (kind == V_STRING) {                  /* a plucked shape and some noise go round a line as long as the note's period */
        float *l = line[w - v], lp = 0.0f, e2 = 0.0f, sum = 0.0f, g, len1 = 1.0f / w->ic;
        float soft = 6.28f * w->ic * (2.0f + (float)k.set.tone);   /* as many overtones for a high note as for a low one */
        uint32_t n = (uint32_t)len1 + 2u;
        w->im = len1 > 400.0f ? 0.5f : 0.02f + 0.48f * (len1 / 400.0f) * (len1 / 400.0f);   /* how dull each round makes it: less for high notes */
        w->r2 = len1 - w->im < (float)(LINE - 3u) ? len1 - w->im : (float)(LINE - 3u);   /* what that filter adds */
        w->lfo = 1.0f - 0.7f * len1 / SR;    /* how much comes back: about 10 s to fall 60 dB */
        for (j = 0; j < LINE; j++) {
            noise = noise * 1664525u + 1013904223u;
            lp += ((float)(int32_t)noise * (1.0f / 2147483648.0f) - lp) * (soft > 1.0f ? 1.0f : soft);
            g = (float)j * w->ic;            /* plucked at a seventh of its length */
            l[j] = j < n ? (g < 0.15f ? g / 0.15f : (1.0f - g) / 0.85f) - 0.5f + lp * (0.1f + 0.08f * (float)k.set.tone) : 0.0f;
            sum += l[j];
        }
        for (j = 0; j < n && j < LINE; j++) {
            l[j] -= sum / (float)n;          /* no standing offset */
            e2 += l[j] * l[j];
        }
        g = 1.0f;
        e2 = e2 / (float)n + 1e-6f;          /* and as loud: g = 0.45 / sqrt(e2) */
        for (j = 0; j < 14u; j++)
            g = 0.5f * (g + 0.2f / (e2 * g));
        for (j = 0; j < n && j < LINE; j++)
            l[j] *= g;
        w->at = n < LINE ? n : 0u;
        w->env = w->peak;
        w->stage = 1;
        w->hold = (int32_t)(len + 2.5f * SR);
        w->fall = 1.0f / (0.12f * SR);
        return;
    }
    if (kind == V_WIND) {                    /* noise through a narrow filter on the note */
        float f = w->ic < 0.11f ? w->ic : 0.11f;
        w->im = 2.0f * sine(0.5f * f);
        w->r2 = 0.006f + 0.004f * (float)(12 - k.set.tone > 0 ? 12 - k.set.tone : 0);   /* its width */
        for (j = 0, w->lfo = 1.0f; j < 12u; j++)   /* sqrt(2 width / f), so that every note is as loud */
            w->lfo = 0.5f * (w->lfo + 2.0f * w->r2 / w->im / w->lfo);
    }
    w->idx = T->index * (float)k.set.tone * (0.25f / 6.2831853f);   /* in cycles */
    if (w->im > 0.45f)                       /* no modulator past the top */
        w->idx = 0.0f;
    if (T->held) {
        float a = T->attack * SR < len ? T->attack * SR : len;
        w->up = w->peak / a;
        w->hold = (int32_t)len;
        w->fall = 4.0f / (T->decay * SR);
        w->idx_to = w->idx;
        w->idx *= 0.3f;
        w->idx_k = 1.0f / (0.5f * a + 0.2f * len + 1.0f);
    } else {
        float l = len / SR < 3.0f ? len / SR : 3.0f;
        w->up = w->peak / (T->attack * SR);
        w->hold = 0;
        w->fall = 4.0f / ((T->decay + l) * SR);
        w->idx_to = w->idx * 0.1f;
        w->idx_k = 5.0f / (T->decay * SR);
    }
}

static void voice_run(voice_t *w, float *d, uint32_t n)
{
    uint32_t i;
    float drift = 0.0f;
    if (w->kind == V_PAIR) {                 /* the second carrier wanders a little, about once in 8 s */
        w->lfo += (float)n * (0.12f / SR);
        if (w->lfo >= 1.0f)
            w->lfo -= 1.0f;
        drift = w->ic * w->r2 * (1.0f + 0.0018f * sine(w->lfo));
    }
    for (i = 0; i < n; i++) {
        float s;
        if (w->stage == 0) {
            w->env += w->up;
            if (w->env >= w->peak) {
                w->env = w->peak;
                w->stage = 1;
            }
        } else if (w->stage == 2)
            w->env -= w->env * w->fall;
        if (w->stage < 2 && --w->hold <= 0 && w->stage == 1)
            w->stage = 2;
        if (w->kind == V_FM) {
            w->idx += (w->idx_to - w->idx) * w->idx_k;
            s = sine(w->pc + w->idx * sine(w->pm));
            w->pm += w->im;
            if (w->pm >= 1.0f)
                w->pm -= 1.0f;
        } else if (w->kind == V_PAIR) {
            float m = w->idx * sine(w->pm);
            w->idx += (w->idx_to - w->idx) * w->idx_k;
            s = 0.5f * (sine(w->pc + m) + sine(w->p2 + m));
            w->pm += w->im;
            if (w->pm >= 1.0f)
                w->pm -= 1.0f;
            w->p2 += drift;
            if (w->p2 >= 1.0f)
                w->p2 -= 1.0f;
        } else if (w->kind == V_WIND) {
            noise = noise * 1664525u + 1013904223u;
            w->lo += w->im * w->band;
            w->band += w->im * ((float)(int32_t)noise * (1.0f / 2147483648.0f) - w->lo - w->r2 * w->band);
            s = w->band * w->lfo * 1.6f;
        } else if (w->kind == V_STRING) {
            float *l = line[w - v];          /* read r2 samples back: whole ones, and an allpass for the rest */
            uint32_t back = (uint32_t)(w->r2 - 0.1f), q = w->at + LINE - back;
            float d = w->r2 - (float)back, c = (1.0f - d) / (1.0f + d);
            s = c * (l[q % LINE] - w->lo) + l[(q - 1u) % LINE];
            l[w->at] = (s + (w->lo - s) * w->im) * w->lfo;
            w->lo = s;
            if (++w->at >= LINE)
                w->at = 0;
        } else if (w->kind == V_KICK) {
            w->ic += (43.0f / SR - w->ic) * 0.0011f;
            s = sine(w->pc);
        } else {
            float x;
            noise = noise * 1664525u + 1013904223u;
            x = (float)(int32_t)noise * (1.0f / 2147483648.0f);
            s = x - w->pm;                   /* a bright noise: its low end taken out */
            w->pm += s * 0.55f;
        }
        w->pc += w->ic;
        if (w->pc >= 1.0f)
            w->pc -= 1.0f;
        d[i] += s * w->env;
    }
    if (w->stage == 2 && w->env < 0.00004f)
        w->on = 0;
}

/* a hall: two diffusers into four delay lines that feed each other */
static const uint16_t RL[4] = {2311, 2777, 3191, 3767}, RA[2] = {347, 557};
static float rd[4][3767] KOS_POOL, ra[2][557] KOS_POOL, rf[4];
static uint16_t ri[4], rj[2];
static float wet_now;
static void reverb(const float *in, float *lr, uint32_t n, float wet)
{
    static const float G[4] = {0.904f, 0.886f, 0.870f, 0.849f};   /* about 3.6 s to fall 60 dB */
    uint32_t i, j;
    for (i = 0; i < n; i++) {
        float x = in[i] * 0.5f, a[4], h;
        wet_now += (wet - wet_now) * 0.001f;
        for (j = 0; j < 2u; j++) {
            float b = ra[j][rj[j]], y = b - 0.6f * x;
            ra[j][rj[j]] = x + 0.6f * y;
            if (++rj[j] >= RA[j])
                rj[j] = 0;
            x = y;
        }
        for (j = 0; j < 4u; j++)
            a[j] = rd[j][ri[j]];
        h = (a[0] + a[1] + a[2] + a[3]) * 0.5f;
        for (j = 0; j < 4u; j++) {
            float f = x + (a[j] - h) * G[j];
            rf[j] += (f - rf[j]) * 0.45f;    /* the walls take the top off */
            f = rf[j];
            rd[j][ri[j]] = f > -1e-12f && f < 1e-12f ? 0.0f : f;   /* no denormals */
            if (++ri[j] >= RL[j])
                ri[j] = 0;
        }
        lr[2u * i] = in[i] + (a[0] - a[2]) * wet_now;
        lr[2u * i + 1u] = in[i] + (a[1] - a[3]) * wet_now;
    }
}

static float frame_len(void) { return SR * 15.0f / (float)k.bpm; }   /* four frames a beat, in samples */
static void play_note(const kos_ev_t *e, float frame)   /* in the key; a chord is three of them */
{
    kos_ev_t n = *e;
    int kind = TIM[e->ch & 15u].kind, root, i, up[3] = {0, 7, 12};   /* no key: the root, the fifth, the octave */
    if (kind == V_KICK || kind == V_HAT) {
        n.kind = e->kind == EV_MONO ? EV_MONO : EV_NOTE;
        note_start(&n, frame);
        return;
    }
    root = snap(e->a);
    if (e->kind != EV_CHORD) {
        n.a = (uint8_t)root;
        note_start(&n, frame);
        return;
    }
    if (k.scale) {
        for (up[1] = 3; up[1] < 5 && !in_key(root + up[1]); up[1]++)
            ;
        up[2] = in_key(root + 7) ? 7 : in_key(root + 6) ? 6 : 8;
    }
    n.kind = EV_NOTE;
    n.b = (uint8_t)((e->b * 3u + 3u) / 4u);
    for (i = 0; i < 3; i++)
        if (root + up[i] <= 127) {
            n.a = (uint8_t)(root + up[i]);
            note_start(&n, frame);
        }
}

/* what $ says, in the audio interrupt: a letter (or a word and a colon, as in ORCA: bpm:140) and its value */
enum { AL_NONE, AL_WHAT, AL_EMPTY, AL_UNSAVED, AL_LESSON };
static int digit(char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'z' ? c - 'a' + 10 : c >= 'A' && c <= 'Z' ? c - 'A' + 10 : -1; }
static void command(uint32_t at, uint32_t n)
{
    const char *t = k.o.g + at;
    char w = t[0] >= 'A' && t[0] <= 'Z' ? (char)(t[0] + 32) : t[0];
    uint32_t i, p = 1, dec = 0, nd = 0;
    int one;
    for (i = 1; i < n; i++)
        if (t[i] == ':')
            p = i + 1u;
    for (i = p; i < n && t[i] >= '0' && t[i] <= '9' && nd < 5u; i++, nd++)
        dec = dec * 10u + (uint32_t)(t[i] - '0');
    one = p < n ? digit(t[p]) : -1;
    if (k.o.frame <= 1u && (w == 's' || w == 'f' || w == 'm'))
        return;                              /* D and U strike in the very first frame: leave only once the grid has played */
    if (w == 's') {                          /* stop */
        k.play = 0;
        k.hush = 1;
    } else if (w == 'b' && nd)
        k.bpm = dec < 20u ? 20u : dec > 240u ? 240u : dec;
    else if (w == 'f' && nd)
        k.o.frame = dec;
    else if (w == 't' && one >= 0)
        k.set.tone = (uint8_t)(one > 12 ? 12 : one);
    else if (w == 'r' && one >= 0)
        k.set.rev = (uint8_t)(one > 10 ? 10 : one);
    else if (w == 'm' && one >= 1 && one <= (int)KOS_SLOTS) {
        if (k.lesson)
            k.alert = AL_LESSON;
        else if (k.slots.s[one - 1].used != 1u)
            k.alert = AL_EMPTY;
        else if (k.dirty)                    /* never over what is not saved */
            k.alert = AL_UNSAVED;
        else
            k.jump = (uint8_t)one;
    } else if (w == 'k' && p < n && t[p] == '0')
        k.scale = 0;
    else if (w == 'k' && p + 1u < n && digit(t[p + 1u]) >= 0 && digit(t[p + 1u]) < 10 && orca_semitone(t[p]) >= 0) {
        k.root = (uint8_t)(orca_semitone(t[p]) % 12);
        k.scale = (uint8_t)digit(t[p + 1u]);
    } else
        k.alert = AL_WHAT;
}
static void slot_load(const kos_slot_t *s);

static void commands(void)                   /* before the notes of their own step, so a key or a tempo counts for them */
{
    uint32_t i;
    for (i = 0; i < k.o.nev; i++)
        if (k.o.ev[i].kind == EV_CMD)
            command((uint32_t)k.o.ev[i].ch << 8 | k.o.ev[i].a, k.o.ev[i].b);
}
static void frame_now(void)
{
    uint32_t i;
    float frame;
    orca_step(&k.o);
    commands();
    if (k.jump) {                            /* $m: this step is already the new grid's first, so the beat goes on */
        k.set.preset = (uint8_t)(KOS_NEX + k.jump - 1u);
        slot_load(&k.slots.s[k.jump - 1u]);
        k.undo_n = 0;
        orca_step(&k.o);
        commands();
        k.jump = 0;
    }
    frame = frame_len();
    for (i = 0; i < k.o.nev; i++) {
        const kos_ev_t *e = &k.o.ev[i];
        if (e->kind <= EV_MONO || e->kind == EV_CHORD)
            play_note(e, frame);
        else if (e->kind == EV_CC)
            midi_out((uint8_t)(0xB0u | e->ch), (uint8_t)(64u + e->a > 127u ? 127u : 64u + e->a), e->b);
        else if (e->kind == EV_BEND)
            midi_out((uint8_t)(0xE0u | e->ch), e->a, e->b);
    }
}
static void let_go(void)                     /* every voice fades, every MIDI note ends */
{
    uint32_t i;
    for (i = 0; i < NV; i++) {
        v[i].stage = 2;
        if (v[i].fall < 0.0008f)
            v[i].fall = 0.0008f;
    }
    for (i = 0; i < NOFF; i++)
        if (off[i].on) {
            midi_out((uint8_t)(0x80u | off[i].ch), off[i].note, 0);
            off[i].on = 0;
        }
}
void kos_panic(void)
{
    uint32_t i, j;
    k.play = 0;
    let_go();
    for (i = 0; i < NV; i++)
        v[i].on = 0;
    for (j = 0; j < 4u; j++) {
        rf[j] = 0;
        for (i = 0; i < 3767u; i++)
            rd[j][i] = 0;
    }
}

#define CHUNK 64u
void kos_render(float *lr, uint32_t n)
{
    static float dry[CHUNK];
    uint32_t i, m;
    if (k.hush) {
        k.hush = 0;
        let_go();
    }
    while (n) {
        m = n < CHUNK ? n : CHUNK;
        if (k.step && !k.play && !k.busy) {
            k.step = 0;
            frame_now();
        }
        if (k.play) {
            if (until < 1.0f) {
                if (!k.busy) {               /* the main loop is replacing the grid: at the next block */
                    frame_now();
                    until += frame_len();
                }
            }
            if (until >= 1.0f && until < (float)m)
                m = (uint32_t)until;
            if (until >= 1.0f)
                until -= (float)m;
        }
        for (i = 0; i < m; i++)
            dry[i] = 0.0f;
        for (i = 0; i < NV; i++)
            if (v[i].on)
                voice_run(&v[i], dry, m);
        reverb(dry, lr, m, (float)k.set.rev * 0.055f);
        for (i = 0; i < 2u * m; i++) {       /* a soft ceiling */
            float s = lr[i];
            s = s > 1.5f ? 1.5f : s < -1.5f ? -1.5f : s;
            lr[i] = s - s * s * s * (4.0f / 27.0f);
        }
        for (i = 0; i < NOFF; i++)
            if (off[i].on && (off[i].left -= (int32_t)m) <= 0) {
                midi_out((uint8_t)(0x80u | off[i].ch), off[i].note, 0);
                off[i].on = 0;
            }
        lr += 2u * m;
        n -= m;
    }
}

/* ----------------------------------------------------------------- edits --- */
static void mark(void)                       /* the grid as it is now, for LFO (undo) */
{
    uint32_t i;
    for (i = 0; i < KOS_CELLS; i++)
        k.undo[k.undo_at][i] = k.o.g[i];
    k.undo_at = (k.undo_at + 1u) % NUNDO;
    if (k.undo_n < NUNDO)
        k.undo_n++;
    k.dirty = 1;
}
static void ports_clear(void)
{
    uint32_t i;
    for (i = 0; i < KOS_CELLS; i++)
        k.o.port[i].op = 0;
}
static void box(int *x0, int *y0, int *x1, int *y1)
{
    int ax = k.ax < 0 ? k.x : k.ax, ay = k.ax < 0 ? k.y : k.ay;
    *x0 = ax < k.x ? ax : k.x;
    *x1 = ax < k.x ? k.x : ax;
    *y0 = ay < k.y ? ay : k.y;
    *y1 = ay < k.y ? k.y : ay;
}
static void unselect(void) { k.ax = -1; k.sel = 0; }
static void move_to(int x, int y)
{
    k.x = x < 0 ? 0 : x >= KOS_W ? KOS_W - 1 : x;
    k.y = y < 0 ? 0 : y >= (k.lesson ? PANEL : KOS_H) ? (k.lesson ? PANEL : KOS_H) - 1 : y;
}
static void write(char c, int follow)
{
    int x, y, x0, y0, x1, y1, one = k.ax < 0;
    mark();
    box(&x0, &y0, &x1, &y1);
    for (y = y0; y <= y1; y++)
        for (x = x0; x <= x1; x++) {
            k.o.port[y * KOS_W + x].op = 0;
            k.o.g[y * KOS_W + x] = c;
        }
    if (one && follow && c != '.')
        move_to(k.x + 1, k.y);
    unselect();
}
static void copy(void)
{
    int x, y, x0, y0, x1, y1;
    box(&x0, &y0, &x1, &y1);
    k.cw = x1 - x0 + 1;
    k.ch = y1 - y0 + 1;
    for (y = 0; y < k.ch; y++)
        for (x = 0; x < k.cw; x++)
            k.clip[y * k.cw + x] = orca_at(&k.o, x0 + x, y0 + y);
    unselect();
    say("Zkopírováno");
}
static void paste(void)
{
    int x, y;
    if (!k.cw) {
        say("Nic není zkopírované");
        return;
    }
    mark();
    k.busy = 1;
    for (y = 0; y < k.ch && k.y + y < KOS_H; y++)
        for (x = 0; x < k.cw && k.x + x < KOS_W; x++)
            k.o.g[(k.y + y) * KOS_W + k.x + x] = k.clip[y * k.cw + x];
    ports_clear();
    k.busy = 0;
    unselect();
}
static void undo(void)
{
    uint32_t i;
    if (!k.undo_n) {
        say("Není co vrátit");
        return;
    }
    k.undo_n--;
    k.undo_at = (k.undo_at + NUNDO - 1u) % NUNDO;
    k.busy = 1;
    for (i = 0; i < KOS_CELLS; i++)
        k.o.g[i] = k.undo[k.undo_at][i];
    ports_clear();
    k.busy = 0;
}
static void slot_load(const kos_slot_t *s)   /* whatever the flash holds becomes a legal grid */
{
    static char row[KOS_CELLS + KOS_H + 1];
    uint32_t i, n = 0, rng = k.o.rng;
    for (i = 0; i < KOS_CELLS; i++) {
        row[n++] = s->g[i] && s->g[i] != '\n' ? s->g[i] : '.';
        if (i % KOS_W == KOS_W - 1u)
            row[n++] = '\n';
    }
    row[n] = 0;
    orca_load(&k.o, row);
    k.o.rng = rng;
    k.bpm = s->bpm < 20u ? 120u : s->bpm;
}
static void settle(void)                     /* once through, so the screen shows what reads what */
{
    if (!k.play) {
        orca_step(&k.o);
        k.o.frame = 0;
        k.o.nev = 0;
    }
}
static void load_preset(uint32_t p)
{
    uint32_t rng = k.o.rng;
    int empty = 0;
    k.busy = 1;
    k.set.preset = (uint8_t)p;
    k.jump = 0;
    k.scale = 0;                             /* a grid that wants a key says so */
    if (p < KOS_NEX) {
        orca_load(&k.o, kos_examples[p].text);
        k.bpm = kos_examples[p].bpm;
    } else {
        const kos_slot_t *s = &k.slots.s[p - KOS_NEX];
        orca_clear(&k.o);
        empty = s->used != 1u;
        if (!empty) {
            slot_load(s);
        }
    }
    k.o.rng = rng;
    settle();
    k.busy = 0;
    k.undo_n = 0;
    k.dirty = 0;
    unselect();
    move_to(1, empty ? 3 : 0);
}

/* ---------------------------------------------------- lessons, the manual --- */
static void lesson_open(uint32_t n)          /* 1 .. */
{
    const kos_lesson_t *L = &kos_lessons[n - 1u];
    uint32_t i, rng = k.o.rng;
    k.busy = 1;
    if (!k.lesson) {
        k.aside.g.used = 1;
        k.aside.g.bpm = (uint8_t)k.bpm;
        for (i = 0; i < KOS_CELLS; i++)
            k.aside.g.g[i] = k.o.g[i];
        k.aside.frame = k.o.frame;
        k.aside.dirty = k.dirty;
        k.aside.root = k.root;
        k.aside.scale = k.scale;
        k.aside.tone = k.set.tone;
        k.aside.rev = k.set.rev;
        k.aside.x = k.x;
        k.aside.y = k.y;
    }
    k.lesson = (uint8_t)n;
    k.jump = k.scale = 0;
    k.set.tone = k.aside.tone;               /* a lesson may have turned them */
    k.set.rev = k.aside.rev;
    orca_load(&k.o, L->grid);
    k.o.rng = rng;
    k.bpm = L->bpm;
    settle();
    k.busy = 0;
    k.undo_n = 0;
    k.dirty = 0;
    unselect();
    move_to(L->x, L->y);
}
static void lesson_close(void)               /* the player's grid as it was */
{
    if (!k.lesson)
        return;
    k.busy = 1;
    k.lesson = 0;
    slot_load(&k.aside.g);
    k.o.frame = k.aside.frame;
    k.root = k.aside.root;
    k.scale = k.aside.scale;
    k.set.tone = k.aside.tone;
    k.set.rev = k.aside.rev;
    k.busy = 0;
    k.undo_n = 0;
    k.dirty = k.aside.dirty;
    unselect();
    move_to(k.aside.x, k.aside.y);
    say("Zpátky u tvé mřížky");
}

/* the manual's pages; on a song there is one more in front: what is done in it */
static uint32_t song_page(void) { return !k.lesson && k.set.preset < KOS_NEX ? 1u : 0u; }
static uint32_t npages(void) { return (uint32_t)KOS_NPAGE + song_page(); }
static kos_page_t page_now(void)
{
    uint32_t n = song_page();
    if (n && !k.page) {
        kos_page_t p = {0, 0, 0};
        p.title = kos_examples[k.set.preset].name;
        p.text = kos_examples[k.set.preset].how;
        return p;
    }
    return kos_pages[(k.page - n) % KOS_NPAGE];
}
static int page_find(char c)                 /* the page about a sign; 0: there is none */
{
    uint32_t i;
    if (c >= 'a' && c <= 'z')
        c = (char)(c - 32);
    for (i = 0; i < KOS_NPAGE; i++)
        if (c && kos_pages[i].op == c) {
            k.page = (uint8_t)(i + song_page());
            return 1;
        }
    return 0;
}
static void page_turn(int d)
{
    int n = (int)npages();
    k.page = (uint8_t)(((int)k.page + d % n + n) % n);
}
static const char *row_end(const char *s) { while (*s && *s != '\n') s++; return s; }
static void page_copy(void)                  /* its example, to be put into the grid with GLO */
{
    const char *s = page_now().text, *e;
    int w = 0, n = 0, x;
    for (e = s; *e; e = *e ? e + 1 : e) {
        const char *b = e;
        e = row_end(e);
        if (*b == '>') {
            n++;
            if (e - b - 1 > w)
                w = (int)(e - b) - 1;
        }
    }
    if (!n) {
        say("Tady příklad není");
        return;
    }
    k.cw = w;
    k.ch = 0;
    for (e = s; *e; e = *e ? e + 1 : e) {
        const char *b = e;
        e = row_end(e);
        if (*b != '>')
            continue;
        for (x = 0; x < w; x++)
            k.clip[k.ch * w + x] = b + 1 + x < e ? b[1 + x] : '.';
        k.ch++;
    }
    say("Zkopírováno: HOME a GLO");
}

/* ---------------------------------------------------------------- colours --- */
uint32_t kos_rgb[PC_N] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x000000, 0xFFFFFF, 0x9A9A9A};
static const uint8_t MIXED[KOS_MIX] = {PC_BG, PC_TXT, PC_OP, PC_IN, PC_OUT, PC_CUR};
static const char *const MIX_NAME[KOS_MIX] = {"pozadí", "text", "operátory", "co čtou", "co píšou", "kurzor"};
static uint32_t hsv(const uint8_t m[3])      /* hue 0..71, saturation and light 0..20 */
{
    uint32_t v = m[2] * 255u / 20u, lo = v * (20u - m[1]) / 20u, f = m[0] % 12u, up = lo + (v - lo) * f / 12u,
             dn = v - (v - lo) * f / 12u;
    switch (m[0] / 12u) {
    case 0: return v << 16 | up << 8 | lo;
    case 1: return dn << 16 | v << 8 | lo;
    case 2: return lo << 16 | v << 8 | up;
    case 3: return lo << 16 | dn << 8 | v;
    case 4: return up << 16 | lo << 8 | v;
    default: return v << 16 | lo << 8 | dn;
    }
}
static void to_hsv(uint32_t c, uint8_t m[3])
{
    int r = (int)(c >> 16 & 255u), g = (int)(c >> 8 & 255u), b = (int)(c & 255u), hi = r > g ? r : g, lo = r < g ? r : g, d, u;
    hi = hi > b ? hi : b;
    lo = lo < b ? lo : b;
    d = hi - lo;
    u = !d ? 0 : hi == r ? 12 * (g - b) / d : hi == g ? 24 + 12 * (b - r) / d : 48 + 12 * (r - g) / d;
    m[0] = (uint8_t)((u + 72) % 72);
    m[1] = (uint8_t)(hi ? (20 * d + hi / 2) / hi : 0);
    m[2] = (uint8_t)((hi * 20 + 127) / 255);
}
static uint32_t between(uint32_t a, uint32_t b, uint32_t part)   /* part sixteenths of the way from a to b */
{
    uint32_t i, r = 0;
    for (i = 0; i < 24u; i += 8u)
        r |= (((a >> i & 255u) * (16u - part) + (b >> i & 255u) * part) / 16u) << i;
    return r;
}
static void paint(void)
{
    uint32_t i;
    if (k.set.theme < KOS_NREADY)
        for (i = 0; i < 10u; i++)
            kos_rgb[i] = kos_themes[k.set.theme].c[i];
    else {
        for (i = 0; i < KOS_MIX; i++)
            kos_rgb[MIXED[i]] = hsv(k.set.mix[i]);
        kos_rgb[PC_DOT] = between(kos_rgb[PC_BG], kos_rgb[PC_TXT], 4);
        kos_rgb[PC_REM] = between(kos_rgb[PC_BG], kos_rgb[PC_TXT], 9);
        kos_rgb[PC_SEL] = between(kos_rgb[PC_BG], kos_rgb[PC_CUR], 5);
        kos_rgb[PC_BAR] = between(kos_rgb[PC_BG], kos_rgb[PC_TXT], 2);
    }
    k.look++;
}
static void mix_from(uint32_t theme)         /* the player's own begins as a copy of a ready one */
{
    uint32_t i;
    for (i = 0; i < KOS_MIX; i++)
        to_hsv(kos_themes[theme].c[MIXED[i]], k.set.mix[i]);
}
static void view(int to)                     /* the grid, the manual or the colours */
{
    if (k.view == VW_THEME && to != VW_THEME && k.repaint) {
        k.repaint = 0;
        k.want_theme = 1;
        say("Barvy uložené");
    }
    k.view = (uint8_t)to;
}
static int comment_at(int x, int y)         /* between two #, or on one */
{
    int i, in = 0;
    for (i = 0; i <= x; i++)
        if (orca_at(&k.o, i, y) == '#' && (in || !k.o.port[y * KOS_W + i].op)) {
            if (i == x)
                return 1;
            in = !in;
        }
    return in;
}
static void help_open(void)
{
    const kos_port_t *p = &k.o.port[k.y * KOS_W + k.x];
    k.page = 0;
    if (song_page() && comment_at(k.x, k.y))
        ;                                    /* a song's heading: what is done in it */
    else if (!page_find(p->op ? (char)p->op : orca_at(&k.o, k.x, k.y)) && k.lesson)
        page_find(':');
    view(VW_HELP);
}
static void go_home(void)                    /* HOME: one thing closed at a time, else the zoom */
{
    if (k.view != VW_GRID)
        view(VW_GRID);
    else if (k.lesson)
        lesson_close();
    else
        k.set.zoom = !k.set.zoom;
}
int kos_want_theme(void) { int w = k.want_theme; k.want_theme = 0; return w; }

static void save(void)
{
    uint32_t i, p = k.set.preset;
    if (k.lesson) {                          /* to the clipboard: from there into a place of the player's own */
        for (i = 0; i < KOS_LROWS * KOS_W; i++)
            k.clip[i] = k.o.g[i];
        k.cw = KOS_W;
        k.ch = KOS_LROWS;
        say("Zkopírováno: HOME a GLO");
        return;
    }
    if (p < KOS_NEX) {                       /* an example: into the first free place of the player's own */
        for (i = 0; i < KOS_SLOTS && k.slots.s[i].used == 1u; i++)
            ;
        if (i == KOS_SLOTS) {
            say("Plno: PRESET vyber místo");
            return;
        }
        p = KOS_NEX + i;
    }
    {
        kos_slot_t *s = &k.slots.s[p - KOS_NEX];
        s->used = 1;
        s->bpm = (uint8_t)k.bpm;
        for (i = 0; i < KOS_CELLS; i++)
            s->g[i] = k.o.g[i];
    }
    k.set.preset = (uint8_t)p;
    k.want_save = 1;
}
int kos_want_save(void) { int w = k.want_save; k.want_save = 0; return w; }
void kos_saved(int ok)
{
    if (ok) {
        k.dirty = 0;
        say_num("Uloženo: moje", k.set.preset - KOS_NEX + 1u);
    } else
        say("ULOŽENÍ SE NEPOVEDLO");
}

void kos_init(const kos_settings_t *set, const kos_slots_t *slots)
{
    uint32_t i, j;
    k.play = k.busy = k.hush = k.step = k.alert = k.jump = 0;
    k.root = k.scale = 0;
    k.hello = 1;
    k.now = k.msg_until = 0;
    k.cw = k.ch = 0;
    k.layer = k.last_layer = LAY_UP;
    k.want_save = k.want_theme = k.repaint = 0;
    k.view = k.lesson = k.page = k.pick = 0;
    k.vx = k.vy = 0;
    k.o.rng = 0x2545F491u;
    until = 0.0f;
    if (set && (set->magic == KOS_SET_MAGIC || set->magic == KOS_SET_MAGIC_02 || set->magic == KOS_SET_MAGIC_01)
        && set->preset < NPRESET && set->tone <= 12u && set->rev <= 10u) {
        uint32_t old = set->magic == KOS_SET_MAGIC_01 ? KOS_NEX_01 : set->magic == KOS_SET_MAGIC_02 ? KOS_NEX_02 : KOS_NEX;
        k.set = *set;
        if (set->preset >= old)              /* the songs grew in front of the player's own */
            k.set.preset = (uint8_t)(set->preset < old + KOS_SLOTS ? set->preset + KOS_NEX - old : 1u);
        if (set->magic != KOS_SET_MAGIC || set->theme >= NTHEME)
            k.set.theme = 0;
        k.set.magic = KOS_SET_MAGIC;
    } else {
        k.set.magic = KOS_SET_MAGIC;
        k.set.preset = 1;
        k.set.tone = 4;
        k.set.rev = 5;
        k.set.zoom = 0;
        k.set.follow = 1;
        k.set.theme = 0;
    }
    for (i = 0, j = k.set.theme == KOS_NREADY; i < KOS_MIX; i++)   /* the player's own colours, if they are ones */
        if (k.set.mix[i][0] > 71u || k.set.mix[i][1] > 20u || k.set.mix[i][2] > 20u)
            j = 2;
    if (j != 1u && (j == 2u || !(k.set.mix[0][2] | k.set.mix[1][2])))
        mix_from(0);
    paint();
    k.slots.magic = KOS_SLOT_MAGIC;
    for (i = 0; i < KOS_SLOTS; i++) {
        kos_slot_t *d = &k.slots.s[i];
        if (slots && slots->magic == KOS_SLOT_MAGIC) {
            *d = slots->s[i];
            continue;
        }
        d->used = d->bpm = d->rsv[0] = d->rsv[1] = 0;
        for (j = 0; j < KOS_CELLS; j++)
            d->g[j] = '.';
    }
    k.bpm = 120;
    load_preset(k.set.preset);
}

/* ----------------------------------------------------------------- panel --- */
static const uint8_t WK[16] = {0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26},
                     BK[11] = {1, 3, 5, 8, 10, 13, 15, 17, 20, 22, 25};
/* what a key types in this layer; 1..4 the arrows (left, up, down, right), 0 nothing, 5 the layer key, 6 the manual,
 * 7 the lessons, 8 the colours */
static char key_char(int key)
{
    static const char NUM[16] = {'.', '*', '#', ':', '%', '!', '?', '=', '$', 6, 7, 8, 1, 2, 3, 4};
    int i;
    for (i = 0; i < 11; i++)
        if (BK[i] == key)
            return i == 10 ? 5 : (char)((k.layer == LAY_NUM ? '0' : k.layer == LAY_LOW ? 'a' : 'A') + i);
    for (i = 0; i < 16; i++)
        if (WK[i] == key)
            return k.layer == LAY_NUM ? NUM[i] : (char)((k.layer == LAY_LOW ? 'a' : 'A') + 10 + i);
    return 0;
}
void kos_key(int key)
{
    char c = key_char(key);
    if (k.view != VW_GRID && c && c != 5 && !(c >= 6 && c <= 8)) {   /* nothing is typed into what is not seen */
        if (k.view == VW_THEME)
            say("HOME zavře barvy");
        else if (c == 1 || c == 2 || c == 3 || c == 4)
            page_turn(c <= 2 ? -1 : 1);
        else if (!page_find(c))
            say("O tomhle stránka není");
        return;
    }
    switch (c) {
    case 0: break;
    case 6:
        if (k.view == VW_HELP)
            view(VW_GRID);
        else
            help_open();
        break;
    case 7:
        if (k.lesson && k.view == VW_GRID)
            lesson_close();
        else {
            view(VW_GRID);
            if (!k.lesson)
                lesson_open(1);
        }
        break;
    case 8: view(k.view == VW_THEME ? VW_GRID : VW_THEME); break;
    case 1: move_to(k.x - 1, k.y); break;
    case 2: move_to(k.x, k.y - 1); break;
    case 3: move_to(k.x, k.y + 1); break;
    case 4: move_to(k.x + 1, k.y); break;
    case 5:
        if (k.layer == LAY_NUM)
            k.layer = k.last_layer;
        else {
            k.last_layer = k.layer;
            k.layer = LAY_NUM;
        }
        break;
    default: write(c, k.set.follow); break;
    }
}
void kos_button(int b)
{
    if (k.view != VW_GRID && (b <= K_LFO || b == K_GLO || b == K_REC)) {   /* what would change the grid unseen */
        say(k.view == VW_HELP ? "HOME zavře nápovědu" : "HOME zavře barvy");
        return;
    }
    switch (b) {
    case K_FX: write('*', k.set.follow); break;
    case K_SEL:
        k.sel = !k.sel;
        k.ax = k.sel ? k.x : -1;
        k.ay = k.y;
        break;
    case K_ENV: write('.', 0); break;
    case K_LFO: undo(); break;
    case K_EDIT:
        if (k.view == VW_HELP)
            page_copy();
        else if (k.view == VW_THEME) {
            if (k.set.theme < KOS_NREADY) {
                mix_from(k.set.theme);
                k.set.theme = KOS_NREADY;
                k.repaint = 1;
                paint();
                say("Vlastní je teď kopie");
            } else
                say("Tohle už je Vlastní");
        } else
            copy();
        break;
    case K_GLO: paste(); break;
    case K_HOME: go_home(); break;
    case K_SAVE: save(); break;
    case K_ARP:
        k.o.frame = 0;
        say("Počítadlo od nuly");
        break;
    case K_SEQ:                              /* one frame, with its notes */
        if (k.play) {
            k.play = 0;
            k.hush = 1;
        } else
            k.step = 1;
        break;
    case K_PLAY:
        if (k.play) {
            k.play = 0;
            k.hush = 1;
        } else {
            until = 0.0f;
            k.play = 1;
        }
        break;
    case K_REC:
        k.set.follow = !k.set.follow;
        say(k.set.follow ? "Kurzor jde po znaku dál" : "Kurzor zůstává");
        break;
    case K_OCTDN: k.layer = k.last_layer = LAY_LOW; break;
    case K_OCTUP: k.layer = k.last_layer = LAY_UP; break;
    default: break;
    }
}
static int lim(int a, int lo, int hi) { return a < lo ? lo : a > hi ? hi : a; }
static void enc_theme(int e, int d)
{
    int part = e == KE_K3 ? 0 : e == KE_ALGO ? 1 : 2;
    uint8_t *m = &k.set.mix[k.pick][part];
    if (e == KE_K1 || e == KE_PRESET) {
        k.set.theme = (uint8_t)(((int)k.set.theme + d % (int)NTHEME + (int)NTHEME) % (int)NTHEME);
    } else if (e == KE_K2) {
        k.pick = (uint8_t)lim(k.pick + d, 0, (int)KOS_MIX - 1);
        return;
    } else if (k.set.theme < KOS_NREADY) {
        say("Míchat jde jen Vlastní");
        return;
    } else
        *m = (uint8_t)(part == 0 ? ((*m + d) % 72 + 72) % 72 : lim(*m + d, 0, 20));
    k.repaint = 1;
    paint();
}
void kos_enc(int e, int d)
{
    static const char S[] = ".0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ*:#=$";
    int i, n = (int)sizeof S - 1;
    char c;
    if (!d)
        return;
    if (k.view == VW_THEME && e != KE_SELECT) {
        enc_theme(e, d);
        return;
    }
    if (k.view == VW_HELP && (e == KE_K1 || e == KE_K2 || e == KE_K3 || e == KE_PRESET)) {
        page_turn(d);
        return;
    }
    if (k.lesson && e == KE_PRESET) {
        lesson_open((uint32_t)lim(k.lesson + (d > 0 ? 1 : -1), 1, (int)KOS_NLESSON));
        return;
    }
    switch (e) {
    case KE_SELECT: k.bpm = (uint32_t)lim((int)k.bpm + 2 * d, 20, 240); say_num("Tempo", k.bpm); break;
    case KE_ALGO: k.set.tone = (uint8_t)lim(k.set.tone + d, 0, 12); say_num("Barva", k.set.tone); break;
    case KE_PRESET: load_preset((k.set.preset + (d > 0 ? 1u : NPRESET - 1u)) % NPRESET); break;
    case KE_K1: move_to(k.x + d, k.y); break;
    case KE_K2: move_to(k.x, k.y + d); break;
    case KE_K3:
        c = orca_at(&k.o, k.x, k.y);
        if (c >= 'a' && c <= 'z')
            c = (char)(c - 32);
        for (i = n - 1; i > 0 && S[i] != c; i--)
            ;
        c = S[((i + d) % n + n) % n];
        if (k.layer == LAY_LOW && c >= 'A' && c <= 'Z')
            c = (char)(c + 32);
        write(c, 0);
        break;
    case KE_K4: k.set.rev = (uint8_t)lim(k.set.rev + d, 0, 10); say_num("Dozvuk", k.set.rev); break;
    default: break;
    }
}
uint32_t kos_lit_buttons(void)
{
    return (k.sel ? 1u << K_SEL : 0u) | (k.set.zoom ? 1u << K_HOME : 0u) | (k.dirty && !k.lesson ? 1u << K_SAVE : 0u)
           | (k.play ? 1u << K_PLAY : 0u) | (k.set.follow ? 1u << K_REC : 0u)
           | (k.layer == LAY_LOW ? 1u << K_OCTDN : 0u) | (k.layer == LAY_UP ? 1u << K_OCTUP : 0u);
}
uint32_t kos_lit_keys(void)
{
    uint32_t i, m = 0;
    if (k.layer == LAY_NUM)
        for (i = 0; i < KOS_NKEYS; i++)
            if (key_char((int)i))
                m |= 1u << i;
    return m;
}

/* ---------------------------------------------------------------- screen --- */
void kos_tick_ui(uint32_t ms)
{
    uint8_t a = k.alert;
    k.now = ms;
    if (k.hello) {
        k.hello = 0;
        say("Kosatka " KOS_VERSION);
    }
    if (a) {
        k.alert = 0;
        say(a == AL_LESSON ? "$m: v lekci nejde" : a == AL_EMPTY ? "$m: tam nic není" : a == AL_UNSAVED ? "$m: nejdřív SAVE" : "$: tomu nerozumím");
    }
}

void kos_glyph(uint8_t g, uint8_t r[10])
{
    uint32_t i;
    for (i = 0; i < 10u; i++)
        r[i] = g < 95u + KOS_EXTRA ? kos_font[g][i] : 0;
    if (g == GL_DOT)
        r[5] = 0x10;
    if (g == GL_PORT)
        r[4] = r[5] = 0x30;
}
/* UTF-8 text into a row of cells from column x; what does not fit is cut */
static void put_text(kos_cell_t *row, int x, const char *s, int fg)
{
    while (*s && x < KOS_W) {
        uint32_t c = (uint8_t)*s++, g = 0, i;
        if (c >= 0xC0u && *s) {
            c = (c & 0x1Fu) << 6 | ((uint8_t)*s++ & 0x3Fu);
            for (i = 0; i < KOS_EXTRA; i++)
                if (kos_extra[i] == c)
                    g = 95u + i;
        } else if (c >= 32u && c < 127u)
            g = c - 32u;
        row[x].glyph = (uint8_t)g;
        row[x++].fg = (uint8_t)fg;
    }
}
/* rows of text as kos_book.h has them, from row y; each row begins one cell in if there is room */
static void put_rows(kos_cell_t c[KOS_ROWS][KOS_W], int y, const char *s, int hint)
{
    char t[64];
    while (*s) {
        const char *e = row_end(s);
        int fg = *s == '>' ? PC_OP : *s == '^' ? hint : PC_TXT, x = *s == '>';
        uint32_t n = 0;
        if (*s == '>' || *s == '^')
            s++;
        while (s < e && n + 1u < sizeof t)
            t[n++] = *s++;
        t[n] = 0;
        if (y < KOS_ROWS - 2)
            put_text(c[y++], x, t, fg);
        s = *e ? e + 1 : e;
    }
}
static void screen_help(kos_cell_t c[KOS_ROWS][KOS_W])
{
    kos_page_t p = page_now();
    if (p.title)
        put_text(c[1], 0, p.title, PC_OP);
    else {
        char t[2] = {p.op, 0};
        put_text(c[1], 0, t, PC_OP);
        put_text(c[1], 2, help(p.op), PC_OP);
    }
    put_rows(c, 3, p.text, PC_IN);
}
static void screen_theme(kos_cell_t c[KOS_ROWS][KOS_W])   /* in black and white, whatever is being mixed */
{
    char t[64];
    const uint8_t *m = k.set.mix[k.pick];
    int x, y, own = k.set.theme == KOS_NREADY;
    for (y = 1 + PANEL; y <= KOS_H; y++)
        for (x = 0; x < KOS_W; x++) {
            c[y][x].glyph = 0;
            c[y][x].bg = PC_BLACK;
        }
    t[0] = 0;
    cat(t, sizeof t, "Barvy ");
    cat_num(t, sizeof t, k.set.theme + 1u);
    cat(t, sizeof t, "/");
    cat_num(t, sizeof t, NTHEME);
    cat(t, sizeof t, " ");
    cat(t, sizeof t, own ? "Vlastní" : kos_themes[k.set.theme].name);
    put_text(c[14], 0, t, PC_WHITE);
    for (x = 0; x < 10; x++)
        c[14][20 + x].bg = (uint8_t)x;
    put_text(c[15], 0, "KNOB 1 vybere", PC_GREY);
    if (own) {
        t[0] = 0;
        cat(t, sizeof t, "KNOB 2 ");
        cat(t, sizeof t, MIX_NAME[k.pick]);
        put_text(c[16], 0, t, PC_WHITE);
        c[16][28].bg = c[16][29].bg = MIXED[k.pick];
        for (y = 0; y < 3; y++) {
            static const char *const N[3] = {"KNOB 3 odstín ", "ALGO   sytost ", "KNOB 4 světlo "};
            t[0] = 0;
            cat(t, sizeof t, N[y]);
            cat_num(t, sizeof t, y == 0 ? m[0] * 5u : m[y] * 5u);
            put_text(c[17 + y], 0, t, PC_WHITE);
        }
    } else {
        put_text(c[17], 0, "EDIT udělá kopii do Vlastní,", PC_GREY);
        put_text(c[18], 0, "tu si pak domícháš kolečky.", PC_GREY);
    }
    put_text(c[20], 0, "HOME zavře a uloží", PC_GREY);
}
void kos_screen(kos_cell_t c[KOS_ROWS][KOS_W], int *zoomed)
{
    int z = k.set.zoom && k.view == VW_GRID && !k.lesson, panel = k.lesson || k.view == VW_THEME, cols = z ? KOS_W / 2 : KOS_W, rows = z ? KOS_H / 2 : panel ? PANEL : KOS_H, x, y, x0, y0, x1, y1;
    const char *d = 0;
    char t[64];
    const kos_port_t *p = &k.o.port[k.y * KOS_W + k.x];
    kos_port_t pc = *p;
    char at = orca_at(&k.o, k.x, k.y);
    uint32_t frame = k.o.frame;
    *zoomed = z;
    if (z) {                                 /* the view follows the cursor, two cells from the edge */
        if (k.x < k.vx + 2)
            k.vx = k.x - 2;
        if (k.x > k.vx + cols - 3)
            k.vx = k.x - cols + 3;
        if (k.y < k.vy + 1)
            k.vy = k.y - 1;
        if (k.y > k.vy + rows - 2)
            k.vy = k.y - rows + 2;
        k.vx = lim(k.vx, 0, KOS_W - cols);
        k.vy = lim(k.vy, 0, KOS_H - rows);
    } else
        k.vx = k.vy = 0;
    for (y = 0; y < KOS_ROWS; y++)
        for (x = 0; x < KOS_W; x++) {
            c[y][x].glyph = 0;
            c[y][x].fg = PC_TXT;
            c[y][x].bg = y == 0 || y > KOS_H || (k.lesson && k.view != VW_HELP && y > PANEL) ? PC_BAR : PC_BG;
            c[y][x].rsv = 0;
        }
    /* the header: the grid's name, what is not saved, the tempo */
    if (k.view == VW_HELP || k.lesson) {
        t[0] = 0;
        cat(t, sizeof t, k.view == VW_HELP ? "Nápověda " : "Lekce ");
        cat_num(t, sizeof t, k.view == VW_HELP ? (k.page < npages() ? k.page + 1u : 1u) : k.lesson);
        cat(t, sizeof t, "/");
        cat_num(t, sizeof t, k.view == VW_HELP ? npages() : (uint32_t)KOS_NLESSON);
        if (k.view != VW_HELP) {
            cat(t, sizeof t, " ");
            cat(t, sizeof t, kos_lessons[k.lesson - 1u].name);
        }
        put_text(c[0], 0, t, PC_TXT);
    } else if (k.set.preset < KOS_NEX)
        put_text(c[0], 0, kos_examples[k.set.preset].name, PC_TXT);
    else {
        t[0] = 0;
        cat(t, sizeof t, k.slots.s[k.set.preset - KOS_NEX].used == 1u ? "Moje " : "Prázdná ");
        cat_num(t, sizeof t, k.set.preset - KOS_NEX + 1u);
        put_text(c[0], 0, t, PC_TXT);
    }
    if (k.dirty && !k.lesson && k.view != VW_HELP)
        put_text(c[0], 18, "neulož.", PC_REM);
    t[0] = 0;
    cat_num(t, sizeof t, k.bpm);
    cat(t, sizeof t, k.play ? ">" : " ");
    put_text(c[0], KOS_W - (int)slen(t), t, k.play ? PC_OP : PC_TXT);
    if (k.view == VW_HELP) {
        screen_help(c);
        rows = 0;
    } else if (k.view == VW_THEME)
        screen_theme(c);
    else if (k.lesson)
        put_rows(c, 1 + PANEL, kos_lessons[k.lesson - 1u].text, PC_OP);
    /* the grid */
    box(&x0, &y0, &x1, &y1);
    for (y = 0; y < rows; y++) {
        int rem = 0, i;
        for (i = 0; i < k.vx; i++)           /* a comment begun left of the view */
            if (orca_at(&k.o, i, y + k.vy) == '#' && (rem || !k.o.port[(y + k.vy) * KOS_W + i].op))
                rem = !rem;
        for (x = 0; x < cols; x++) {
            int gx = x + k.vx, gy = y + k.vy, r = rem;
            char g = orca_at(&k.o, gx, gy);
            kos_port_t q = k.o.port[gy * KOS_W + gx];
            kos_cell_t *e = &c[1 + y][x];
            if (g == '#' && (rem || !q.op)) {
                r = 1;
                rem = !rem;
            }
            if (g == '.') {
                e->glyph = q.op ? GL_PORT : GL_DOT;
                e->fg = q.op ? PC_REM : PC_DOT;
            } else {
                e->glyph = (uint8_t)(g - 32);
                e->fg = r ? PC_REM : g == '*' ? PC_OUT : q.op ? (q.out ? PC_OUT : PC_IN) : help(g) ? PC_OP : PC_TXT;
            }
            if (k.ax >= 0 && gx >= x0 && gx <= x1 && gy >= y0 && gy <= y1)
                e->bg = PC_SEL;
            if (gx == k.x && gy == k.y) {
                e->bg = PC_CUR;
                e->fg = PC_BG;
            }
        }
    }
    /* the foot: where the cursor is, the layer, what is under it */
    t[0] = 0;
    cat_num(t, sizeof t, (uint32_t)k.x);
    cat(t, sizeof t, ",");
    cat_num(t, sizeof t, (uint32_t)k.y);
    put_text(c[21], 0, t, PC_REM);
    put_text(c[21], 7, k.layer == LAY_UP ? "ABC" : k.layer == LAY_LOW ? "abc" : "123", PC_TXT);
    if (k.set.follow)
        put_text(c[21], 11, "->", PC_TXT);
    if (k.sel)
        put_text(c[21], 14, "VÝBĚR", PC_OP);
    if (k.scale) {                           /* the key */
        t[0] = "CcDdEFfGgAaB"[k.root % 12u];
        t[1] = (char)('0' + k.scale);
        t[2] = 0;
        put_text(c[21], 20, t, PC_IN);
    }
    t[0] = 0;
    cat(t, sizeof t, "f");
    cat_num(t, sizeof t, frame);
    put_text(c[21], KOS_W - (int)slen(t), t, PC_REM);
    t[0] = 0;
    if (k.now < k.msg_until)
        cat(t, sizeof t, k.msg);
    else if (k.view == VW_HELP)
        cat(t, sizeof t, "KNOB 1 listuje, HOME zavře");
    else if (k.view == VW_GRID && song_page() && comment_at(k.x, k.y))
        cat(t, sizeof t, k.layer == LAY_NUM ? "T ukáže rozbor skladby" : "123 a T: rozbor skladby");
    else if (k.view == VW_GRID && (pc.op || (d = help(at)) != 0)) {
        t[0] = pc.op ? (char)pc.op : at;
        t[1] = 0;
        cat(t, sizeof t, pc.op ? ": " : " ");
        cat(t, sizeof t, pc.op ? PORT_NAME[pc.name] : d);
    } else if (k.layer == LAY_NUM)           /* what the three keys beside the arrows open */
        cat(t, sizeof t, k.lesson ? "T nápověda U konec V barvy" : "T nápověda U lekce V barvy");
    else if (!k.play)
        cat(t, sizeof t, "PLAY pustí zvuk");
    put_text(c[22], 0, t, PC_TXT);
}
