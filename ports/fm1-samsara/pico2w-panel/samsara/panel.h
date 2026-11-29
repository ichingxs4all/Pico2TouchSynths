/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Michel Gutlich */
/* The panel: the screen, the two knobs, the button and the touch pads, over ports/control.h's actions. main.cpp
 * includes it once, after control.h; everything here runs in core 0's loop.
 *
 *   left knob                 the volume
 *   right knob                the value of the parameter on the screen
 *   button held + left knob   the page          button held + right knob   the parameter on the page
 *   button tapped             the garden grows / rests
 *   button held 2 s, alone    save
 *   button held + pads 1, 2   for 2.5 s: the USB bootloader, for a new .uf2 (let go to cancel)
 *   pads                      each adds its note to the home scale or takes it out (pad 1 is C)
 *   button held + pad 1-4     piece 1-4 (Samsara, Maranasati, Anatta, Nirvana)
 *   button held + pad 13      freeze          + pad 14  the bells an octave down     + pad 15  an octave up
 *   button held + pad 16      the next chord
 *
 * The knobs are potentiometers, so after the screen moves to another parameter (or MIDI changes it), the right
 * knob picks the value up when it passes it, as the FM-1's knobs do: until then the screen says which way to turn.
 * The left knob picks the volume up the same way after it has chosen a page. */
#pragma once
#include "screen.h"
#include "oled.h"
#include "touch.h"

/* ------------------------------------------------------------------ the pages */
enum { I_PAR, I_PIECE, I_GROW, I_FREEZE, I_CPU };
typedef struct {
    uint8_t kind, par;
    const char *label;
} item_t;
typedef struct {
    const char *name;
    uint8_t n;
    item_t it[5];
} page_t;
/* SAMSARA's FM-1 pages and their knobs (app/ui.c VIEW_KNOB), TIDE (its HOME page) first, and a page for what its
 * buttons do. Root is on PLAY here (on the FM-1 it is the Setup page's), with the piece and the mode. */
static const page_t PAGES[] = {
    {"TIDE", 4, {{I_PAR, P_MOOD, "Mood"}, {I_PAR, P_DENSITY, "Density"}, {I_PAR, P_DRIFT, "Drift"},
                 {I_PAR, P_SPACE, "Space"}}},
    {"PLAY", 5, {{I_PIECE, 0, "Piece"}, {I_PAR, P_ROOT, "Root"}, {I_PAR, P_MODE, "Mode"}, {I_GROW, 0, "Garden"},
                 {I_FREEZE, 0, "Freeze"}}},
    {"PAD", 4, {{I_PAR, P_PAD, "Level"}, {I_PAR, P_SWELL, "Swell"}, {I_PAR, P_BRIGHT, "Bright"},
                {I_PAR, P_PADTONE, "Colour"}}},
    {"BELLS", 4, {{I_PAR, P_BELLS, "Amount"}, {I_PAR, P_BTONE, "Tone"}, {I_PAR, P_BOCT, "Octave"},
                  {I_PAR, P_EVOLVE, "Evolve"}}},
    {"BASS", 4, {{I_PAR, P_BASS, "Level"}, {I_PAR, P_BASSOCT, "Octave"}, {I_PAR, P_GLIDE, "Glide"},
                 {I_PAR, P_FIFTH, "Fifth"}}},
    {"GROUND", 3, {{I_PAR, P_PULSE, "Level"}, {I_PAR, P_MOTION, "Motion"}, {I_PAR, P_TEMPO, "Tempo"}}},
    {"SPACE", 4, {{I_PAR, P_ECHO, "Echo"}, {I_PAR, P_ETIME, "Echo time"}, {I_PAR, P_REVERB, "Reverb"},
                  {I_PAR, P_SIZE, "Size"}}},
    {"SETUP", 3, {{I_PAR, P_TUNE, "Tune"}, {I_PAR, P_MIDI, "MIDI out"}, {I_CPU, 0, "CPU load"}}},
};
#define PG_PLAY 1                                /* the page with Garden (its item 3), for the button's tap */
#define NPAGES ((int)(sizeof PAGES / sizeof PAGES[0]))

static const uint8_t PAD_PIN[] = SAM_PADS;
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
    uint32_t pads;
    uint32_t vol_until;                          /* the volume is on the screen until then */
    char msg[24];
    uint32_t msg_until;
    bool quiet;                                  /* the panel's own changes: the screen shows them, no message */
    int8_t lag_v[2];                             /* Garden and Freeze as last set: the engine takes them a */
    uint32_t lag_t[2];                           /* block later */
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
    (void)arg;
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

static void item_range(const item_t *it, int *lo, int *hi)
{
    *lo = 0;
    *hi = 1;
    if (it->kind == I_PAR) {
        *lo = en_param_info(it->par)->lo;
        *hi = en_param_info(it->par)->hi;
    } else if (it->kind == I_PIECE) {
        *hi = NPIECES - 1;
    } else if (it->kind == I_CPU) {
        *hi = 100;
    }
}

static int item_get(const item_t *it)
{
    int k = it->kind == I_FREEZE;
    switch (it->kind) {
    case I_PAR: return proj.par[it->par];
    case I_PIECE: return proj.piece;
    case I_GROW:
    case I_FREEZE:
        if (millis() - pn.lag_t[k] < 200u)
            return pn.lag_v[k];
        return k ? en_frozen : en_playing;
    default: return (int)(sam_now_pct > 100u ? 100u : sam_now_pct);
    }
}

static void item_set(const item_t *it, int v)
{
    int k = it->kind == I_FREEZE;
    pn.quiet = true;
    switch (it->kind) {
    case I_PAR: param_set(it->par, v); break;
    case I_PIECE:
        if (v != proj.piece)
            set_piece(v);
        break;
    case I_GROW:
    case I_FREEZE:
        if (k)
            en_freeze(v);
        else
            grow(v);
        pn.lag_v[k] = (int8_t)v;
        pn.lag_t[k] = millis();
        break;
    default: break;
    }
    pn.quiet = false;
}

static void item_text(const item_t *it, int v, char *t)
{
    switch (it->kind) {
    case I_PAR: en_param_text(it->par, v, t); break;
    case I_PIECE: snprintf(t, 12, "%s", piece_name(v)); break;
    case I_GROW: strcpy(t, v ? "Growing" : "Resting"); break;
    case I_FREEZE: strcpy(t, v ? "On" : "Off"); break;
    default:                                     /* now / the most since switching on; the guard's step */
        if (en_shed)
            snprintf(t, 16, "%u/%u%% G%u", (unsigned)sam_now_pct, (unsigned)sam_peak_ever, (unsigned)en_shed);
        else
            snprintf(t, 16, "%u/%u%%", (unsigned)sam_now_pct, (unsigned)sam_peak_ever);
        break;
    }
}

/* ------------------------------------------------------------------ the knobs */
static int knob_map(int pos, int n)              /* pos to one of n values; a little room at each end */
{
    int v = (pos - 8) * n / 1008;
    return v < 0 ? 0 : v >= n ? n - 1 : v;
}

/* a reading: SAM_KNOB_OVERSAMPLE conversions averaged, 0..4095 */
static int knob_sample(uint8_t pin)
{
    int sum = 0;
    for (int i = 0; i < SAM_KNOB_OVERSAMPLE; i++)
        sum += analogRead(pin);
    sum /= SAM_KNOB_OVERSAMPLE;
#if SAM_KNOB_INVERT
    sum = 4095 - sum;
#endif
    return sum;
}

/* Smoothed in three steps, every 2 ms: the average of a few conversions; a low-pass that is slow while the knob
 * rests (it irons out the ADC's noise) and quick while it turns (so it doesn't lag the hand); and a dead band, so
 * the position only moves once the reading has left it by more than SAM_KNOB_HYST, and then trails it by that
 * much. A knob at rest never wobbles between two values. */
static bool knob_read(knob_t *k)                 /* true: it moved */
{
    int32_t x = knob_sample(k->pin) * 16, d = x - k->acc;
    int v;
    /* far from the smoothed value: the hand, followed closely; near it: noise, followed slowly */
    k->acc += (d > 16 * 48 || d < -16 * 48) ? d / 2 : d / SAM_KNOB_SMOOTH;
    v = (int)(k->acc / 64);                      /* 0..1023 */
    if (v > k->pos + SAM_KNOB_HYST) {
        k->pos = v - SAM_KNOB_HYST;
        return true;
    }
    if (v < k->pos - SAM_KNOB_HYST) {
        k->pos = v + SAM_KNOB_HYST;
        return true;
    }
    return false;
}

/* picks the value up when the knob passes it: from where it last was to where it is, across cur */
static bool passes(int from, int to, int cur) { return (from <= cur && to >= cur) || (from >= cur && to <= cur); }

static int vol_now(void) { return (int)((sam_gain_q12 * 127u + 2048u) / 4096u); }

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
            sam_gain_q12 = (uint32_t)to * 4096u / 127u;
            k->had = (int32_t)sam_gain_q12;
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
/* Debounced by counting: once a millisecond the count goes up while the contact reads closed and down while it
 * reads open, and the button only changes when the count reaches SAM_DEBOUNCE_MS (down) or 0 (up). Bounces and
 * a stray spike of noise just move the count a little; a real press gets there SAM_DEBOUNCE_MS later. */
static void button(uint32_t now)
{
    bool was = pn.held;
    while (now - pn.btn_t >= 1u) {               /* one sample a millisecond, caught up after a slow pass */
        pn.btn_t++;
        if (digitalRead(SAM_BUTTON) == LOW) {
            if (pn.btn_n < SAM_DEBOUNCE_MS)
                pn.btn_n++;
        } else if (pn.btn_n) {
            pn.btn_n--;
        }
        if (pn.btn_n >= SAM_DEBOUNCE_MS)
            pn.held = true;
        else if (!pn.btn_n)
            pn.held = false;
        if (now - pn.btn_t > 50u)                /* a long stall: no need to replay all of it */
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
        int on = !item_get(&PAGES[PG_PLAY].it[3]);   /* a tap: the garden grows or rests */
        grow(on);
        pn.lag_v[0] = (int8_t)on;
        pn.lag_t[0] = now;
    }
}

static void held_pad(int i)
{
    char t[8];
    if (i < NPIECES) {
        set_piece(i);
    } else if (i == 12) {                        /* the FM-1's REC */
        say("FREEZE", en_frozen ? "OFF" : "ON");
        pn.lag_v[1] = (int8_t)!item_get(&PAGES[PG_PLAY].it[4]);
        pn.lag_t[1] = millis();
        en_freeze(pn.lag_v[1]);
    } else if (i == 13 || i == 14) {             /* OCT- / OCT+ */
        pn.quiet = true;
        param_set(P_BOCT, proj.par[P_BOCT] + (i == 14 ? 1 : -1));
        pn.quiet = false;
        en_param_text(P_BOCT, proj.par[P_BOCT], t);
        say("BELL OCTAVE", t);
    } else if (i == 15) {                        /* EDIT */
        en_next();
        say("NEXT CHORD", en_playing ? "ON THE BAR" : nullptr);
    }
}

static void pads(uint32_t now)
{
    uint32_t t = touch_poll(), hit = t & ~pn.pads;
    (void)now;
    pn.pads = t;
    for (int i = 0; i < NPADS; i++)
        if (hit >> i & 1u) {
            if (pn.held) {                       /* held: a piece, or a button of the FM-1's */
                pn.turned = true;
                held_pad(i);
            } else {
                toggle_note((SAM_PAD_FIRST_NOTE + i) % 12);
            }
        }
}

/* ------------------------------------------------------------------ the screen
 *   y 0    the piece                                   GROWING / RESTING / FROZEN / HOLD (or a message, inverted)
 *   y 9    the harmonic field as it is now             the chord
 *   y 17   the field, C to B: a block for each note in it, a mark over the chord's, a line under its root; a dot
 *          under a note of the home scale the field has left (a pad brings it home)
 *   y 28   the tide: all the way across when it is in, shorter as the garden ebbs
 *   y 31   the page                                    the pages, as dots (inverted while the button is held)
 *   y 42   the parameter                               1/4, or which way to turn to pick it up
 *   y 48   its value, large
 *   y 63   its value, as a bar (and where the knob is, while it has yet to pick it up) */
static void text_right(int y, const char *s, int on) { scr_text(SCR_W - scr_text_w(s, 1), y, s, 1, on); }

static void draw(uint32_t now)
{
    char t[32];
    const item_t *it = cur_item();
    int root = proj.par[P_ROOT];
    bool vol = now < pn.vol_until && !pn.held;
    scr_clear();

    if ((int32_t)(pn.msg_until - now) > 0) {
        scr_fill(0, 0, SCR_W, 9, 1);
        scr_text(1, 1, pn.msg, 1, 0);
    } else {
        scr_text(0, 1, piece_name(proj.piece), 1, 1);
        text_right(1, en_frozen ? "FROZEN" : !en_playing ? "RESTING" : proj.par[P_DRIFT] <= 0 ? "HOLD"
                      : en_ext ? "EXT" : "GROWING", 1);
    }

    {
        uint32_t fp = en_field_pool;
        if (fp) {
            en_field_name(t);
        } else {                                 /* before the engine's first block: home */
            snprintf(t, sizeof t, "%s %s", EN_NOTE_NAME[root],
                     proj.pool == EN_MODE_POOL[proj.par[P_MODE]] ? EN_MODE_NAME[proj.par[P_MODE]] : "Custom");
        }
        t[11] = 0;                               /* room for the chord */
    }
    scr_text(0, 9, t, 1, 1);
    {
        int pcs[5] = {en_chord_root, en_chord[0] % 12, en_chord[1] % 12, en_chord[2] % 12, en_chord[3] % 12};
        char c[16];
        text_right(9, en_chord_name(pcs, 5, c), 1);
    }

    {
        uint32_t home = ((uint32_t)proj.pool << root | (uint32_t)proj.pool >> (12 - root)) & 0xFFFu, field = home;
        int froot = root;
        if (en_field_pool) {                     /* the field, as absolute pitch classes */
            uint32_t fp = en_field_pool, fr = en_field_root % 12u;
            field = (fp << fr | fp >> (12u - fr)) & 0xFFFu;
            froot = (int)fr;
        }
        for (int pc = 0; pc < 12; pc++) {
            int x = 4 + pc * 10;
            bool chord = false;
            for (int k = 0; k < EN_NPAD; k++)
                chord |= en_chord[k] % 12 == pc;
            if (field >> pc & 1u)
                scr_fill(x, 20, 8, 4, 1);
            else
                scr_hline(x, 23, 8, 1);
            if ((home >> pc & 1u) && !(field >> pc & 1u))
                scr_px(x + 3, 25, 1);
            if (chord)
                scr_fill(x + 2, 17, 4, 2, 1);
            if (pc == froot)
                scr_hline(x, 25, 8, 1);
        }
    }

    {
        float tide = 1.0f + en_cond[CD_EBB] * (1.0f / 16.0f);   /* as the FM-1's screen: 0 dB in, -16 dB out */
        int w = (int)((tide < 0.0f ? 0.0f : tide > 1.0f ? 1.0f : tide) * SCR_W + 0.5f);
        for (int x = 0; x < SCR_W; x++)
            if (x < w || !(x & 3))
                scr_px(x, 28, 1);
    }

    {
        int on = pn.held ? 0 : 1;
        if (pn.held)
            scr_fill(0, 30, SCR_W, 9, 1);
        scr_text(1, 31, vol ? "VOLUME" : PAGES[pn.page].name, 1, on);
        for (int i = 0; i < NPAGES; i++) {
            int x = SCR_W - 2 - (NPAGES - i) * 6;
            if (i == pn.page)
                scr_fill(x, 32, 4, 4, on);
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

    if (pn.held && !pn.turned && now - pn.down_t > 500u && now - pn.down_t < SAM_HOLD_SAVE_MS) {
        scr_text(0, 42, "keep holding: save", 1, 1);
    } else {
        scr_text(0, 42, it->label, 1, 1);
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
        if (scr_text_w(t, 2) <= SCR_W)
            scr_text(0, 48, t, 2, 1);
        else
            scr_text(0, 52, t, 1, 1);
        scr_hline(0, 63, n ? (v - lo) * SCR_W / n : 0, 1);
        if (lo < 0 && hi > 0)                    /* Mood, Space, Tune: the middle is the recipe's */
            scr_fill(SCR_W / 2, 61, 1, 2, 1);
        if (it->kind != I_CPU && !pn.kr.caught && n)
            scr_fill(knob_map(pn.kr.pos, n + 1) * (SCR_W - 1) / n, 60, 1, 4, 1);
    }
}

/* ------------------------------------------------------------------ the firmware update
 * The button held with pads 1 and 2 touched, for 2.5 s, restarts the board into the RP2350's USB bootloader, so a
 * new .uf2 can go onto the RP2350 drive without reaching for BOOTSEL: the same gesture as the PicoVintageSynth
 * Collection's instruments on this panel. After half a second the screen counts down; letting go of any of the
 * three cancels. On the way the two pads still do what they do with the button held.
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
        sam_gain_q12 = 0;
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
    pinMode(SAM_BUTTON, INPUT_PULLUP);
    pn.kl.pin = SAM_KNOB_L;
    pn.kr.pin = SAM_KNOB_R;
    for (knob_t *k : {&pn.kl, &pn.kr}) {
        int raw = knob_sample(k->pin);
        k->acc = raw * 16;
        k->pos = k->last = raw / 4;
    }
    pn.btn_t = millis();
    pn.kl.caught = true;                         /* the volume is where the knob is */
    sam_gain_q12 = (uint32_t)knob_map(pn.kl.pos, 128) * 4096u / 127u;
    pn.kl.had = (int32_t)sam_gain_q12;
    if (oled_begin()) {
        scr_clear();
        scr_text((SCR_W - scr_text_w("SAMSARA", 2)) / 2, 14, "SAMSARA", 2, 1);
        scr_text((SCR_W - scr_text_w("for Brett", 1)) / 2, 36, "for Brett", 1, 1);
        scr_text((SCR_W - scr_text_w("growing...", 1)) / 2, 50, "growing...", 1, 1);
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
    /* a value changed from elsewhere (MIDI, the console, a new piece): the knobs pick it up again */
    if (pn.kl.caught && (int32_t)sam_gain_q12 != pn.kl.had)
        pn.kl.caught = false;
    if (pn.kr.caught && cur_item()->kind != I_CPU && item_get(cur_item()) != pn.kr.had)
        pn.kr.caught = false;
    if (pn.held && !pn.turned && !pn.saved && now - pn.down_t >= SAM_HOLD_SAVE_MS) {
        pn.saved = true;
        save();
    }
    if (now - pn.touch_t >= 10u) {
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
