// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71

// octave_overlay.h - the keyboard octave on top of an instrument's frame
// (pico_test_synth): a popup while it is being switched, a badge in the title
// row for as long as it is not 0. And the touch settings page.
#ifndef PICOFACE_OCTAVE_OVERLAY_H
#define PICOFACE_OCTAVE_OVERLAY_H

#include "picoface/ui.h"

namespace picoface {
namespace ui {

void octaveOverlay(Display& d, int octave, bool popup);

// The whole screen. Velocity and pressure are the last ones played, to set the
// sensitivity by.
void touchSettingsPage(Display& d, bool aftertouch, int sens, int sensMax, int velocity, int pressure);

} // namespace ui
} // namespace picoface

#endif // PICOFACE_OCTAVE_OVERLAY_H
