/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Michel Gutlich */
/* What the FM1-800's controls do, for the panel (panel.h), MIDI and the serial console: the 128 program slots and
 * their flash (prog800.c's banks: A the 64 factory programs, each rewritable; B 64 more, INIT until saved), the
 * program playing and its edits (ui800.c u8_ed), the global settings (the phaser, the echo, the high-pass, MIDI,
 * the tuning, the tempo), the octave, the sequencer. main.cpp includes it once; it all runs in core 0's loop, the
 * engine's only command producer. */
#pragma once
#include "engine.h"
#include "touch.h"
#include "store.h"

#define NSLOT 128u
#define PER 32u                                  /* slots a sector */
#define MARK 0xA5u

typedef struct { uint8_t p[EN_PROG_BYTES], mark; } rec_t;

/* the global settings, saved by themselves (prog800.c p8g_t); the phaser, the echo and the high-pass always start
 * off, as the Poly-800 did: their settings wait for them */
typedef struct {
    uint8_t ver, slot;
    int8_t tune, oct;
    uint8_t ph_rate, ph_depth, ph_fb, ph_mix, ph_stages;
    uint8_t ec_delay, ec_repeat, ec_balance, ec_age;
    uint8_t hp_cut, hp_mg, midi_ch, bendr, modd, tempo, ext;
    uint8_t at, sens;                            /* aftertouch on; the touch sensitivity, 1..9 (added last) */
} glob_t;
#define GLOB_VER 1u
#define GLOB_OLD offsetof(glob_t, at)            /* what was saved before them */
static const glob_t GLOB_DEF = {GLOB_VER, 0, 0, 0, 4, 6, 3, 5, 0, 50, 4, 4, 3, 25, 1, 0, 2, 0, 120, 0, 1, 5};

static uint8_t progs[NSLOT][EN_PROG_BYTES];      /* each slot as stored (or its factory program) */
static uint8_t ed[EN_PROG_BYTES];                /* the program playing, edited here */
static glob_t g, g_saved;
static struct {
    uint8_t slot, dest, edited;                  /* the slot playing; where SAVE writes; edited since loaded */
    uint8_t ph_on, ec_on, hp_on;
    uint8_t was_rec;                             /* the sequencer was entering (its end saves it) */
    uint32_t g_due;                              /* the settings changed: save from then (0: nothing to save) */
} cs;

static void port_say(const char *a, const char *b);   /* panel.h: a message on the screen */
static void say(const char *a, const char *b)
{
    Serial.printf("%s%s%s\n", a, b ? " " : "", b ? b : "");
    port_say(a, b);
}

/* ------------------------------------------------------------------ to the engine */
static void post(uint8_t c, uint8_t a, int16_t b)
{
    uint32_t t0 = millis();
    while (!en_post(c, a, b) && millis() - t0 < 100u)    /* full: core 1 drains it every 0.7 ms */
        delayMicroseconds(50);
}

static void send_prog(void)
{
    for (uint32_t i = EN_MODE_OFF; i < EN_PROG_BYTES; i++)
        post(EN_PBYTE, (uint8_t)i, ed[i]);
    post(EN_APPLY, 0, 0);
}

static void glob_dirty(void) { cs.g_due = millis() | 1u; }

static void midi_send(uint8_t st, uint8_t d1, uint8_t d2);   /* main.cpp: USB and the TRS jack */
static uint8_t out_ch(void) { return g.midi_ch ? (uint8_t)(g.midi_ch - 1u) : 0u; }

static void note_on(uint8_t n, uint8_t vel)       /* vel: the voice's level (P8_VEL_DEPTH), and MIDI out */
{
    post(EN_ON, n, vel);
    midi_send((uint8_t)(0x90u | out_ch()), n, vel ? vel : 1u);
}
static void note_off(uint8_t n)
{
    post(EN_OFF, n, 0);
    midi_send((uint8_t)(0x80u | out_ch()), n, 0);
}

/* aftertouch: the pads' pressure is a second hand on the mod wheel (the larger of the two counts), and goes out as
 * channel pressure */
static uint8_t wheel_in, wheel_pads;
static void wheel_post(void) { post(EN_SET, EN_MODW, wheel_in > wheel_pads ? wheel_in : wheel_pads); }
static void pad_pressure(uint8_t v)
{
    wheel_pads = v;
    wheel_post();
    midi_send((uint8_t)(0xD0u | out_ch()), v, 0);
}

/* ------------------------------------------------------------------ the programs */
static const char *slot_txt(uint32_t s, char *b)  /* "A11" */
{
    uint32_t n = (s % 64u / 8u + 1u) * 10u + s % 8u + 1u;
    b[0] = s < 64u ? 'A' : 'B', b[1] = (char)('0' + n / 10u), b[2] = (char)('0' + n % 10u), b[3] = 0;
    return b;
}
static const char *prog_name(const uint8_t *p) { return (const char *)p + EN_NAME_OFF; }

static void load_slot(uint32_t s)
{
    s %= NSLOT;
    memcpy(ed, progs[s], EN_PROG_BYTES);
    cs.slot = cs.dest = (uint8_t)s, cs.edited = 0;
    send_prog();
    if (g.slot != s) {
        g.slot = (uint8_t)s;
        glob_dirty();
    }
}

static int save_bank(uint32_t b)
{
    static rec_t r[PER];
    for (uint32_t i = 0; i < PER; i++) {
        memcpy(r[i].p, progs[b * PER + i], EN_PROG_BYTES);
        r[i].mark = MARK;
    }
    return store_save(ST_BANK0 + b, r, sizeof r);
}

/* SAVE: the program playing into the slot SAVE is set to (the one playing, unless the PLAY page's "Save to" moved
 * it), which then plays */
static void save_prog(void)
{
    char t[8];
    uint8_t f[EN_PROG_BYTES];
    en_factory(cs.dest, f);
    ed[0] = f[0];                                /* the slot's own number */
    memcpy(progs[cs.dest], ed, EN_PROG_BYTES);
    if (save_bank(cs.dest / PER)) {
        say("SAVE FAILED", nullptr);
        return;
    }
    cs.slot = cs.dest, cs.edited = 0;
    g.slot = cs.slot;
    glob_dirty();
    say("SAVED", slot_txt(cs.slot, t));
}

/* GLO + SAVE: the slot's factory program (bank B: INIT), to play and edit; SAVE keeps it */
static void factory_prog(void)
{
    en_factory(cs.slot, ed);
    cs.edited = 1;
    send_prog();
    say("FACTORY", "(save to keep)");
}

/* SAVE held while switching on (here: the console's "restore A"): all of bank A back to the factory programs */
static void restore_a(void)
{
    for (uint32_t s = 0; s < 64u; s++)
        en_factory(s, progs[s]);
    if (save_bank(0) || save_bank(1)) {
        say("RESTORE FAILED", nullptr);
        return;
    }
    if (cs.slot < 64u)
        load_slot(cs.slot);
    say("BANK A", "RESTORED");
}

/* a parameter of the program playing (EN_PAR k), as KNOB 1 sets it */
static void edit(uint32_t k, int v)
{
    if (k >= EN_NPAR)
        return;
    v = v < 0 ? 0 : v > EN_PAR[k].max ? EN_PAR[k].max : v;
    if (ed[EN_PAR[k].off] == v)
        return;
    ed[EN_PAR[k].off] = (uint8_t)v;
    cs.edited = 1;
    post(EN_PBYTE, (uint8_t)EN_PAR[k].off, (int16_t)v);
    post(EN_APPLY, 0, 0);
}

/* ------------------------------------------------------------------ the global settings */
static void send_globals(void)
{
    post(EN_SET, EN_TUNE, g.tune);
    post(EN_SET, EN_PH_RATE, g.ph_rate);
    post(EN_SET, EN_PH_DEPTH, g.ph_depth);
    post(EN_SET, EN_PH_FB, g.ph_fb);
    post(EN_SET, EN_PH_STAGES, g.ph_stages);
    post(EN_SET, EN_PH_MIX, cs.ph_on ? g.ph_mix : 0);
    post(EN_SET, EN_HP_ON, cs.hp_on);
    post(EN_SET, EN_HP_CUT, g.hp_cut);
    post(EN_SET, EN_HP_MG, g.hp_mg);
    post(EN_SET, EN_BENDR, g.bendr);
    post(EN_SET, EN_MODD, g.modd);
    post(EN_ECHO, 0, cs.ec_on);
    post(EN_ECHO, 1, g.ec_delay);
    post(EN_ECHO, 2, g.ec_repeat);
    post(EN_ECHO, 3, g.ec_balance);
    post(EN_ECHO, 4, g.ec_age);
    post(EN_TEMPO, 0, g.tempo);
    post(EN_EXT, 0, g.ext);
}

static void phaser(int on)
{
    cs.ph_on = (uint8_t)on;
    post(EN_SET, EN_PH_MIX, on ? g.ph_mix : 0);
}
static void echo(int on)
{
    cs.ec_on = (uint8_t)on;
    post(EN_ECHO, 0, (int16_t)on);
}
static void highpass(int on)
{
    cs.hp_on = (uint8_t)on;
    post(EN_SET, EN_HP_ON, (int16_t)on);
}

/* a setting by its engine id (EN_TUNE, EN_PH_*, EN_HP_CUT, EN_HP_MG, EN_BENDR, EN_MODD) */
static uint8_t *glob_of(uint32_t id)
{
    switch (id) {
    case EN_PH_RATE: return &g.ph_rate;
    case EN_PH_DEPTH: return &g.ph_depth;
    case EN_PH_FB: return &g.ph_fb;
    case EN_PH_STAGES: return &g.ph_stages;
    case EN_HP_CUT: return &g.hp_cut;
    case EN_HP_MG: return &g.hp_mg;
    case EN_BENDR: return &g.bendr;
    case EN_MODD: return &g.modd;
    default: return (uint8_t *)&g.tune;
    }
}
static void set_glob(uint32_t id, int v)
{
    uint8_t *p = glob_of(id);
    if (id == EN_TUNE ? (int8_t)*p == v : *p == v)
        return;
    *p = (uint8_t)v;
    post(EN_SET, (uint8_t)id, (int16_t)v);
    glob_dirty();
}
static void set_ph_mix(int v)
{
    g.ph_mix = (uint8_t)v;
    if (cs.ph_on)
        post(EN_SET, EN_PH_MIX, (int16_t)v);
    glob_dirty();
}
static uint8_t *echo_of(uint32_t k) { return k == 1u ? &g.ec_delay : k == 2u ? &g.ec_repeat : k == 3u ? &g.ec_balance : &g.ec_age; }
static void set_echo(uint32_t k, int v)
{
    *echo_of(k) = (uint8_t)v;
    post(EN_ECHO, (uint8_t)k, (int16_t)v);
    glob_dirty();
}
static void set_tempo(int v)
{
    g.tempo = (uint8_t)v;
    post(EN_TEMPO, 0, (int16_t)v);
    glob_dirty();
}
static void set_ext(int v)
{
    g.ext = (uint8_t)v;
    post(EN_EXT, 0, (int16_t)v);
    glob_dirty();
}
static void set_octave(int v)
{
    char t[8];
    v = v < -3 ? -3 : v > 3 ? 3 : v;
    g.oct = (int8_t)v;
    glob_dirty();
    snprintf(t, sizeof t, "%+d", v);
    say("OCTAVE", t);
}

/* ------------------------------------------------------------------ the sequencer (seq800.c) */
static void seq_rec(void)                        /* REC: a new sequence, or the end of one (saved) */
{
    post(EN_REC, 0, en_stat.rec ? 0 : 1);
    say(en_stat.rec ? "SEQUENCE" : "REC", en_stat.rec ? "ENTERED" : "play the steps");
}
static void seq_play(void)                       /* PLAY/STOP */
{
    if (en_stat.rec) {
        say("REC", "first end the entry");
        return;
    }
    if (!en_stat.steps) {
        say("NO SEQUENCE", "REC enters one");
        return;
    }
    post(EN_PLAY, 0, 0);
    if (g.ext)
        say(en_stat.armed || en_stat.playing ? "STOP" : "WAITING", en_stat.armed || en_stat.playing ? nullptr : "for START");
    else
        say(en_stat.playing ? "STOP" : "PLAY", nullptr);
}

static void seq_save(void)
{
    const uint8_t *b;
    uint32_t n = en_seq(&b);
    uint8_t buf[512];
    if (n > sizeof buf)
        n = sizeof buf;
    memcpy(buf, b, n);
    if (!n)
        buf[0] = 0xFFu;                          /* an empty sequence: one byte en_init turns away */
    if (store_save(ST_SEQ, buf, n ? n : 1u))
        say("SEQ SAVE FAILED", nullptr);
}

/* ------------------------------------------------------------------ boot, the loop's share */
static void ctl_boot(void)
{
    static rec_t r[PER];
    static uint8_t seq[512];
    int n;
    for (uint32_t b = 0; b < NSLOT / PER; b++) {
        bool ok = store_load(ST_BANK0 + b, r, sizeof r) == (int)sizeof r;
        for (uint32_t i = 0; i < PER; i++) {
            uint32_t s = b * PER + i;
            if (ok && r[i].mark == MARK)
                memcpy(progs[s], r[i].p, EN_PROG_BYTES);
            else
                en_factory(s, progs[s]);
        }
    }
    g = GLOB_DEF;
    n = store_load(ST_GLOBAL, &g, sizeof g);     /* (a save from before at and sens leaves their defaults) */
    if ((n != (int)sizeof g && n != (int)GLOB_OLD) || g.ver != GLOB_VER)
        g = GLOB_DEF;
    if (g.sens < 1u || g.sens > 9u)
        g.sens = 5u;
    touch_sensitivity(g.sens);
    g_saved = g;
    n = store_load(ST_SEQ, seq, sizeof seq);
    en_init(n > 0 ? seq : nullptr, n > 0 ? (uint32_t)n : 0u);
    send_globals();
    load_slot(g.slot);
}

static void ctl_poll(void)
{
    uint32_t now = millis();
    if (cs.was_rec && !en_stat.rec)              /* an entry ended: the sequence saved */
        seq_save();
    cs.was_rec = en_stat.rec;
    if (cs.g_due && now - cs.g_due >= P8_AUTOSAVE_MS && !en_stat.busy && !en_stat.playing && !en_stat.rec) {
        cs.g_due = 0;
        if (memcmp(&g, &g_saved, sizeof g)) {
            if (!store_save(ST_GLOBAL, &g, sizeof g))
                g_saved = g;
        }
    }
}

/* ------------------------------------------------------------------ MIDI in (seq800.c: notes, bend, the wheel) */
static void midi_msg(uint8_t st, uint8_t d1, uint8_t d2)
{
    uint8_t ty = st & 0xF0u;
    switch (st) {                                /* real time: the sequencer's EXT clock */
    case 0xF8: post(EN_CLK, 0, 0); return;
    case 0xFA: post(EN_START, 0, 0); return;
    case 0xFB: post(EN_CONT, 0, 0); return;
    case 0xFC: post(EN_STOP, 0, 0); return;
    default: break;
    }
    if (st >= 0xF0u || (g.midi_ch && (st & 15u) != g.midi_ch - 1u))
        return;
    if (ty == 0x90u && d2)
        post(EN_ON, d1, d2);
    else if (ty == 0x80u || ty == 0x90u)
        post(EN_OFF, d1, 0);
    else if (ty == 0xE0u)
        post(EN_SET, EN_BEND, (int16_t)(((int)d2 << 7 | d1) - 8192));
    else if (ty == 0xB0u && d1 == 1u)
        wheel_in = d2, wheel_post();
    else if (ty == 0xB0u && (d1 == 120u || d1 == 123u))
        post(EN_ALLOFF, 0, 0);
    else if (ty == 0xC0u)                        /* (not the FM-1's: the panel has no PRESETS encoder) */
        load_slot(d1);
}

/* the TRS jack's bytes: running status, real time between */
static void din_byte(uint8_t b)
{
    static uint8_t st, d[2], n;
    if (b >= 0xF8u) {
        midi_msg(b, 0, 0);
        return;
    }
    if (b & 0x80u) {
        st = b < 0xF0u ? b : 0;
        n = 0;
        return;
    }
    if (!st)
        return;
    d[n++] = b;
    if (n == ((st & 0xE0u) == 0xC0u ? 1u : 2u)) {
        midi_msg(st, d[0], n > 1 ? d[1] : 0);
        n = 0;
    }
}

/* ------------------------------------------------------------------ the console */
static int port_cmd(const char *cmd, const char *arg);   /* panel.h: touch, knobs */

static void status_print(void)
{
    char t[8];
    Serial.printf("program %s %s%s, saves to %s; octave %+d; voices %s\n", slot_txt(cs.slot, t), prog_name(ed),
                  cs.edited ? " (edited)" : "", slot_txt(cs.dest, t + 4), g.oct,
                  ed[EN_PAR[46].off] ? "double (4)" : "whole (8)");
    Serial.printf("phaser %s, echo %s, high-pass %s; tune %+d; MIDI channel %s%u\n", cs.ph_on ? "on" : "off",
                  cs.ec_on ? "on" : "off", cs.hp_on ? "on" : "off", g.tune, g.midi_ch ? "" : "omni ",
                  (unsigned)g.midi_ch);
    Serial.printf("sequence %u steps, %u notes; %s; tempo %u, clock %s\n", en_stat.steps, en_stat.notes,
                  en_stat.rec ? "entering" : en_stat.playing ? "playing" : en_stat.armed ? "waiting" : "stopped",
                  (unsigned)g.tempo, g.ext ? "EXT" : "INT");
    Serial.printf("held %u; CPU %u%% now, %u%% at most\n", en_stat.nheld, (unsigned)en_now_pct,
                  (unsigned)en_peak_pct);
}

static void console_line(char *line)
{
    char *cmd = strtok(line, " \t"), *arg = strtok(nullptr, "");
    if (!cmd)
        return;
    if (!strcasecmp(cmd, "help")) {
        Serial.println("status, prog N (0-127), save, factory, restore A, panic, rec, tie, rest, play, tempo N,\n"
                       "phaser, echo, hp, oct N, touch, touchlog N, touchdiag, knobs");
    } else if (!strcasecmp(cmd, "status")) {
        status_print();
    } else if (!strcasecmp(cmd, "prog") && arg) {
        load_slot((uint32_t)atoi(arg));
        status_print();
    } else if (!strcasecmp(cmd, "save")) {
        save_prog();
    } else if (!strcasecmp(cmd, "factory")) {
        factory_prog();
    } else if (!strcasecmp(cmd, "restore") && arg && (arg[0] == 'A' || arg[0] == 'a')) {
        restore_a();
    } else if (!strcasecmp(cmd, "panic")) {
        post(EN_ALLOFF, 0, 0);
    } else if (!strcasecmp(cmd, "rec")) {
        seq_rec();
    } else if (!strcasecmp(cmd, "tie")) {
        post(EN_TIE, 0, 0);
    } else if (!strcasecmp(cmd, "rest")) {
        post(EN_REST, 0, 0);
    } else if (!strcasecmp(cmd, "play")) {
        seq_play();
    } else if (!strcasecmp(cmd, "tempo") && arg) {
        int v = atoi(arg);
        set_tempo(v < 40 ? 40 : v > 240 ? 240 : v);
    } else if (!strcasecmp(cmd, "phaser")) {
        phaser(!cs.ph_on);
    } else if (!strcasecmp(cmd, "echo")) {
        echo(!cs.ec_on);
    } else if (!strcasecmp(cmd, "hp")) {
        highpass(!cs.hp_on);
    } else if (!strcasecmp(cmd, "oct") && arg) {
        set_octave(atoi(arg));
    } else if (!port_cmd(cmd, arg)) {
        Serial.printf("? %s (help)\n", cmd);
    }
}

static void console_poll(void)
{
    static char line[64];
    static uint32_t n;
    while (Serial.available()) {
        int c = Serial.read();
        if (c == '\r' || c == '\n') {
            line[n] = 0;
            if (n)
                console_line(line);
            n = 0;
        } else if (n + 1u < sizeof line) {
            line[n++] = (char)c;
        }
    }
}
