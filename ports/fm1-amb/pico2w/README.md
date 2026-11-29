# AMB-1 on the Raspberry Pi Pico 2 W

The same instrument as on the FM-1, running on a Pico 2 W (RP2350): `app/dsp/amb.c` (the engine) and
`app/project.c` (the eight pieces, each kept as you leave it) are compiled unchanged. Audio goes out through an
I2S DAC. You tend it over USB MIDI, a DIN/TRS MIDI jack or the serial console. The MIDI chart and console commands
are the same as the [ESP32-S3 port's](../esp32s3/README.md#midi); the two ports share that code
(`ports/control.h`).

Unlike the S3, the Pico needs no external RAM: all ~290 KB of the engine's buffers fit in the RP2350's 520 KB.
A plain Pico 2 works too (`FQBN=rp2040:rp2040:rpipico2:arch=arm,usbstack=tinyusb,freq=200`); the radio isn't used.

## Wiring

**I2S DAC** (PCM5102A-style). The Pico's I2S runs on a PIO, so LRCK is always the pin after BCK:

| DAC | Pico 2 W |
| --- | --- |
| BCK | GP20 (pin 26) |
| LRCK / LCK | GP21 (pin 27) |
| DIN | GP22 (pin 29) |
| SCK, FMT, FLT, DEMP | GND |
| XSMT | 3V3 (unmuted) |
| VIN, GND | VBUS (5 V) or 3V3(OUT), GND |

**DIN / TRS MIDI** on UART0, 31250 baud. It's on by default; RX has a pull-up, so it stays quiet if nothing is wired:

| Jack | Wiring |
| --- | --- |
| MIDI in | DIN pin 4 → 220 Ω → optocoupler (6N138 / H11L1 / PC900) LED anode; DIN pin 5 → LED cathode; a 1N4148 across the LED, reversed. The optocoupler's output, pulled up to 3V3 (470 Ω–10 kΩ), → **GP1 (pin 2)** |
| MIDI out | 3V3 → 33 Ω → DIN pin 4; **GP0 (pin 1)** → 10 Ω → DIN pin 5; DIN pin 2 → GND |

For a 3.5 mm TRS jack, type A: DIN pin 4 = ring, pin 5 = tip, pin 2 = sleeve.

All of this is set in [`amb1/config.h`](amb1/config.h), and any of it can be overridden for a build with `DEFINES`.

## Build and flash

Needs `arduino-cli` with Earle Philhower's arduino-pico core (`rp2040:rp2040`, 5.x or later for the RP2350), and
fm1-base in `base/` (`git submodule update --init`) or anywhere else with `FM1_BASE=`.

```sh
pico2w/build.sh                              # pico2w/build/amb1.ino.uf2
```

To flash: hold BOOTSEL while plugging the Pico in, then drag `pico2w/build/amb1.ino.uf2` onto the RP2350 drive. Or,
once AMB-1 is running, `pico2w/build.sh --upload -p /dev/cu.usbmodem1101`.

It shows up as a USB MIDI device called AMB-1 plus a serial port. It starts growing as soon as it boots.

## Speed

The engine is heavy for a microcontroller: four pad voices, six FM bells, the pulse, a tape echo and a plate reverb,
at 44.1 kHz. The build runs the RP2350 at **200 MHz**, the speed Raspberry Pi rates it for. Type `status` in the
console to see the render's load (average and peak, as a share of each block's time). If the peak gets near 100%
(you'd hear clicks), build faster:

```sh
FREQ=250 pico2w/build.sh                     # or 300
```

Keep the ARM cores (`arch=arm`): the RP2350's RISC-V cores have no FPU, and the engine is all float.

The engine runs from flash, through the RP2350's 16 KB cache. If the load is high even at 300 MHz, the next step
would be to move the render's hot functions into RAM.

## Saving

Saving uses the same project as the FM-1, stored in a 4 KB sector at the end of the flash (the core's EEPROM). It
saves when asked (CC 106 or `save`), and otherwise by itself 4 s after a change, but only while resting. Writing
flash stops core 1 (the audio) for a moment, so it never saves on its own while the garden plays. The 46 ms of I2S
buffering may ride out a save asked for mid-play, but it may also click.

## How it runs

- `amb1/engine.c` includes `app/dsp/amb.c` at -O2, with plain static buffers (no engine changes for this port).
- `amb1/audio.cpp`, on core 1: renders 256-frame blocks and writes them to I2S on a PIO at 44.1 kHz, as 24-bit audio
  in 32-bit slots. It starts once core 0 has the engine and the project up.
- `amb1/main.cpp`, on core 0: USB MIDI (Adafruit TinyUSB), the UART and boot, around `ports/control.h`. That's the
  engine's only command producer, as the FM-1's main loop is.
- `amb1/storage.cpp` and `ports/shim/plat.h`: fm1-base's store on the flash, so `app/project.c` builds unchanged.

Not ported: the screen, the help cards, the screen reader, the LEDs, USB audio, the FM-1's update and rescue paths,
and anything wireless (Bluetooth MIDI would be the natural next step).
