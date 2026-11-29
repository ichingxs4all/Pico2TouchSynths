/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Michel Gutlich */
/* The FM1-800 instrument on the Pico: its Poly-800 (firmware/src/p800.c), tape echo (echo800.c) and sequencer
 * (seq800.c), unchanged, with the FM-1 build's output stage (fx.c: DC block, limiter, knee). engine.c builds them.
 *
 * Two cores: core 1 renders (en_render) and owns everything inside; core 0 (the panel, MIDI, the console) only
 * posts commands (en_post: a single-producer queue, drained between the Poly-800's 32-sample blocks) and reads
 * en_stat, a summary core 1 writes each block. A program is sent as bytes (EN_PBYTE, then EN_APPLY): core 0 keeps
 * the program it edits, core 1 the copy it plays. */
#pragma once
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define EN_FS 44100u
#define EN_BLOCK 128u                    /* frames a call of en_render */
#define EN_NPROG 64u                     /* the factory programs (bank A) */

/* p800.c's settings that no program holds (its P800_* enum; engine.c checks they agree) */
enum { EN_TUNE, EN_VOL, EN_AGE, EN_PH_STAGES, EN_PH_RATE, EN_PH_DEPTH, EN_PH_FB, EN_PH_MIX, EN_HP_ON, EN_HP_CUT,
       EN_PH_DEEP, EN_HP_MG, EN_BEND, EN_BENDR, EN_MODW, EN_MODD, EN_NSET };

enum {
    EN_ON, EN_OFF,                       /* a: the note */
    EN_PBYTE,                            /* the playing program's byte a is b */
    EN_APPLY,                            /* .. done: the cutoff and key tracking worked out again */
    EN_SET,                              /* p800_set(a, b) */
    EN_ECHO,                             /* the echo's a (0 on, 1 DELAY 0..99, 2 REPEAT, 3 BALANCE, 4 AGE 0..10) is b */
    EN_ALLOFF,                           /* every note lets go */
    EN_REC,                              /* b 1: a new sequence (the old one cleared), 0: the entry ends */
    EN_TIE, EN_REST,                     /* while entering: a step */
    EN_PLAY,                             /* PLAY/STOP, as the FM1-800's (INT: start / stop; EXT: ready / not) */
    EN_TEMPO,                            /* b: BPM, 40..240 */
    EN_EXT,                              /* b 1: follow MIDI clock */
    EN_CLK, EN_START, EN_CONT, EN_STOP,  /* MIDI real time */
};

typedef struct {
    uint8_t nheld, held[16];             /* the notes held (keys, MIDI, the sequencer) */
    uint8_t busy;                        /* something sounds */
    uint8_t rec, playing, armed, ext;
    uint16_t steps, notes, at;           /* the sequence: its steps, notes, the step it is on */
    uint8_t last_kind, nlast, last[8];   /* the step entered last: 1 notes, 2 TIE, 3 REST */
} en_stat_t;
extern volatile en_stat_t en_stat;

/* the CPU: core 1's load now and the most a block has taken, percent of its time */
extern volatile uint32_t en_now_pct, en_peak_pct;

void en_init(const uint8_t *seq, uint32_t seq_len);    /* core 0, before core 1 renders; the sequence saved, or 0 */
int en_post(uint8_t cmd, uint8_t a, int16_t b);        /* core 0: 0 when the queue is full */
void en_render(int32_t *lr, uint32_t gain_q12);        /* core 1: EN_BLOCK frames, interleaved, Q15 (32767 full) */
uint32_t en_seq(const uint8_t **buf);                  /* the sequence, for saving: read only while not entering */

/* the programs: p800_prog_t as bytes (the name at EN_NAME_OFF, 24 bytes, its number at 0) */
#define EN_PROG_BYTES 72u              /* sizeof(p800_prog_t) (engine.c checks it) */
extern const uint32_t EN_NAME_OFF, EN_MODE_OFF;
void en_factory(uint32_t slot, uint8_t *prog);         /* bank A (0..63): the factory program; B (64..127): INIT */

/* the program's parameters, in the order the Poly-800's SELECT steps through them (ui800.c U8_PAR) */
enum { PK_NUM, PK_ONOFF, PK_WAVE, PK_OCT, PK_KT, PK_POL, PK_TRIG, PK_VOICES };
typedef struct { const char *sec, *name; uint8_t kind, max; uint16_t off; } en_par_t;
extern const en_par_t EN_PAR[];
extern const uint32_t EN_NPAR;
void en_par_text(uint32_t k, uint32_t v, char *b);    /* the value's words */

uint32_t en_echo_ms(uint32_t delay);                  /* the echo's DELAY (0..99), in ms */

#ifdef __cplusplus
}
#endif
