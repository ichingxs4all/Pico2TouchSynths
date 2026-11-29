/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Michel Gutlich */
/* SAMSARA on a Pico 2 W panel: the same instrument (app/dsp/amb.c) and pieces (app/project.c) as on the FM-1, on
 * an I2S DAC, played from its own screen, knobs, button and touch pads (panel.h), and over MIDI (USB, and a TRS
 * jack on UART0) or the serial console (USB). The MIDI chart and the console are ports/control.h's. This file is
 * core 0's part: USB MIDI, the UART, the panel, boot. Core 1 renders (audio.cpp). The radio is not used. */
#include <Arduino.h>
#include <Adafruit_TinyUSB.h>
#include "config.h"
#define CTL_SAY_HOOK 1                           /* control.h's messages go to the screen too */
#define CTL_PORT_CMD 1                           /* and the console takes "touch" and "knobs" */
#include "control.h"
#include "panel.h"

extern volatile uint8_t sam_ready;               /* audio.cpp: core 1 waits for it */

Adafruit_USBD_MIDI usb_midi;

uint32_t port_random(void) { return rp2040.hwrand32(); }

static void midi_in(void)
{
    uint8_t pk[4];
    while (usb_midi.readPacket(pk))
        midi_msg(pk[1], pk[2], pk[3]);
#if SAM_MIDI_RX >= 0
    while (SAM_MIDI_UART.available())
        ctl_din_byte((uint8_t)SAM_MIDI_UART.read());
#endif
}

static void midi_out(void)                       /* the engine's (clock, and notes when MIDI out is on) */
{
    uint8_t st, d1, d2;
    int len;
    while (ctl_midi_out(&st, &d1, &d2, &len)) {
        uint8_t pk[4] = {(uint8_t)(st >= 0xF0u ? 0x0Fu : st >> 4), st, d1, d2};
        if (TinyUSBDevice.mounted())
            usb_midi.writePacket(pk);
#if SAM_MIDI_TX >= 0
        uint8_t b[3] = {st, d1, d2};
        SAM_MIDI_UART.write(b, (size_t)len);
#endif
    }
}

void setup()
{
    if (!TinyUSBDevice.isInitialized())
        TinyUSBDevice.begin(0);
    TinyUSBDevice.setManufacturerDescriptor("SAMSARA");
    TinyUSBDevice.setProductDescriptor("SAMSARA");
    usb_midi.setStringDescriptor("SAMSARA");
    usb_midi.begin();
    Serial.begin(115200);
    if (TinyUSBDevice.mounted()) {               /* enumerated before MIDI was there: again, with it */
        TinyUSBDevice.detach();
        delay(10);
        TinyUSBDevice.attach();
    }
#if SAM_MIDI_TX >= 0
    SAM_MIDI_UART.setTX(SAM_MIDI_TX);
#endif
#if SAM_MIDI_RX >= 0
    SAM_MIDI_UART.setRX(SAM_MIDI_RX);
#endif
#if SAM_MIDI_RX >= 0 || SAM_MIDI_TX >= 0
    SAM_MIDI_UART.begin(31250);
#endif
#if SAM_MIDI_RX >= 0
    gpio_pull_up(SAM_MIDI_RX);                   /* an unwired jack: idle, not noise */
#endif
    panel_begin();                               /* the screen, the knobs (the volume), the pads at rest */
    ctl_boot();
    sam_ready = 1;                               /* core 1 starts the audio */
}

void loop()
{
#ifdef TINYUSB_NEED_POLLING_TASK
    TinyUSBDevice.task();
#endif
    midi_in();
    midi_out();
    ctl_poll();
    panel_poll();
}
