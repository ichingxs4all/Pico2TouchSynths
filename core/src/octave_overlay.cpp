// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71

#include "octave_overlay.h"

#include <cstdio>

#include "u8g2.h"
#include "picoface/ui_kit.h"

namespace picoface {
namespace ui {

namespace {

constexpr int kBadgeW = 17;
constexpr int kBadgeH = 11;

// The rightmost stretch of the title row with nothing drawn in it, so the badge
// covers neither the title nor the page dots. The row is tile row 0 and the
// upper half of row 1; a free column is all lit (the kit's header bar) or all
// dark. The right edge when there is none.
int freeColumn(const uint8_t* buf)
{
    int run = 0;
    for (int x = 127; x >= 0; --x) {
        const uint8_t a = buf[x], b = buf[128 + x] & 0x07;
        const bool free = (a == 0xFF && b == 0x07) || (a == 0 && b == 0);
        run = free ? run + 1 : 0;
        if (run >= kBadgeW + 2) return x + 1;
    }
    return 128 - kBadgeW;
}

} // namespace

void octaveOverlay(Display& d, int octave, bool popup)
{
    u8g2_t* u = d.raw();
    const u8g2_t state = *u;       // font, colour, position mode: the instrument's
    char text[8];
    snprintf(text, sizeof text, octave ? "%+d" : "%d", octave);

    if (popup) {
        kit::popup(d, "OCTAVE", text);
    } else if (octave != 0) {
        const uint8_t* buf = u8g2_GetBufferPtr(u);
        const int  x   = freeColumn(buf);
        const bool lit = buf[x] != 0;          // on the bar: dark badge, and vice versa
        u8g2_SetFontPosBaseline(u);
        u8g2_SetFontMode(u, 1);
        u8g2_SetDrawColor(u, lit ? 0 : 1);
        u8g2_DrawBox(u, x, 0, kBadgeW, kBadgeH);
        u8g2_SetDrawColor(u, lit ? 1 : 0);
        u8g2_SetFont(u, u8g2_font_6x10_tf);
        u8g2_DrawStr(u, x + (kBadgeW - u8g2_GetStrWidth(u, text) + 1) / 2, 9, text);
    }
    *u = state;
}

void touchSettingsPage(Display& d, bool aftertouch, int sens, int sensMax, int velocity, int pressure)
{
    u8g2_t* u = d.raw();
    const u8g2_t state = *u;
    char title[24], level[8];
    snprintf(title, sizeof title, "TOUCH  v%d a%d", velocity, pressure);
    snprintf(level, sizeof level, "%d", sens);
    d.clear();
    kit::header(d, title);
    kit::panelDuo(d, {"Aftertch", aftertouch ? "On" : "Off", -1.0f, false},
                     {"Sens", level, (float)(sens - 1) / (float)(sensMax - 1), false});
    *u = state;
}

} // namespace ui
} // namespace picoface
