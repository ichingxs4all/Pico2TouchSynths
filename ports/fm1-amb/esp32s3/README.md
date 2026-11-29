# AMB-1 on the ESP32-S3

The same instrument as on the FM-1, running on an ESP32-S3: `app/dsp/amb.c` (the engine) and `app/project.c` (the
eight pieces, each kept as you leave it) are compiled unchanged. The audio goes out through an I2S DAC. There's no
screen or panel: you tend it over MIDI (USB, plus an optional DIN/TRS jack) or from a serial console.

## Hardware

- An ESP32-S3 board **with PSRAM** (the 124 KB tape loop lives there), e.g. an ESP32-S3-DevKitC-1 N8R8 / N16R8.
- A PCM5102A-style I2S DAC (the common purple boards):

| DAC | ESP32-S3 |
| --- | --- |
| BCK | GPIO 5 |
| LRCK / LCK | GPIO 6 |
| DIN | GPIO 7 |
| SCK | GND (the DAC makes its own clock) |
| FMT, FLT, DEMP | GND |
| XSMT | 3V3 (unmuted) |
| VIN, GND | 5V / 3V3, GND |

The pins, the MIDI channel, the boot volume and the DIN MIDI UART are all set in [`amb1/config.h`](amb1/config.h);
the N16R8 build overrides the MIDI ones (below).

## Build and flash

Needs `arduino-cli` with the esp32 core 3.x (`arduino-cli core install esp32:esp32`) and fm1-base in `base/`
(`git submodule update --init`), or anywhere else with `FM1_BASE=`. It only uses fm1-base's `include/fastmath.h`.

There are two builds:

| Script | Board | MIDI | Files |
| --- | --- | --- | --- |
| `esp32s3/build.sh` | any ESP32-S3 with octal PSRAM (4 MB flash layout) | USB only | `esp32s3/build/generic/` |
| `esp32s3/build-n16r8.sh` | ESP32-S3 **N16R8** (16 MB flash, 8 MB octal PSRAM) | USB, plus DIN/TRS MIDI on the board's **TX / RX** pins | `esp32s3/build/n16r8/` |

```sh
esp32s3/build-n16r8.sh                                   # esp32s3/build/n16r8/amb1.ino.bin
esp32s3/build-n16r8.sh --upload -p /dev/cu.usbmodem1101  # build and flash (hold BOOT, tap RESET first if needed)
```

`amb1.ino.merged.bin` in each folder is the whole image (bootloader, partitions, app) to write at 0x0, for
esptool or a web flasher. For quad PSRAM (N8R2, N4R2) with the generic build:

```sh
FQBN=esp32:esp32:esp32s3:USBMode=default,CDCOnBoot=cdc,CPUFreq=240,PSRAM=enabled esp32s3/build.sh
```

`DEFINES` overrides anything in `config.h` for a build, e.g. `DEFINES="-DAMB_MIDI_RX=18 -DAMB_MIDI_TX=17"
esp32s3/build.sh` puts DIN MIDI on other pins (on UART1).

### DIN / TRS MIDI on the N16R8 build

The N16R8 build runs MIDI at 31250 baud on UART0, the pins labelled **TX (GPIO 43)** and **RX (GPIO 44)**. The
console and USB MIDI stay on the native USB port. Both jacks work at once, and the engine's MIDI out goes to both.
Wire them as the MIDI spec's 3.3 V circuits:

| Jack | Wiring |
| --- | --- |
| MIDI in | DIN pin 4 → 220 Ω → optocoupler (6N138 / H11L1 / PC900) LED anode; DIN pin 5 → LED cathode; a 1N4148 across the LED, reversed. The optocoupler's output, pulled up to 3V3 (470 Ω–10 kΩ), → **RX (GPIO 44)** |
| MIDI out | 3V3 → 33 Ω → DIN pin 4; **TX (GPIO 43)** → 10 Ω → DIN pin 5; DIN pin 2 → GND |

For a 3.5 mm TRS jack, type A (MIDI's standard, as on the FM-1): DIN pin 4 = ring, pin 5 = tip, pin 2 = sleeve.
Type B swaps tip and ring.

The chip's ROM prints a short boot banner on TX at 115200 baud right after a reset, before AMB-1 starts. A MIDI
device on the other end may see a few stray bytes then. After that, only MIDI goes out of TX, because the build turns
debug output off.

Plug into the S3's **USB** port (the native one, not UART). It shows up as a USB MIDI device called AMB-1 and a
serial port. It starts growing as soon as it boots, like the FM-1.

## MIDI

Any channel by default (`AMB_MIDI_CHANNEL`). The FM-1's panel maps to MIDI like this:

| MIDI | What it does | On the FM-1 |
| --- | --- | --- |
| Note on | Adds that note to the scale, or takes it out (the root stays; at least 3 notes) | the keys |
| Program 0–7 | Switches piece | PRESETS |
| CC 7 | Volume | MASTER |
| CC 20–47 | The parameters, 0–127 over each one's range (table below) | KNOB 1–4 |
| CC 102 | ≥ 64 grows, < 64 rests | PLAY |
| CC 103 | Freeze: ≥ 64 on, < 64 off | REC |
| CC 104 | The next chord | EDIT |
| CC 105 | The mode (0–127 across the eight) | ALGORITHM |
| CC 106 | Save | SAVE |
| CC 107 | Puts the piece back to its recipe | SAVE held |
| CC 120 / 123 | Silence, now | |
| Clock, start, stop | The grid follows an external clock while it keeps coming | |

| CC | Parameter | CC | Parameter | CC | Parameter | CC | Parameter |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 20 | Pad | 27 | Hits | 34 | Bell tone | 41 | Bell octave |
| 21 | Bells | 28 | Echo | 35 | Motion | 42 | Pad colour |
| 22 | Bass | 29 | Echo time | 36 | Tune | 43 | Bass octave |
| 23 | Pulse | 30 | Reverb | 37 | MIDI out | 44 | Glide |
| 24 | Density | 31 | Size | 38 | Tempo | 45 | Fifth |
| 25 | Evolve | 32 | Bright | 39 | Root | 46 | Swing |
| 26 | Drift | 33 | Swell | 40 | Mode | 47 | Hats |

The parameters are the ones in [`app/dsp/amb.h`](../app/dsp/amb.h), CC 20 + their index. Type `params` in the
console to see this list with their current values. With MIDI out on, the engine sends its clock and notes back out
over USB (and the DIN jack, if one is wired).

## The console

Open the serial port at any baud rate, for example `screen /dev/cu.usbmodem1101`, and type `help`:

```
status            piece, key, scale, chord, tempo, CPU load
params            every parameter and its value
play / rest       grows / rests            freeze    on / off
next              the next chord           panic     silence
piece N / mode N  0-7                      note C#   in or out of the scale
vol N             0-127                    set tempo 60, set "echo time" 2, set 4 80
save / reset      save / the piece back to its recipe
```

## Saving

Saving uses the same project layout as the FM-1, stored in NVS. It saves when asked (CC 106 or `save`), and
otherwise by itself 4 s after a change, but only while resting. A flash write pauses both cores for a moment, so it
never saves on its own while the garden plays. The 46 ms of DMA buffering usually rides a save out without a click.

## How it runs

- `amb1/engine.c` includes `app/dsp/amb.c` at -O2. `EN_TAPE_ALLOC` (the one hook added to the engine) gets the
  tape loop from PSRAM, because the S3's static RAM can't hold all ~280 KB of the engine's buffers. The plate reverb's
  139 KB stays in internal RAM, where its random access is fast.
- `amb1/audio.cpp`: a task pinned to core 1 renders 256-frame blocks and writes them to I2S at 44.1 kHz, as 24-bit
  audio in 32-bit slots. `status` shows the render's CPU load per block, both average and peak.
- `../ports/control.h`, shared with the [Pico 2 W port](../pico2w/README.md): the MIDI chart, the console and
  autosave. These are the FM-1 UI's actions (`ui.c`) without the screen. `amb1/main.cpp` adds the S3's USB MIDI and
  UART around it. The main loop is the engine's only command producer, as the FM-1's is.
- `amb1/storage.cpp` and `../ports/shim/plat.h`: fm1-base's store on NVS, so `app/project.c` builds unchanged.

Not ported: the screen, the help cards, the screen reader, the LEDs, USB audio, and the FM-1's update and rescue paths.
