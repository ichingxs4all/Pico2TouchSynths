# FM1-800 on a Pico 2 W panel

FM1-800 on a Raspberry Pi Pico 2 W with its own controls: a 128 x 64 SSD1306 screen, two knobs, a button and sixteen
touch pads to play it on, and an I2S DAC for the sound. The Poly-800 (`firmware/src/p800.c`), its tape echo
(`echo800.c`) and its sequencer (`seq800.c`) are the FM-1's, unchanged, with the FM-1 build's output stage around them
(the DC block, the limiter and the knee). USB MIDI, the TRS MIDI jack and the serial console work too. The board and
its wiring are those of the AMB-1 and SAMSARA panel ports, so a panel built for them runs FM1-800 as it is.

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

All of this is in [`fm1800/config.h`](fm1800/config.h). You can override any of it for a build with `DEFINES`, for
example `DEFINES="-DP8_OLED_ADDR=0x3D"` for a screen at the other address, `-DP8_OLED_FLIP=0` if the screen is upside
down, `-DP8_KNOB_INVERT=1` if the knobs turn the wrong way, or `-DP8_PAD_FIRST_NOTE=60` to start the pads at C4.

## Playing it

The pads are a keyboard: pad 1 is C3 and they go up in semitones to D#4 (pad 16). Touch several at once for a chord
(up to 4 pads). The octave moves them from -3 to +3.

| Do this | What it does |
| --- | --- |
| Touch a pad | Play its note |
| Turn the left knob | Volume |
| Turn the right knob | The value of the parameter on the screen (the Poly-800's KNOB 1) |
| Hold the button, turn the left knob | Choose the page |
| Hold the button, turn the right knob | Choose the parameter on the page (the Poly-800's SELECT) |
| Tap the button | Play / stop the sequence (PLAY/STOP) |
| Hold the button for 2 s, touching nothing else | SAVE: the program into the slot "Save to" shows |
| Hold the button, touch pads 1 and 2, keep holding 2.5 s | Restart into the USB bootloader (the RP2350 drive) for a new `.uf2`; let go to cancel |

With the button held, the pads are the FM-1's buttons:

| Pad | | Pad | | Pad | |
| --- | --- | --- | --- | --- | --- |
| 1 | OCT- | 7 | Phaser on / off | 13 | PLAY/STOP |
| 2 | (the firmware update, with pad 1) | 8 | Echo on / off | 14 | The slot's factory program (GLO + SAVE) |
| 3 | Octave back to 0 | 9 | High-pass on / off | 15 | All notes off |
| 4 | Program down | 10 | REC: start / end an entry | 16 | OCT+ |
| 5 | Program up | 11 | TIE (the FM-1's ARP) | | |
| 6 | The same number in the other bank (GLO + PRESETS) | 12 | REST (the FM-1's SEQ) | | |

The pages:

| Page | Parameters |
| --- | --- |
| PLAY | Program (A11..A88, B11..B88), Save to, Octave |
| DCO 1 | Wave, 16', 8', 4', 2', Octave, Level |
| DCO 2 | Wave, 16', 8', 4', 2', Octave, Level, Interval, Detune |
| VCF | Cutoff, Resonance, Key track, EG intensity, EG polarity, Trigger, Noise |
| DEG 1, DEG 2, DEG 3 | Attack, Decay, Break point, Slope, Sustain, Release |
| MG | Frequency, Delay, DCO intensity, VCF intensity |
| VOICE | Chorus, Voices (Whole: 8, Double: 4) |
| PHASER | Phaser on / off, Rate, Depth, Feedback, Mix, Stages |
| ECHO | Echo on / off, Delay (ms), Repeat, Balance, Age |
| HI-PASS | High-pass on / off, Cutoff, MG sweep |
| SEQ | Play, Tempo (40–240), Clock (INT, or EXT to follow MIDI clock), Record |
| GLOBAL | MIDI channel (OMNI, 1–16), Bend range, Mod wheel (VIB, VCF, BOTH), Tune (±50 cents), Aftertouch (on, off), Touch sens (1–9, 5 as built), CPU load |

The program pages are the Poly-800's parameters in the order its SELECT steps through them, a page a section. An edit
sounds at once and goes into a copy of the program, as on the FM-1: the screen shows `*` after the name, and choosing
another program drops the edit unless you saved it.

**Saving.** SAVE writes into the slot on the PLAY page's "Save to", which is the slot playing until you turn it. To
make a program of your own from a factory one, turn "Save to" to a B slot and hold the button. Bank A holds the 64
factory programs and every slot is rewritable; bank B starts as 64 INIT programs. Held + pad 14 brings back the slot's
factory program (bank B: INIT) to play, and SAVE keeps it. To put all of bank A back, type `restore A` in the
console.

**The sequencer** works as the FM1-800's. Held + pad 10 starts a new entry: every note or chord you play is a step
(a 16th), held + pad 11 adds a TIE and held + pad 12 a REST. Held + pad 10 again ends it, and the sequence is saved.
Tap the button to play it and tap again to stop. Up to 256 steps and 256 notes. With Clock on EXT, PLAY only readies it
(`WAIT` on the screen); the drum machine's START plays it and its STOP stops it.

The phaser, the echo and the high-pass are off when you switch on, as on the Poly-800. Their settings, the tuning,
MIDI, the tempo, the clock, the octave and the program last chosen are saved by themselves 3 s after a change, once
nothing sounds.

The knobs work by **pick-up**, as on AMB-1's and SAMSARA's panels. When you move to another parameter, the right knob
won't change its value until you turn it past the value it has now. Until then the screen shows `turn >` or
`< turn`, and a tick where the knob is. The left knob does the same with the volume after you've used it to choose a
page. At boot, the volume is wherever the left knob is.

## The screen

```
A11 STRINGS          *     the slot and the program; * when edited (messages show here for a moment)
WHOLE +0      PH EC HP     Whole / Double and the octave; the effects that are on, or REC n / PLAY n/N / WAIT
▯▮▯▮▯▯▮▯▮▯▮▯▯▮▯▯           the pads, as a keyboard: a key fills while its note sounds (pads, MIDI or the sequence)
DCO 1         ·■·········  the page and where it is among the fourteen (inverted while the button is held)
Wave              1/7      the parameter; 1/7, or which way to turn the knob to pick it up
Saw                        its value, large
━━━━━━━━━━━━━━━━━━━━━━     and as a bar
```

## MIDI and the console

| MIDI | What it does |
| --- | --- |
| Notes | Play (on the GLOBAL page's channel, or all of them on OMNI) |
| Pitch bend | Bends by the Bend range |
| CC 1 | The mod wheel: the MG, to the pitch, the filter or both |
| CC 120, 123 | All notes off |
| Program 0–127 | The slot: 0–63 bank A, 64–127 bank B (not on the FM-1, which has PRESETS for it) |
| Clock, start, continue, stop | The sequencer, with Clock on EXT |

The pads' notes go out on USB MIDI and the TRS jack, on the GLOBAL page's channel (channel 1 on OMNI).

The serial console (115200 baud over USB) takes `help`, `status`, `prog N`, `save`, `factory`, `restore A`,
`panic`, `rec`, `tie`, `rest`, `play`, `tempo N`, `phaser`, `echo`, `hp`, `oct N`, and the panel's own `touch`,
`touchlog N`, `touchdiag` and `knobs`.

## Build and flash

You need `arduino-cli` and Earle Philhower's arduino-pico core (`rp2040:rp2040`, with Adafruit TinyUSB for USB MIDI).
The engine comes straight from `firmware/src`, so there's nothing else to fetch, and the screen driver is part of the
sketch.

```sh
pico2w-panel/build.sh                        # pico2w-panel/build/fm1800.ino.uf2
pico2w-panel/build.sh --upload -p PORT       # build and flash over USB
```

To flash it, hold BOOTSEL while you plug the Pico in, then drag the `.uf2` onto the RP2350 drive. It runs at 250 MHz by
default; `FREQ=200` goes back to the speed Raspberry Pi rates the RP2350 for. The build keeps the last 64 KB of the
flash for the programs, the settings and the sequence (`flash=4194304_65536`), and uses six 4 KB sectors of it.

## Touch pads

As on the AMB-1 and SAMSARA panels: each pad is timed as it charges through its resistor, and a finger slows it down.
At boot the panel learns each pad's time with nothing touching it, so **keep your hands off the pads for the first
second** (the screen says so). The pads are scanned every 5 ms here (10 ms on the other ports), so a note starts
about 10 ms after a touch and stops about 20 ms after you let go. A scan where more than 4 pads (`P8_TOUCH_MAX_PADS`)
jump together is thrown away as noise, which is also why a chord is 4 pads at most.

If the pads are too sensitive or not sensitive enough, rebuild with a different `P8_TOUCH_PCT` (30 % by default) or
`P8_TOUCH_MIN` (4 steps). The console's `touch`, `touchlog` and `touchdiag` show what the pads read.

**Velocity.** The pads sense no pressure, only how much finger is on them, so a note's velocity is how far past the
threshold its pad already reads when the touch is confirmed. A fast, flat strike covers the pad at once and plays
loud; a slow or grazing touch plays soft. It adds no delay. Just past the threshold is velocity 20 (`P8_TOUCH_VEL_MIN`),
80 % slower than at rest or more is 127 (`P8_TOUCH_VEL_PCT`), on a square-root curve; `-DP8_TOUCH_VELOCITY=0` goes
back to a fixed 100. The velocity sets the note's level in the Poly-800 voice (the original has none) and goes out
with the note on USB and TRS MIDI; notes coming in on MIDI play at their own velocity. The curve is a square, 18 dB
from the softest note to full. `P8_VEL_DEPTH` is how much of it (88 % by default); `-DP8_VEL_DEPTH=0` plays every note
in full, as on the original. The noise is shared by all the voices and does not follow it, and the sequencer stores no
velocity: its notes play in full. The console's `touch` shows each pad's last velocity.

**Aftertouch.** A finger pressed harder covers more of its pad. Once a touch has settled (150 ms), how much slower its
pad gets is the pressure: 6 % of the time at rest (`P8_TOUCH_AT_DEAD`) starts it and 40 % (`P8_TOUCH_AT_PCT`) is full.
It works as the mod wheel (the GLOBAL page's Mod wheel says what that moves); the larger of it and CC 1 counts. It goes
out on USB and TRS MIDI as channel pressure. `-DP8_TOUCH_AT=0` leaves it out; the GLOBAL page's Aftertouch
switches it off.

**Sensitivity.** The GLOBAL page's Touch sens scales the touch threshold, full velocity and the aftertouch range
together, from twice the distance from rest at 1 to half of it at 9. Both settings are saved with the others.

## How it runs

- `fm1800/main.cpp` runs on core 0: USB MIDI, the UART, the console, the controls (`control.h`: the 128 program
  slots, the edits, the settings, the sequencer's buttons) and the panel (`panel.h`). It's the engine's only command
  producer.
- `fm1800/audio.cpp` runs on core 1: the engine 128 frames at a time, to the I2S DAC on a PIO, with 8 blocks of
  buffer, timing each block for the CPU load.
- `fm1800/engine.c` builds `p800.c`, `echo800.c` and `seq800.c` at -O2, with what the FM-1's build gives them: the
  tape (a 1.49 s delay line), the soft clip, a transport for the sequencer and the output stage. Core 0's commands
  wait in a queue that core 1 empties between the Poly-800's 32-sample blocks. When nothing has sounded for a
  second the Poly-800 rests and costs nothing, as on the FM-1.
- `fm1800/store.cpp` keeps the programs (four sectors of 32 slots), the settings and the sequence in the flash. A
  save stops the audio for a moment, so it may click if something is sounding.

The build compiles, and on a computer the engine plays every program, the sequencer enters and plays steps, and the
echo and the phaser work. None of it has run on the hardware yet. The CPU load on the board (the GLOBAL page's CPU
load), the touch thresholds, which way the knobs turn and the screen's orientation are the things most likely to
need checking.
