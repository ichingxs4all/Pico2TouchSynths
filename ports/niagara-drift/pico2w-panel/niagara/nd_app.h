/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Michel Gutlich */
/* The FM-1's app (app.c: scenes, gestures, the motion loop, the clock, saving) as the panel sees it. Everything here
 * runs in core 0's loop, except dr_render (audio.cpp, core 1). */
#pragma once
#ifdef __cplusplus
#include <stdint.h>
extern "C" {
#endif
#include "app/plat.h"
#include "drone.h"

extern volatile uint32_t nd_master;              /* MASTER, Q12 */
extern uint32_t nd_pads;                         /* bit i: white key i of the FM-1 is held (0-7 scenes, 8-15 gestures) */
extern uint8_t nd_press[16];                     /* ... how hard, 0..127 */
extern uint8_t nd_pressure;                      /* the pads' pressure is used (else time stands in) */

void nd_boot(void);
void nd_input(void);                             /* the FM-1's ui_input_only: between frames */
void nd_frame(void);                             /* its ui_frame, without the colour screen: every 16 ms */
void nd_midi_packet(const uint8_t *pk, uint32_t us);

/* what the FM-1's buttons do */
void nd_play(int on);                            /* -1: the other way */
int nd_playing(void);
void nd_drone_out(int g);                        /* a drone out / in on its own */
void nd_swell(void);
void nd_loop(void);
int nd_loop_state(void);                         /* 0 idle, 1 recording, 2 looping */
void nd_undo(void);
void nd_keep(void);                              /* SEL tapped: what a hand holds stays */
int nd_can_keep(void);                           /* ... there is something: a pad held past its tap */
void nd_wave(int w);
void nd_lfo_reset(void);
void nd_switch(int p);                           /* P_PLOCK, P_PLINK, P_SYNC, P_XMOD: its next setting */
void nd_bank(int dir);                           /* the bank left / right, as on the keys: 1-6, the Presets' two */
void nd_bank_to(int i);
int nd_bank_at(void);                            /* 0..7 in that row */
const char *nd_bank_name(int i);
void nd_store(int n);                            /* the sound into scene key n (0..7) of the bank */
void nd_save(void);
int nd_preset(int n);                            /* Preset n (0..15), as its key tapped */
void nd_note(int g, int note);
void nd_gesture(int g, int on);                  /* latch gesture g (DR_G_*) on / off */

/* values */
int nd_par(int p);
void nd_par_set(int p, int v);                   /* as the FM-1's knob or switch would */
int nd_pitch_par(int g);                         /* drone g's pitch (drone II linked: its offset) */
void nd_pitch_set(int g, int v);                 /* to the Tuning's nearest note */
int nd_fine(int g);                              /* cents off it */
void nd_fine_set(int g, int c);
int nd_clocked(int p);                           /* the parameter a clock puts in its place (or p) */
int nd_gtime(void);                              /* Gesture time, 0 slow .. 100 fast */
void nd_gtime_set(int v);
void nd_gtime_text(int v, char *t);
void nd_hold_note(void);                         /* the panel is being touched: no autosave under the hand */

/* the screen */
int nd_msg(char *t, uint32_t n);                 /* a message showing: its text */
void nd_say(const char *a, const char *b);
void nd_where(char *t, uint32_t n);              /* the scene, the Preset, or the bank; "> .." on the way */
int nd_gest(char *t, uint32_t n);                /* the gesture being played and how far in; 0: none */
int nd_dirty(void);
int nd_clock_bpm(void);                          /* 0: none */
int nd_scene_has(int n);
int nd_scene_at(void);

#ifdef __cplusplus
}
#endif
