# The pico_test_synth board variant

`-DPICOFACE_BOARD=pico_test_synth` builds every instrument for todbot's
[pico_test_synth](https://github.com/todbot/pico_test_synth) **2** with a Pico 2
in its socket. The board has the same audio, display and MIDI as the PicoFace
board, but its controls are different: no encoders. Instead it has two pots, one
button and sixteen capacitive touch pads. The firmware maps those controls onto
the three encoders the instruments are written for, and the pads also play the
instrument as a keyboard.

```bash
cmake -S . -B build-pts -DCMAKE_BUILD_TYPE=Release -DPICOFACE_BOARD=pico_test_synth
cmake --build build-pts
```

The images have the same names as the default ones (`build-pts/<instrument>.uf2`),
so keep them in their own build directory.

## Flash: 4 MB unless you say otherwise

The socket takes a Pico 2, so the variant builds for the `pico2` board profile
and its 4 MB of flash. One instrument does not fit, and it skips itself at
configure time with a note instead of producing an image:

| Instrument | Flash | On the 4 MB profile |
|---|---|---|
| PicoFaceMT | 7.89 MB | skipped |

PicoFaceJV builds with banks A and B, PicoFaceRD as two images, one per machine
(`PicoFaceRD_MKS20`, `PicoFaceRD_MK80`), and PicoFaceM1 with its PCM packed
losslessly. Their ROM data, the D5's and the CM's
are flashed separately: [ROM_REGION.md](ROM_REGION.md).

The rest fit, CP with 190 KB to spare. The linker holds every image to the
profile's size, so a future image that outgrows 4 MB fails its build rather
than its board.

The guard is there because an oversized image gives no error when you flash
it. On a 4 MB chip, addresses past the end wrap round to the start. The tail
of the image overwrites the boot code and the image header, and the board comes
back in BOOTSEL a few seconds later with nothing on the screen. That is what the
4.48 MB M1 did on a Pico 2 in this socket, while the DX built the same way
started.

With a 16 MB Pico-format RP2350 board in the socket (a Pimoroni Pico Plus 2,
say), name its profile and everything builds:

```bash
cmake -S . -B build-pts -DCMAKE_BUILD_TYPE=Release -DPICOFACE_BOARD=pico_test_synth -DPICO_BOARD=pimoroni_pico_plus2_rp2350
```

## Pins

| GPIO | Function |
|---|---|
| GP28 | middle button, to ground (internal pull-up) |
| GP27 / GP26 | right / left knob (ADC1 / ADC0) |
| GP22 / GP21 / GP20 | I2S data / LR clock / bit clock (PCM5102) |
| GP19 / GP18 | I2C SCL / SDA (i2c1): SSD1306 128x64 at 0x3C, mounted upside down |
| GP17 / GP16 | TRS MIDI in / out (uart0, 31250 baud) |
| GP0 ... GP15 | touch pads 1-16, each with a 1M pull-up |
| GP25 | Pico LED |

The pin block is in [core/include/project_config.h](../core/include/project_config.h).
The I2S pins come from the board variant in the top-level `CMakeLists.txt`, like
every other board's.

There is **no stdio UART** in this variant. Pads 1 and 2 sit on GP0/GP1, where
the SDK would put uart0's console, and MIDI needs uart0 on GP16/17.

**Only the pico_test_synth2 works.** The first pico_test_synth used pull-downs on
the pads, and the RP2350's erratum E9 keeps a pin with its input enabled at about
2 V against a weak pull-down. That pad never discharges, so the board's own
README says that board is for the RP2040 Pico only. If no pull-up is fitted (or
the first board is used), the pad never rises during calibration and is simply
switched off. The rest of the instrument keeps working.

## Controls

| Control | Acts as |
|---|---|
| left knob | ParamA encoder |
| right knob | ParamB encoder |
| button held + either knob | SEL encoder (navigation) |
| button, tapped | SEL press |
| button held 0.6 s, nothing else touched | SEL long press |
| button held + pad 2 / pad 3 | ParamA / ParamB button (press; 0.6 s for a long press) |
| button held + pad 1 / pad 16 (far left / far right) | keyboard octave down / up (±3, clamped) |
| button held + pad 4 | touch settings (see below) |
| button held + pad 1 + pad 2, for 2.5 s | firmware update (the three-button gesture) |
| pads, button up | notes, chromatic, pad 1 = C3 (MIDI 48), with velocity (see below) |

**SEL is decided late.** The instruments read SEL's level, not only its press:
VS and M1 count a click on release, and CP acts on release. So the button must
not report SEL down at all when it is being used as a shift. A tap therefore
reaches the instrument on release, as one tick down and the next tick up. A long
press reaches it after 0.6 s of holding with nothing else touched, and stays down
until release. Holding the button for more than 0.6 s *before* turning a knob or
touching a pad therefore counts as a long press. Start the shift move within that
time.

**Knobs are relative.** A pot has a position, and the encoder it stands in for
does not. Each knob's travel is cut into about a hundred steps (40 ADC counts,
with a quarter-step hysteresis), and a step change is reported as an encoder
delta. A fast turn counts double. With the button held, both knobs move SEL.

The known limit: there is no clutch. A knob at the end of its travel can go no
further, and turning it back moves the value back. A parameter with more than
about a hundred steps (two hundred with fast turns), such as a long program
list, can therefore not be crossed in one sweep from one end of the knob.

**Pad notes** go to the instrument on MIDI channel 1, through the same dispatch
as a note from USB or TRS. They are also sent out on TRS MIDI and, when a host
has the device open, on USB MIDI. An instrument whose receive channel is set to
something other than 1 (or to "off") stays silent for the pads. The note-off
always carries the note its note-on had, even if the octave changed in between.
The octave starts at 0 after every boot. The screen shows it in a popup for
1.2 s when it is switched, and in a badge in the title row for as long as it is
not 0 ([core/src/octave_overlay.cpp](../core/src/octave_overlay.cpp), drawn by
the core on top of the instrument's frame). Pad 1
is also half of the firmware gesture: when pad 2 joins it, the octave step pad 1
took is taken back, and ParamA (pad 2) does not press.

## How the pads are read

[core/src/touch_panel.cpp](../core/src/touch_panel.cpp) uses the same principle
as CircuitPython's `touchio` with `Pull.UP`. All sixteen pads are driven low
together and released together, and one RAM-resident loop polls the input
register. For each pin it records the iteration in which the pin read high. A
finger adds capacitance and the count goes up.

- Every 2 ms, from the main loop. Interrupts are off only for the polling loop,
  which is capped at twice the largest on-threshold. That is a few tens of
  microseconds on the reference estimate.
- The unit is loop iterations, which depends on the core clock. Every threshold
  is therefore relative to a baseline. The baseline is the mean of sixteen scans
  right after the splash, then tracked while the pad is untouched: it falls
  quickly (a pad touched during calibration recovers) and rises slowly (drift).
- On at 120 % of baseline, off at 110 %, each at least 24 / 12 counts above it,
  and two scans in a row (4 ms) to change state. `PICOFACE_TOUCH_ON_PCT`,
  `PICOFACE_TOUCH_OFF_PCT` and `PICOFACE_TOUCH_MIN_DELTA` override these.

**Velocity.** The pads have no pressure sensor, only capacitance, so the
velocity comes from how far over its baseline a pad already reads by the time
its touch is confirmed: the larger count of the two confirming scans, 2 and
4 ms after it crossed the on-threshold. A fast, flat strike covers the pad at
once and reads high; a finger that creeps on, or a fingertip that grazes the
pad, is still near the threshold. It costs no latency, because the note starts
on the same scan as before. Just over the threshold plays velocity 20, 180 % of
the baseline or more plays 127, with a square-root curve in between. The note
goes to the instrument and out on TRS and USB MIDI with that velocity, so every
instrument that answers velocity on MIDI answers it on the pads too.
`PICOFACE_TOUCH_VEL_FULL_PCT` (full scale, default 180) and
`PICOFACE_TOUCH_VEL_MIN` (default 20) tune it, and `PICOFACE_TOUCH_VELOCITY=0`
goes back to a fixed velocity of 100. The full scale is an estimate: read a
firm press on the diagnostics screen and set it a little below that count as a
percentage of the baseline.

**Aftertouch.** A finger pressed harder flattens and covers more of its pad, so
the count goes on rising after the strike. Each sounding pad keeps a smoothed
count and a reference: the highest smoothed count of the first 120 ms, following
the finger down when it eases off. A strike alone is therefore not aftertouch.
From 6 % of the baseline over the reference the pressure starts, 40 % over it is
127 (`PICOFACE_TOUCH_AT_DEAD_PCT`, `PICOFACE_TOUCH_AT_FULL_PCT`). The hardest
pressed pad counts, sent at most every 20 ms, and 0 as soon as the last note pad
is let go. `PICOFACE_TOUCH_AFTERTOUCH=0` leaves it out. Every instrument sends it
on TRS and USB as channel pressure; what it does in the instrument itself:

| Instrument | Pad pressure |
|---|---|
| D5, JV, M1, VS | channel aftertouch, as the patch has it |
| DX, OB, CM | the modulation wheel; the larger of it and CC 1 counts |
| MD | the modulation wheel up to a third of its travel, without moving the panel's Mod Whl |
| CP, J6, MT, RD, SM, YC | nothing (no aftertouch and no playable modulation in the engine); MIDI out only |

**Touch settings.** Button + pad 4 opens the same page in every instrument: the
left knob switches the aftertouch on and off, the right knob sets the
sensitivity, 1 to 9. A tap of the button, or button + pad 4 again, leaves it.
The sensitivity scales every distance from the baseline (on and off thresholds,
full velocity, aftertouch) from 200 % at 1 over 100 % at 5 to 50 % at 9. The pads
keep playing and the title shows the last velocity and the pressure. Two seconds
after a change it is written to flash, each instrument keeping its own: four
bytes at the end of the instrument's settings record (the trailer in
[veeprom.h](../core/include/veeprom.h)), so no flash outside the existing two
sectors is used. With the aftertouch off nothing is sent on MIDI either.

**Diagnostics.** `-DPICOFACE_EXTRA_DEFINES=PICOFACE_TOUCH_DIAG=1` builds an
image whose screen shows, for each of the sixteen pads, its raw count above its
baseline, inverted while the pad reads as touched, and then the velocity of its
note (`v87`) in place of the baseline. The instrument still plays.
This is the tool for setting the thresholds on a real board.

## Not verified

None of this has run on a pico_test_synth yet. In particular:

- The thresholds are estimates. Neither the raw counts of an untouched pad
  nor a finger's increase has been measured. Use the diagnostics image first.
- The velocity range. The 180 % full scale is a guess at what a firm press
  reads; the diagnostics screen shows each note's velocity to set it by.
- Aftertouch. Its range is an estimate too, and how much further a count rises
  under a finger pressed harder has not been measured on this board.
- The audio and CPU budget with the scan running. The scan is cheap by
  estimate, but the boot benchmark has not been read on this board.
- The TRS MIDI input stage. RX gets the internal pull-up, which is harmless if
  the board has its own.
