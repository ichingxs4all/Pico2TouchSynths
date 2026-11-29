/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Michel Gutlich */
/* AMB-1 on the ESP32-S3: the same instrument (app/dsp/amb.c) and the same pieces (app/project.c) as on the
 * FM-1, on an I2S DAC, tended over MIDI (USB, and a DIN/TRS jack if wired) or the serial console. No screen
 * and no panel: the FM-1's keys, buttons and knobs become notes and CCs (ports/control.h, README.md).
 * This file is the S3's part: USB MIDI, the UART, boot. */
#include <Arduino.h>
#include <USB.h>
#include <USBMIDI.h>
#include "config.h"
#include "audio.h"
#include "control.h"

USBMIDI usb_midi("AMB-1");

uint32_t port_random(void) { return esp_random(); }

static void midi_in(void)
{
    midiEventPacket_t pk;
    while (usb_midi.readPacket(&pk))
        midi_msg(pk.byte1, pk.byte2, pk.byte3);
#if AMB_MIDI_RX >= 0
    while (AMB_MIDI_UART.available())
        ctl_din_byte((uint8_t)AMB_MIDI_UART.read());
#endif
}

static void midi_out(void)                       /* the engine's (clock, and notes when MIDI out is on) */
{
    uint8_t st, d1, d2;
    int len;
    while (ctl_midi_out(&st, &d1, &d2, &len)) {
        midiEventPacket_t pk = {(uint8_t)(st >= 0xF0u ? 0x0Fu : st >> 4), st, d1, d2};
        usb_midi.writePacket(&pk);
#if AMB_MIDI_TX >= 0
        uint8_t b[3] = {st, d1, d2};
        AMB_MIDI_UART.write(b, len);
#endif
    }
}

extern "C" void amb_fatal(const char *why)
{
    for (;;) {
        Serial.print("AMB-1: ");
        Serial.println(why);
        delay(2000);
    }
}

void setup()
{
    USB.productName("AMB-1");
    USB.manufacturerName("AMB-1");
    usb_midi.begin();
    USB.begin();
    Serial.begin(115200);
#if AMB_MIDI_RX >= 0 || AMB_MIDI_TX >= 0
    AMB_MIDI_UART.begin(31250, SERIAL_8N1, AMB_MIDI_RX, AMB_MIDI_TX);
#endif
    ctl_boot();
    audio_begin();
}

void loop()
{
    midi_in();
    midi_out();
    ctl_poll();
    delay(1);
}
