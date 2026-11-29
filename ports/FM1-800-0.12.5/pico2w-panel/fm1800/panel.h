/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Michel Gutlich */
/* The panel: the screen, the two knobs, the button and the sixteen touch pads, over control.h's actions. main.cpp
 * includes it once, after control.h; everything here runs in core 0's loop. The knobs, the button's debounce and
 * the pick-up are AMB-1's and SAMSARA's panels'.
 *
 *   pads                      a keyboard: pad 1 is C3 (at octave 0), up in semitones to D#4; chords of up to 4
 *   left knob                 the volume (MASTER)
 *   right knob                the value of the parameter on the screen (the Poly-800's KNOB 1)
 *   button held + left knob   the page          button held + right knob   the parameter (the Poly-800's SELECT)
 *   button tapped             the sequence plays / stops (PLAY/STOP)
 *   button held 2 s, alone    SAVE: the program into the slot "Save to" names (the one playing, unless moved)
 *   button held + pads 1, 2   for 2.5 s: the USB bootloader, for a new .uf2 (let go to cancel)
 *   button held + a pad       the FM-1's buttons:
 *       1 OCT-  16 OCT+   3 octave 0           4 program -1   5 program +1   6 the other bank (GLO + PRESETS)
 *       7 phaser on / off   8 echo on / off   9 high-pass on / off
 *      10 REC (start / end an entry)   11 TIE (ARP)   12 REST (SEQ)   13 PLAY/STOP
 *      14 the factory program (GLO + SAVE: to play; SAVE keeps it)   15 every note off
 *       2 nothing: with pad 1 it is the firmware update */
#pragma once
#include "screen.h"
#include "oled.h"
#include "touch.h"

/* ------------------------------------------------------------------ the pages */
enum { I_PROG, I_DEST, I_OCT, I_PAR, I_SET, I_PHON, I_PHMIX, I_ECON, I_EC, I_HPON, I_TEMPO, I_CLOCK, I_REC, I_PLAY,
       I_MIDICH, I_AT, I_SENS, I_CPU };
typedef struct {
    uint8_t kind, a;                             /* I_PAR: EN_PAR's index; I_SET: the engine's id; I_EC: the field */
    const char *label;                           /* (I_PAR: EN_PAR's name) */
} item_t;
typedef struct {
    const char *name;
    uint8_t n;
    item_t it[9];
} page_t;
#define PAR(k) {I_PAR, k, nullptr}
/* the Poly-800's parameters in the order its SELECT steps through them (DCO 1 to the voices), a page a section;
 * then the FM1-800's pages: PHASER and ECHO (FX), HIGH-PASS, SEQUENCE, GLOBAL */
static const page_t PAGES[] = {
    {"PLAY", 3, {{I_PROG, 0, "Program"}, {I_DEST, 0, "Save to"}, {I_OCT, 0, "Octave"}}},
    {"DCO 1", 7, {PAR(0), PAR(1), PAR(2), PAR(3), PAR(4), PAR(5), PAR(6)}},
    {"DCO 2", 9, {PAR(7), PAR(8), PAR(9), PAR(10), PAR(11), PAR(12), PAR(13), PAR(14), PAR(15)}},
    {"VCF", 7, {PAR(17), PAR(18), PAR(19), PAR(20), PAR(21), PAR(22), PAR(16)}},
    {"DEG 1", 6, {PAR(23), PAR(24), PAR(25), PAR(26), PAR(27), PAR(28)}},
    {"DEG 2", 6, {PAR(29), PAR(30), PAR(31), PAR(32), PAR(33), PAR(34)}},
    {"DEG 3", 6, {PAR(35), PAR(36), PAR(37), PAR(38), PAR(39), PAR(40)}},
    {"MG", 4, {PAR(41), PAR(42), PAR(43), PAR(44)}},
    {"VOICE", 2, {PAR(45), PAR(46)}},
    {"PHASER", 6, {{I_PHON, 0, "Phaser"}, {I_SET, EN_PH_RATE, "Rate"}, {I_SET, EN_PH_DEPTH, "Depth"},
                   {I_SET, EN_PH_FB, "Feedback"}, {I_PHMIX, 0, "Mix"}, {I_SET, EN_PH_STAGES, "Stages"}}},
    {"ECHO", 5, {{I_ECON, 0, "Echo"}, {I_EC, 1, "Delay"}, {I_EC, 2, "Repeat"}, {I_EC, 3, "Balance"},
                 {I_EC, 4, "Age"}}},
    {"HI-PASS", 3, {{I_HPON, 0, "High-pass"}, {I_SET, EN_HP_CUT, "Cutoff"}, {I_SET, EN_HP_MG, "MG sweep"}}},
    {"SEQ", 4, {{I_PLAY, 0, "Play"}, {I_TEMPO, 0, "Tempo"}, {I_CLOCK, 0, "Clock"}, {I_REC, 0, "Record"}}},
    {"GLOBAL", 7, {{I_MIDICH, 0, "MIDI channel"}, {I_SET, EN_BENDR, "Bend range"}, {I_SET, EN_MODD, "Mod wheel"},
                   {I_SET, EN_TUNE, "Tune"}, {I_AT, 0, "Aftertouch"}, {I_SENS, 0, "Touch sens"}, {I_CPU, 0, "CPU load"}}},
};
#define NPAGES ((int)(sizeof PAGES / sizeof PAGES[0]))

static const uint8_t PAD_PIN[] = P8_PADS;
#define NPADS ((int)(sizeof PAD_PIN / sizeof PAD_PIN[0]))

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
    uint32_t down_t, btn_t;
    uint8_t btn_n;                               /* the debounce count */
    uint32_t pads, playing;                      /* the pads touched; those sounding a note */
    bool octdn;                                  /* pad 1, held with the button, lowered the octave */
    uint8_t pad_note[16];                        /* .. the note each one started (the octave may move meanwhile) */
    uint32_t vol_until;                          /* the volume is on the screen until then */
    char msg[24];
    uint32_t msg_until;
    bool quiet;                                  /* the panel's own changes: the screen shows them, no message */
    int8_t lag_v[2];                             /* PLAY and REC as last set: the engine takes them a block */
    uint32_t lag_t[2];                           /* later */
    uint32_t knobs_t, touch_t, frame_t;
} pn;

/* ------------------------------------------------------------------ messages, the console */
static void port_say(const char *a, const char *b)
{
    int k = 0;
    if (pn.quiet)
        return;
    for (; a && *a && k < 21; a++)
        pn.msg[k++] = *a;
    if (b && *b && k < 20)
        pn.msg[k++] = ' ';
    for (; b && *b && k < 21; b++)
        pn.msg[k++] = *b;
    pn.msg[k] = 0;
    pn.msg_until = millis() + 1500u;
}

static int port_cmd(const char *cmd, const char *arg)
{
    if (!strcasecmp(cmd, "touch")) {
        touch_report(Serial);
        return 1;
    }
    if (!strcasecmp(cmd, "touchlog")) {
        touch_log(Serial, arg ? atoi(arg) : 40);
        return 1;
    }
    if (!strcasecmp(cmd, "touchdiag")) {
        touch_diag(Serial);
        return 1;
    }
    if (!strcasecmp(cmd, "knobs")) {
        Serial.printf("knobs: left %d, right %d (0-1023); button %s; screen %s\n", pn.kl.pos, pn.kr.pos,
                      pn.held ? "down" : "up", oled_present() ? "found" : "not found");
        return 1;
    }
    return 0;
}

/* ------------------------------------------------------------------ the items' values */
static const item_t *cur_item(void) { return &PAGES[pn.page].it[pn.item]; }

static void set_range(uint32_t id, int *lo, int *hi)
{
    *lo = 0;
    switch (id) {
    case EN_TUNE: *lo = -50, *hi = 50; break;
    case EN_PH_STAGES: *hi = 5; break;            /* 2 .. 12 stages */
    case EN_HP_CUT: *hi = 99; break;
    case EN_HP_MG: *hi = 1; break;
    case EN_BENDR: *hi = 12; break;
    case EN_MODD: *hi = 2; break;
    default: *hi = 10; break;                    /* the phaser's RATE, DEPTH, FEEDBACK */
    }
}

static void item_range(const item_t *it, int *lo, int *hi)
{
    *lo = 0;
    *hi = 1;
    switch (it->kind) {
    case I_PROG:
    case I_DEST: *hi = NSLOT - 1; break;
    case I_OCT: *lo = -3, *hi = 3; break;
    case I_PAR: *hi = EN_PAR[it->a].max; break;
    case I_SET: set_range(it->a, lo, hi); break;
    case I_PHMIX: *hi = 10; break;
    case I_EC: *hi = it->a == 1 ? 99 : 10; break;
    case I_TEMPO: *lo = 40, *hi = 240; break;
    case I_MIDICH: *hi = 16; break;
    case I_SENS: *lo = 1, *hi = 9; break;
    case I_CPU: *hi = 100; break;
    default: break;
    }
}

static int item_get(const item_t *it)
{
    int k = it->kind == I_REC;
    switch (it->kind) {
    case I_PROG: return cs.slot;
    case I_DEST: return cs.dest;
    case I_OCT: return g.oct;
    case I_PAR: return ed[EN_PAR[it->a].off];
    case I_SET: return it->a == EN_TUNE ? g.tune : *glob_of(it->a);
    case I_PHON: return cs.ph_on;
    case I_PHMIX: return g.ph_mix;
    case I_ECON: return cs.ec_on;
    case I_EC: return *echo_of(it->a);
    case I_HPON: return cs.hp_on;
    case I_TEMPO: return g.tempo;
    case I_CLOCK: return g.ext;
    case I_PLAY:
    case I_REC:
        if (millis() - pn.lag_t[k] < 200u)
            return pn.lag_v[k];
        return k ? en_stat.rec : (en_stat.playing || en_stat.armed);
    case I_MIDICH: return g.midi_ch;
    case I_AT: return g.at != 0;
    case I_SENS: return g.sens;
    default: return (int)(en_now_pct > 100u ? 100u : en_now_pct);
    }
}

static void item_set(const item_t *it, int v)
{
    pn.quiet = true;
    switch (it->kind) {
    case I_PROG: load_slot((uint32_t)v); break;
    case I_DEST: cs.dest = (uint8_t)v; break;
    case I_OCT:
        set_octave(v);
        break;
    case I_PAR: edit(it->a, v); break;
    case I_SET: set_glob(it->a, v); break;
    case I_PHON: phaser(v); break;
    case I_PHMIX: set_ph_mix(v); break;
    case I_ECON: echo(v); break;
    case I_EC: set_echo(it->a, v); break;
    case I_HPON: highpass(v); break;
    case I_TEMPO: set_tempo(v); break;
    case I_CLOCK: set_ext(v); break;
    case I_PLAY:
    case I_REC: {
        int k = it->kind == I_REC;
        if (v != item_get(it)) {
            if (k)
                seq_rec();
            else
                seq_play();
            pn.lag_v[k] = (int8_t)v;
            pn.lag_t[k] = millis();
        }
        break;
    }
    case I_MIDICH:
        g.midi_ch = (uint8_t)v;
        glob_dirty();
        break;
    case I_AT:
        g.at = (uint8_t)v;
        glob_dirty();
        break;
    case I_SENS:
        g.sens = (uint8_t)v;
        touch_sensitivity(v);
        glob_dirty();
        break;
    default: break;
    }
    pn.quiet = false;
}

static void item_text(const item_t *it, int v, char *t)
{
    static const char *const MODD[3] = {"VIB", "VCF", "BOTH"};
    switch (it->kind) {
    case I_PROG:
    case I_DEST: slot_txt((uint32_t)v, t); break;
    case I_OCT: snprintf(t, 8, "%+d", v); break;
    case I_PAR: en_par_text(it->a, (uint32_t)v, t); break;
    case I_SET:
        if (it->a == EN_TUNE)
            snprintf(t, 12, "%+d c", v);
        else if (it->a == EN_PH_STAGES)
            snprintf(t, 12, "%d", 2 * (v + 1));
        else if (it->a == EN_HP_MG)
            strcpy(t, v ? "On" : "Off");
        else if (it->a == EN_MODD)
            strcpy(t, MODD[v < 3 ? v : 0]);
        else if (it->a == EN_BENDR)
            snprintf(t, 12, "%d semi", v);
        else
            snprintf(t, 12, "%d", v);
        break;
    case I_EC:
        if (it->a == 1)
            snprintf(t, 12, "%u ms", (unsigned)en_echo_ms((uint32_t)v));
        else
            snprintf(t, 12, "%d", v);
        break;
    case I_PHON:
    case I_ECON:
    case I_AT:
    case I_HPON: strcpy(t, v ? "On" : "Off"); break;
    case I_CLOCK: strcpy(t, v ? "EXT" : "INT"); break;
    case I_PLAY:
        strcpy(t, en_stat.armed && !en_stat.playing ? "Waiting" : v ? "Playing" : "Stopped");
        break;
    case I_REC: strcpy(t, v ? "Entering" : "Off"); break;
    case I_MIDICH:
        if (v)
            snprintf(t, 8, "%d", v);
        else
            strcpy(t, "OMNI");
        break;
    case I_TEMPO: snprintf(t, 12, "%d", v); break;
    default: snprintf(t, 16, "%u/%u%%", (unsigned)en_now_pct, (unsigned)en_peak_pct); break;
    }
}

static const char *item_label(const item_t *it) { return it->kind == I_PAR ? EN_PAR[it->a].name : it->label; }

/* ------------------------------------------------------------------ the knobs */
static int knob_map(int pos, int n)              /* pos to one of n values; a little room at each end */
{
    int v = (pos - 8) * n / 1008;
    return v < 0 ? 0 : v >= n ? n - 1 : v;
}

static int knob_sample(uint8_t pin)              /* P8_KNOB_OVERSAMPLE conversions averaged, 0..4095 */
{
    int sum = 0;
    for (int i = 0; i < P8_KNOB_OVERSAMPLE; i++)
        sum += analogRead(pin);
    sum /= P8_KNOB_OVERSAMPLE;
#if P8_KNOB_INVERT
    sum = 4095 - sum;
#endif
    return sum;
}

/* smoothed (every 2 ms): averaged, a low-pass slow at rest and quick while turning, and a dead band */
static bool knob_read(knob_t *k)                 /* true: it moved */
{
    int32_t x = knob_sample(k->pin) * 16, d = x - k->acc;
    int v;
    k->acc += (d > 16 * 48 || d < -16 * 48) ? d / 2 : d / P8_KNOB_SMOOTH;
    v = (int)(k->acc / 64);                      /* 0..1023 */
    if (v > k->pos + P8_KNOB_HYST) {
        k->pos = v - P8_KNOB_HYST;
        return true;
    }
    if (v < k->pos - P8_KNOB_HYST) {
        k->pos = v + P8_KNOB_HYST;
        return true;
    }
    return false;
}

static bool passes(int from, int to, int cur) { return (from <= cur && to >= cur) || (from >= cur && to <= cur); }

/* the volume: 0..127 on the knob, square law to MASTER (fx.c master_of_pot) */
static int vol_now(void)
{
    uint32_t g12 = p8_gain_q12, v = 0;
    while (v < 127u && (v + 1u) * (v + 1u) * 4096u / (127u * 127u) <= g12)
        v++;
    return (int)v;
}
static void vol_set(int v) { p8_gain_q12 = (uint32_t)(v * v) * 4096u / (127u * 127u); }

static void left_moved(void)
{
    knob_t *k = &pn.kl;
    if (pn.held) {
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
        int to = knob_map(k->pos, 128), cur = vol_now();
        if (!k->caught && passes(knob_map(k->last, 128), to, cur))
            k->caught = true;
        if (k->caught) {
            vol_set(to);
            k->had = (int32_t)p8_gain_q12;
        }
        pn.vol_until = millis() + 1500u;
    }
    k->last = k->pos;
}

static void right_moved(void)
{
    knob_t *k = &pn.kr;
    const item_t *it;
    if (pn.held) {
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
            k->had = lo + to;
        }
        pn.vol_until = 0;
    }
    k->last = k->pos;
}

/* ------------------------------------------------------------------ the button, the pads */
static void button(uint32_t now)
{
    bool was = pn.held;
    while (now - pn.btn_t >= 1u) {               /* one sample a millisecond, caught up after a slow pass */
        pn.btn_t++;
        if (digitalRead(P8_BUTTON) == LOW) {
            if (pn.btn_n < P8_DEBOUNCE_MS)
                pn.btn_n++;
        } else if (pn.btn_n) {
            pn.btn_n--;
        }
        if (pn.btn_n >= P8_DEBOUNCE_MS)
            pn.held = true;
        else if (!pn.btn_n)
            pn.held = false;
        if (now - pn.btn_t > 50u)
            pn.btn_t = now - 1u;
    }
    if (pn.held == was)
        return;
    if (pn.held) {
        pn.down_t = now;
        pn.turned = pn.saved = false;
        pn.kl.press = pn.kl.pos;
        pn.kr.press = pn.kr.pos;
        pn.kl.sel = pn.kr.sel = false;
        pn.vol_until = 0;
    } else if (!pn.turned && !pn.saved && now - pn.down_t < 600u) {
        seq_play();                              /* a tap: PLAY/STOP */
    }
}

static void held_pad(int i)
{
    char t[32];
    switch (i) {
    case 0:                                      /* OCT- (with pad 2: the firmware update, no step) */
        if (pn.pads & 2u)
            break;
        pn.octdn = g.oct > -3;
        set_octave(g.oct - 1);
        break;
    case 1:                                      /* the firmware update: pad 1's step is taken back */
        if (pn.octdn) {
            pn.octdn = false;
            set_octave(g.oct + 1);
        }
        break;
    case 2: set_octave(0); break;
    case 3:
    case 4:
    case 5: {                                    /* PRESETS, and GLO + PRESETS: the other bank */
        uint32_t s = i == 5 ? cs.slot ^ 64u : (cs.slot + (i == 4 ? 1u : NSLOT - 1u)) % NSLOT;
        char n[8];
        load_slot(s);
        snprintf(t, sizeof t, "%s", prog_name(ed));
        say(slot_txt(s, n), t);
        break;
    }
    case 6:
        phaser(!cs.ph_on);
        say("PHASER", cs.ph_on ? "ON" : "OFF");
        break;
    case 7:
        echo(!cs.ec_on);
        say("ECHO", cs.ec_on ? "ON" : "OFF");
        break;
    case 8:
        highpass(!cs.hp_on);
        say("HIGH-PASS", cs.hp_on ? "ON" : "OFF");
        break;
    case 9:
        pn.lag_v[1] = (int8_t)!en_stat.rec;
        pn.lag_t[1] = millis();
        seq_rec();
        break;
    case 10:
        if (en_stat.rec) {
            post(EN_TIE, 0, 0);
            say("TIE", nullptr);
        }
        break;
    case 11:
        if (en_stat.rec) {
            post(EN_REST, 0, 0);
            say("REST", nullptr);
        }
        break;
    case 12: seq_play(); break;
    case 13: factory_prog(); break;
    case 14:
        post(EN_ALLOFF, 0, 0);
        say("ALL NOTES OFF", nullptr);
        break;
    case 15: set_octave(g.oct + 1); break;       /* OCT+ (SAVE is the button held 2 s, alone) */
    default: break;
    }
}

static int pad_note(int i)
{
    int n = P8_PAD_FIRST_NOTE + 12 * g.oct + i;
    return n < 0 ? 0 : n > 127 ? 127 : n;
}

static void pads(void)
{
    uint32_t t = touch_poll(), hit = t & ~pn.pads, gone = pn.pads & ~t;
    pn.pads = t;
    if (gone & 1u)
        pn.octdn = false;
    for (int i = 0; i < NPADS; i++) {
        if ((gone >> i & 1u) && (pn.playing >> i & 1u)) {
            pn.playing &= ~(1u << i);
            note_off(pn.pad_note[i]);
        }
        if (hit >> i & 1u) {
            if (pn.held) {                       /* held: one of the FM-1's buttons */
                pn.turned = true;
                held_pad(i);
            } else {
                pn.pad_note[i] = (uint8_t)pad_note(i);
                pn.playing |= 1u << i;
                note_on(pn.pad_note[i], touch_velocity(i));
            }
        }
    }
}

static void aftertouch(uint32_t now)             /* a change, at most every 20 ms; letting go at once */
{
    static uint32_t at_t;
    uint8_t v = g.at ? touch_pressure(pn.playing) : 0;
    int d = (int)v - wheel_pads;
    if (!d || (v && v < 127u && d > -2 && d < 2) || (v && now - at_t < 20u))
        return;
    at_t = now;
    pad_pressure(v);
}

/* ------------------------------------------------------------------ the screen
 *   y 0    the slot and the program's name                    * when edited (or a message, inverted)
 *   y 9    WHOLE / DOUBLE and the octave                      PH EC HP, or the sequencer: REC n, PLAY n/N, WAIT
 *   y 18   the pads, as a keyboard: a key filled while its note sounds (from the pads, MIDI or the sequence)
 *   y 30   the page                                           the pages, as dots (inverted while the button is held)
 *   y 42   the parameter                                      1/N, or which way to turn to pick it up
 *   y 48   its value, large
 *   y 63   its value, as a bar (and where the knob is, while it has yet to pick it up) */
static void text_right(int y, const char *s, int on) { scr_text(SCR_W - scr_text_w(s, 1), y, s, 1, on); }

static void draw_keys(void)
{
    uint8_t snd[128 / 8] = {0};
    for (uint32_t i = 0; i < en_stat.nheld && i < 16u; i++)
        snd[en_stat.held[i] >> 3 & 15] |= (uint8_t)(1u << (en_stat.held[i] & 7u));
    for (int i = 0; i < NPADS; i++) {
        int n = pad_note(i), x = i * 8, pc = n % 12;
        bool black = pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10;
        bool on = (snd[n >> 3] >> (n & 7) & 1) || (pn.playing >> i & 1u);
        int h = black ? 6 : 10, y = 18;
        if (on) {
            scr_fill(x, y, 7, h, 1);
        } else {
            scr_hline(x, y, 7, 1);
            scr_hline(x, y + h - 1, 7, 1);
            scr_fill(x, y, 1, h, 1);
            scr_fill(x + 6, y, 1, h, 1);
            if (black)
                scr_fill(x + 2, y + 2, 3, 2, 1);
        }
        if (pc == 0)                             /* a C: a tick under it */
            scr_fill(x + 3, 29, 1, 1, 1);
    }
}

static void draw(uint32_t now)
{
    char t[32], s[8];
    const item_t *it = cur_item();
    bool vol = now < pn.vol_until && !pn.held;
    scr_clear();

    if ((int32_t)(pn.msg_until - now) > 0) {
        scr_fill(0, 0, SCR_W, 9, 1);
        scr_text(1, 1, pn.msg, 1, 0);
    } else {
        snprintf(t, sizeof t, "%s %.16s", slot_txt(cs.slot, s), prog_name(ed));
        scr_text(0, 1, t, 1, 1);
        if (cs.edited)
            text_right(1, "*", 1);
    }

    snprintf(t, sizeof t, "%s %+d", ed[EN_PAR[46].off] ? "DOUBLE" : "WHOLE", g.oct);
    scr_text(0, 9, t, 1, 1);
    if (en_stat.rec) {
        snprintf(t, sizeof t, "REC %u", en_stat.steps);
    } else if (en_stat.playing) {
        snprintf(t, sizeof t, "PLAY %u/%u", en_stat.at ? en_stat.at : en_stat.steps, en_stat.steps);
    } else if (en_stat.armed) {
        strcpy(t, "WAIT");
    } else {
        t[0] = 0;
        if (cs.ph_on)
            strcat(t, " PH");
        if (cs.ec_on)
            strcat(t, " EC");
        if (cs.hp_on)
            strcat(t, " HP");
    }
    text_right(9, t, 1);

    draw_keys();

    {
        int on = pn.held ? 0 : 1;
        if (pn.held)
            scr_fill(0, 30, SCR_W, 9, 1);
        scr_text(1, 31, vol ? "VOLUME" : PAGES[pn.page].name, 1, on);
        for (int i = 0; i < NPAGES; i++) {
            int x = SCR_W - 2 - (NPAGES - i) * 5;
            if (i == pn.page)
                scr_fill(x, 32, 3, 4, on);
            else
                scr_px(x + 1, 34, on);
        }
    }

    if (vol) {
        int v = vol_now();
        snprintf(t, sizeof t, "%d%%", v * 100 / 127);
        scr_text(0, 48, t, 2, 1);
        scr_hline(0, 63, v * SCR_W / 127, 1);
        if (!pn.kl.caught) {
            text_right(42, knob_map(pn.kl.pos, 128) < v ? "turn >" : "< turn", 1);
            scr_fill(knob_map(pn.kl.pos, 128) * (SCR_W - 1) / 127, 60, 1, 4, 1);
        }
        return;
    }

    if (pn.held && !pn.turned && now - pn.down_t > 500u && now - pn.down_t < P8_HOLD_SAVE_MS) {
        snprintf(t, sizeof t, "hold: save to %s", slot_txt(cs.dest, s));
        scr_text(0, 42, t, 1, 1);
    } else {
        scr_text(0, 42, item_label(it), 1, 1);
        if (it->kind != I_CPU && !pn.kr.caught && !pn.held) {
            int lo, hi;
            item_range(it, &lo, &hi);
            text_right(42, knob_map(pn.kr.pos, hi - lo + 1) < item_get(it) - lo ? "turn >" : "< turn", 1);
        } else {
            snprintf(t, sizeof t, "%d/%d", pn.item + 1, PAGES[pn.page].n);
            text_right(42, t, 1);
        }
    }
    {
        int lo, hi, v = item_get(it), n;
        item_range(it, &lo, &hi);
        n = hi - lo;
        item_text(it, v, t);
        if (it->kind == I_PROG || it->kind == I_DEST) {   /* the slot, and what is in it */
            int x = scr_text(0, 48, t, 2, 1);
            const uint8_t *p = it->kind == I_PROG ? ed : progs[v];
            snprintf(t, sizeof t, "%.11s", prog_name(p));
            scr_text(x + 4, 52, t, 1, 1);
        } else if (scr_text_w(t, 2) <= SCR_W) {
            scr_text(0, 48, t, 2, 1);
        } else {
            scr_text(0, 52, t, 1, 1);
        }
        scr_hline(0, 63, n ? (v - lo) * SCR_W / n : 0, 1);
        if (lo < 0 && hi > 0)                    /* Tune, Octave: the middle */
            scr_fill(SCR_W / 2, 61, 1, 2, 1);
        if (it->kind != I_CPU && !pn.kr.caught && n)
            scr_fill(knob_map(pn.kr.pos, n + 1) * (SCR_W - 1) / n, 60, 1, 4, 1);
    }
}

/* ------------------------------------------------------------------ the firmware update
 * The button held with pads 1 and 2 touched, for 2.5 s, restarts the board into the RP2350's USB bootloader, so a
 * new .uf2 can go onto the RP2350 drive without reaching for BOOTSEL: the same gesture as the PicoVintageSynth
 * Collection's instruments on this panel. After half a second the screen counts down; letting go of any of the
 * three cancels. On the way the octave step pad 1 took, if it came first, is taken back.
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
        p8_gain_q12 = 0;
        boot_go = now | 1u;
    }
    return true;
}

static void boot_draw(uint32_t now)
{
    char t[8];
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
    pinMode(P8_BUTTON, INPUT_PULLUP);
    pn.kl.pin = P8_KNOB_L;
    pn.kr.pin = P8_KNOB_R;
    for (knob_t *k : {&pn.kl, &pn.kr}) {
        int raw = knob_sample(k->pin);
        k->acc = raw * 16;
        k->pos = k->last = raw / 4;
    }
    pn.btn_t = millis();
    pn.kl.caught = true;                         /* the volume is where the knob is */
    vol_set(knob_map(pn.kl.pos, 128));
    pn.kl.had = (int32_t)p8_gain_q12;
    if (oled_begin()) {
        scr_clear();
        scr_text((SCR_W - scr_text_w("FM1-800", 2)) / 2, 12, "FM1-800", 2, 1);
        scr_text((SCR_W - scr_text_w("a Poly-800 tribute", 1)) / 2, 34, "a Poly-800 tribute", 1, 1);
        scr_text((SCR_W - scr_text_w("hands off the pads", 1)) / 2, 50, "hands off the pads", 1, 1);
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
    /* a value changed from elsewhere (MIDI, the console, a pad): the knobs pick it up again */
    if (pn.kl.caught && (int32_t)p8_gain_q12 != pn.kl.had)
        pn.kl.caught = false;
    if (pn.kr.caught && cur_item()->kind != I_CPU && item_get(cur_item()) != pn.kr.had)
        pn.kr.caught = false;
    if (pn.held && !pn.turned && !pn.saved && now - pn.down_t >= P8_HOLD_SAVE_MS) {
        pn.saved = true;
        save_prog();
    }
    if (now - pn.touch_t >= 5u) {
        pn.touch_t = now;
        pads();
        aftertouch(now);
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
