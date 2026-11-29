/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Michel Gutlich */
/* SAMSARA off the FM-1 (pico2w-panel/), from AMB-1's ports: what a port shares. The FM-1 UI's actions (ui.c)
 * without the screen, MIDI in as the panel, the serial console, the guard, autosave, and the engine's MIDI out. A
 * port's main.cpp includes this once, after its config.h, and provides port_random(); its audio sets sam_load_pct,
 * sam_peak_pct, sam_now_pct and sam_peak_ever, calls en_overload() after a block that took over 90 % of its time,
 * and renders at sam_gain_q12.
 *
 *   notes            each key adds its note to the home scale or takes it out (the root stays; 3 notes at least)
 *   program 0-3      the piece (Samsara, Maranasati, Anatta, Nirvana)
 *   CC 20-49         the parameters, in amb.h's order (P_PAD = CC 20 ... P_HATS = CC 47, P_MOOD = CC 48,
 *                    P_SPACE = CC 49), 0-127 over each range. The Tide page's four: Mood 48, Density 24, Drift 26,
 *                    Space 49
 *   CC 7             volume
 *   CC 102           >= 64 grows, < 64 rests     CC 103  freeze (>= 64 on)
 *   CC 104           the next chord              CC 105  the mode (0-127 over the eight)
 *   CC 106           save                        CC 107  the piece back to its recipe
 *   CC 120 / 123     everything quiet, now
 *   clock, start, continue, stop: the grid follows them while they keep coming
 *
 * Threads: the port's main loop is the engine's only producer of commands (en_*): every ctl_* call comes from
 * it. The render (the port's audio) runs elsewhere and only calls en_render and, from inside it, en_midi_out. */
#pragma once
#include <Arduino.h>
#include <ctype.h>
#include <strings.h>
#include "sam_port.h"

extern "C" {
#include "app.h"
}

uint32_t port_random(void);                      /* the port's: entropy for the generators */

volatile uint32_t sam_gain_q12 = (SAM_VOLUME * 4096u) / 127u;
volatile uint32_t sam_load_pct, sam_peak_pct, sam_now_pct, sam_peak_ever;

/* the engine's MIDI out, from the render: through a ring to the main loop, which sends it */
#define MQ 64u
static volatile uint32_t mq[MQ], mq_w, mq_r;
extern "C" void en_midi_out(uint32_t st, uint32_t d1, uint32_t d2)
{
    uint32_t w = mq_w;
    if (w - mq_r >= MQ)
        return;
    mq[w % MQ] = st | d1 << 8 | d2 << 16;
    __asm__ volatile("" ::: "memory");
    mq_w = w + 1;
}
static int ctl_midi_out(uint8_t *st, uint8_t *d1, uint8_t *d2, int *len)   /* the next message out, if any */
{
    uint32_t r = mq_r, m;
    if (r == mq_w)
        return 0;
    m = mq[r % MQ];
    __asm__ volatile("" ::: "memory");
    mq_r = r + 1;
    *st = (uint8_t)m;
    *d1 = (uint8_t)(m >> 8);
    *d2 = (uint8_t)(m >> 16);
    *len = *st >= 0xF0u ? 1 : (*st & 0xE0u) == 0xC0u ? 2 : 3;
    return 1;
}

static uint8_t dirty;
static uint32_t changed_t;

#ifdef CTL_SAY_HOOK
static void port_say(const char *a, const char *b);   /* the port's: a screen shows the message too */
#endif
static void say(const char *a, const char *b = nullptr)
{
#ifdef CTL_SAY_HOOK
    port_say(a, b);
#endif
    Serial.print(a);
    if (b) {
        Serial.print(' ');
        Serial.print(b);
    }
    Serial.println();
}

static void mark_dirty(void)
{
    dirty = 1;
    changed_t = millis();
}

/* ------------------------------------------------- the FM-1 UI's actions (ui.c), without the screen */
static int pool_count(uint32_t p)
{
    int n = 0;
    for (int i = 0; i < 12; i++)
        n += (int)(p >> i & 1u);
    return n;
}

static void set_mode(int m)
{
    m = (m % EN_NMODES + EN_NMODES) % EN_NMODES;
    proj.par[P_MODE] = (int16_t)m;
    proj.pool = EN_MODE_POOL[m];
    en_set(P_MODE, m);
    en_pool(proj.pool);
    say("MODE", EN_MODE_NAME[m]);
    mark_dirty();
}

static void param_set(int k, int v)
{
    const en_param_t *p = en_param_info(k);
    char t[16];
    if (k == P_MODE) {
        set_mode(v);
        return;
    }
    v = v < p->lo ? p->lo : v > p->hi ? p->hi : v;
    if (v == proj.par[k])
        return;
    proj.par[k] = (int16_t)v;
    en_set(k, v);
    en_param_text(k, v, t);
    say(p->name, t);
    mark_dirty();
}

static void toggle_note(int pc)
{
    int rel = (pc - proj.par[P_ROOT] + 12) % 12;
    uint32_t p = proj.pool ^ (1u << rel);
    if (rel == 0) {
        say("THE ROOT STAYS");
        return;
    }
    if (pool_count(p) < 3) {
        say("3 NOTES AT LEAST");
        return;
    }
    proj.pool = (uint16_t)p;
    en_pool(p);
    say(p >> rel & 1u ? "ADDED" : "REMOVED", EN_NOTE_NAME[pc]);
    mark_dirty();
}

static void set_piece(int i)
{
    project_piece(i);
    project_apply();
    en_seed(port_random());
    en_regrow();
    say("PIECE", piece_name(proj.piece));
    mark_dirty();
}

static void grow(int on)
{
    if (on == (int)en_playing)
        return;
    if (on) {
        en_seed(port_random());
        en_play(1);
        say("GROWING");
    } else {
        en_play(0);
        say("RESTING");
    }
}

static void save(void)
{
    if (project_save() == 0) {
        dirty = 0;
        say("SAVED");
    } else {
        say("NOT SAVED", "FLASH ERROR");
    }
}

static void reset_piece(void)
{
    project_piece_reset();
    project_apply();
    en_regrow();
    say("RESET", piece_name(proj.piece));
    mark_dirty();
}

/* ------------------------------------------------------------------ MIDI in (USB or a jack) */
static void midi_msg(uint8_t st, uint8_t d1, uint8_t d2)
{
    if (st >= 0xF8u) {
        if (st == 0xF8u || st == 0xFAu || st == 0xFBu || st == 0xFCu)
            en_clock(st == 0xF8u ? EN_CLK_TICK : st == 0xFAu ? EN_CLK_START : st == 0xFBu ? EN_CLK_CONTINUE : EN_CLK_STOP);
        return;
    }
    if (st < 0x80u || st >= 0xF0u)
        return;
    if (SAM_MIDI_CHANNEL && (int)(st & 0x0Fu) != SAM_MIDI_CHANNEL - 1)
        return;
    switch (st & 0xF0u) {
    case 0x90:
        if (d2)
            toggle_note(d1 % 12);
        break;
    case 0xC0: set_piece(d1 % NPIECES); break;
    case 0xB0:
        if (d1 >= 20 && d1 < 20 + P_NPARAMS) {
            const en_param_t *p = en_param_info(d1 - 20);
            param_set(d1 - 20, p->lo + (d2 * (p->hi - p->lo) + 63) / 127);
        } else if (d1 == 7) {
            sam_gain_q12 = (uint32_t)d2 * 4096u / 127u;
        } else if (d1 == 102) {
            grow(d2 >= 64);
        } else if (d1 == 103) {
            if ((d2 >= 64) != (int)en_frozen) {
                en_freeze(d2 >= 64);
                say("FREEZE", d2 >= 64 ? "ON" : "OFF");
            }
        } else if (d1 == 104 && d2) {
            en_next();
            say("NEXT CHORD", en_playing ? "ON THE BAR" : nullptr);
        } else if (d1 == 105) {
            if ((int)(d2 * EN_NMODES / 128) != proj.par[P_MODE])
                set_mode(d2 * EN_NMODES / 128);
        } else if (d1 == 106 && d2) {
            save();
        } else if (d1 == 107 && d2) {
            reset_piece();
        } else if (d1 == 120 || d1 == 123) {
            en_panic();
        }
        break;
    default: break;
    }
}


/* a DIN / TRS jack's bytes to messages: running status, real time between a message's bytes */
[[maybe_unused]] static void ctl_din_byte(uint8_t b)   /* (unused in a build with no jack) */
{
    static uint8_t run, d[2], n;
    if (b >= 0xF8u) {
        midi_msg(b, 0, 0);
    } else if (b & 0x80u) {
        run = b < 0xF0u ? b : 0;
        n = 0;
    } else if (run) {
        uint8_t need = (run & 0xE0u) == 0xC0u ? 1 : 2;
        d[n++] = b;
        if (n == need) {
            midi_msg(run, d[0], need == 2 ? d[1] : 0);
            n = 0;
        }
    }
}

/* ------------------------------------------------------------ the console */
static void status(void)
{
    int pcs[5] = {en_chord_root, en_chord[0] % 12, en_chord[1] % 12, en_chord[2] % 12, en_chord[3] % 12};
    char chord[16];
    char field[16];
    Serial.printf("SAMSARA %s  %s  home %s %s  now %s  %s%s%s  chord %s  tempo %d\n", EN_VERSION,
                  piece_name(proj.piece), EN_NOTE_NAME[proj.par[P_ROOT]],
                  proj.pool == EN_MODE_POOL[proj.par[P_MODE]] ? EN_MODE_NAME[proj.par[P_MODE]] : "Custom",
                  en_field_name(field), en_playing ? "growing" : "resting", en_frozen ? ", frozen" : "",
                  proj.par[P_DRIFT] <= 0 ? ", hold" : "", en_chord_name(pcs, 5, chord), proj.par[P_TEMPO]);
    Serial.printf("cpu %u%% now, %u%% (peak %u%%) over the last second, %u%% at most since switching on; guard %u\n",
                  (unsigned)sam_now_pct, (unsigned)sam_load_pct, (unsigned)sam_peak_pct, (unsigned)sam_peak_ever,
                  (unsigned)en_shed);
    Serial.printf("tide %d dB  weather: density %d, bright %d (-100..100)  tone %s\n", (int)en_cond[CD_EBB],
                  (int)(en_arc * 100.0f), (int)(en_cond[CD_BRIGHT] * 100.0f / 1.2f), en_tone_word());
    Serial.print("home scale:");
    for (int i = 0; i < 12; i++)
        if (proj.pool >> i & 1u)
            Serial.printf(" %s", EN_NOTE_NAME[(i + proj.par[P_ROOT]) % 12]);
    Serial.println();
}

static void params(void)
{
    char t[16];
    for (int i = 0; i < P_NPARAMS; i++) {
        en_param_text(i, proj.par[i], t);
        Serial.printf("  CC %2d  %-10s %s\n", 20 + i, en_param_info(i)->name, t);
    Serial.println("  (Pulse is the Ground's level; Hits, Swing and Hats are not used)");
    }
}

static void help(void)
{
    Serial.println("status | params | play | rest | freeze | next | save | reset | panic\n"
                   "piece N (0-3) | mode N (0-7) | note C# (in / out of the scale) | vol N (0-127)\n"
                   "set NAME V   e.g. set mood 20, set drift 0 (hold), set \"echo time\" 2, set 4 80 (by number)");
    for (int i = 0; i < NPIECES; i++)
        Serial.printf("  piece %d: %s\n", i, piece_name(i));
}

static int note_pc(const char *s)
{
    for (int i = 0; i < 12; i++)
        if (!strcasecmp(s, EN_NOTE_NAME[i]))
            return i;
    static const char *const SHARP[12] = {"", "Db", "", "D#", "", "", "Gb", "", "G#", "", "A#", ""};
    for (int i = 0; i < 12; i++)
        if (SHARP[i][0] && !strcasecmp(s, SHARP[i]))
            return i;
    return isdigit((unsigned char)s[0]) ? atoi(s) % 12 : -1;
}

#ifdef CTL_PORT_CMD
static int port_cmd(const char *cmd, const char *arg);   /* 1: the port took it */
#endif
static void command(char *line)
{
    char *cmd = strtok(line, " \t"), *a, *rest;
    if (!cmd)
        return;
    a = strtok(nullptr, "");
    rest = a;
    if (!strcasecmp(cmd, "help") || !strcmp(cmd, "?")) help();
    else if (!strcasecmp(cmd, "status")) status();
    else if (!strcasecmp(cmd, "params")) params();
    else if (!strcasecmp(cmd, "play")) grow(1);
    else if (!strcasecmp(cmd, "rest")) grow(0);
    else if (!strcasecmp(cmd, "freeze")) { say("FREEZE", en_frozen ? "OFF" : "ON"); en_freeze(!en_frozen); }
    else if (!strcasecmp(cmd, "next")) { en_next(); say("NEXT CHORD"); }
    else if (!strcasecmp(cmd, "save")) save();
    else if (!strcasecmp(cmd, "reset")) reset_piece();
    else if (!strcasecmp(cmd, "panic")) en_panic();
    else if (!strcasecmp(cmd, "piece") && a) set_piece(atoi(a));
    else if (!strcasecmp(cmd, "mode") && a) set_mode(atoi(a));
    else if (!strcasecmp(cmd, "vol") && a) sam_gain_q12 = (uint32_t)constrain(atoi(a), 0, 127) * 4096u / 127u;
    else if (!strcasecmp(cmd, "note") && a) {
        int pc = note_pc(a);
        if (pc >= 0)
            toggle_note(pc);
        else
            say("NO SUCH NOTE", a);
    } else if (!strcasecmp(cmd, "set") && rest) {
        /* the name (quoted if it has a space) or the number, then the value */
        char name[16];
        int k = -1, n = 0;
        while (*rest == ' ')
            rest++;
        if (*rest == '"') {
            rest++;
            while (*rest && *rest != '"' && n < 15)
                name[n++] = *rest++;
            if (*rest == '"')
                rest++;
        } else {
            while (*rest && *rest != ' ' && n < 15)
                name[n++] = *rest++;
        }
        name[n] = 0;
        if (isdigit((unsigned char)name[0]))
            k = atoi(name);
        else
            for (int i = 0; i < P_NPARAMS; i++)
                if (!strcasecmp(name, en_param_info(i)->name))
                    k = i;
        if (k < 0 || k >= P_NPARAMS || !*rest)
            say("SET WHAT?", "(params lists them)");
        else
            param_set(k, atoi(rest));
    }
#ifdef CTL_PORT_CMD
    else if (port_cmd(cmd, a)) {                 /* the port's own commands */
    }
#endif
    else {
        say("?", "(help)");
    }
}

static void console(void)
{
    static char line[64];
    static uint8_t n;
    while (Serial.available()) {
        char c = (char)Serial.read();
        if (c == '\r' || c == '\n') {
            line[n] = 0;
            if (n)
                command(line);
            n = 0;
        } else if (n < sizeof line - 1) {
            line[n++] = c;
        }
    }
}

/* ------------------------------------------------------------------ boot, loop */
static void ctl_boot(void)                       /* as the FM-1 (app_init, ui_init): it grows from the start */
{
    en_init();
    project_load();                              /* the saved project, or the recipes */
    project_apply();
    en_seed(port_random());
    en_play(1);
}

static void ctl_poll(void)                       /* the console, the guard, autosave; every pass of the main loop */
{
    static uint8_t shown;
    static uint32_t guard_t;
    console();
    if (millis() - guard_t >= 20u) {             /* the guard (amb.h en_load), as the FM-1's frame tells it */
        guard_t = millis();
        en_load(sam_now_pct, guard_t);
    }
    /* as the FM-1's: resting, quiet a while, the pad faded (a flash write stops the audio for a moment) */
    if (dirty && !en_playing && en_pad_level <= 0.01f && millis() - changed_t > SAM_AUTOSAVE_MS)
        save();
    if (!shown && millis() > 3000u) {            /* once a host has had time to open the port */
        shown = 1;
        status();
        say("help: the commands");
    }
}
