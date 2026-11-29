/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Michel Gutlich */
/* FM1-800 on a Pico 2 W panel: the same Poly-800, tape echo and sequencer as on the FM-1 (engine.c), on an I2S DAC,
 * played from its touch pads, knobs and button (panel.h), over MIDI (USB, and a TRS jack on UART0) or from the
 * serial console (USB). This file is core 0's part: USB MIDI, the UART, the console, the panel, boot. Core 1 renders
 * (audio.cpp). The radio is not used. */
#include <Arduino.h>
#include <Adafruit_TinyUSB.h>
#include "config.h"

extern volatile uint8_t p8_ready;                /* audio.cpp: core 1 waits for it */
extern volatile uint32_t p8_gain_q12;

#include "control.h"
#include "panel.h"

Adafruit_USBD_MIDI usb_midi;

static void midi_send(uint8_t st, uint8_t d1, uint8_t d2)
{
    uint8_t pk[4] = {(uint8_t)(st >> 4), st, d1, d2};
    if (TinyUSBDevice.mounted())
        usb_midi.writePacket(pk);
#if P8_MIDI_TX >= 0
    uint8_t b[3] = {st, d1, d2};
    P8_MIDI_UART.write(b, (st & 0xE0u) == 0xC0u ? 2 : 3);   /* (a program or pressure: one data byte) */
#endif
}

static void midi_in(void)
{
    uint8_t pk[4];
    while (usb_midi.readPacket(pk))
        if ((pk[0] & 15u) >= 8u || (pk[0] & 15u) == 0x0Fu)   /* channel messages and single bytes (real time) */
            midi_msg(pk[1], pk[2], pk[3]);
#if P8_MIDI_RX >= 0
    while (P8_MIDI_UART.available())
        din_byte((uint8_t)P8_MIDI_UART.read());
#endif
}

void setup()
{
    if (!TinyUSBDevice.isInitialized())
        TinyUSBDevice.begin(0);
    TinyUSBDevice.setManufacturerDescriptor("FM1-800");
    TinyUSBDevice.setProductDescriptor("FM1-800 Pico");
    usb_midi.setStringDescriptor("FM1-800");
    usb_midi.begin();
    Serial.begin(115200);
    if (TinyUSBDevice.mounted()) {               /* enumerated before MIDI was there: again, with it */
        TinyUSBDevice.detach();
        delay(10);
        TinyUSBDevice.attach();
    }
#if P8_MIDI_TX >= 0
    P8_MIDI_UART.setTX(P8_MIDI_TX);
#endif
#if P8_MIDI_RX >= 0
    P8_MIDI_UART.setRX(P8_MIDI_RX);
#endif
#if P8_MIDI_RX >= 0 || P8_MIDI_TX >= 0
    P8_MIDI_UART.begin(31250);
#endif
#if P8_MIDI_RX >= 0
    gpio_pull_up(P8_MIDI_RX);                    /* an unwired jack: idle, not noise */
#endif
    panel_begin();                               /* the screen, the knobs (the volume), the pads at rest */
    ctl_boot();                                  /* the programs, the settings and the sequence from the flash */
    p8_ready = 1;                                /* core 1 starts the audio */
}

void loop()
{
#ifdef TINYUSB_NEED_POLLING_TASK
    TinyUSBDevice.task();
#endif
    midi_in();
    console_poll();
    ctl_poll();
    panel_poll();
}
