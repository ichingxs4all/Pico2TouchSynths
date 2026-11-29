/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Michel Gutlich */
/* Niagara Drift on a Pico 2 W panel: the FM-1's engine (engine.c) and app (app.c) on an I2S DAC, played from its touch
 * pads, knobs and button (panel.h), over MIDI (USB, and a TRS jack on UART0) or from the serial console (USB). This
 * file is core 0's part: USB MIDI, the UART, the console, boot. Core 1 renders (audio.cpp). The radio is not used. */
#include <Arduino.h>
#include <Adafruit_TinyUSB.h>
#include "config.h"
#include "nd_app.h"

extern volatile uint8_t nd_ready;                /* audio.cpp: core 1 waits for it */
extern volatile uint32_t nd_peak_pct;
extern "C" {
extern volatile uint32_t nd_now_pct, nd_late;
uint32_t nd_millis(void) { return millis(); }
uint32_t nd_micros(void) { return micros(); }
}

#include "panel.h"

Adafruit_USBD_MIDI usb_midi;

/* Notes (channel 1 drone I, 2 drone II), clock and Start go to the FM-1's own MIDI code. The panel adds: program 0-15
 * a Preset, CC 7 the volume, CC 102 play (>= 64) / stop, CC 120 silence now, CC 123 stop. */
static void midi_packet(const uint8_t *pk)
{
    uint8_t st = pk[1], d1 = pk[2] & 127u, d2 = pk[3] & 127u;
    if ((st & 0xF0u) == 0xC0u)
        (void)nd_preset(d1);
    else if ((st & 0xF0u) == 0xB0u) {
        if (d1 == 7)
            nd_master = master_of(d2 * 1023 / 127);
        else if (d1 == 102)
            nd_play(d2 >= 64);
        else if (d1 == 120) {
            nd_play(0);
            dr_panic();
        } else if (d1 == 123)
            nd_play(0);
    } else
        nd_midi_packet(pk, micros());
}

static void din_byte(uint8_t b)                  /* running status; real time between a message's bytes */
{
    static uint8_t run, d[2], n;
    if (b >= 0xF8u) {
        const uint8_t pk[4] = {0x0F, b, 0, 0};
        midi_packet(pk);
    } else if (b & 0x80u) {
        run = b < 0xF0u ? b : 0;
        n = 0;
    } else if (run) {
        uint8_t need = (run & 0xE0u) == 0xC0u ? 1 : 2;
        d[n++] = b;
        if (n == need) {
            const uint8_t pk[4] = {(uint8_t)(run >> 4), run, d[0], (uint8_t)(need == 2 ? d[1] : 0)};
            midi_packet(pk);
            n = 0;
        }
    }
}

static void midi_in(void)
{
    uint8_t pk[4];
    while (usb_midi.readPacket(pk))
        if ((pk[0] & 15u) >= 8u)                 /* channel messages and single bytes (real time) */
            midi_packet(pk);
#if ND_MIDI_RX >= 0
    while (ND_MIDI_UART.available())
        din_byte((uint8_t)ND_MIDI_UART.read());
#endif
}

/* ------------------------------------------------------------------ the console */
static void status(void)
{
    char t[32];
    nd_where(t, sizeof t);
    Serial.printf("NIAGARA DRIFT  %s  %s%s  bank %s  loop %s\n", t, nd_playing() ? "playing" : "stopped",
                  nd_dirty() ? ", not saved" : "", nd_bank_name(nd_bank_at()),
                  nd_loop_state() == 2 ? "playing" : nd_loop_state() ? "recording" : "off");
    Serial.printf("cpu %u%% now, %u%% at most since switching on, %u late blocks; clock %d BPM\n", (unsigned)nd_now_pct,
                  (unsigned)nd_peak_pct, (unsigned)nd_late, nd_clock_bpm());
}

static void command(char *line)
{
    char *cmd = strtok(line, " \t"), *a = strtok(nullptr, " \t"), *b = strtok(nullptr, " \t");
    if (!cmd)
        return;
    if (!strcasecmp(cmd, "status")) status();
    else if (!strcasecmp(cmd, "play")) nd_play(1);
    else if (!strcasecmp(cmd, "stop")) nd_play(0);
    else if (!strcasecmp(cmd, "panic")) { nd_play(0); dr_panic(); }
    else if (!strcasecmp(cmd, "save")) nd_save();
    else if (!strcasecmp(cmd, "undo")) nd_undo();
    else if (!strcasecmp(cmd, "loop")) nd_loop();
    else if (!strcasecmp(cmd, "preset") && a) (void)nd_preset(atoi(a) - 1);
    else if (!strcasecmp(cmd, "bank") && a) nd_bank_to(atoi(a) - 1);
    else if (!strcasecmp(cmd, "store") && a && atoi(a) >= 1 && atoi(a) <= 8) nd_store(atoi(a) - 1);
    else if (!strcasecmp(cmd, "gesture") && a && b) nd_gesture(atoi(a) - 1, atoi(b));
    else if (!strcasecmp(cmd, "note") && a && b) nd_note(atoi(a) == 2, atoi(b) & 127);
    else if (!strcasecmp(cmd, "vol") && a) nd_master = master_of(constrain(atoi(a), 0, 127) * 1023 / 127);
    else if (!strcasecmp(cmd, "set") && a && b && isdigit((unsigned char)*a) && atoi(a) < DR_NPARAMS) nd_par_set(atoi(a), atoi(b));
    else if (!strcasecmp(cmd, "peakreset")) { nd_peak_pct = 0; nd_late = 0; }
    else if (!strcasecmp(cmd, "params")) {
        for (int i = 0; i < DR_NPARAMS; i++) {
            char t[16];
            dr_param_text(i, nd_par(i), t);
            Serial.printf("  %3d  %s%-12s %s\n", i, i < GP_N ? "I " : i < P_XMOD ? "II " : "", dr_param_info(i)->name, t);
        }
    } else if (!panel_cmd(cmd, a))
        Serial.println("status | play | stop | panic | save | undo | loop | preset 1-16 | bank 1-8 | store 1-8 |\n"
                       "gesture 1-8 0/1 | note 1/2 N | vol 0-127 | params | set N V | peakreset |\n"
                       "touch | touchlog N | touchdiag | knobs");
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
void setup()
{
    if (!TinyUSBDevice.isInitialized())
        TinyUSBDevice.begin(0);
    TinyUSBDevice.setManufacturerDescriptor("Niagara Drift");
    TinyUSBDevice.setProductDescriptor("Niagara Drift Pico");
    usb_midi.setStringDescriptor("Niagara Drift");
    usb_midi.begin();
    Serial.begin(115200);
    if (TinyUSBDevice.mounted()) {               /* enumerated before MIDI was there: again, with it */
        TinyUSBDevice.detach();
        delay(10);
        TinyUSBDevice.attach();
    }
#if ND_MIDI_TX >= 0
    ND_MIDI_UART.setTX(ND_MIDI_TX);
#endif
#if ND_MIDI_RX >= 0
    ND_MIDI_UART.setRX(ND_MIDI_RX);
#endif
#if ND_MIDI_RX >= 0 || ND_MIDI_TX >= 0
    ND_MIDI_UART.begin(31250);
#endif
#if ND_MIDI_RX >= 0
    gpio_pull_up(ND_MIDI_RX);                    /* an unwired jack: idle, not noise */
#endif
    panel_begin();                               /* the screen, the knobs (the volume), the pads at rest */
    nd_boot();
    panel_settings();                            /* the panel's own, saved beside the project */
    nd_ready = 1;                                /* core 1 starts the audio */
}

void loop()
{
    static uint32_t last_frame, last_in;
    uint32_t now;
#ifdef TINYUSB_NEED_POLLING_TASK
    TinyUSBDevice.task();
#endif
    midi_in();
    console();
    panel_poll();
    now = millis();
    if (now - last_frame >= 16u) {               /* as the FM-1's loop: a frame, and the input in between */
        last_frame = last_in = now;
        nd_frame();
    } else if (now != last_in) {
        last_in = now;
        nd_input();
    }
}
