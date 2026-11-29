/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Michel Gutlich */
/* The instrument, unchanged: FM1-800's Poly-800 (firmware/src/p800.c), its tape echo (echo800.c) and its sequencer
 * (seq800.c), on the include path from build.sh, at -O2. Around them, what the FM-1's build puts there: the tape
 * (fx.c's delay line), the soft clip, a part's transport (seq.c: song.playing, the steps' timing, MIDI clock) and the
 * output stage (fx.c master_out, as FM1_800 builds it). The scale is the FM-1's: the Poly-800's full scale (Q16
 * 65536) is half the mix's (eng_p800.c p8e_mix), MASTER (the left knob) after the echo, then the limiter and knee.
 * Everything in here runs on core 1; core 0 only posts commands (engine.h). */
#pragma GCC optimize("O2")
#include <stddef.h>
#include <string.h>
#include "engine.h"

#define P800_POOL                        /* plain static buffers: the Pico has no .pool section */
#include "config.h"
#define P800_VEL_DEPTH P8_VEL_DEPTH
#include "p800.c"

/* ------------------------------------------------------------------ the tape echo */
#define DLY_LEN 65536u                   /* fx.c: 1.49 s */
static int16_t dly_buf[DLY_LEN];

/* the soft clip (Felucca's dsp): x Q15 to 32767 tanh(x / 32768), small-signal gain 1. A Pade approximant, exact
 * at 0 and reaching 1.0 at x = 3 (where it stays) */
static int32_t softclip(int32_t x)
{
    float t = (float)x * (1.0f / 32768.0f), t2;
    if (t >= 3.0f)
        return 32767;
    if (t <= -3.0f)
        return -32767;
    t2 = t * t;
    return (int32_t)(t * (27.0f + t2) / (27.0f + 9.0f * t2) * 32767.0f);
}
#include "echo800.c"

/* ------------------------------------------------------------------ the sequencer */
static struct { uint8_t playing; } song;          /* (seq.c's transport: only what seq800.c reads) */
#include "seq800.c"

/* ------------------------------------------------------------------ the output stage (fx.c, FM1_800) */
#define LIM_T 18000
#define LIM_ATK 7
#define LIM_REL 15
static int32_t lim_env = LIM_T, dc_l, dc_r, dce_l, dce_r;

static inline int32_t dc_block(int32_t x, int32_t *dc, int32_t *err)
{
    int32_t e = x * 64 - *dc + *err, d = e >> 12;
    *err = e - d * 4096;
    *dc += d;
    return x - ((*dc + 32) >> 6);
}

static inline int32_t knee(int32_t x)
{
    int32_t a = x < 0 ? -x : x;
    if (a <= 24576)
        return x;
    a -= 24576;
    a = 24576 + (softclip(a > 65536 ? 262144 : a * 4) >> 2);
    return x < 0 ? -a : a;
}

static inline void master_out(int32_t *l, int32_t *r)
{
    int32_t al, ar, a;
    *l = dc_block(*l, &dc_l, &dce_l);
    *r = dc_block(*r, &dc_r, &dce_r);
    al = *l < 0 ? -*l : *l;
    ar = *r < 0 ? -*r : *r;
    a = al > ar ? al : ar;
    if (a > lim_env)
        lim_env += (a - lim_env) >> LIM_ATK;
    else if (lim_env > LIM_T)
        lim_env -= ((lim_env - LIM_T) >> LIM_REL) + 1;
    if (lim_env > LIM_T) {
        int32_t g = (int32_t)(((uint32_t)LIM_T << 15) / (uint32_t)lim_env);
        *l = ((*l >> 4) * g) >> 11;
        *r = ((*r >> 4) * g) >> 11;
    }
    *l = knee(*l);
    *r = knee(*r);
}

/* ------------------------------------------------------------------ the commands */
typedef struct { uint8_t c, a; int16_t b; } cmd_t;
#define QN 1024u
static cmd_t q[QN];
static uint32_t q_w, q_r;

int en_post(uint8_t cmd, uint8_t a, int16_t b)
{
    uint32_t w = q_w;
    if (w - __atomic_load_n(&q_r, __ATOMIC_ACQUIRE) >= QN)
        return 0;
    q[w % QN].c = cmd, q[w % QN].a = a, q[w % QN].b = b;
    __atomic_store_n(&q_w, w + 1u, __ATOMIC_RELEASE);
    return 1;
}

volatile en_stat_t en_stat;
volatile uint32_t en_now_pct, en_peak_pct;
static p800_prog_t en_prog;                       /* the program playing (core 1's copy) */
static uint32_t to_step, period, top;             /* INT: Q8 samples to the next step, a step in samples */
static uint32_t tempo = 120, clk_n, since_clk, clk_iv = 919;   /* EXT: clocks since START, samples between them */
static uint16_t live;                             /* blocks to render on once quiet (eng_p800.c p8e_live) */
#define TAIL ((uint16_t)(P800_FS / P800_BLK))

static uint32_t step_q8(void) { return (uint32_t)(EN_FS * 15u * 256u / tempo); }   /* a 16th */

static void all_off(void)
{
    sq_release();
    while (p8.nheld)
        p800_note_off(p8.held[p8.nheld - 1u]);
}

static void run(const cmd_t *c)
{
    switch (c->c) {
    case EN_ON: p800_note_on_vel(c->a, (uint32_t)c->b & 127u); break;
    case EN_OFF: p800_note_off(c->a); break;
    case EN_PBYTE:
        if (c->a < sizeof en_prog)
            ((uint8_t *)&en_prog)[c->a] = (uint8_t)c->b;
        break;
    case EN_APPLY: p800_apply(); break;
    case EN_SET: p800_set(c->a, c->b); break;
    case EN_ECHO:
        switch (c->a) {
        case 0: ec.on = (uint8_t)!!c->b; break;
        case 1: ec.delay = (uint8_t)(c->b > 99 ? 99 : c->b); break;
        case 2: ec.repeat = (uint8_t)c->b; break;
        case 3: ec.balance = (uint8_t)c->b; break;
        default: ec.age = (uint8_t)c->b; break;
        }
        break;
    case EN_ALLOFF: all_off(); break;
    case EN_REC:
        if (c->b) {
            song.playing = 0, sq_armed = 0;
            sq_clear();
            sq.rec = 1;
        } else if (sq.rec) {
            if (sq.ngrp)
                (void)sq_add(1, sq.grp, sq.ngrp);
            sq.ngrp = 0;
            sq.rec = 0;
        }
        break;
    case EN_TIE:
    case EN_REST:
        if (sq.rec)
            (void)sq_add(c->c == EN_TIE ? SQ_TIE : SQ_REST, 0, 0);
        break;
    case EN_PLAY:
        if (sq.rec)
            break;
        if (!sq_ext) {
            if (song.playing)
                song.playing = 0;
            else if (sq.nsteps)
                song.playing = 1, top = 1, to_step = 0;
        } else if (sq_armed || song.playing) {
            sq_armed = 0, song.playing = 0;
        } else {
            sq_armed = 1;                        /* waiting for the drum machine's START */
        }
        break;
    case EN_TEMPO: tempo = c->b < 40 ? 40u : c->b > 240 ? 240u : (uint32_t)c->b; break;
    case EN_EXT:
        sq_ext = (uint8_t)!!c->b;
        song.playing = 0, sq_armed = 0;
        break;
    case EN_CLK:
        clk_iv = since_clk ? since_clk : clk_iv;
        since_clk = 0;
        if (sq_ext && song.playing) {
            if (clk_n % 6u == 0u)                /* 24 a quarter: a 16th each 6 */
                sq_step(top, clk_iv * 6u), top = 0;
            clk_n++;
        }
        break;
    case EN_START:
    case EN_CONT:
        if (sq_ext && sq_armed && sq.nsteps && !sq.rec) {
            song.playing = 1;
            if (c->c == EN_START)
                clk_n = 0, top = 1;
        }
        break;
    case EN_STOP:
        if (sq_ext)
            song.playing = 0;
        break;
    default: break;
    }
}

static void drain(void)
{
    uint32_t r = q_r, w = __atomic_load_n(&q_w, __ATOMIC_ACQUIRE);
    while (r != w) {
        run(&q[r % QN]);
        r++;
    }
    __atomic_store_n(&q_r, r, __ATOMIC_RELEASE);
}

static void seq_block(void)
{
    since_clk += P800_BLK;
    if (since_clk > EN_FS * 2u)
        since_clk = EN_FS * 2u;
    sq_tick(P800_BLK);
    sq_rec_poll();
    if (song.playing && !sq_ext) {
        period = step_q8() >> 8;
        if (to_step <= P800_BLK << 8) {
            sq_step(top, period);
            top = 0;
            to_step += step_q8();
        }
        to_step -= P800_BLK << 8;
    }
    if (!sq.nsteps && song.playing)
        song.playing = 0;
}

static void status(void)
{
    uint32_t i;
    en_stat.nheld = p8.nheld;
    for (i = 0; i < p8.nheld && i < 16u; i++)
        en_stat.held[i] = p8.held[i];
    en_stat.busy = (uint8_t)(live != 0);
    en_stat.rec = sq.rec, en_stat.playing = song.playing, en_stat.armed = sq_armed, en_stat.ext = sq_ext;
    en_stat.steps = sq.nsteps, en_stat.notes = sq.nnotes, en_stat.at = sq.at;
    en_stat.last_kind = sq.last_kind, en_stat.nlast = sq.nlast;
    for (i = 0; i < 8u; i++)
        en_stat.last[i] = sq.last[i];
}

void en_render(int32_t *lr, uint32_t gain_q12)
{
    int32_t bl[P800_BLK], br[P800_BLK], ml[P800_BLK], mr[P800_BLK];
    uint32_t k, i;
    int32_t mg = (int32_t)gain_q12;
    for (k = 0; k < EN_BLOCK; k += P800_BLK) {
        drain();
        seq_block();
        for (i = 0; i < P800_BLK; i++)
            ml[i] = mr[i] = 0;
        if (p800_busy())
            live = TAIL;
        if (live) {                              /* quiet a second: it rests, costing nothing */
            live--;
            p800_render(bl, br);
            for (i = 0; i < P800_BLK; i++)
                ml[i] = bl[i] >> 2, mr[i] = br[i] >> 2;
        }
        echo_block(ml, mr, P800_BLK);
        for (i = 0; i < P800_BLK; i++) {
            int32_t l = ((ml[i] >> 2) * mg) >> 10, r = ((mr[i] >> 2) * mg) >> 10;
            master_out(&l, &r);
            lr[2u * (k + i)] = l;
            lr[2u * (k + i) + 1u] = r;
        }
    }
    status();
}

/* ------------------------------------------------------------------ boot, the sequence */
void en_init(const uint8_t *seq, uint32_t len)
{
    uint32_t rd = 0, steps = 0, notes = 0;
    p800_init();
    en_prog = P800_PROGS[0];
    p8.pg = &en_prog;
    p800_apply();
    sq_clear();
    if (seq && len && len <= SQ_BYTES) {         /* a sequence saved: checked step by step */
        while (rd < len) {
            uint32_t b = seq[rd];
            if (b == SQ_TIE || b == SQ_REST) {
                rd++;
            } else if (b >= 1u && b <= SQ_CHORD && rd + 1u + b <= len) {
                notes += b;
                rd += 1u + b;
            } else {
                break;
            }
            steps++;
        }
        if (rd == len && steps <= SQ_MAXS && notes <= SQ_MAXN) {
            memcpy(sq.buf, seq, len);
            sq.len = (uint16_t)len, sq.nsteps = (uint16_t)steps, sq.nnotes = (uint16_t)notes;
        }
    }
    status();
}

uint32_t en_seq(const uint8_t **buf)
{
    *buf = sq.buf;
    return sq.len;
}

/* ------------------------------------------------------------------ the programs */
_Static_assert((int)EN_NSET == (int)P800_NSET && (int)EN_MODD == (int)P800_MODD && (int)EN_HP_MG == (int)P800_HP_MG &&
                   (int)EN_TUNE == (int)P800_TUNE && (int)EN_PH_MIX == (int)P800_PH_MIX, "engine.h's settings");
_Static_assert(EN_PROG_BYTES == sizeof(p800_prog_t), "a program is 72 bytes");
const uint32_t EN_NAME_OFF = offsetof(p800_prog_t, name);
const uint32_t EN_MODE_OFF = offsetof(p800_prog_t, mode);

/* INIT (prog800.c P8S_INIT): one DCO, a saw at 8', the filter open, the envelopes an organ's gate */
static const p800_prog_t P8S_INIT = {
    0, "INIT", 0,
    {{1, 1, {0, 1, 0, 0}, 31}, {1, 1, {0, 1, 0, 0}, 31}},
    0, 0, 0,
    99, 0, 0, 0, 0, 1,
    0,
    {{0, 0, 31, 0, 31, 4}, {0, 0, 31, 0, 31, 4}, {0, 0, 31, 0, 31, 4}},
    {8, 0, 0, 0},
};

void en_factory(uint32_t slot, uint8_t *prog)
{
    p800_prog_t g = slot < 64u ? P800_PROGS[slot] : P8S_INIT;
    g.num = (uint8_t)((slot % 64u / 8u + 1u) * 10u + slot % 8u + 1u);   /* 11..88 */
    memcpy(prog, &g, sizeof g);
}

uint32_t en_echo_ms(uint32_t d) { return (EC_DELAY[d < 100u ? d : 99u] * 10u + 220u) / 441u; }

#define PO(f) ((uint16_t)offsetof(p800_prog_t, f))
#define DCO(n, d) {n, "Wave", PK_WAVE, 1, PO(dco[d].saw)}, {n, "16'", PK_ONOFF, 1, PO(dco[d].foot[0])},       \
    {n, "8'", PK_ONOFF, 1, PO(dco[d].foot[1])}, {n, "4'", PK_ONOFF, 1, PO(dco[d].foot[2])},                    \
    {n, "2'", PK_ONOFF, 1, PO(dco[d].foot[3])}, {n, "Octave", PK_OCT, 2, PO(dco[d].oct)},                      \
    {n, "Level", PK_NUM, 31, PO(dco[d].level)}
#define DEG(n, e) {n, "Attack", PK_NUM, 31, PO(deg[e][0])}, {n, "Decay", PK_NUM, 31, PO(deg[e][1])},           \
    {n, "Break point", PK_NUM, 31, PO(deg[e][2])}, {n, "Slope", PK_NUM, 31, PO(deg[e][3])},                    \
    {n, "Sustain", PK_NUM, 31, PO(deg[e][4])}, {n, "Release", PK_NUM, 31, PO(deg[e][5])}
const en_par_t EN_PAR[] = {
    DCO("DCO 1", 0),                                                     /* 0..6 */
    DCO("DCO 2", 1),                                                     /* 7..13 */
    {"DCO 2", "Interval", PK_NUM, 12, PO(iv)}, {"DCO 2", "Detune", PK_NUM, 3, PO(dt)},          /* 14, 15 */
    {"NOISE", "Noise", PK_NUM, 15, PO(nz)},                                                     /* 16 */
    {"VCF", "Cutoff", PK_NUM, 99, PO(co)}, {"VCF", "Resonance", PK_NUM, 15, PO(rs)},            /* 17, 18 */
    {"VCF", "Key track", PK_KT, 2, PO(kt)}, {"VCF", "EG intensity", PK_NUM, 15, PO(ei)},        /* 19, 20 */
    {"VCF", "EG polarity", PK_POL, 1, PO(ep)}, {"VCF", "Trigger", PK_TRIG, 1, PO(tr)},          /* 21, 22 */
    DEG("DEG 1", 0), DEG("DEG 2", 1), DEG("DEG 3", 2),                   /* 23..28, 29..34, 35..40 */
    {"MG", "Frequency", PK_NUM, 15, PO(mg[0])}, {"MG", "Delay", PK_NUM, 15, PO(mg[1])},         /* 41, 42 */
    {"MG", "DCO intensity", PK_NUM, 15, PO(mg[2])}, {"MG", "VCF intensity", PK_NUM, 15, PO(mg[3])},   /* 43, 44 */
    {"CHORUS", "Chorus", PK_ONOFF, 1, PO(ch)},                                                  /* 45 */
    {"VOICES", "Voices", PK_VOICES, 1, PO(mode)},                                               /* 46 */
};
const uint32_t EN_NPAR = sizeof EN_PAR / sizeof EN_PAR[0];

void en_par_text(uint32_t k, uint32_t v, char *b)
{
    static const char *const W[][3] = {{"", "", ""}, {"Off", "On", ""}, {"Square", "Saw", ""}, {"Low", "Mid", "High"},
                                       {"Off", "Half", "Full"}, {"Normal", "Invert", ""}, {"Single", "Multi", ""},
                                       {"Whole", "Double", ""}};
    uint32_t kind = k < EN_NPAR ? EN_PAR[k].kind : PK_NUM;
    if (kind == PK_NUM) {
        uint32_t n = 0;
        char t[12];
        do
            t[n++] = (char)('0' + v % 10u);
        while ((v /= 10u) && n < sizeof t);
        while (n)
            *b++ = t[--n];
        *b = 0;
    } else {
        strcpy(b, W[kind][v < 3u ? v : 0u]);
    }
}
