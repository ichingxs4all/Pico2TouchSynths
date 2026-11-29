# Niagara Drift on a Pico 2 W panel

[Niagara Drift](https://github.com/evanyerburgh/niagara-drift) (by evanyerburgh), a drone synth for the M-VAVE FM-1, on
a Raspberry Pi Pico 2 (or 2 W) with a 128 x 64 SSD1306 screen, two knobs, a button and sixteen touch pads, and an I2S
DAC. The board and its wiring are those of the AMB-1, SAMSARA and FM1-800 panel ports, so it runs on the same panel.

Both the engine (`firmware/src/dsp`) and the app (`firmware/src/app`: the Presets, scenes, gestures, the motion loop,
MIDI clock, saving) are the FM-1's, unchanged. Only its controls and its screen are the panel's. This port is an
independent one, not by or endorsed by Niagara Drift's author; please don't report its problems to the original project.
Made from commit 887c3d7 (after 0.3.1). GPL-3.0-only, as Niagara Drift is; `screen.c`, `oled.cpp` and `touch.cpp` keep
the MPL-2.0 of the ports they come from.

## Wiring

| Pin | What |
| --- | --- |
| GP28 | the middle button, to GND (the pull-up is inside) |
| GP27 / GP26 | the right / left knob (a potentiometer's wiper, between 3V3 and GND) |
| GP22 / GP21 / GP20 | I2S data (the DAC's DIN) / LR clock / bit clock |
| GP19 / GP18 | I2C SCL / SDA, the screen |
| GP17 / GP16 | TRS MIDI in / out (UART0) |
| GP0 .. GP15 | touch pads 1 .. 16, each with a high-value resistor to 3V3 |

All of it is in [`niagara/config.h`](niagara/config.h) and can be overridden with `DEFINES`, for example
`DEFINES="-DND_OLED_ADDR=0x3D"`, `-DND_OLED_FLIP=0` or `-DND_KNOB_INVERT=1`.

## Playing it

As on the FM-1 it starts silent: **tap the button** and the drones fade in. The sixteen pads are the FM-1's sixteen
white keys.

| Do this | What it does |
| --- | --- |
| Tap the button | PLAY: the drones fade in or out |
| Touch pad 1–8 | A scene of the bank: the sound morphs there over the Scene time |
| Hold pad 1–8 | A visit: back when you let go |
| Touch pad 9–12 | Tick, Chord, Snarl, Stutter: a tap latches it, a tap lets go of it; hold it and it's in while you hold |
| Touch pad 13–16 | Weight, Shift, Clean, Wash: the same |
| Tap the button while holding a pad | Keep what it's doing (the FM-1's SEL) |
| Turn the left knob | Volume; its last fifth drives the sound |
| Turn the right knob | The value of the parameter on the screen |
| Hold the button, turn the left / right knob | Choose the page / the parameter on it |
| Hold the button for 2 s, touching nothing else | Save |
| Hold the button, touch pads 1 and 2, keep holding 2.5 s | Restart into the USB bootloader (the RP2350 drive) for a new `.uf2`; let go to cancel |

With the button held, the pads are the FM-1's other buttons:

| Pad | | Pad | | Pad | |
| --- | --- | --- | --- | --- | --- |
| 1 | The bank before | 7 | Undo the last scene (again: redo) | 13 | Pitch link |
| 2 | (the firmware update, with pad 1) | 8 | STORE: then touch pad 1–8 | 14 | Hard sync |
| 3 | Drone I out / in | 9 | LFO wave I: the next | 15 | Cross-mod: the next |
| 4 | Drone II out / in | 10 | LFO wave II: the next | 16 | The next bank |
| 5 | Swell on / off | 11 | LFO reset | | |
| 6 | Motion loop: record, loop, stop | 12 | Pitch lock | | |

The banks, from the left: yours 1 to 6 (8 scenes each), then the Presets 1–8 and 9–16, which can't be stored into. It
starts on Presets 1–8.

| Page | Parameters |
| --- | --- |
| DRONES | Each drone's Level and Cutoff |
| PITCH | Each drone's Pitch (on the Tuning's notes; with Pitch link drone II's is the interval) and Fine tune, Tuning, Pitch lock |
| FILTER | Each drone's Resonance and Filter (LP, BP, HP) |
| LIFE | Feedback, Drift, Character, Age |
| TONE | Each drone's Noise and its Colour |
| OSC | Each drone's X-Wave and Width |
| SUB+DRIVE | Each drone's Osc/Sub, Sub, Sub wave, Drive |
| PARTNER | Each drone's Partner, Interval, Detune |
| LFO | Rate, Movement, Wave I, Wave II, Lock to Swell |
| SENDS I, SENDS II | The drone's oscillator and filter: which LFO, what it moves, how deep |
| MODS | Speed mod, Source, Delay LFO, Delay mod, Cross-mod, X-mod amt, Pitch link, Hard sync |
| MOVES | Shift's move, Glide, Wander, Scale, Gesture time |
| SWELL | Swell, Rate, Depth, Shape, Swing |
| DELAY | Repeats, Mix, Time, Drive, Type |
| REVERB | Length, Mix, Damp, Type, Into reverb |
| SETUP | Fade, Morph, Scene time, MIDI sync, Tune A, Stereo |
| SYSTEM | Bank, Pad pressure, Pressure sens, Touch sens (1–9, 5 as built), CPU load (now / the most since switching on) |

On a MIDI clock, the Swell's Rate, the LFO's Rate, the delay's Time and the Scene time become divisions and note values.

**Pad pressure** (SYSTEM) is off to start, and a held pad moves the sound by time. On, pads 1–12 work as the FM-1's
pressure keys: the harder you press, the further a scene is blended in, and the deeper gestures 9–12 go. The pads
sense it as a finger covering more of them, which is untested here. If a held pad 9–12 does nothing, switch it off.

The knobs work by **pick-up**: after a change of parameter, scene or bank the right knob doesn't move a value until it
passes it. Until then the screen shows `turn >` or `< turn` and a tick where the knob is.

## MIDI and the console

Notes on channel 1 tune drone I and on channel 2 drone II. Clock and Start are followed (SETUP's MIDI sync). The panel
adds: program 0–15 a Preset, CC 7 the volume, CC 102 play (≥ 64) or stop, CC 120 silence now, CC 123 stop. Nothing is
sent. The screen reader and the FM-1's installer and backup over USB aren't here.

The serial console (115200 baud over USB): any unknown word lists its commands. `status` shows the CPU load and how many
blocks were late; `touch`, `touchlog N`, `touchdiag` and `knobs` show what the panel reads.

## Build and flash

You need `arduino-cli` and Earle Philhower's arduino-pico core (`rp2040:rp2040`, with Adafruit TinyUSB).

```sh
pico2w-panel/build.sh            # pico2w-panel/build/niagara.ino.uf2
pico2w-panel/test/run.sh         # the panel on this computer, and the engine's samples against the FM-1's
```

It runs at 250 MHz; `FREQ=300` goes faster, if the CPU load gets near 100 %. Hold BOOTSEL while you plug the Pico in (or
use the gesture above) and put the `.uf2` on the RP2350 drive.

## How it runs

- Core 0 runs the app (a frame every 16 ms, the input every millisecond), MIDI, the console and the panel. Core 1
  renders 256 frames at a time to the I2S DAC, with 8 blocks (46 ms) of buffer.
- The drones' and the effects' loops run from RAM, as on the FM-1, and `-ffp-contract=off` keeps its sums.
- `store.cpp` keeps the scenes and settings, each object twice, in 64 KB of the flash 132 KB before its end. FM1-800's
  programs and AMB-1's and SAMSARA's projects lie behind that and stay. Anything big enough to reach there (a
  PicoFaceCP image, a ROM image) and Niagara Drift overwrite each other's.
- As on the FM-1 a save dips the sound out first: the flash write stops the audio for about 50 ms.

None of this has run on the hardware. On a computer the engine's samples are the FM-1's, bit for bit, and it costs about
1.6 times what AMB-1's does on its starting sound and 2.1 times (AMB-1's busiest block) at its very worst. The CPU
load, the pads' pressure, the touch thresholds and the knobs' direction are the things to check first.
