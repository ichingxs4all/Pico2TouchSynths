# SAMSARA on a Pico 2 W panel

SAMSARA on a Raspberry Pi Pico 2 W with its own controls: a 128 x 64 SSD1306 screen, two knobs, a button and sixteen
touch pads, and an I2S DAC for the sound. The engine (`app/dsp/amb.c`) and the pieces (`app/project.c`) are the
FM-1's, unchanged. USB MIDI, the TRS MIDI jack and the serial console work too. The port is AMB-1's Pico 2 W panel
port, set to SAMSARA's pages, its four knobs and its guard. The board and its wiring are the same, so a panel built
for AMB-1 runs SAMSARA as it is.

## Wiring

| Pin | What |
| --- | --- |
| GP28 | the middle button, to GND (the pull-up is inside) |
| GP27 | the right knob (a potentiometer's wiper, between 3V3 and GND) |
| GP26 | the left knob |
| GP22 | I2S data (the DAC's DIN) |
| GP21 | I2S LR clock (LRCK) |
| GP20 | I2S bit clock (BCK) |
| GP19 | I2C SCL, the screen |
| GP18 | I2C SDA, the screen |
| GP17 | TRS MIDI in (UART0 RX) |
| GP16 | TRS MIDI out (UART0 TX) |
| GP0 .. GP15 | touch pads 1 .. 16, each with a high-value resistor to 3V3 (or to GND: it finds out at boot) |

All of this is in [`samsara/config.h`](samsara/config.h). You can override any of it for a build with `DEFINES`, for
example `DEFINES="-DSAM_OLED_ADDR=0x3D"` for a screen at the other address, `-DSAM_OLED_FLIP=0` if the screen is
upside down (it's turned 180 degrees by default, as this panel mounts it), or `-DSAM_KNOB_INVERT=1` if the knobs turn
the wrong way. Pad 1 is C, and the pads go up in semitones from there (`SAM_PAD_FIRST_NOTE`). To change which pin is
which pad, edit `SAM_PADS`.

The knobs are smoothed: each reading averages 8 conversions, a low-pass filter calms it while the knob rests (but
follows quickly while you turn), and a small dead band keeps a resting knob from flickering between two values. The
button is debounced: it must read pressed for 25 ms more than released before it counts. If a knob still jitters,
raise `SAM_KNOB_SMOOTH` (8) or `SAM_KNOB_HYST` (4); if the button misses quick taps or double-triggers, change
`SAM_DEBOUNCE_MS` (25).

## Playing it

| Do this | What it does |
| --- | --- |
| Turn the left knob | Volume |
| Turn the right knob | The value of the parameter on the screen |
| Hold the button, turn the left knob | Choose the page |
| Hold the button, turn the right knob | Choose the parameter on the page |
| Tap the button | Start or stop the garden (it grows / rests) |
| Hold the button for 2 s, touching nothing else | Save |
| Hold the button, touch pads 1 and 2, keep holding 2.5 s | Restart into the USB bootloader (the RP2350 drive) for a new `.uf2`; let go to cancel |
| Touch a pad | Add its note to the home scale, or take it out (the root stays; 3 notes at least). As on the FM-1, this brings the harmonic field home |
| Hold the button, touch pad 1–4 | Switch to piece 1–4: Samsara, Maranasati, Anatta, Nirvana |
| Hold the button, touch pad 13 | Freeze (the FM-1's REC) |
| Hold the button, touch pad 14 / 15 | The bells an octave down / up (OCT− / OCT+) |
| Hold the button, touch pad 16 | The next chord, on the bar (EDIT) |

The pages follow SAMSARA's on the FM-1, with TIDE (its HOME page) first and a page for what its buttons did:

| Page | Parameters |
| --- | --- |
| TIDE | Mood (dark .. bright), Density, Drift (the pace of all change; fully down: Hold), Space (near .. far) |
| PLAY | Piece, Root, Mode, Garden (growing / resting), Freeze |
| PAD | Level, Swell, Bright, Colour (Rhodes, Voices, Choir) |
| BELLS | Amount, Tone, Octave, Evolve |
| BASS | Level, Octave, Glide, Fifth |
| GROUND | Level, Motion, Tempo |
| SPACE | Echo, Echo time, Reverb, Size |
| SETUP | Tune, MIDI out, CPU load (now / the most since switching on, and the guard's step) |

Root is on the PLAY page here; on the FM-1 it is on Setup. The FM-1's Lights setting has nothing to light on the panel,
so it isn't here.

The knobs are potentiometers, so they work by **pick-up**. When you move to another parameter, the right knob won't
change its value until you turn it past the value it has now. Until then, the screen shows `turn >` or `< turn` and a
tick where the knob is. The same happens if MIDI changes the value. The left knob does the same with the volume after
you've used it to choose a page. At boot, the volume is wherever the left knob is.

There's no control on the panel to put a piece back to its recipe. Use MIDI (CC 107) or the console (`reset`).

## The screen

```
Samsara         GROWING     the piece; growing / resting / frozen / hold (messages show here for a moment)
D Dorian            Em7     the harmonic field as it is now (it leaves home over the hours); the chord
 ▄ ▄▄  ▄ ▄▄ ▄ ▄             the field, C to B: a block for each note in it, a mark over the chord's notes, a line
                            under its root, a dot under a note of the home scale that the field has left
━━━━━━━━━━━━━━━·  ·  ·      the tide: all the way across while it's in, shorter as the garden ebbs
TIDE             ■· · · ·   the page and where it is among the eight (inverted while the button is held)
Mood             turn >     the parameter; 1/4, or which way to turn the knob to pick it up
12                          its value, large
━━━━━━━━━━━━━━|             and as a bar (a tick in the middle for Mood, Space and Tune: the recipe's)
```

## MIDI and the console

| MIDI | What it does |
| --- | --- |
| Notes | Each key adds its note to the home scale or takes it out |
| Program 0–3 | The piece |
| CC 20–49 | The parameters, in `app/dsp/amb.h`'s order, 0–127 over each one's range. The TIDE page's four: Mood CC 48, Density CC 24, Drift CC 26, Space CC 49 (`params` lists them all) |
| CC 7 | Volume |
| CC 102 / 103 | Grow (≥ 64) or rest / freeze (≥ 64 on) |
| CC 104 / 105 | The next chord / the mode (0–127 over the eight) |
| CC 106 / 107 | Save / the piece back to its recipe |
| CC 120, 123 | Everything quiet, now |
| Clock, start, continue, stop | The grid follows them while they keep coming |

CC 23 (Pulse) is the Ground's level, as on the FM-1. Hits, Swing and Hats are still in the list but do nothing.

The serial console (115200 baud over USB) takes `help`, `status` (the piece, the home key and the field as it is now,
the chord, the tide and the weather, the CPU load and the guard), `params`, `play`, `rest`, `freeze`, `next`, `save`,
`reset`, `panic`, `piece N`, `mode N`, `note C#`, `vol N` and `set NAME V` (for example `set mood 20`, `set drift 0`,
`set "echo time" 2`). It also takes the panel's own: `touch`, `touchlog N`, `touchdiag` and `knobs` (below).

## Build and flash

You need `arduino-cli` and Earle Philhower's arduino-pico core (`rp2040:rp2040`, with Adafruit TinyUSB for USB MIDI).
fm1-base is in this tree (`base/`), so there's nothing else to fetch. The screen driver is part of the sketch, so you
don't need any extra libraries.

```sh
pico2w-panel/build.sh                        # pico2w-panel/build/samsara.ino.uf2
pico2w-panel/build.sh --upload -p PORT       # build and flash over USB
```

To flash it, hold BOOTSEL while you plug the Pico in, then drag the `.uf2` onto the RP2350 drive. It runs at 250 MHz by
default, for headroom; `FREQ=300` goes faster, `FREQ=200` goes back to the speed Raspberry Pi rates the RP2350 for.

## The guard

SAMSARA's engine protects itself when the CPU can't keep up, as on the FM-1. The audio core measures each block. At
62 % of a block's time or more, the engine sheds a step every 0.4 s: first the bells ring four at a time at most, then
two pad voices and three bells, then one voice and two bells. Each voice fades out, so the guard itself never makes a
glitch. It gives a step back after 20 s at 50 % or less. A block over 90 % sheds a step at once. The SETUP page's CPU
load shows the load now, the most a block has taken since switching on, and `G1`–`G3` while the guard is shedding.
If it sheds often, rebuild with `FREQ=300`.

## Touch pads

On this panel each pad has a pull-up resistor to 3V3. A pad is measured by how long it takes to get back to high after
being driven low. A finger adds capacitance, so it slows the pad down. At boot, the panel checks which way each pad's
resistor pulls, then learns each pad's time with nothing touching it, so **keep your hands off the pads for the first
second**. After that it adjusts slowly as the room changes.

A scan where more than 4 pads (`SAM_TOUCH_MAX_PADS`) jump together is noise and is thrown away. A pad must read touched
for 20 ms before it counts, and released for 40 ms before it lets go. The scan runs from RAM, so its timing doesn't
depend on the flash cache the audio core is using. The RP2350's leakage erratum (RP2350-E9) can hold a high-impedance
pin at about 2 V while its input is on, so each pad's input is switched on only for the instant it's read.

| Command | What it shows |
| --- | --- |
| `touch` | Each pad's time at rest and now, in steps of 250 ns, whether it's touched, and how many scans were thrown away |
| `touchlog N` | N raw scans, 10 ms apart (40 if you leave out N) |
| `touchdiag` | How each pad is wired: how long it takes to fall after being driven high, and to rise after being driven low |
| `knobs` | The knob positions, the button, and whether a screen answered |

If the pads are too sensitive or not sensitive enough, rebuild with a different `SAM_TOUCH_PCT` (how much slower than
at rest counts as a touch, 30 % by default) or `SAM_TOUCH_MIN` (at least this many steps, 4 by default).

## How it runs

- `samsara/main.cpp` runs on core 0: USB MIDI, the UART, the console and the guard (`ports/control.h`), and the panel
  (`panel.h`). It's the engine's only command producer.
- `samsara/panel.h` holds the pages, the knobs' pick-up, the button, the pads and the drawing. `screen.c` is the
  framebuffer and a 5 x 7 font. `oled.cpp` sends the framebuffer to the SSD1306 one 8-row page at a time, and only the
  pages that changed. `touch.cpp` reads the pads.
- `samsara/audio.cpp` runs on core 1: the engine a block (256 frames) at a time, to the I2S DAC on a PIO, with 8 blocks
  of buffer. It measures each block for the guard.
- `samsara/engine.c` builds `app/dsp/amb.c` at -O2 with plain static buffers (about 390 KB of the RP2350's 520 KB of
  SRAM in all). `project_pico.c` builds `app/project.c`, over `storage.cpp`: the project in one 4 KB flash sector,
  through the core's EEPROM, under its own magic (`SAM1`), so an AMB-1 project on the same board isn't read.

Saving happens when you ask (hold the button, CC 106 or `save`), or by itself 4 s after a change, as on the FM-1: while
it's resting and the pad has faded. A save stops the audio for a moment, so it may click if the garden is playing.

None of this has run on the hardware yet. The build compiles, and on a computer SAMSARA's engine costs about what
AMB-1's does a block, so the headroom should be much the same. The CPU load on the board, the touch thresholds, which
way the knobs turn and the screen's orientation (`SAM_OLED_FLIP`) are the things most likely to need checking.
