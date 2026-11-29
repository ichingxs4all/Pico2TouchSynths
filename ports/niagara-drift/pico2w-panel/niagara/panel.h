/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Michel Gutlich */
/* The panel: the screen, the two knobs, the button and the touch pads, over nd_app.h. main.cpp includes it once;
 * everything here runs in core 0's loop.
 *
 *   left knob                 the volume (MASTER: its last fifth drives the sound)
 *   right knob                the value of the parameter on the screen
 *   button held + left knob   the page          button held + right knob   the parameter on the page
 *   button tapped             the drones fade in / out (PLAY)
 *   ... while a pad is held   what the pad is doing is kept (the FM-1's SEL)
 *   button held 2 s, alone    save
 *   button held + pads 1, 2   for 2.5 s: the USB bootloader, for a new .uf2 (let go to cancel)
 *   pads 1-8                  the bank's scenes         pads 9-12, 13-16   the gestures
 *   button held + a pad       held_pad(), below: the FM-1's other buttons
 *
 * The knobs are potentiometers, so after the screen moves to another parameter (or a scene, the motion loop or MIDI
 * changes it), the right knob picks the value up when it passes it: until then the screen says which way to turn.
 * The left knob picks the volume up the same way after it has chosen a page. */
#pragma once
#include "screen.h"
#include "oled.h"
#include "touch.h"

/* ------------------------------------------------------------------ the pages */
enum { I_PAR, I_PITCH, I_FINE, I_GTIME, I_BANK, I_PRESS, I_SENS, I_CPU };
typedef struct {
    uint8_t kind, par;                           /* par: the parameter, or the drone (0, 1) */
    const char *label;
} item_t;
typedef struct {
    const char *name;
    uint8_t n;
    item_t it[8];
} page_t;
#define PI_(p, t) {I_PAR, DR_GP(0, p), "I " t}
#define PII(p, t) {I_PAR, DR_GP(1, p), "II " t}
#define PG(p, t) {I_PAR, p, t}
/* the FM-1's pages in its order, what its black keys switch beside the knobs they belong to */
static const page_t PAGES[] = {
    {"DRONES", 4, {PI_(GP_LEVEL, "Level"), PI_(GP_CUTOFF, "Cutoff"), PII(GP_LEVEL, "Level"), PII(GP_CUTOFF, "Cutoff")}},
    {"PITCH", 6, {{I_PITCH, 0, "I Pitch"}, {I_FINE, 0, "I Fine tune"}, {I_PITCH, 1, "II Pitch"},
                  {I_FINE, 1, "II Fine tune"}, PG(P_TUNING, "Tuning"), PG(P_PLOCK, "Pitch lock")}},
    {"FILTER", 4, {PI_(GP_RESO, "Resonance"), PI_(GP_MODE, "Filter"), PII(GP_RESO, "Resonance"), PII(GP_MODE, "Filter")}},
    {"LIFE", 4, {PG(P_FEEDBACK, "Feedback"), PG(P_DRIFT, "Drift"), PG(P_CHAR, "Character"), PG(P_AGE, "Age")}},
    {"TONE", 4, {PI_(GP_NOISE, "Noise"), PI_(GP_NCOLOR, "Colour"), PII(GP_NOISE, "Noise"), PII(GP_NCOLOR, "Colour")}},
    {"OSC", 4, {PI_(GP_WAVE, "X-Wave"), PI_(GP_WIDTH, "Width"), PII(GP_WAVE, "X-Wave"), PII(GP_WIDTH, "Width")}},
    {"SUB+DRIVE", 8, {PI_(GP_MIX, "Osc/Sub"), PI_(GP_SUBOCT, "Sub"), PG(P_SUBW_0, "I Sub wave"), PI_(GP_DRIVE, "Drive"),
                      PII(GP_MIX, "Osc/Sub"), PII(GP_SUBOCT, "Sub"), PG(P_SUBW_1, "II Sub wave"), PII(GP_DRIVE, "Drive")}},
    {"PARTNER", 6, {PI_(GP_PARTNER, "Partner"), PI_(GP_INTERVAL, "Interval"), PI_(GP_DETUNE, "Detune"),
                    PII(GP_PARTNER, "Partner"), PII(GP_INTERVAL, "Interval"), PII(GP_DETUNE, "Detune")}},
    {"LFO", 5, {PG(P_LFO_RATE, "Rate"), PG(P_MOVE, "Movement"), PG(P_LFO_W1, "Wave I"), PG(P_LFO_W2, "Wave II"),
                PG(P_LFO_LOCK, "Lock to Swell")}},
    {"SENDS I", 6, {PI_(GP_OLFO, "Osc LFO"), PI_(GP_OLFO_DEST, "Osc to"), PI_(GP_OLFO_DEPTH, "Osc depth"),
                    PI_(GP_FLFO, "Filt LFO"), PI_(GP_FLFO_DEST, "Filt to"), PI_(GP_FLFO_DEPTH, "Filt depth")}},
    {"SENDS II", 6, {PII(GP_OLFO, "Osc LFO"), PII(GP_OLFO_DEST, "Osc to"), PII(GP_OLFO_DEPTH, "Osc depth"),
                     PII(GP_FLFO, "Filt LFO"), PII(GP_FLFO_DEST, "Filt to"), PII(GP_FLFO_DEPTH, "Filt depth")}},
    {"MODS", 8, {PG(P_LFO_RMOD, "Speed mod"), PG(P_LFO_RMOD_SRC, "Source"), PG(P_DLY_LFO, "Delay LFO"),
                 PG(P_DLY_LFO_DEPTH, "Delay mod"), PG(P_XMOD, "Cross-mod"), PG(P_XMOD_AMT, "X-mod amt"),
                 PG(P_PLINK, "Pitch link"), PG(P_SYNC, "Hard sync")}},
    {"MOVES", 5, {PG(P_SHIFT_MOVE, "Shift's move"), PG(P_GLIDE, "Glide"), PG(P_WANDER, "Wander"), PG(P_WSCALE, "Scale"),
                  {I_GTIME, 0, "Gesture time"}}},
    {"SWELL", 5, {PG(P_PULSE, "Swell"), PG(P_PULSE_RATE, "Rate"), PG(P_PULSE_DEPTH, "Depth"), PG(P_PULSE_SHAPE, "Shape"),
                  PG(P_PULSE_SWING, "Swing")}},
    {"DELAY", 5, {PG(P_DLY_REPEATS, "Repeats"), PG(P_DLY_MIX, "Mix"), PG(P_DLY_TIME, "Time"), PG(P_DLY_DRIVE, "Drive"),
                  PG(P_DLY_TYPE, "Type")}},
    {"REVERB", 5, {PG(P_REV_LEN, "Length"), PG(P_REV_MIX, "Mix"), PG(P_REV_DAMP, "Damp"), PG(P_REV_TYPE, "Type"),
                   PG(P_DLY_ROUTE, "Into reverb")}},
    {"SETUP", 6, {PG(P_FADE, "Fade"), PG(P_MORPH, "Morph"), PG(P_SCENE_T, "Scene time"), PG(P_CLK_SYNC, "MIDI sync"),
                  PG(P_TUNE, "Tune A"), PG(P_WIDTH, "Stereo")}},
    {"SYSTEM", 5, {{I_BANK, 0, "Bank"}, {I_PRESS, 0, "Pad pressure"}, PG(P_PRESS_SENS, "Pressure sens"),
                   {I_SENS, 0, "Touch sens"}, {I_CPU, 0, "CPU load"}}},
};
#define NPAGES ((int)(sizeof PAGES / sizeof PAGES[0]))
static_assert(DR_NPARAMS <= 256, "an item's parameter is a byte");

static const uint8_t PAD_PIN[] = ND_PADS;
#define NPADS ((int)(sizeof PAD_PIN / sizeof PAD_PIN[0]))
static_assert(NPADS == 16, "a pad for each white key");

/* ------------------------------------------------------------------ the state */
typedef struct {
    uint8_t pin;
    int32_t acc;                                 /* the reading, smoothed, x 16 (0..4095 x 16) */
    int pos;                                     /* where it is: 0..1023, with a little hysteresis */
    int last;                                    /* pos when it last moved (for picking a value up) */
    int press;                                   /* pos when the button went down */
    bool caught;                                 /* it holds its value: it turns it */
    bool sel;                                    /* this hold, it is choosing (a page, a parameter) */
    int32_t had;                                 /* the value it last set (to see a change from elsewhere) */
} knob_t;

static struct {
    knob_t kl, kr;
    uint8_t page, item;
    bool held, turned, saved;                    /* the button; this hold, a knob or a pad was used; it saved */
    bool keep;                                   /* pressed while a pad was held: it keeps what the pad does */
    uint32_t down_t, btn_t;
    uint8_t btn_n;                               /* the debounce count */
    uint32_t pads;                               /* touched now */
    uint32_t mine;                               /* ... touched with the button held: not scenes or gestures */
    int bank_was;                                /* the bank before pad 1 stepped it (the firmware gesture takes it back) */
    uint32_t store_until;                        /* STORE is waiting for a scene pad until then (0: not) */
    uint32_t vol_until;                          /* the volume is on the screen until then */
    uint32_t knobs_t, touch_t, frame_t;
    int vol;                                     /* 0..1023 */
} pn;

/* the panel's own settings, in the slot the FM-1 keeps its panel map in */
static struct {
    uint32_t magic;
    uint8_t pressure, sens, rsv[2];
} ps = {0x31504E44u, 0, 5, {0, 0}};              /* "DNP1" */
static uint32_t ps_due;                          /* changed: saved with the sound stopped, or by a save */

static void panel_settings(void)
{
    decltype(ps) s;
    if (plat_store_load(OBJ_PANEL, &s, sizeof s) == (int)sizeof s && s.magic == ps.magic && s.pressure <= 1 &&
        s.sens >= 1 && s.sens <= 9)
        ps = s;
    nd_pressure = ps.pressure;
    touch_sensitivity(ps.sens);
}

static bool panel_cmd(const char *cmd, const char *arg)
{
    if (!strcasecmp(cmd, "touch"))
        touch_report(Serial);
    else if (!strcasecmp(cmd, "touchlog"))
        touch_log(Serial, arg ? atoi(arg) : 40);
    else if (!strcasecmp(cmd, "touchdiag"))
        touch_diag(Serial);
    else if (!strcasecmp(cmd, "knobs"))
        Serial.printf("knobs: left %d, right %d (0-1023); button %s; screen %s\n", pn.kl.pos, pn.kr.pos,
                      pn.held ? "down" : "up", oled_present() ? "found" : "not found");
    else
        return false;
    return true;
}

/* ------------------------------------------------------------------ the items' values */
static const item_t *cur_item(void) { return &PAGES[pn.page].it[pn.item]; }
static int par_of(const item_t *it) { return nd_clocked(it->par); }   /* (a clock's divisions in a rate's place) */

static void item_range(const item_t *it, int *lo, int *hi)
{
    *lo = 0;
    *hi = 1;
    switch (it->kind) {
    case I_PAR:
    case I_PITCH: {
        const dr_param_t *p = dr_param_info(it->kind == I_PAR ? par_of(it) : nd_pitch_par(it->par));
        *lo = p->lo;
        *hi = p->hi;
        break;
    }
    case I_FINE: *lo = -50; *hi = 50; break;
    case I_GTIME: *hi = 100; break;
    case I_BANK: *hi = 7; break;
    case I_SENS: *lo = 1; *hi = 9; break;
    case I_CPU: *hi = 100; break;
    default: break;
    }
}

static int item_get(const item_t *it)
{
    switch (it->kind) {
    case I_PAR: return nd_par(par_of(it));
    case I_PITCH: return nd_par(nd_pitch_par(it->par));
    case I_FINE: return nd_fine(it->par);
    case I_GTIME: return nd_gtime();
    case I_BANK: return nd_bank_at();
    case I_PRESS: return ps.pressure;
    case I_SENS: return ps.sens;
    default: return (int)(nd_now_pct > 100u ? 100u : nd_now_pct);
    }
}

static void item_set(const item_t *it, int v)
{
    switch (it->kind) {
    case I_PAR: nd_par_set(par_of(it), v); break;
    case I_PITCH: nd_pitch_set(it->par, v); break;
    case I_FINE: nd_fine_set(it->par, v); break;
    case I_GTIME: nd_gtime_set(v); break;
    case I_BANK: nd_bank_to(v); break;
    case I_PRESS:
        ps.pressure = nd_pressure = (uint8_t)v;
        ps_due = millis() | 1u;
        break;
    case I_SENS:
        ps.sens = (uint8_t)v;
        touch_sensitivity(v);
        ps_due = millis() | 1u;
        break;
    default: break;
    }
}

static void item_text(const item_t *it, int v, char *t, size_t n)
{
    static const char *const SUB[7] = {"", "-1 oct", "-2 oct", "1/3", "1/5", "-3 oct", "-4 oct"};
    char b[24];
    switch (it->kind) {
    case I_PAR: {
        int p = par_of(it);
        if (p < P_XMOD && p % GP_N == GP_SUBOCT)
            snprintf(t, n, "%s", SUB[v < 7 ? v : 0]);
        else {
            dr_param_text(p, v, b);
            snprintf(t, n, "%s", b);
        }
        break;
    }
    case I_PITCH:
        dr_param_text(nd_pitch_par(it->par), v, b);
        snprintf(t, n, "%s", b);
        break;
    case I_FINE: snprintf(t, n, "%+d c", v); break;
    case I_GTIME:
        nd_gtime_text(v, b);
        snprintf(t, n, "%s", b);
        break;
    case I_BANK: snprintf(t, n, "%s", nd_bank_name(v)); break;
    case I_PRESS: snprintf(t, n, "%s", v ? "On" : "Off"); break;
    case I_SENS: snprintf(t, n, "%d", v); break;
    default: snprintf(t, n, "%u/%u%%", (unsigned)nd_now_pct, (unsigned)nd_peak_pct); break;   /* now / the most */
    }
}

/* ------------------------------------------------------------------ the knobs */
static int knob_map(int pos, int n)              /* pos to one of n values; a little room at each end */
{
    int v = (pos - 8) * n / 1008;
    return v < 0 ? 0 : v >= n ? n - 1 : v;
}

static int knob_sample(uint8_t pin)              /* ND_KNOB_OVERSAMPLE conversions averaged, 0..4095 */
{
    int sum = 0;
    for (int i = 0; i < ND_KNOB_OVERSAMPLE; i++)
        sum += analogRead(pin);
    sum /= ND_KNOB_OVERSAMPLE;
#if ND_KNOB_INVERT
    sum = 4095 - sum;
#endif
    return sum;
}

/* smoothed as on the AMB-1, SAMSARA and FM1-800 panels: an average, a low-pass that is slow at rest and quick while
 * the knob turns, and a dead band */
static bool knob_read(knob_t *k)                 /* true: it moved */
{
    int32_t x = knob_sample(k->pin) * 16, d = x - k->acc;
    int v;
    k->acc += (d > 16 * 48 || d < -16 * 48) ? d / 2 : d / ND_KNOB_SMOOTH;
    v = (int)(k->acc / 64);                      /* 0..1023 */
    if (v > k->pos + ND_KNOB_HYST) {
        k->pos = v - ND_KNOB_HYST;
        return true;
    }
    if (v < k->pos - ND_KNOB_HYST) {
        k->pos = v + ND_KNOB_HYST;
        return true;
    }
    return false;
}

/* picks the value up when the knob passes it: from where it last was to where it is, across cur */
static bool passes(int from, int to, int cur) { return (from <= cur && to >= cur) || (from >= cur && to <= cur); }

/* 0..1023 to MASTER, the FM-1's taper (main_fm1.c): a volume, square law, over the first 4/5 of the turn, then the
 * drive in a straight line */
static uint32_t master_of(int k)
{
    uint32_t u = (uint32_t)(k < 0 ? 0 : k > 1023 ? 1023 : k);
    return u < 819u ? 3277u * u * u / (819u * 819u) : 3277u + (u - 819u) * 819u / 204u;
}

static void left_moved(void)
{
    knob_t *k = &pn.kl;
    if (pn.held && !pn.keep) {
        if (!k->sel && abs(k->pos - k->press) > 24)
            k->sel = true;                       /* a real turn, not a nudge */
        if (k->sel) {
            int p = knob_map(k->pos, NPAGES);
            pn.turned = true;
            k->caught = false;                   /* the volume: picked up again after */
            if (p != pn.page) {
                pn.page = (uint8_t)p;
                pn.item = 0;
                pn.kr.caught = false;
            }
        }
    } else {
        int to = knob_map(k->pos, 1024);
        if (!k->caught && passes(knob_map(k->last, 1024), to, pn.vol))
            k->caught = true;
        if (k->caught) {
            pn.vol = to;
            nd_master = master_of(to);
            k->had = (int32_t)nd_master;
        }
        pn.vol_until = millis() + 1500u;
    }
    k->last = k->pos;
}

static void right_moved(void)
{
    knob_t *k = &pn.kr;
    const item_t *it;
    if (pn.held && !pn.keep) {
        if (!k->sel && abs(k->pos - k->press) > 24)
            k->sel = true;
        if (k->sel) {
            int i = knob_map(k->pos, PAGES[pn.page].n);
            pn.turned = true;
            if (i != pn.item) {
                pn.item = (uint8_t)i;
                k->caught = false;
            }
        }
    } else if ((it = cur_item())->kind != I_CPU) {
        int lo, hi, n, to, cur;
        item_range(it, &lo, &hi);
        n = hi - lo + 1;
        to = knob_map(k->pos, n);
        cur = item_get(it) - lo;
        if (!k->caught && passes(knob_map(k->last, n), to, cur))
            k->caught = true;
        if (k->caught) {
            if (to != cur)
                item_set(it, lo + to);
            k->had = item_get(it);               /* (a pitch lands on its Tuning's note) */
        }
        pn.vol_until = 0;
    }
    k->last = k->pos;
}

/* ------------------------------------------------------------------ the button, the pads */
/* Debounced by counting: once a millisecond the count goes up while the contact reads closed and down while it
 * reads open, and the button only changes when the count reaches ND_DEBOUNCE_MS (down) or 0 (up). */
static void button(uint32_t now)
{
    bool was = pn.held;
    while (now - pn.btn_t >= 1u) {               /* one sample a millisecond, caught up after a slow pass */
        pn.btn_t++;
        if (digitalRead(ND_BUTTON) == LOW) {
            if (pn.btn_n < ND_DEBOUNCE_MS)
                pn.btn_n++;
        } else if (pn.btn_n) {
            pn.btn_n--;
        }
        if (pn.btn_n >= ND_DEBOUNCE_MS)
            pn.held = true;
        else if (!pn.btn_n)
            pn.held = false;
        if (now - pn.btn_t > 50u)                /* a long stall: no need to replay all of it */
            pn.btn_t = now - 1u;
    }
    if (pn.held == was)
        return;
    nd_hold_note();
    if (pn.held) {
        pn.down_t = now;
        pn.turned = pn.saved = pn.keep = false;
        pn.kl.press = pn.kl.pos;
        pn.kr.press = pn.kr.pos;
        pn.kl.sel = pn.kr.sel = false;
        pn.vol_until = 0;
        pn.bank_was = -1;
        if (nd_pads && nd_can_keep()) {          /* a pad is bending the sound: keep it there */
            pn.keep = pn.turned = true;
            nd_keep();
        } else if (pn.store_until) {             /* a press lets go of STORE */
            pn.store_until = 0;
            pn.turned = true;
            nd_say("STORE", "CANCELLED");
        }
    } else if (!pn.turned && !pn.saved && now - pn.down_t < 600u) {
        nd_play(-1);                             /* a tap */
    }
}

/* the button held: the FM-1's other buttons and its global black keys */
static void held_pad(int i, uint32_t now)
{
    switch (i) {
    case 0:
        pn.bank_was = nd_bank_at();
        nd_bank(-1);
        break;
    case 1:                                      /* only the firmware update's, with pad 1 */
        if ((pn.pads & 1u) && pn.bank_was >= 0)
            nd_bank_to(pn.bank_was);             /* pad 1's step, taken back */
        break;
    case 2: nd_drone_out(0); break;              /* HOME + PLAY */
    case 3: nd_drone_out(1); break;              /* SEL + PLAY */
    case 4: nd_swell(); break;                   /* ARP */
    case 5: nd_loop(); break;                    /* REC */
    case 6: nd_undo(); break;                    /* SEL + SAVE */
    case 7:                                      /* SAVE held: the next scene pad stores */
        if (nd_bank_at() >= 6)
            nd_say("PRESETS ARE FIXED", nullptr);
        else
            pn.store_until = (now + 6000u) | 1u;
        break;
    case 8: nd_wave(0); break;                   /* OCT- */
    case 9: nd_wave(1); break;                   /* OCT+ */
    case 10: nd_lfo_reset(); break;              /* D#4 */
    case 11: nd_switch(P_PLOCK); break;          /* C#4 */
    case 12: nd_switch(P_PLINK); break;          /* C#5 */
    case 13: nd_switch(P_SYNC); break;           /* D#5 */
    case 14: nd_switch(P_XMOD); break;           /* F#5 */
    case 15: nd_bank(1); break;
    default: break;
    }
}

static void pads(uint32_t now)
{
    uint32_t t = touch_poll(), hit = t & ~pn.pads;
    pn.pads = t;
    pn.mine &= t;
    for (int i = 0; i < NPADS; i++)
        if (hit >> i & 1u) {
            if (pn.held && !pn.keep) {
                pn.turned = true;
                pn.mine |= 1u << i;
                held_pad(i, now);
            } else if (pn.store_until && i < 8) {
                pn.store_until = 0;
                pn.mine |= 1u << i;
                nd_store(i);
            }
        }
    nd_pads = t & ~pn.mine;                      /* the rest are the FM-1's white keys */
    for (int i = 0; i < 12; i++)
        nd_press[i] = nd_pads >> i & 1u ? touch_pressure(1u << i) : 0;
}

/* ------------------------------------------------------------------ the screen
 *   y 0    the scene (or a gesture being played, or a message, inverted)        PLAY / STOP / REC / LOOP
 *   y 10   the drones' waves as they sound: drone I on the left, drone II on the right
 *   y 31   the page                                    how far along the pages (inverted while the button is held)
 *   y 41   the parameter                               1/4, or which way to turn to pick it up
 *   y 49   its value, large
 *   y 63   its value, as a bar (and where the knob is, while it has yet to pick it up) */
static void text_right(int y, const char *s, int on) { scr_text(SCR_W - scr_text_w(s, 1), y, s, 1, on); }

static void draw_scope(int g, int x0)            /* 62 wide, y 10 .. 28 */
{
    int was = 0;
    for (int x = 0; x < 62; x++) {
        float v = dr_scope[g][x * DR_SCOPE_N / 62];
        int y = 19 - (int)(v * 9.0f + (v < 0.0f ? -0.5f : 0.5f));
        y = y < 10 ? 10 : y > 28 ? 28 : y;
        if (x && y != was) {
            int a = y < was ? y : was, b = y < was ? was : y;
            scr_fill(x0 + x, a, 1, b - a + 1, 1);
        } else
            scr_px(x0 + x, y, 1);
        was = y;
    }
}

static void draw(uint32_t now)
{
    char t[40];
    const item_t *it = cur_item();
    bool vol = (int32_t)(pn.vol_until - now) > 0 && !pn.held;
    scr_clear();

    if (pn.store_until && (int32_t)(pn.store_until - now) <= 0) {
        pn.store_until = 0;
        nd_say("STORE", "CANCELLED");
    }
    if (pn.store_until) {
        scr_fill(0, 0, SCR_W, 9, 1);
        scr_text(1, 1, "STORE: TOUCH PAD 1-8", 1, 0);
    } else if (nd_msg(t, 22)) {
        scr_fill(0, 0, SCR_W, 9, 1);
        scr_text(1, 1, t, 1, 0);
    } else {
        const char *st = nd_loop_state() == 1 ? "REC" : nd_loop_state() == 2 ? "LOOP" : nd_playing() ? "PLAY" : "STOP";
        if (!nd_gest(t, 16))
            nd_where(t, 16);
        scr_text(0, 1, t, 1, 1);
        if (nd_dirty())
            scr_px(SCR_W - scr_text_w(st, 1) - 4, 7, 1);   /* something isn't saved yet */
        text_right(1, st, 1);
    }

    if (pn.held && !pn.keep && !pn.turned && now - pn.down_t > 250u) {   /* what the pads do now, in short */
        scr_text(0, 10, "1<bank 3,4 I,II 5Swl", 1, 1);
        scr_text(0, 20, "6Loop 7Undo 8Sto 16>", 1, 1);
    } else {
        draw_scope(0, 0);
        draw_scope(1, 66);
        for (int y = 10; y < 29; y += 3)
            scr_px(64, y, 1);
    }

    {
        int on = pn.held ? 0 : 1;
        if (pn.held)
            scr_fill(0, 30, SCR_W, 9, 1);
        scr_text(1, 31, vol ? "VOLUME" : PAGES[pn.page].name, 1, on);
        for (int i = 0; i < NPAGES; i++) {
            int x = SCR_W - 2 - (NPAGES - i) * 3;
            if (i == pn.page)
                scr_fill(x, 32, 2, 4, on);
            else
                scr_px(x, 34, on);
        }
    }

    if (vol) {
        snprintf(t, sizeof t, "%d%%%s", pn.vol * 100 / 1023, pn.vol > 819 ? " drive" : "");
        scr_text(0, 49, t, 2, 1);
        scr_hline(0, 63, pn.vol * SCR_W / 1023, 1);
        if (!pn.kl.caught) {
            text_right(41, knob_map(pn.kl.pos, 1024) < pn.vol ? "turn >" : "< turn", 1);
            scr_fill(knob_map(pn.kl.pos, 1024) * (SCR_W - 1) / 1023, 60, 1, 4, 1);
        }
        return;
    }

    if (pn.held && !pn.turned && now - pn.down_t > 500u && now - pn.down_t < ND_HOLD_SAVE_MS) {
        scr_text(0, 41, "keep holding: save", 1, 1);
    } else {
        scr_text(0, 41, it->kind == I_PITCH && it->par && nd_pitch_par(1) == P_PLINK_OFF ? "II Link" : it->label, 1, 1);
        if (it->kind != I_CPU && !pn.kr.caught && !pn.held) {
            int lo, hi;
            item_range(it, &lo, &hi);
            text_right(41, knob_map(pn.kr.pos, hi - lo + 1) < item_get(it) - lo ? "turn >" : "< turn", 1);
        } else {
            snprintf(t, sizeof t, "%d/%d", pn.item + 1, PAGES[pn.page].n);
            text_right(41, t, 1);
        }
    }
    {
        int lo, hi, v = item_get(it), n;
        item_range(it, &lo, &hi);
        n = hi - lo;
        item_text(it, v, t, sizeof t);
        if (scr_text_w(t, 2) <= SCR_W)
            scr_text(0, 49, t, 2, 1);
        else
            scr_text(0, 52, t, 1, 1);
        scr_hline(0, 63, n ? (v - lo) * SCR_W / n : 0, 1);
        if (lo < 0 && hi == -lo)                 /* a depth, a tuning: the middle is none */
            scr_fill(SCR_W / 2, 61, 1, 2, 1);
        if (it->kind != I_CPU && !pn.kr.caught && n)
            scr_fill(knob_map(pn.kr.pos, n + 1) * (SCR_W - 1) / n, 60, 1, 4, 1);
    }
}

/* ------------------------------------------------------------------ the firmware update
 * The button held with pads 1 and 2 touched, for 2.5 s, restarts the board into the RP2350's USB bootloader, so a
 * new .uf2 can go onto the RP2350 drive without reaching for BOOTSEL: the same gesture as AMB-1's, SAMSARA's and
 * FM1-800's, and the PicoVintageSynthCollection's instruments on this panel. After half a second the screen counts
 * down; letting go of any of the three cancels.
 *
 * Before the jump the volume goes to 0 and the loop keeps running for 150 ms, so the audio already queued plays out
 * silent rather than the DAC being left on a note. reset_usb_boot(0, 0) (rp2040.rebootToBootloader) names no
 * activity LED: on RP2350 A2 the SDK would otherwise reboot into RISC-V. Nothing is saved on the way out. */
#define BOOT_ARM_MS 500u                         /* the screen counts down */
#define BOOT_HOLD_MS 2500u                       /* committed */
#define BOOT_DRAIN_MS 150u                       /* the silence has reached the DAC */
static uint32_t boot_since, boot_go;             /* 0: not */

static bool boot_gesture(uint32_t now)           /* true: it has the screen */
{
    if (boot_go) {
        if (now - boot_go >= BOOT_DRAIN_MS)
            rp2040.rebootToBootloader();         /* does not return */
        return true;
    }
    if (!pn.held || (pn.pads & 3u) != 3u) {
        boot_since = 0;
        return false;
    }
    if (!boot_since) {
        boot_since = now | 1u;
        return false;
    }
    if (now - boot_since < BOOT_ARM_MS)
        return false;
    if (now - boot_since >= BOOT_HOLD_MS) {
        nd_master = 0;
        boot_go = now | 1u;
    }
    return true;
}

static void boot_draw(uint32_t now)
{
    char t[16];
    scr_clear();
    scr_text((SCR_W - scr_text_w("FIRMWARE UPDATE", 1)) / 2, 1, "FIRMWARE UPDATE", 1, 1);
    if (boot_go) {
        scr_text((SCR_W - scr_text_w("USB drive RP2350", 1)) / 2, 30, "USB drive RP2350", 1, 1);
        return;
    }
    snprintf(t, sizeof t, "%u", (unsigned)((BOOT_HOLD_MS - (now - boot_since) + 999u) / 1000u));
    scr_text((SCR_W - scr_text_w(t, 2)) / 2, 22, t, 2, 1);
    scr_text((SCR_W - scr_text_w("let go to cancel", 1)) / 2, 52, "let go to cancel", 1, 1);
}

/* ------------------------------------------------------------------ boot, loop */
static void panel_begin(void)
{
    analogReadResolution(12);
    pinMode(ND_BUTTON, INPUT_PULLUP);
    pn.kl.pin = ND_KNOB_L;
    pn.kr.pin = ND_KNOB_R;
    for (knob_t *k : {&pn.kl, &pn.kr}) {
        int raw = knob_sample(k->pin);
        k->acc = raw * 16;
        k->pos = k->last = raw / 4;
    }
    pn.btn_t = millis();
    pn.bank_was = -1;
    pn.kl.caught = true;                         /* the volume is where the knob is */
    pn.vol = knob_map(pn.kl.pos, 1024);
    nd_master = master_of(pn.vol);
    pn.kl.had = (int32_t)nd_master;
    if (oled_begin()) {
        scr_clear();
        scr_text((SCR_W - scr_text_w("NIAGARA", 2)) / 2, 8, "NIAGARA", 2, 1);
        scr_text((SCR_W - scr_text_w("DRIFT", 2)) / 2, 26, "DRIFT", 2, 1);
        scr_text((SCR_W - scr_text_w("hands off the pads", 1)) / 2, 52, "hands off the pads", 1, 1);
        oled_mark();
        while (oled_busy())
            oled_send_one();
    }
    touch_begin();                               /* hands off the pads for this moment */
}

static void panel_poll(void)
{
    uint32_t now = millis();
    button(now);
    if (now - pn.knobs_t >= 2u) {
        pn.knobs_t = now;
        if (knob_read(&pn.kl))
            left_moved();
        if (knob_read(&pn.kr))
            right_moved();
    }
    /* a value changed from elsewhere (a scene, the loop, MIDI, the console): the knobs pick it up again */
    if (!boot_go && pn.kl.caught && (int32_t)nd_master != pn.kl.had) {
        pn.kl.caught = false;
        for (pn.vol = 0; pn.vol < 1023 && master_of(pn.vol) < nd_master;)
            pn.vol++;
    }
    if (pn.kr.caught && cur_item()->kind != I_CPU && item_get(cur_item()) != pn.kr.had)
        pn.kr.caught = false;
    if (pn.held && !pn.turned && !pn.saved && now - pn.down_t >= ND_HOLD_SAVE_MS) {
        pn.saved = true;
        nd_save();
    }
    if (ps_due && now - ps_due > 4000u && !nd_playing() && dr_fade <= 0.0f && dr_tail < 1e-4f && !pn.held && !pn.pads) {
        ps_due = 0;
        if (plat_store_save(OBJ_PANEL, &ps, sizeof ps))
            nd_say("NOT SAVED", "FLASH ERROR");
    }
    if (now - pn.touch_t >= 5u) {
        pn.touch_t = now;
        pads(now);
    }
    bool boot = boot_gesture(now);
    if (oled_present()) {
        if (oled_busy()) {
            oled_send_one();
        } else if (now - pn.frame_t >= 40u) {
            pn.frame_t = now;
            if (boot)
                boot_draw(now);
            else
                draw(now);
            oled_mark();
        }
    }
}
