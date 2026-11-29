// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71

// touch_panel.h - the front panel of the pico_test_synth board.
//
// That board has two potentiometers, one button and sixteen capacitive pads
// where the PicoFace board has three encoders with push buttons. The
// instruments are written against the encoders (picoface::ui::InputState), so
// this driver produces exactly that snapshot from the controls there are, and
// plays the pads as a keyboard on the side:
//
//   left knob                 ParamA encoder
//   right knob                ParamB encoder
//   button + either knob      SEL encoder
//   button, tapped            SEL press
//   button, held 0.6 s        SEL long press (only if nothing else was used)
//   button + pad 1 / pad 16   keyboard octave down / up
//   button + pad 2 / pad 3    ParamA / ParamB button (press, long press)
//   button + pad 4            touch settings (see picoface_main.cpp)
//   button + pad 1 + pad 2    held: firmware update (the three-button gesture)
//   pads, button up           notes, chromatic from C3 (MIDI 48), with velocity
//
// The knobs are absolute and the encoders they stand for are not; each knob
// turns its travel into about a hundred steps, and turns them faster when it
// is moved fast. See docs/PICO_TEST_SYNTH.md.
//
// Only built into the pico_test_synth variant; everything here is a no-op
// otherwise.
#ifndef PICOFACE_TOUCH_PANEL_H
#define PICOFACE_TOUCH_PANEL_H

#include <cstdint>

#include "picoface/ui.h"

namespace picoface {
namespace panel {

// A pad went down (on = true) or up. 'note' is the MIDI note it plays; the
// note-off always carries the note the note-on had, whatever the octave is by
// then. 'velocity' is 1..127 for a note-on, from how fast and how fully the
// finger covered the pad (see touch_panel.cpp), and 0 for a note-off.
using NoteFn = void (*)(uint8_t note, uint8_t velocity, bool on);

// Aftertouch, 0..127: the hardest-pressed sounding pad. Called on a change, at
// most every 20 ms, and with 0 at once when the last note pad is let go.
using PressureFn = void (*)(uint8_t value);

// Pins, ADC and the touch baseline. Call once, with nobody touching the pads
// (the splash is over by then; a pad held during it calibrates itself back
// down within a few hundred milliseconds of being let go).
void init(NoteFn onNote, PressureFn onPressure);

// Every main-loop pass. Scans the pads and the button every 2 ms and reports
// pad notes through the callback right away, not at the 20 ms UI rate.
void poll(uint32_t nowUs);

// Fills the snapshot for one UI tick. 'firmwareGesture' is true while the
// three-button combination is held.
void buildInput(ui::InputState& in, uint32_t nowMs, bool& firmwareGesture);

// Diagnostics: raw count and baseline of a pad, in loop iterations.
uint32_t padRaw(int pad);
uint32_t padBaseline(int pad);
bool     padTouched(int pad);

// Touch settings. The sensitivity, 1..9 with 5 the tuned defaults, scales how
// far a pad has to read over its baseline: to count as touched, for velocity
// 127, and for aftertouch. Higher needs less finger.
constexpr int kSensMin = 1, kSensMax = 9, kSensDefault = 5;
void setSensitivity(int level);
int  sensitivity();
void setAftertouch(bool on);
bool aftertouch();
uint8_t pressure();              // the last one reported, 0..127
uint8_t lastVelocity();          // velocity of the last pad note
bool takeSettingsPress();        // button + pad 4 since the last call

// The keyboard octave, -3..3, and a count that moves whenever an octave pad
// was used (also at the end of the range), for the display.
int      octave();
uint32_t octaveEvents();

uint8_t  padVelocity(int pad);   // velocity of the pad's last note

} // namespace panel
} // namespace picoface

#endif // PICOFACE_TOUCH_PANEL_H
