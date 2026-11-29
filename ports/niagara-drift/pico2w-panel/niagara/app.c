/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Michel Gutlich */
/* The FM-1's app, unchanged: firmware/src/app/project.c (the sounds, the banks, the Presets) and ui.c (scenes,
 * gestures, the motion loop, MIDI and its clock, saving), over plat.h implemented here for the panel. Two things
 * are left out: the colour screen (nothing is drawn on it, so the compiler drops its code, its canvas and its fonts;
 * the panel draws its own) and the screen reader (it never hears a listener).
 * The pads are the FM-1's sixteen white keys. Its black keys, page buttons and knobs are the nd_* calls below, which
 * do what ui.c's input() does for them. OM_HOST: plain buffers (no .pool section), no start animation. */
#define OM_HOST 1
#include <stdio.h>
#include <string.h>
#include "nd_app.h"

/* ------------------------------------------------------------------ the colour screen: none */
static void lcd_sync(void) {}
static void lcd_fill(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint16_t c) { (void)x, (void)y, (void)w, (void)h, (void)c; }
static void lcd_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *px) { (void)x, (void)y, (void)w, (void)h, (void)px; }
#include "gfx.c"

/* ------------------------------------------------------------------ plat.h */
extern uint32_t nd_millis(void), nd_micros(void);   /* main.cpp */
volatile uint32_t nd_master = 2048;
uint32_t nd_pads;
uint8_t nd_press[16], nd_pressure;
static uint32_t sim_btn;
static const uint8_t WK[16] = {0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26};   /* ui.c WHITE_K */

uint32_t plat_ms(void) { return nd_millis(); }
uint32_t plat_us(void) { return nd_micros(); }
uint32_t plat_buttons(void) { return sim_btn; }
uint32_t plat_keys(void)
{
    uint32_t k = 0;
    for (int i = 0; i < 16; i++)
        if (nd_pads >> i & 1u)
            k |= 1u << WK[i];
    return k;
}
int32_t plat_enc(int role) { return (void)role, 0; }
uint32_t plat_master(void) { return nd_master; }
int plat_pressure(uint32_t k)                    /* the keys that sense it on the FM-1: 1-12 */
{
    if (nd_pressure)
        for (int i = 0; i < 12; i++)
            if (WK[i] == k)
                return nd_pads >> i & 1u ? nd_press[i] : 0;
    return -1;
}
void plat_leds(const uint8_t *b, const uint8_t *k) { (void)b, (void)k; }
int plat_headphones(void) { return 1; }          /* a line out: no speaker low cut */
extern volatile uint32_t nd_now_pct, nd_late;
uint32_t plat_cpu_pct(void) { return nd_now_pct; }
uint32_t plat_xruns(void) { return nd_late; }
int plat_store_held(void) { return 0; }
static uint32_t store_buf[PLAT_STORE_MAX / 4u];
void *plat_store_buf(void) { return store_buf; }

#define MQN 256u
static uint32_t mq[MQN], mq_us[MQN], mq_w, mq_r;  /* (both ends in core 0's loop) */
void nd_midi_packet(const uint8_t *pk, uint32_t us)
{
    if (mq_w - mq_r >= MQN)
        return;
    mq_us[mq_w % MQN] = us;
    mq[mq_w++ % MQN] = (uint32_t)pk[0] | (uint32_t)pk[1] << 8 | (uint32_t)pk[2] << 16 | (uint32_t)pk[3] << 24;
}
int plat_midi_in(uint32_t *pkt, uint32_t *us)
{
    if (mq_r == mq_w)
        return 0;
    *us = mq_us[mq_r % MQN];
    *pkt = mq[mq_r++ % MQN];
    return 1;
}
void plat_midi_out(uint32_t pkt) { (void)pkt; }

/* ------------------------------------------------------------------ the app */
#include "app/app.h"
#define ANN_NAME "Niagara Drift"
#include "announce.c"
static int ann_wire_send(const uint8_t *p, uint32_t n) { return (void)p, (void)n, 0; }
#include "app/project.c"
#include "app/ui.c"

void nd_boot(void)
{
    dr_init();
    project_load();
    project_apply();
    ui_init();
    ui.splash_done = 1;
}

void nd_input(void) { input(); }

void nd_frame(void)                              /* ui_frame() without the screen, the lights and the tips (they name the
                                                  * FM-1's buttons); a message's second part still follows it */
{
    input();
    press_run();
    gesture_run();
    ui.tip_q = 0;
    tips_run();
    scene_morph();
    autosave();
    ui.frame++;
}

/* ------------------------------------------------------------------ its buttons and black keys */
void nd_hold_note(void) { ui.act_t = plat_ms(); }

void nd_play(int on)                             /* input(): PLAY on the press */
{
    static uint8_t seeded;
    if (on < 0)
        on = !ui.playing;
    if (!seeded) {
        seeded = 1;
        dr_seed(plat_us());
    }
    nd_hold_note();
    if (on == (int)ui.playing)
        return;
    ui.playing = (uint8_t)on;
    dr_play(on);
}
int nd_playing(void) { return ui.playing; }

void nd_drone_out(int g)                         /* SEL + PLAY (II), HOME + PLAY (I) */
{
    param_set(P_II_OUT, proj.par[P_II_OUT] ^ (g ? 1 : 2));
    say(g ? "DRONE II" : "DRONE I", DR_OUT(proj.par[P_II_OUT], g) ? "OUT" : "IN");
}

void nd_swell(void)                              /* ARP on its page */
{
    param_set(P_PULSE, !proj.par[P_PULSE]);
    say("SWELL", proj.par[P_PULSE] ? "ON" : "OFF");
}

void nd_loop(void) { loop_button(); }
int nd_loop_state(void) { return ui.loop; }
void nd_undo(void) { scene_undo(); }
void nd_save(void) { save_ask(-1); }

int nd_can_keep(void)                            /* leds(): when SEL glows */
{
    const uint32_t now = plat_ms();
    int g;
    if (ui.press >= 0 && !ui.press_done && now - ui.press_t0 >= PR_WAIT_MS)
        return 1;
    if (ui.visit >= 0 && now - ui.visit_t >= HOLD_MS)
        return 1;
    for (g = 0; g < DR_NGEST; g++)
        if ((ui.g_held >> g & 1u) && !(ui.g_rel >> g & 1u) && now - ui.g_t0[g] >= GEST_TAP_MS)
            return 1;
    return 0;
}

void nd_keep(void)                               /* SEL pressed and let go, as input() sees it */
{
    if (ui.visit >= 0) {                         /* (a timed visit, which the FM-1 itself hasn't: a knob keeps it there) */
        ui.visit = -1;
        say("KEPT", 0);
    }
    sim_btn = 1u << B_SEL;
    input();
    sim_btn = 0;
    ui.btn_used |= 1u << B_SEL;
    input();
}

void nd_wave(int w)
{
    char t[16];
    wave_step(w, 1);
    dr_param_text(w ? P_LFO_W2 : P_LFO_W1, proj.par[w ? P_LFO_W2 : P_LFO_W1], t);
    say(w ? "LFO II" : "LFO I", t);
}

void nd_lfo_reset(void)
{
    const sw_t w = {S_LFORESET, 0};
    sw_toggle(w);
}

void nd_switch(int p)
{
    const sw_t w = {(uint8_t)(p == P_PLOCK ? S_PLOCK : p == P_PLINK ? S_PLINK : p == P_SYNC ? S_SYNC : S_XMOD), 1};
    sw_toggle(w);
    ui.scene_at = -1;
}

int nd_bank_at(void)
{
    int i;
    for (i = 0; i < 8; i++)
        if (KEY_BANK[i] == proj.bank)
            return i;
    return 0;
}
const char *nd_bank_name(int i) { return BANK_N[KEY_BANK[i & 7]]; }
void nd_bank_to(int i)
{
    if (i < 0 || i > 7 || ui.press >= 0 || ui.visit >= 0)   /* (not while a scene key is held) */
        return;
    if (proj.bank != KEY_BANK[i]) {
        proj.bank = KEY_BANK[i];
        ui.scene_at = -1;
        mark_dirty();
    }
}
void nd_bank(int dir)
{
    int i = nd_bank_at() + dir;
    nd_bank_to(i < 0 ? 0 : i > 7 ? 7 : i);
    say("BANK", BANK_N[proj.bank]);
}

void nd_store(int n) { scene_store(n); }

int nd_preset(int n)
{
    if (n < 0 || n >= NPRESETS)
        return -1;
    nd_bank_to(n < NPLAY ? 6 : 7);
    if (!BANK_IS_PRESETS(proj.bank))
        return -1;
    ui.press = ui.visit = -1;
    scene_recall(n % NPLAY, 1);
    return 0;
}

void nd_note(int g, int note)
{
    const uint8_t pk[4] = {9, (uint8_t)(g ? 0x91 : 0x90), (uint8_t)note, 100};
    nd_midi_packet(pk, plat_us());
}

void nd_gesture(int g, int on)                   /* a tap: latched at full, or let go */
{
    if (g < 0 || g >= DR_NGEST)
        return;
    param_set(gl_par(g), on ? 100 : 0);
    loop_note(gl_par(g), on ? 100 : 0, 0);
    hands_on(gl_par(g));
    nd_hold_note();
}

/* ------------------------------------------------------------------ values */
int nd_par(int p) { return proj.par[p]; }

int nd_clocked(int p)                            /* knob_own(), SELECT: what a MIDI clock puts in its place */
{
    if (dr_ext_spb > 0.0f)
        switch (p) {
        case P_PULSE_RATE: return P_PULSE_DIV;
        case P_DLY_TIME: return P_DLY_NOTE;
        case P_SCENE_T: return P_SCENE_BARS;
        case P_LFO_RATE: return P_LFO_DIV;
        default: break;
        }
    return p;
}

#define SLIDE_MS 40                              /* the panel's knob moves a value every few ms: it glides between */

static void knob_hand(int p)                     /* input(): a hand on a knob */
{
    if (p < 0 || !scene_room(p))
        ui.scene_at = -1;
    ui.morph = -1;
    ui.visit = -1;
    ui.press = -1;
    nd_hold_note();
}

static int is_switch(int p)                      /* the FM-1's black keys and OCT- / OCT+, and SELECT / ALGORITHM: a */
{                                                /* scene on its way goes on, and leaves what the hand moved alone */
    const int gp = p < P_XMOD ? p % GP_N : -1;
    return gp == GP_PARTNER || gp == GP_SUBOCT || gp == GP_MODE || gp == GP_OLFO || gp == GP_OLFO_DEST || gp == GP_FLFO ||
           gp == GP_FLFO_DEST || p == P_XMOD || p == P_SYNC || p == P_PLINK || p == P_PLOCK || p == P_DLY_LFO ||
           p == P_LFO_LOCK || p == P_PULSE || p == P_LFO_W1 || p == P_LFO_W2 || p == P_LFO_RATE || p == P_LFO_DIV ||
           p == P_MOVE;
}

void nd_par_set(int p, int v)
{
    const dr_param_t *in = dr_param_info(p);
    const int wide = in->hi - in->lo > 24;
    v = v < in->lo ? in->lo : v > in->hi ? in->hi : v;
    if (v == proj.par[p])
        return;
    if (is_switch(p)) {
        hands_on(p);
        if (!scene_room(p))
            ui.scene_at = -1;
        nd_hold_note();
        if (p == P_PLINK) {
            link_set(v);
            hands_on(P_PLINK_OFF);
            hands_on(DR_GP(1, GP_PITCH));
            return;
        }
    } else {
        knob_hand(p);
    }
    if (p == P_PLINK_OFF)
        dr_slide(1, SLIDE_MS);
    else if (wide)
        dr_pslide(p, SLIDE_MS);
    param_set(p, v);
    if (p == P_TUNING)
        tun_keep_t = -1;                         /* the hand chose it */
    loop_note(p, proj.par[p], wide ? SLIDE_MS : 0);
}

int nd_pitch_par(int g) { return g && proj.par[P_PLINK] ? P_PLINK_OFF : DR_GP(g, GP_PITCH); }

static void pitch_to(int g, int p, int v)
{
    const dr_param_t *in = dr_param_info(p);
    v = v < in->lo ? in->lo : v > in->hi ? in->hi : v;
    if (v == proj.par[p])
        return;
    knob_hand(p);
    dr_slide(g, SLIDE_MS);
    param_set(p, v);
    loop_note(p, proj.par[p], SLIDE_MS);
}

void nd_pitch_set(int g, int v)                  /* pitch_turn(): onto the Tuning's grid, SEL's fine tuning kept */
{
    const int p = nd_pitch_par(g);
    pitch_to(g, p, grid_near(p, v) + proj.tun_off[tun_i(p)]);
}

int nd_fine(int g) { return proj.tun_off[tun_i(nd_pitch_par(g))]; }
void nd_fine_set(int g, int c)                   /* ... SEL held: cents off it */
{
    const int p = nd_pitch_par(g), ti = tun_i(p), at = proj.par[p] - proj.tun_off[ti];
    if (c == proj.tun_off[ti])
        return;
    proj.tun_off[ti] = (int8_t)c;
    tun_keep_t = -1;
    pitch_to(g, p, at + c);
    mark_dirty();
}

int nd_gtime(void) { return 100 - proj.mtime; }
void nd_gtime_set(int v)
{
    proj.mtime = (uint8_t)(100 - v);
    mark_dirty();
    nd_hold_note();
}
void nd_gtime_text(int v, char *t)               /* mtime_turn(): shown as Weight's time in */
{
    const uint8_t was = proj.mtime;
    float s;
    (void)v;
    proj.mtime = (uint8_t)(100 - v);
    s = fm_exp2f((float)DR_GEST_TIME[DR_G_WEIGHT] * 0.0490689f) * mtime_k();
    proj.mtime = was;
    if (s < 9.95f)
        t = dec1(s, t);
    else
        itoa_u((uint32_t)(s + 0.5f), t);
    while (*t)
        t++;
    scopy(t, " s");
}

/* ------------------------------------------------------------------ the screen */
void nd_say(const char *a, const char *b) { say(a, b); }

static void cat(char *t, uint32_t n, const char *s)
{
    uint32_t k = (uint32_t)strlen(t);
    while (*s && k + 1u < n)
        t[k++] = *s++;
    t[k] = 0;
}

int nd_msg(char *t, uint32_t n)
{
    t[0] = 0;
    if ((int32_t)(ui.msg_until - plat_ms()) <= 0 || !ui.msg[0][0])
        return 0;
    cat(t, n, ui.msg[0]);
    if (strstr(ui.msg[0], "EDIT") || strchr(ui.msg[0], '['))   /* a hint naming the FM-1's buttons: */
        return t[0] = 0, 0;
    if (ui.msg[1][0] && !strchr(ui.msg[1], '[')) {
        cat(t, n, " ");
        cat(t, n, ui.msg[1]);
    } else if (!strncmp(ui.msg[1], "EMPTY", 5)) {   /* (the panel's way instead) */
        cat(t, n, " EMPTY");
    }
    for (; *t; t++)
        if (*t == '\\')                          /* gen_font.py's arrow */
            *t = '>';
    return 1;
}

static void where_name(char *t, uint32_t n, int bank, int k)
{
    char s[12];
    scene_name(s, bank, k);
    cat(t, n, s);
    if (BANK_IS_PRESETS(bank)) {
        cat(t, n, " ");
        cat(t, n, preset_name(k + (bank == BANK_PRESETS2 ? NPLAY : 0)));
    }
}

void nd_where(char *t, uint32_t n)
{
    t[0] = 0;
    if (ui.morph >= 0 && ui.morph < NSCENES) {
        cat(t, n, "> ");
        where_name(t, n, proj.bank, ui.morph);
    } else if (ui.morph == VISIT_BACK) {
        cat(t, n, "> back");
    } else if (ui.scene_at >= 0) {
        where_name(t, n, proj.bank, ui.scene_at);
    } else if (BANK_IS_PRESETS(proj.bank)) {
        cat(t, n, BANK_N[proj.bank]);
    } else {
        cat(t, n, "BANK ");
        cat(t, n, BANK_N[proj.bank]);
    }
}

int nd_gest(char *t, uint32_t n)
{
    char d[12];
    int g, best = -1;
    for (g = 0; g < DR_NGEST; g++)               /* one held first, else the one furthest in */
        if (ui.g_amt[g] > 0.0f && (best < 0 || ((ui.g_held >> g & 1u) && !(ui.g_held >> best & 1u)) ||
                                   (!((ui.g_held >> best & 1u) && !(ui.g_held >> g & 1u)) && ui.g_amt[g] > ui.g_amt[best])))
            best = g;
    t[0] = 0;
    if (best < 0)
        return 0;
    cat(t, n, GESTURE[best]);
    cat(t, n, " ");
    itoa_u((uint32_t)(ui.g_amt[best] * 100.0f + 0.5f), d);
    cat(t, n, d);
    cat(t, n, "%");
    return 1;
}

int nd_dirty(void) { return ui.dirty; }
int nd_clock_bpm(void) { return dr_ext_spb > 0.0f ? (int)(60.0f * DR_SR / dr_ext_spb + 0.5f) : 0; }
int nd_scene_has(int n) { return scene_has(proj.bank, n); }
int nd_scene_at(void) { return ui.scene_at; }
