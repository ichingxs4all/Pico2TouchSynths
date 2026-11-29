# AMB-1 on a Pico 2 W panel

The [Pico 2 W port](../pico2w/README.md), with its own controls: a 128 x 64 SSD1306 screen, two knobs, a button
and sixteen touch pads. The engine (`app/dsp/amb.c`) and the pieces (`app/project.c`) are the FM-1's, unchanged.
USB MIDI, the TRS MIDI jack and the serial console all work as on the other ports. The MIDI chart and the console
commands are in the [ESP32-S3 port's README](../esp32s3/README.md#midi).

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

All of this is in [`amb1/config.h`](amb1/config.h). You can override any of it for a build with `DEFINES`, for
example `DEFINES="-DAMB_OLED_ADDR=0x3D"` for a screen at the other address, `-DAMB_OLED_FLIP=0` if the screen
is upside down (it's turned 180 degrees by default, as this panel mounts it), or `-DAMB_KNOB_INVERT=1` if the knobs
turn the wrong way. Pad 1 is C, and the pads go up in semitones from there (`AMB_PAD_FIRST_NOTE`). To change which
pin is which pad, edit `AMB_PADS`.

The knobs are smoothed: each reading averages 8 conversions, a low-pass filter calms it while the knob rests
(but follows quickly while you turn), and a small dead band keeps a resting knob from flickering between two
values. The button is debounced: it must read pressed for 25 ms more than released before it counts, so contact
bounce and noise spikes are ignored. If a knob still jitters, raise `AMB_KNOB_SMOOTH` (8) or `AMB_KNOB_HYST` (4);
if the button misses quick taps or double-triggers, change `AMB_DEBOUNCE_MS` (25).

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
| Touch a pad | Add its note to the scale, or take it out (the root stays; 3 notes at least) |
| Hold the button, touch pad 1–8 | Switch to piece 1–8 |

The pages follow the FM-1's, with a first page for what its buttons did:

| Page | Parameters |
| --- | --- |
| PLAY | Piece, Mode, Root, Garden (growing / resting), Freeze |
| GARDEN | Tempo, Evolve, Motion, Drift |
| PAD | Level, Swell, Bright, Colour |
| BELLS | Level, Density, Tone, Octave |
| BASS | Level, Octave, Glide, Fifth |
| PULSE | Level, Hits, Swing, Hats |
| SPACE | Echo, Echo time, Reverb, Size |
| SETUP | Tune, MIDI out, CPU load (average / peak) |

The knobs are potentiometers, so they work by **pick-up**. When you move to another parameter, the right knob
won't change its value until you turn it past the value it has now. Until then, the screen shows `turn >` or
`< turn` and a tick where the knob is. The same happens if MIDI changes the value. The left knob does the same with
the volume after you've used it to choose a page. At boot, the volume is wherever the left knob is.

There are no controls on the panel for "next chord" or "reset the piece to its recipe". Use MIDI (CC 104, CC 107)
or the console (`next`, `reset`) for those.

## The screen

```
Departures      GROWING     the piece; growing / resting / frozen (messages show here for a moment)
C# Mixolyd.        F#m7     the key and the scale ("Custom" once the pads have changed it); the chord
 ▄ ▄▄  ▄ ▄▄ ▄ ▄             the scale, C to B: a block for each note in it, a mark over the chord's notes,
                            a line under the root
━━━━━━━━━·  ·  ·  ·  ·      how far the garden is to the next chord
SPACE            · · ·■·    the page and where it is among the eight (inverted while the button is held)
Echo time        turn >     the parameter; 2/4, or which way to turn the knob to pick it up
1/4.                        its value, large
━━━━━━━━━━━━━               and as a bar
```

## Build and flash

The same as the [Pico 2 W port](../pico2w/README.md#build-and-flash): you need `arduino-cli`, the arduino-pico core
and fm1-base. The screen driver is part of the sketch, so you don't need any extra libraries.

```sh
pico2w-panel/build.sh                        # pico2w-panel/build/amb1.ino.uf2
```

To flash it, hold BOOTSEL while you plug the Pico in, then drag the `.uf2` onto the RP2350 drive. It runs at
250 MHz by default, for headroom (the Pico 2 W port uses 200, which is what Raspberry Pi rates the RP2350 for). If
`status` (or the SETUP page's CPU load) shows the peak getting close to 100%, rebuild with `FREQ=300`; `FREQ=200`
goes back to the rated speed.

## Touch pads

On this panel each pad has a pull-up resistor to 3V3. A pad is measured by how long it takes to get back to high
after being driven low: all the pads are driven low, let go, and read again and again until each one is back. A
finger adds capacitance, so it slows the pad down. At boot, the panel checks which way each pad's resistor pulls,
so pads wired to GND would work too. It then learns each pad's time with nothing touching it, so **keep your hands
off the pads for the first second**. After that it adjusts slowly as the room changes.

Every 70–80 ms or so, something on the board (most likely the screen's refresh) nudges all the pads at once, so a
scan reads early. A finger moves one pad, or a few, so any scan where more than 4 pads (`AMB_TOUCH_MAX_PADS`) jump
together is thrown away. A pad must also read touched for 20 ms before it counts, and released for 40 ms before it
lets go. The scan runs from RAM, so its timing doesn't depend on the flash cache the audio core is using.

The RP2350 has a leakage problem (erratum RP2350-E9) that can hold a high-impedance pin at about 2 V while its
input is switched on, so each pad's input is switched on only for the instant it's read.

The console has three commands for checking the pads:

| Command | What it shows |
| --- | --- |
| `touch` | Each pad's time at rest and now, in steps of 250 ns, whether it's touched, and how many scans were thrown away |
| `touchlog N` | N raw scans, 10 ms apart (40 if you leave out N) |
| `touchdiag` | How each pad is wired: how long it takes to fall after being driven high, and to rise after being driven low |

If the pads are too sensitive or not sensitive enough, rebuild with a different `AMB_TOUCH_PCT` (how much slower
than at rest counts as a touch, 30% by default) or `AMB_TOUCH_MIN` (at least this many steps, 4 by default). A pad
that never settles back (for example, one with no resistor) is left out, and `touch` says so. The console command
`knobs` shows the knob positions, the button, and whether a screen answered.

## How it runs

- `amb1/main.cpp` runs on core 0: USB MIDI, the UART, the console (`ports/control.h`) and the panel (`panel.h`).
  It's the engine's only command producer.
- `amb1/panel.h` holds the pages, the knobs' pick-up, the button, the pads and the drawing. `screen.c` is the
  framebuffer and a 5 x 7 font. `oled.cpp` sends the framebuffer to the SSD1306 one 8-row page at a time, and only
  the pages that changed, so no pass of the main loop waits more than about 3 ms on I2C. `touch.cpp` reads the pads.
- `amb1/audio.cpp` (core 1), `storage.cpp`, `engine.c` and `project_pico.c` are copies of the
  [Pico 2 W port's](../pico2w/README.md#how-it-runs).

Saving works as on the Pico 2 W port: when you ask (hold the button, CC 106 or `save`), or by itself 4 s after a
change while it's resting. A save stops the audio for a moment, so it may click if the garden is playing.

None of this has run on the hardware yet. The touch thresholds, which way the knobs turn, and the screen's
orientation (`AMB_OLED_FLIP`) are the settings most likely to need adjusting.
