/* SPDX-License-Identifier: MPL-2.0
 * The ORCA language: one call of orca_step is one frame of the grid. */
#include "kosatka.h"

#define IDX(x, y) ((y) * KOS_W + (x))
static int in(int x, int y) { return x >= 0 && y >= 0 && x < KOS_W && y < KOS_H; }
static int is_low(char c) { return c >= 'a' && c <= 'z'; }
static int is_up(char c) { return c >= 'A' && c <= 'Z'; }
static char low(char c) { return is_up(c) ? (char)(c + 32) : c; }
static int val(char c) { c = low(c); return c >= '0' && c <= '9' ? c - '0' : is_low(c) ? c - 'a' + 10 : 0; }
static char key(int v, int up)
{
    v = ((v % 36) + 36) % 36;
    return (char)(v < 10 ? '0' + v : (up ? 'A' : 'a') + v - 10);
}
static int legal(char c)
{
    return (c >= '0' && c <= '9') || is_low(c) || is_up(c) || c == '.' || c == '*' || c == '#' || c == ':' || c == '%'
           || c == '!' || c == '?' || c == '=' || c == '$';
}
static int is_op(char c) { return legal(c) && c != '.' && !(c >= '0' && c <= '9'); }

char orca_at(const orca_t *o, int x, int y) { return in(x, y) ? o->g[IDX(x, y)] : '.'; }
static void put(orca_t *o, int x, int y, char c) { if (in(x, y)) o->g[IDX(x, y)] = c; }
static int near_bang(const orca_t *o, int x, int y)
{
    return orca_at(o, x + 1, y) == '*' || orca_at(o, x - 1, y) == '*' || orca_at(o, x, y + 1) == '*'
           || orca_at(o, x, y - 1) == '*';
}

static void wipe(orca_t *o)                  /* locks, ports, variables */
{
    uint32_t i;
    for (i = 0; i < KOS_CELLS; i++) {
        o->lock[i] = 0;
        o->port[i].op = o->port[i].name = o->port[i].out = 0;
    }
    for (i = 0; i < 128u; i++)
        o->var[i] = '.';
    o->nev = 0;
}
void orca_clear(orca_t *o)
{
    uint32_t i;
    for (i = 0; i < KOS_CELLS; i++)
        o->g[i] = '.';
    wipe(o);
    o->frame = 0;
}
void orca_load(orca_t *o, const char *s)
{
    int x = 0, y = 0;
    orca_clear(o);
    for (; *s && y < KOS_H; s++) {
        if (*s == '\n') {
            x = 0;
            y++;
        } else if (x < KOS_W) {
            o->g[IDX(x, y)] = legal(*s) ? *s : '.';
            x++;
        }
    }
}

/* the port names: kosatka.c has their words, in this order */
enum { N_OUT, N_A, N_B, N_RATE, N_MOD, N_X, N_Y, N_LEN, N_IN, N_HOLD, N_STEP, N_NAME, N_READ, N_POS, N_VAL, N_FIELD,
       N_FROM, N_TO, N_NOW, N_HITS, N_OF, N_GOAL, N_CH, N_OCT, N_NOTE, N_VEL, N_KNOB, N_FINE, N_COARSE, N_CMD };

typedef struct { orca_t *o; int x, y; char c; } op_t;
static void port(op_t *t, int dx, int dy, int name, int out)
{
    int x = t->x + dx, y = t->y + dy;
    if (in(x, y)) {
        kos_port_t *p = &t->o->port[IDX(x, y)];
        t->o->lock[IDX(x, y)] = 1;
        p->op = (uint8_t)t->c;
        p->name = (uint8_t)name;
        p->out = (uint8_t)out;
    }
}
static char raw(op_t *t, int dx, int dy, int name, char def)
{
    char g = orca_at(t->o, t->x + dx, t->y + dy);
    port(t, dx, dy, name, 0);
    return (g == '.' || g == '*') && def ? def : g;
}
static int num(op_t *t, int dx, int dy, int name, char def, int lo, int hi)
{
    int v = val(raw(t, dx, dy, name, def));
    return v < lo ? lo : v > hi ? hi : v;
}
static void outp(op_t *t, char g, int dx, int dy)
{
    port(t, dx, dy, N_OUT, 1);
    put(t->o, t->x + dx, t->y + dy, g);
}
static void out_num(op_t *t, int v) { outp(t, key(v, is_up(orca_at(t->o, t->x + 1, t->y))), 0, 1); }
static void out_bang(op_t *t, int b) { outp(t, b ? '*' : '.', 0, 1); }
static void move(op_t *t, int dx, int dy)
{
    int x = t->x + dx, y = t->y + dy;
    char at = orca_at(t->o, x, y);
    if (!in(x, y) || (at != '.' && at != '*')) {       /* it hit something: a bang where it stood */
        put(t->o, t->x, t->y, '*');
        t->o->lock[IDX(t->x, t->y)] = 1;
        return;
    }
    put(t->o, t->x, t->y, '.');
    put(t->o, x, y, t->c);
    t->o->lock[IDX(x, y)] = 1;
}
static void event(orca_t *o, int kind, int ch, int a, int b, int len)
{
    kos_ev_t *e;
    if (o->nev >= KOS_MAXEV)
        return;
    e = &o->ev[o->nev++];
    e->kind = (uint8_t)kind;
    e->ch = (uint8_t)(ch > 15 ? 15 : ch);
    e->a = (uint8_t)a;
    e->b = (uint8_t)b;
    e->len = (uint8_t)len;
}
/* a note letter to semitones above C: A..G (lower case a semitone up), H.. go on above G; -1 none */
int orca_semitone(char c)
{
    static const int8_t S[7] = {9, 11, 0, 2, 4, 5, 7};          /* A B C D E F G */
    int i;
    if (c == 'e' || c == 'b')
        return c == 'e' ? 5 : 12;
    if (is_up(c))
        i = c - 'A';
    else if (is_low(c))
        i = c - 'a';
    else
        return -1;
    if (i < 7)
        return S[i] + (is_low(c) ? 1 : 0);
    i -= 7;
    return S[i % 7] + 12 * (i / 7 + (i % 7 < 2 ? 0 : 1)) + (is_low(c) ? 1 : 0);
}
static void note(op_t *t, int kind)
{
    char ch = raw(t, 1, 0, N_CH, 0), oc = raw(t, 2, 0, N_OCT, 0), n = raw(t, 3, 0, N_NOTE, 0);
    int v = num(t, 4, 0, N_VEL, 'f', 0, 16), l = num(t, 5, 0, N_LEN, '1', 0, 32), s = orca_semitone(n), m;
    if (!near_bang(t->o, t->x, t->y) || ch == '.' || oc == '.' || s < 0)
        return;
    m = val(oc);
    m = (m > 8 ? 8 : m) * 12 + 24 + s;
    event(t->o, kind, val(ch), m > 127 ? 127 : m, (v * 127 + 8) / 16, l);
}
static uint32_t rnd(orca_t *o) { o->rng = o->rng * 1664525u + 1013904223u; return o->rng >> 16; }   /* 0..65535 */
static char var_get(orca_t *o, char c) { return (uint8_t)c < 128u ? o->var[(uint8_t)c] : '.'; }

static void operate(op_t *t)
{
    orca_t *o = t->o;
    int a, b, i, n, x, y;
    char c, d;
    switch (low(t->c)) {
    case 'a': a = num(t, -1, 0, N_A, 0, 0, 36); b = num(t, 1, 0, N_B, 0, 0, 36); out_num(t, a + b); break;
    case 'b': a = num(t, -1, 0, N_A, 0, 0, 36); b = num(t, 1, 0, N_B, 0, 0, 36); out_num(t, a > b ? a - b : b - a); break;
    case 'c':
        a = num(t, -1, 0, N_RATE, 0, 1, 36);
        b = num(t, 1, 0, N_MOD, '8', 1, 36);
        out_num(t, (int)(o->frame / (uint32_t)a % (uint32_t)b));
        break;
    case 'd':
        a = num(t, -1, 0, N_RATE, 0, 1, 36);
        b = num(t, 1, 0, N_MOD, '8', 1, 36);
        out_bang(t, o->frame % (uint32_t)(a * b) == 0);
        break;
    case 'e': move(t, 1, 0); break;
    case 'n': move(t, 0, -1); break;
    case 's': move(t, 0, 1); break;
    case 'w': move(t, -1, 0); break;
    case 'f': c = raw(t, -1, 0, N_A, 0); d = raw(t, 1, 0, N_B, 0); out_bang(t, c == d); break;
    case 'g':
        x = num(t, -3, 0, N_X, 0, 0, 36);
        y = num(t, -2, 0, N_Y, 0, 0, 36) + 1;
        n = num(t, -1, 0, N_LEN, 0, 1, 36);
        for (i = 0; i < n; i++)
            outp(t, raw(t, i + 1, 0, N_IN, 0), x + i, y);
        break;
    case 'h': port(t, 0, 1, N_HOLD, 1); break;
    case 'i':
        a = num(t, -1, 0, N_STEP, '1', 0, 36);
        b = num(t, 1, 0, N_MOD, 0, 0, 36);
        out_num(t, (val(orca_at(o, t->x, t->y + 1)) + a) % (b > 0 ? b : 36));
        break;
    case 'j':
        c = raw(t, 0, -1, N_IN, 0);
        if (c == t->c)
            break;
        for (i = 1; t->y + i < KOS_H && orca_at(o, t->x, t->y + i) == t->c; i++)
            ;
        outp(t, c, 0, i);
        break;
    case 'y':
        c = raw(t, -1, 0, N_IN, 0);
        if (c == t->c)
            break;
        for (i = 1; t->x + i < KOS_W && orca_at(o, t->x + i, t->y) == t->c; i++)
            ;
        outp(t, c, i, 0);
        break;
    case 'k':
        n = num(t, -1, 0, N_LEN, 0, 1, 36);
        for (i = 1; i <= n; i++)
            if ((c = raw(t, i, 0, N_NAME, 0)) != '.')
                outp(t, var_get(o, c), i, 1);
        break;
    case 'l':
        c = raw(t, -1, 0, N_A, 0);
        d = raw(t, 1, 0, N_B, 0);
        if (c == '.' || d == '.')
            outp(t, '.', 0, 1);
        else
            out_num(t, val(c) < val(d) ? val(c) : val(d));
        break;
    case 'm': a = num(t, -1, 0, N_A, 0, 0, 36); b = num(t, 1, 0, N_B, 0, 0, 36); out_num(t, a * b); break;
    case 'o':
        x = num(t, -2, 0, N_X, 0, 0, 36);
        y = num(t, -1, 0, N_Y, 0, 0, 36);
        outp(t, raw(t, x + 1, y, N_READ, 0), 0, 1);
        break;
    case 'p':
        a = num(t, -2, 0, N_POS, 0, 0, 36);
        n = num(t, -1, 0, N_LEN, 0, 1, 36);
        c = raw(t, 1, 0, N_VAL, 0);
        for (i = 0; i < n; i++)
            port(t, i, 1, N_FIELD, 1);
        outp(t, c, a % n, 1);
        break;
    case 'q':
        x = num(t, -3, 0, N_X, 0, 0, 36);
        y = num(t, -2, 0, N_Y, 0, 0, 36);
        n = num(t, -1, 0, N_LEN, 0, 1, 36);
        for (i = 0; i < n; i++)
            outp(t, raw(t, x + i + 1, y, N_READ, 0), i - n + 1, 1);
        break;
    case 'r':
        a = num(t, -1, 0, N_FROM, 0, 0, 36);
        b = num(t, 1, 0, N_TO, 0, 0, 36);
        if (!b)
            b = 36;
        if (a > b) {
            i = a;
            a = b;
            b = i;
        }
        out_num(t, a == b ? a : a + (int)(rnd(o) * (uint32_t)(b - a) >> 16));
        break;
    case 't':
        a = num(t, -2, 0, N_POS, 0, 0, 36);
        n = num(t, -1, 0, N_LEN, 0, 1, 36);
        for (i = 0; i < n; i++)
            port(t, i + 1, 0, N_FIELD, 0);
        outp(t, raw(t, a % n + 1, 0, N_NOW, 0), 0, 1);
        break;
    case 'u':
        a = num(t, -1, 0, N_HITS, '1', 0, 36);
        b = num(t, 1, 0, N_OF, '8', 1, 36);
        out_bang(t, (int)(((uint32_t)a * ((o->frame + (uint32_t)b - 1u) % (uint32_t)b)) % (uint32_t)b) + a >= b);
        break;
    case 'v':
        c = raw(t, -1, 0, N_NAME, 0);
        d = raw(t, 1, 0, N_VAL, 0);
        if (c != '.')
            o->var[(uint8_t)c & 127u] = d;
        else if (d != '.')
            outp(t, var_get(o, d), 0, 1);
        break;
    case 'x':
        x = num(t, -2, 0, N_X, 0, 0, 36);
        y = num(t, -1, 0, N_Y, 0, 0, 36);
        outp(t, raw(t, 1, 0, N_VAL, 0), x, y + 1);
        break;
    case 'z':
        a = num(t, -1, 0, N_STEP, '1', 0, 36);
        b = num(t, 1, 0, N_GOAL, 0, 0, 36);
        n = val(orca_at(o, t->x, t->y + 1));
        out_num(t, n + (n <= b - a ? a : n >= b + a ? -a : b - n));
        break;
    case '*': put(o, t->x, t->y, '.'); break;
    case '#':
        for (x = t->x; x < KOS_W; x++) {
            o->lock[IDX(x, t->y)] = 1;
            if (x > t->x && orca_at(o, x, t->y) == '#')
                break;
        }
        break;
    case ':': note(t, EV_NOTE); break;
    case '%': note(t, EV_MONO); break;
    case '=': note(t, EV_CHORD); break;
    case '$':                                /* the text up to the next dot */
        for (n = 0; t->x + n + 1 < KOS_W && orca_at(o, t->x + n + 1, t->y) != '.'; n++)
            port(t, n + 1, 0, N_CMD, 0);
        a = IDX(t->x + 1, t->y);
        if (n && near_bang(o, t->x, t->y) && o->nev < KOS_MAXEV) {
            event(o, EV_CMD, 0, a & 255, n, 0);
            o->ev[o->nev - 1u].ch = (uint8_t)(a >> 8);
        }
        break;
    case '!':
        c = raw(t, 1, 0, N_CH, 0);
        d = raw(t, 2, 0, N_KNOB, 0);
        a = num(t, 3, 0, N_VAL, 0, 0, 36);
        if (near_bang(o, t->x, t->y) && c != '.' && d != '.')
            event(o, EV_CC, val(c), val(d), (127 * a + 34) / 35, 0);
        break;
    case '?':
        c = raw(t, 1, 0, N_CH, 0);
        a = num(t, 2, 0, N_FINE, 0, 0, 36);
        b = num(t, 3, 0, N_COARSE, 0, 0, 36);
        if (near_bang(o, t->x, t->y) && c != '.')
            event(o, EV_BEND, val(c), (127 * a + 34) / 35, (127 * b + 34) / 35, 0);
        break;
    default: break;
    }
}

void orca_step(orca_t *o)
{
    uint32_t i, n = 0;
    wipe(o);
    for (i = 0; i < KOS_CELLS; i++)          /* the operators there are as the frame starts, then each in turn */
        if (is_op(o->g[i]))
            o->run[n++] = (uint16_t)i;
        /* (its letter is read again below only where nothing wrote over it: it is locked then) */
    for (i = 0; i < n; i++) {
        op_t t;
        uint32_t at = o->run[i];
        if (o->lock[at])
            continue;
        t.o = o;
        t.x = (int)(at % KOS_W);
        t.y = (int)(at / KOS_W);
        t.c = o->g[at];
        if (!is_op(t.c) || (is_low(t.c) && !near_bang(o, t.x, t.y)))
            continue;
        operate(&t);
    }
    o->frame++;
}
