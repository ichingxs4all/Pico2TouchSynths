// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71

/**
 * Shared entry point for every instrument in the collection.
 * Brings up hardware, USB, display, audio pool, encoders and persistence,
 * then runs the audio producer loop. The instrument itself is only ever
 * reached through picoface::instrument().
 */

#include <stdio.h>
#include <string.h>

#include "pico/stdlib.h"
#include "hardware/irq.h"
#include "pico/bootrom.h"
#include "hardware/clocks.h"
#if PICO_RP2350
#include "hardware/structs/qmi.h"
#endif

#include "project_config.h"
#include "pico_hw.h"
#include "veeprom.h"
#include "get_serial.h"
#include "midi_input_usb.h"
#include "midi_output_usb.h"
#include "midi_serial.h"
#include "audio_subsystem.h"
#include "u8g2.h"
#include "encoder.h"
#include "push_button.h"
#include "picoface/instrument.h"
#include "touch_panel.h"
#ifdef PICOFACE_ROM_BASE
#include "picoface/rom_region.h"
#endif
#include "octave_overlay.h"

#if __has_include("bsp/board_api.h")
#include "bsp/board_api.h"
#else
#include "bsp/board.h"
#endif

#ifndef PICO_AUDIO_I2S_DMA_IRQ
#define PICO_AUDIO_I2S_DMA_IRQ 0
#endif

#if !defined(PICOFACE_BOARD_PICO_TEST_SYNTH)
Encoder g_encSel(PICOFACE_ENC_SEL_PIO, PICOFACE_ENC_SEL_SM, {PIN_SEL_CLK, PIN_SEL_DT}, PIN_UNUSED, NORMAL_DIR, ROTARY_CPR, false, 444);
Encoder g_encA(pio1, PICOFACE_ENC_A_SM, {PIN_PA_CLK, PIN_PA_DT}, PIN_UNUSED, NORMAL_DIR, ROTARY_CPR, false, 444);
Encoder g_encB(pio1, PICOFACE_ENC_B_SM, {PIN_PB_CLK, PIN_PB_DT}, PIN_UNUSED, NORMAL_DIR, ROTARY_CPR, false, 444);
PushButton g_btSel(PIN_SEL_SW, 50);
PushButton g_btA(PIN_PA_SW, 50);
PushButton g_btB(PIN_PB_SW, 50);
#endif

// The display controller. The PicoFace board carries an SH1106; the
// pico_test_synth an SSD1306, mounted upside down. Both are 128x64 with the
// same tile layout, so the incremental flush below works for either.
#if defined(PICOFACE_OLED_SSD1306)
#define PF_OLED_SETUP(u) \
    u8g2_Setup_ssd1306_i2c_128x64_noname_f((u), U8G2_R2, u8x8_byte_pico_hw_i2c, u8x8_gpio_and_delay_pico)
#else
#define PF_OLED_SETUP(u) \
    u8g2_Setup_sh1106_i2c_128x64_noname_f((u), U8G2_R0, u8x8_byte_pico_hw_i2c, u8x8_gpio_and_delay_pico)
#endif
static audio_buffer_pool_t* g_audio_pool = nullptr;
static u8g2_t g_u8g2;
static MIDIInputUSB g_usbmidi;
static volatile uint32_t g_pio_stall_count = 0;
picoface::ui::Display g_display(&g_u8g2);   // facade, holds only the u8g2 pointer

// One bit per half tile row, 16 in all; a set bit is a row still to be
// pushed out, 0 means idle. Display::flush() sets all of them, its ranged
// overload only the rows that changed, and the main loop pushes one row per
// pass instead of calling a blocking SendBuffer. Deliberately not static: core/src/ui/display.cpp refers to it.
uint16_t picoface_ui_flush_mask = 0;

extern "C" void __not_in_flash_func(i2s_callback_func)()
{
    // Rendering happens in the main loop; the IRQ stays deliberately tiny.
    if (!g_audio_pool) return;
    g_pio_stall_count += audio_i2s_consume_txstall();
}

// -----------------------------------------------------------------------------
// MIDI callbacks
// The MIDIInputUSB callbacks deliver the channel number as the LAST argument,
// the picoface instrument interface expects it as the FIRST - swap them here.
// -----------------------------------------------------------------------------
static void pf_note_on(uint8_t n, uint8_t v, uint8_t c)
{
    picoface::instrument().noteOn(c, n, v);
}

static void pf_note_off(uint8_t n, uint8_t v, uint8_t c)
{
    picoface::instrument().noteOff(c, n, v);
}

#if defined(PICOFACE_BOARD_PICO_TEST_SYNTH)
static uint8_t g_wheel    = 0;   // CC 1 as last received over MIDI
static uint8_t g_padWheel = 0;   // the pads' pressure, where it plays CC 1
#endif

static void pf_cc(uint8_t cc, uint8_t v, uint8_t c)
{
#if defined(PICOFACE_BOARD_PICO_TEST_SYNTH)
    // The wheel and the pads share CC 1; the larger one counts.
    if (cc == 121) g_wheel = 0;
    if (cc == 1) {
        g_wheel = v;
        if (v < g_padWheel) v = g_padWheel;
    }
#endif
    picoface::instrument().controlChange(c, cc, v);
}

static void pf_pc(uint8_t p, uint8_t c)
{
    picoface::instrument().programChange(c, p);
}

static void pf_pb(uint16_t bend14, uint8_t c)
{
    // USB delivers 14-bit offset binary 0..16383, the interface wants -8192..8191
    picoface::instrument().pitchBend(c, (int16_t)((int32_t)bend14 - 8192));
}

static void pf_at(uint8_t v, uint8_t c)
{
    picoface::instrument().channelPressure(c, v);
}

static void pf_sysex(const uint8_t* d, uint16_t len)
{
    picoface::instrument().sysEx(d, len);
}

static void pf_sysex_stream(const uint8_t* d, uint16_t len)
{
    picoface::instrument().sysExStream(d, len);
}

static void pf_realtime(uint8_t status)
{
    picoface::instrument().realtime(status);
}

static void pf_activity(void)
{
    picoface::instrument().midiActivity();
}

// -----------------------------------------------------------------------------
// veeprom lock hooks
// nothing to park - the write runs on core0 between two audio blocks.
// veeprom disables the interrupts itself and restores the QMI flash timing
// afterwards.
// -----------------------------------------------------------------------------
static bool pf_flash_lock(void) { return true; }
static void pf_flash_unlock(void) {}

// -----------------------------------------------------------------------------
// long-press detection and input capture
// -----------------------------------------------------------------------------
static constexpr uint32_t PF_LONG_PRESS_MS = 600;
static uint32_t g_btDownSince[picoface::ui::kButtonCount] = {0, 0, 0};
static bool     g_btLongFired[picoface::ui::kButtonCount] = {false, false, false};

#if defined(PICOFACE_BOARD_PICO_TEST_SYNTH)
// -----------------------------------------------------------------------------
// pico_test_synth: the pads are a keyboard
// -----------------------------------------------------------------------------
// A pad plays the instrument directly, on MIDI channel 1, through the same
// dispatch as a note from either wire -- and goes out on both wires as well, so
// the board doubles as a small controller. The instrument's own receive-channel
// setting applies: one listening on another channel stays silent.
static void pf_pad_note(uint8_t note, uint8_t velocity, bool on)
{
    if (on && velocity == 0) velocity = 1;   // a note-on with 0 would be a note-off
    const uint8_t msg[3] = {(uint8_t)(on ? 0x90 : 0x80), note, (uint8_t)(on ? velocity : 0)};
    if (on) picoface::instrument().noteOn(0, note, msg[2]);
    else    picoface::instrument().noteOff(0, note, 0);
    midiSerial().write(msg, 3);
    if (tud_midi_mounted()) usbMidiOut().write(msg, 3);
}

// Pad pressure: to the instrument as it wants it (Instrument::padPressure), and
// out on both wires as channel pressure.
static void pf_pad_pressure(uint8_t value)
{
    picoface::Instrument& inst = picoface::instrument();
    if (inst.padPressureIsWheel()) {
        g_padWheel = value;
        inst.controlChange(0, 1, value > g_wheel ? value : g_wheel);
    } else {
        inst.padPressure(0, value);
    }
    const uint8_t msg[2] = {0xD0, value};
    midiSerial().write(msg, 2);
    if (tud_midi_mounted()) usbMidiOut().write(msg, 2);
}

// The octave on the display. The instruments draw only when something changed,
// so the core keeps a clean copy of their frame: put back before uiTick(),
// taken again after it, and only then is the octave drawn on top.
static uint8_t  g_cleanFrame[128 * 8];
static bool     g_overlaid   = false;
static int      g_ovOctave   = 0;
static bool     g_ovPopup    = false;
static uint32_t g_ovEvents   = 0;
static uint32_t g_ovPopupAt  = 0;
static constexpr uint32_t PF_OCTAVE_POPUP_MS = 1200;

// The touch settings, the same page in every instrument: button + pad 4 opens
// it, the left knob switches the aftertouch, the right one sets the
// sensitivity, a tap of the button (or button + pad 4 again) leaves it. The
// pads keep playing, so a setting can be tried at once. Stored with the
// instrument's own record (veeprom trailer): a mark, the two values, a check.
static bool     g_tsOpen   = false;
static bool     g_tsShown  = false;
static bool     g_tsSwallow = false;   // until every button is up after leaving
static bool     g_tsDirty  = false;
static uint32_t g_tsEditMs = 0;
static int      g_tsTurnA = 0, g_tsTurnB = 0;
static uint32_t g_tsDrawn  = 0;
static uint8_t  g_tsTries  = 0;
static bool     g_tsPopup  = false;
static constexpr uint8_t PF_TS_MARK = 0x54;   // 'T'

static void pf_touch_settings_load(void)
{
    uint8_t t[VEEPROM_TRAILER_SIZE];
    veeprom_trailer(t);
    if (t[0] != PF_TS_MARK || t[3] != (uint8_t)~(t[0] + t[1] + t[2])) return;
    picoface::panel::setAftertouch(t[1] != 0);
    picoface::panel::setSensitivity(t[2]);
}

// Takes the input away from the instrument while the page is up.
static void pf_touch_settings_input(picoface::ui::InputState& in)
{
    namespace panel = picoface::panel;
    bool anyDown = false;
    for (int i = 0; i < (int) picoface::ui::kButtonCount; ++i) anyDown |= in.buttonDown[i];

    if (panel::takeSettingsPress()) {
        g_tsOpen = !g_tsOpen;
        g_tsTurnA = g_tsTurnB = 0;
        g_tsSwallow = true;
    } else if (g_tsOpen && in.pressed(picoface::ui::Button::Sel)) {
        g_tsOpen = false;
        g_tsSwallow = true;
    } else if (g_tsOpen) {
        constexpr int kTurnA = 4, kTurnB = 8;      // knob steps to the next value
        g_tsTurnA += in.delta(picoface::ui::Encoder::ParamA);
        g_tsTurnB += in.delta(picoface::ui::Encoder::ParamB);
        const bool at   = panel::aftertouch();
        const int  sens = panel::sensitivity();
        if (g_tsTurnA >= kTurnA)  { panel::setAftertouch(true);  g_tsTurnA = 0; }
        if (g_tsTurnA <= -kTurnA) { panel::setAftertouch(false); g_tsTurnA = 0; }
        while (g_tsTurnB >= kTurnB)  { panel::setSensitivity(panel::sensitivity() + 1); g_tsTurnB -= kTurnB; }
        while (g_tsTurnB <= -kTurnB) { panel::setSensitivity(panel::sensitivity() - 1); g_tsTurnB += kTurnB; }
        if (at != panel::aftertouch() || sens != panel::sensitivity()) {
            g_tsDirty = true;
            g_tsTries = 0;
            g_tsEditMs = in.nowMs;
        }
    }
    if (g_tsOpen || g_tsSwallow) {
        const uint32_t now = in.nowMs;
        const uint16_t pot = in.pot;
        in = picoface::ui::InputState{};
        in.nowMs = now;
        in.pot = pot;
        if (!anyDown) g_tsSwallow = false;
    }
}

// Two seconds after the last change, when the instrument has no objection.
static void pf_touch_settings_save(picoface::Instrument& inst, uint32_t nowMs)
{
    if (!g_tsDirty || (uint32_t)(nowMs - g_tsEditMs) < 2000u || !inst.settingsSaveAllowed()) return;
    uint8_t t[VEEPROM_TRAILER_SIZE] = {PF_TS_MARK, (uint8_t) picoface::panel::aftertouch(),
                                       (uint8_t) picoface::panel::sensitivity(), 0};
    t[3] = (uint8_t)~(t[0] + t[1] + t[2]);
    if (veeprom_save_trailer(t) || ++g_tsTries >= 3) g_tsDirty = false;
    else g_tsEditMs = nowMs;
}

static void pf_overlay_begin(void)
{
    if (g_overlaid) memcpy(u8g2_GetBufferPtr(&g_u8g2), g_cleanFrame, sizeof g_cleanFrame);
}

static void pf_overlay_end(uint32_t nowMs)
{
    const int      oct = picoface::panel::octave();
    const uint32_t ev  = picoface::panel::octaveEvents();
    bool popup = g_ovPopup;
    if (ev != g_ovEvents) { g_ovEvents = ev; g_ovPopupAt = nowMs; popup = true; }
    if (popup && (uint32_t)(nowMs - g_ovPopupAt) >= PF_OCTAVE_POPUP_MS) popup = false;

    if (g_tsOpen) {
        namespace panel = picoface::panel;
        const uint32_t show = 1u | (uint32_t) panel::aftertouch() << 1 | (uint32_t) panel::sensitivity() << 2 |
                              (uint32_t) panel::lastVelocity() << 8 | (uint32_t) panel::pressure() << 16;
        if (!g_tsShown || show != g_tsDrawn) picoface_ui_flush_mask = 0xFFFFu;
        g_tsShown = g_overlaid = true;
        g_tsDrawn = show;
        g_ovPopup = popup;
        g_ovOctave = oct;
        memcpy(g_cleanFrame, u8g2_GetBufferPtr(&g_u8g2), sizeof g_cleanFrame);
        picoface::ui::touchSettingsPage(g_display, panel::aftertouch(), panel::sensitivity(),
                                        panel::kSensMax, panel::lastVelocity(), panel::pressure());
        if (popup) picoface::ui::octaveOverlay(g_display, oct, true);
        if (popup != g_tsPopup) picoface_ui_flush_mask = 0xFFFFu;
        g_tsPopup = popup;
        return;
    }
    if (g_tsShown) picoface_ui_flush_mask = 0xFFFFu;     // the instrument's frame is back
    g_tsShown = false;

    const bool on = popup || oct != 0;
    if (on != g_overlaid || popup != g_ovPopup || oct != g_ovOctave) picoface_ui_flush_mask = 0xFFFFu;
    g_overlaid = on;
    g_ovPopup  = popup;
    g_ovOctave = oct;
    if (!on) return;
    memcpy(g_cleanFrame, u8g2_GetBufferPtr(&g_u8g2), sizeof g_cleanFrame);
    picoface::ui::octaveOverlay(g_display, oct, popup);
}

// The firmware gesture's three buttons are virtual here (button + pad 1 +
// pad 2), so the panel reports it separately rather than through buttonDown.
static bool g_fwGesture = false;

static void pf_build_input(picoface::ui::InputState& in, uint32_t nowMs)
{
    picoface::panel::buildInput(in, nowMs, g_fwGesture);
}
#else
static constexpr bool g_fwGesture = false;   // read from buttonDown instead

static void pf_build_input(picoface::ui::InputState& in, uint32_t nowMs)
{
    in.nowMs = nowMs;
    // pot is not wired on every board; instruments that use it read it themselves for now
    in.pot = 0;

    PushButton* buttons[3]  = {&g_btSel, &g_btA, &g_btB};
    Encoder*    encoders[3] = {&g_encSel, &g_encA, &g_encB};

    for (int i = 0; i < 3; ++i) {
        in.encoderDelta[i] = (int8_t)encoders[i]->delta();

        bool toggled = buttons[i]->Toggled();
        bool down    = (buttons[i]->ReadButton() == PushButton::PRESSED);

        in.buttonDown[i] = down;
        // Toggled() fires on both edges, so the level is checked too -
        // otherwise releasing would trigger a second event
        in.buttonPressed[i]   = (toggled && down);
        in.buttonLongPress[i] = false;

        if (down && g_btDownSince[i] == 0) {
            g_btDownSince[i] = nowMs;
            g_btLongFired[i] = false;
        }
        if (down && !g_btLongFired[i] && (nowMs - g_btDownSince[i]) >= PF_LONG_PRESS_MS) {
            in.buttonLongPress[i] = true;
            g_btLongFired[i]      = true;
        }
        if (!down) {
            g_btDownSince[i] = 0;
            g_btLongFired[i] = false;
        }
    }
}
#endif

// -----------------------------------------------------------------------------
// firmware update: into the UF2 bootloader from the panel
// -----------------------------------------------------------------------------
// Ten firmware images share one board, so choosing a different instrument is
// something a user does, not something a factory does once. That makes the
// route into the bootloader part of the interface, and it belongs here rather
// than in a menu: a menu entry would have to be added to all ten instruments,
// while the core already owns the buttons and the display.
//
// The gesture is all three encoder buttons together. No instrument uses that
// combination -- they read single presses and long presses -- and it cannot be
// reached by resting a hand on one knob. After half a second the core takes the
// screen and counts down, so nothing happens invisibly and letting go cancels.
//
// Two details worth knowing:
//
//   The audio pipeline is drained before the jump. All-sound-off is sent first
//   and the main loop keeps rendering for a further 150 ms, so the five buffers
//   already queued in the DMA play out silent. Jumping straight away would
//   leave whatever was queued mid-note in the DAC as the clock stops.
//
//   reset_usb_boot's first argument is a GPIO mask for a USB activity LED, and
//   passing PIN_LED here would be the obvious thing to do. It is deliberately 0:
//   on RP2350 A2 silicon the SDK works around an activity-LED bug by rebooting
//   into RISC-V mode when a LED is named (see PICO_BOOTROM_WORKAROUND_RP2350_
//   A2_ACTIVITY_LED_BUG), which is not what anyone wants from a firmware
//   update. No LED, no workaround, Arm bootloader.
//
// Settings are NOT written on the way out. A flash write stalls execution and
// this is not a normal shutdown; the debounced save in the main loop has had
// two seconds of idle to run long before anyone holds three buttons down.
static constexpr uint32_t PF_FW_ARM_MS   = 500;    // core takes the screen
static constexpr uint32_t PF_FW_HOLD_MS  = 2500;   // committed
static constexpr uint32_t PF_FW_DRAIN_MS = 150;    // silence reaches the DAC
static uint32_t g_fwHoldSince = 0;
static uint32_t g_fwCommitted = 0;
static int32_t  g_fwShown     = -1;                // last second drawn

// Returns true while the core owns the display, so the caller skips uiTick.
// No instrument (nullptr) while the ROM data is missing: nothing is sounding.
static bool pf_firmware_update(picoface::Instrument* inst,
                               const picoface::ui::InputState& in,
                               uint32_t nowMs)
{
    if (g_fwCommitted) {
        if ((nowMs - g_fwCommitted) >= PF_FW_DRAIN_MS) reset_usb_boot(0, 0);
        return true;                                  // never returns from that
    }

    const bool all = g_fwGesture || (in.buttonDown[0] && in.buttonDown[1] && in.buttonDown[2]);
    if (!all) { g_fwHoldSince = 0; g_fwShown = -1; return false; }
    if (g_fwHoldSince == 0) { g_fwHoldSince = nowMs; return false; }

    const uint32_t held = nowMs - g_fwHoldSince;
    if (held < PF_FW_ARM_MS) return false;

    if (held < PF_FW_HOLD_MS) {
        // Redraw only when the digit changes -- three times, not once every
        // 20 ms. The countdown goes out through the incremental flush like
        // everything else, because a blocking full-buffer transfer costs more
        // than the audio lead has (see section 2 of the main loop) and two and
        // a half seconds of stutter is a poor thing to hand someone who is
        // about to let go and cancel.
        const int32_t left = (int32_t)((PF_FW_HOLD_MS - held + 999) / 1000);
        if (left != g_fwShown) {
            g_fwShown = left;
            char line[16];
            snprintf(line, sizeof line, "%ld", (long)left);
            g_display.clear();
            g_display.setFont(u8g2_font_7x13B_tf);
            g_display.drawTextCentered(20, "FIRMWARE");
            g_display.drawTextCentered(42, line);
            g_display.setFont(u8g2_font_6x10_tf);
            g_display.drawTextCentered(58, "let go to cancel");
            g_display.flush();
        }
        return true;
    }

    // Committed: silence every channel, say so, and let the loop drain the
    // queued buffers. Here the blocking transfer is right -- the audio is
    // deliberately over, and the message has to be on the glass before the
    // chip resets.
    if (inst) for (uint8_t ch = 0; ch < 16; ++ch) inst->controlChange(ch, 120, 0);
    u8g2_ClearBuffer(&g_u8g2);
    u8g2_SetFont(&g_u8g2, u8g2_font_7x13B_tf);
    u8g2_DrawStr(&g_u8g2, (128 - u8g2_GetStrWidth(&g_u8g2, "BOOTLOADER")) / 2, 28, "BOOTLOADER");
    u8g2_SetFont(&g_u8g2, u8g2_font_6x10_tf);
    u8g2_DrawStr(&g_u8g2, (128 - u8g2_GetStrWidth(&g_u8g2, "drop a .uf2 on it")) / 2, 46,
                 "drop a .uf2 on it");
    u8g2_SendBuffer(&g_u8g2);
    g_fwCommitted = nowMs;
    return true;
}

#ifdef PICOFACE_ROM_BASE
// The instrument plays from a flash region that was never written, or is not
// what it expects. Say which file to flash and wait for the bootloader gesture,
// which has to keep working here: on a closed case it is the only way to flash
// that file. The instrument is never initialised, so nothing reads the region.
[[noreturn]] static void pf_rom_missing(const char* name, picoface::rom::Status status)
{
    board_init();
    usb_serial_init();
    tusb_init();

    PF_OLED_SETUP(&g_u8g2);
    u8g2_InitDisplay(&g_u8g2);
    u8g2_SetPowerSave(&g_u8g2, 0);
#if defined(PICOFACE_BOARD_PICO_TEST_SYNTH)
    picoface::panel::init([](uint8_t, uint8_t, bool) {}, [](uint8_t) {});
#else
    g_btSel.Init();
    g_btA.Init();
    g_btB.Init();
    g_encSel.init();
    g_encA.init();
    g_encB.init();
#endif

    picoface::ui::InputState input{};
    uint32_t last = 0;
    bool drawn = false;
    while (true) {
        tud_task();
#if defined(PICOFACE_BOARD_PICO_TEST_SYNTH)
        picoface::panel::poll(time_us_32());
#endif
        if (picoface_ui_flush_mask != 0) {
            const unsigned row = (unsigned) __builtin_ctz(picoface_ui_flush_mask);
            u8g2_UpdateDisplayArea(&g_u8g2, (row & 1) ? 8 : 0, (uint8_t)(row >> 1), 8, 1);
            picoface_ui_flush_mask &= (uint16_t) ~(1u << row);
        }
        const uint32_t now = to_ms_since_boot(get_absolute_time());
        if (picoface_ui_flush_mask != 0 || (now - last) < 20) continue;
        last = now;
        pf_build_input(input, now);
        if (pf_firmware_update(nullptr, input, now)) {
            drawn = false;          // it took the screen; redraw when it lets go
        } else if (!drawn) {
            drawn = true;
            g_display.clear();
            g_display.setFont(u8g2_font_7x13B_tf);
            g_display.drawTextCentered(12, name);
            g_display.setFont(u8g2_font_5x7_tf);
            g_display.drawTextCentered(25, picoface::rom::statusText(status));
            g_display.drawTextCentered(37, "Flash this file once:");
            g_display.drawTextCentered(47, PICOFACE_ROM_FILE);
#if defined(PICOFACE_BOARD_PICO_TEST_SYNTH)
            g_display.drawTextCentered(62, "hold button + pads 1+2");
#else
            g_display.drawTextCentered(62, "hold all three buttons");
#endif
            g_display.flush();
        }
    }
}
#endif

#if PICOFACE_BOOT_DIAG && PICO_RP2350
// Eight lines of 5x7 text, scrolling; each call redraws and flushes. The I2C
// baud is re-derived on every call because the stages straddle the clk_sys
// change, and a divider computed at 150 MHz is three times too fast at 444.
static void pf_boot_diag_line(const char *line)
{
    static char lines[8][26];
    static int  n = 0;
    if (n == 8) { memmove(lines[0], lines[1], sizeof lines - sizeof lines[0]); n = 7; }
    snprintf(lines[n++], sizeof lines[0], "%s", line);
    i2c_set_baudrate(PICOFACE_OLED_I2C, PICOFACE_OLED_I2C_HZ);
    u8g2_ClearBuffer(&g_u8g2);
    u8g2_SetFont(&g_u8g2, u8g2_font_5x7_tf);
    for (int i = 0; i < n; i++) u8g2_DrawStr(&g_u8g2, 0, 7 + 8 * i, lines[i]);
    u8g2_SendBuffer(&g_u8g2);
}
#endif

int main(void)
{
    // bring up the chip basics before anything else
#if PICOFACE_BOOT_DIAG && PICO_RP2350
    // Boot diagnostics: the display first, at the bootrom's clock and flash
    // timing, before pico_init() changes any of it. The header is what the
    // bootrom left behind; pico_init() then appends one line per stage. On a
    // board that never reaches the splash, the last line on the screen is the
    // stage it did not survive.
    PF_OLED_SETUP(&g_u8g2);
    u8g2_InitDisplay(&g_u8g2);
    u8g2_SetPowerSave(&g_u8g2, 0);
    {
        char l[26];
        snprintf(l, sizeof l, "DIAG A%u b%u %s", (unsigned)rp2350_chip_version(),
                 (unsigned)rp2350_rom_version(), PICOFACE_VERSION);
        pf_boot_diag_line(l);
        snprintf(l, sizeof l, "T %08x", (unsigned)qmi_hw->m[0].timing);
        pf_boot_diag_line(l);
        snprintf(l, sizeof l, "F %08x", (unsigned)qmi_hw->m[0].rfmt);
        pf_boot_diag_line(l);
        snprintf(l, sizeof l, "C %08x", (unsigned)qmi_hw->m[0].rcmd);
        pf_boot_diag_line(l);
    }
    picoface_boot_diag = pf_boot_diag_line;
#endif
    pico_init();
#if PICOFACE_BOOT_DIAG && PICO_RP2350
    pf_boot_diag_line("init done");
    // Leave it readable: the normal splash below would overwrite it.
    for (int i = 0; i < 4000; i++) sleep_ms(1);
#endif

    // grab the singleton instrument
    picoface::Instrument& inst = picoface::instrument();

#ifdef PICOFACE_ROM_BASE
    {
        const picoface::rom::Status rs = picoface::rom::checkRegion();
        if (rs != picoface::rom::Status::Ok) pf_rom_missing(inst.name(), rs);
    }
#endif

    // Installed before init(), so an instrument may already use the veeprom
    // while starting up.
    veeprom_set_lock_hooks(pf_flash_lock, pf_flash_unlock);
    // Before the scan: it decides which records this instrument may see at all.
    veeprom_set_instrument(inst.name());
    veeprom_init();

    inst.init();   // engine first - it determines its own sample rate

    // board, serial and USB stack
    board_init();
    usb_serial_init();
    tusb_init();

    // display setup (SH1106, 128x64, I2C)
    PF_OLED_SETUP(&g_u8g2);
    u8g2_InitDisplay(&g_u8g2);
    u8g2_SetPowerSave(&g_u8g2, 0);
    u8g2_ClearBuffer(&g_u8g2);

    // splash screen: instrument name and firmware version, both centered
    const char* name = inst.name();
    u8g2_SetFont(&g_u8g2, u8g2_font_7x13B_tf);
    u8g2_DrawStr(&g_u8g2, (128 - u8g2_GetStrWidth(&g_u8g2, name)) / 2, 28, name);
    u8g2_SetFont(&g_u8g2, u8g2_font_6x10_tf);
    u8g2_DrawStr(&g_u8g2, (128 - u8g2_GetStrWidth(&g_u8g2, PICOFACE_VERSION)) / 2, 44, PICOFACE_VERSION);

    // Bottom line: which silicon this is, and the flash clock actually in force.
    // Both come up in bug reports (issue #107 turned on exactly this pair) and
    // neither is otherwise readable: picotool does not report the stepping, and
    // the flash timing is a compile-time choice with a runtime fallback -- if
    // set_sys_clock_hz() misses its target the boot keeps the slack timing, so
    // only the register knows what is really running. Read it, do not assume it.
#if PICO_RP2350
    {
        // CLKDIV encodes the SCK period in system clock cycles; 0 means 256.
        const uint32_t clkdivRaw = qmi_hw->m[0].timing & QMI_M0_TIMING_CLKDIV_BITS;
        const uint32_t clkdiv = clkdivRaw ? clkdivRaw : 256u;
        const uint32_t sysHz    = clock_get_hz(clk_sys);
        const uint32_t coreMHz  = (sysHz + 500000u) / 1000000u;
        const uint32_t flashMHz = (sysHz / clkdiv + 500000u) / 1000000u;
        char hw[32];
        // Q or D/S: whether the bootrom got the flash into quad mode. On a
        // board where it did not, the whole fast-timing path is skipped and
        // the flash keeps the bootrom's own (much slower) clock -- so this
        // letter and that number together say why an instrument feels slow.
        // RXDELAY too: it is the other half of the flash timing, it is the one
        // parameter two builds can differ in while showing the same SCK, and
        // without it an A/B of two timings is unreadable at the device.
        const uint32_t rxdelay =
            (qmi_hw->m[0].timing & QMI_M0_TIMING_RXDELAY_BITS) >> QMI_M0_TIMING_RXDELAY_LSB;
        // The core clock leads: it is what set_sys_clock_hz() may silently have
        // failed to reach (the flash figure is derived from it and would then
        // be misread as a flash problem), and it is the parameter the #107
        // board is suspected on. Reading "core/flash" also makes a set of
        // images that differ only in clock target tellable apart at the device.
        //
        // "b" is the bootrom revision (2/3/4 for A2/A3/A4), read from the ROM
        // itself. The stepping letter comes from CHIP_ID, and A4 is by the
        // datasheet a bootrom-only revision on unchanged silicon: the datasheet
        // gives it REVISION 0x8, yet a chip marked A0A4 in #107 reported A3.
        // The ROM byte does not depend on that mapping, so the two together
        // say what the marking on the package actually corresponds to.
        snprintf(hw, sizeof hw, "A%u b%u %c %u/%u r%u", (unsigned)rp2350_chip_version(),
                 (unsigned)rp2350_rom_version(),
                 picoface_flash_is_quad ? 'Q' : 'D', (unsigned)coreMHz,
                 (unsigned)flashMHz, (unsigned)rxdelay);
        u8g2_SetFont(&g_u8g2, u8g2_font_5x7_tf);
        u8g2_DrawStr(&g_u8g2, (128 - u8g2_GetStrWidth(&g_u8g2, hw)) / 2, 60, hw);
    }
#endif
    u8g2_SendBuffer(&g_u8g2);   // blocking is fine here, audio is not running yet

    // hold the splash for 2000 ms, keeping USB alive
    const absolute_time_t splash_end = make_timeout_time_ms(2000);
    while (!time_reached(splash_end)) {
        tud_task();
        sleep_ms(1);
    }

    // buttons and encoders
#if defined(PICOFACE_BOARD_PICO_TEST_SYNTH)
    // Pads, knobs and button; the pads calibrate here, after the splash, when
    // nobody should be touching them.
    pf_touch_settings_load();
    picoface::panel::init(pf_pad_note, pf_pad_pressure);
#else
    g_btSel.Init();
    g_btA.Init();
    g_btB.Init();
#ifdef PICOFACE_ENC_AB_PIO_GPIO_BASE
    // Encoders A and B sit above GPIO 31 on this board (project_config.h).
    // The base can only move while the PIO holds no program, so before their
    // init(); loud on failure, as in lib/audio.
    if (pio_set_gpio_base(pio1, PICOFACE_ENC_AB_PIO_GPIO_BASE) != PICO_OK)
        panic("encoders: cannot set PIO1 GPIO base %d\n", PICOFACE_ENC_AB_PIO_GPIO_BASE);
#endif
    g_encSel.init();
    g_encA.init();
    g_encB.init();
#endif

    // wire up all MIDI callbacks
    g_usbmidi.setNoteOnCallback(pf_note_on);
    g_usbmidi.setNoteOffCallback(pf_note_off);
    g_usbmidi.setCCCallback(pf_cc);
    g_usbmidi.setProgramChangeCallback(pf_pc);
    g_usbmidi.setPitchBendCallback(pf_pb);
    g_usbmidi.setChannelPressureCallback(pf_at);
    g_usbmidi.setSysExCallback(pf_sysex);
    g_usbmidi.setRealtimeCallback(pf_realtime);
    g_usbmidi.setActivityCallback(pf_activity);

    // DIN MIDI onto the very same dispatch functions - an instrument does
    // not care which wire an event arrived on.
    midiSerial().init();
    midiSerial().setNoteOnCallback(pf_note_on);
    midiSerial().setNoteOffCallback(pf_note_off);
    midiSerial().setCCCallback(pf_cc);
    midiSerial().setProgramChangeCallback(pf_pc);
    midiSerial().setPitchBendCallback(pf_pb);
    midiSerial().setChannelPressureCallback(pf_at);
    midiSerial().setSysExCallback(pf_sysex);
    if (inst.wantsSysExStream()) {
        g_usbmidi.setSysExStreamCallback(pf_sysex_stream);
        midiSerial().setSysExStreamCallback(pf_sysex_stream);
    }
    midiSerial().setRealtimeCallback(pf_realtime);
    midiSerial().setActivityCallback(pf_activity);

    // audio output at the engine's own rate
    g_audio_pool = init_audio(inst.sampleRate(), 6);

    irq_set_priority(DMA_IRQ_0 + PICO_AUDIO_I2S_DMA_IRQ, 0x00);
    irq_set_priority(USBCTRL_IRQ, 0xC0);   // audio DMA must outrank USB

    // Restore persisted settings. An instrument that writes its own veeprom
    // record reports size 0 and restores its state itself.
    {
        const size_t need = inst.settingsSize();
        if (need > 0 && need <= VEEPROM_MAX_PAYLOAD) {
            // static buffer - VEEPROM_MAX_PAYLOAD on the stack would be wasteful here
            static uint8_t buf[VEEPROM_MAX_PAYLOAD];
            uint16_t len = 0, ver = 0;
            if (veeprom_load(buf, sizeof(buf), &len, &ver) && ver == inst.settingsVersion() && len >= need)
                inst.settingsLoad(buf, len);
        }
    }

    // hand the display over to the instrument UI
    inst.uiInit(g_display);

    picoface::ui::InputState input{};
    uint32_t last_ui_ms = 0;
    uint32_t last_edit_ms = 0;
    bool settings_dirty = false;

    while (true) {
        // 1. Audio producer in thread context - interruptible by every IRQ
        // -1 = idle, otherwise the number of buffers still to drain
        static int rateDrain = -1;
        audio_buffer_t* buffer;
        while ((buffer = take_audio_buffer(g_audio_pool, false)) != nullptr) {
            inst.render((int32_t*) buffer->buffer->bytes, buffer->max_sample_count);
            buffer->sample_count = buffer->max_sample_count;
            give_audio_buffer(g_audio_pool, buffer);

            // The core must not switch the hardware rate immediately: the roughly
            // five buffers already queued in the DMA pipeline were rendered at the
            // old rate and would otherwise play back 10-15 ms too fast or too slow.
            // So we count down buffer_count-1 further buffers before actually
            // applying the new rate.
            if (rateDrain > 0) {
                if (--rateDrain == 0) {
                    audio_set_sample_freq(inst.sampleRate());
                    rateDrain = -1;
                }
            }
            // A new signal while a countdown is still running simply re-arms it.
            if (inst.consumeSampleRateChange()) rateDrain = 5;
        }

        // 2. Incremental display flush
        // Half tile rows, roughly 1.5 ms of I2C each, so the audio lead does not collapse.
        //
        // Stands aside while MIDI still has bytes queued. The transmit queue is
        // topped up once per pass, so a 1.5 ms I2C block between two passes
        // paces a SysEx dump at roughly a TinyUSB FIFO per 1.5 ms: a 241-byte
        // voice takes about six of those, some 9 ms, where USB itself would be
        // done in four 1 ms frames. An editor reading a voice sees the gaps; the
        // display catches up a few milliseconds later and nobody sees that.
        //
        // Not while the queue is stalled, though: a host that has enumerated
        // the device but reads nothing (a PC with no MIDI program open) never
        // empties it, and waiting for that froze display and encoders of the
        // reface ports three seconds after boot - the UI tick below only runs
        // once the flush is done (#161).
        if (picoface_ui_flush_mask != 0 && (usbMidiOut().empty() || usbMidiOut().stalled())) {
            const unsigned row = (unsigned) __builtin_ctz(picoface_ui_flush_mask);   // lowest pending
            u8g2_UpdateDisplayArea(&g_u8g2, (row & 1) ? 8 : 0, (uint8_t)(row >> 1), 8, 1);
            picoface_ui_flush_mask &= (uint16_t) ~(1u << row);
        }

        // 3. USB and DIN MIDI
        // Drain the transmit queue right after tud_task(): that is the point at
        // which the completion callback has freed the endpoint, so the TinyUSB
        // FIFO has room again. A reface DX voice dump is several USB frames
        // long and leaves over as many iterations as it needs.
        tud_task();
        usbMidiOut().process();
        g_usbmidi.process();
        midiSerial().process();

        // Report I2S underruns to the instrument so it can shed load.
        // (g_i2s_underrun_count comes from audio_i2s.h via audio_subsystem.h)
        static uint32_t last_underrun = 0;
        if (g_i2s_underrun_count > last_underrun) {
            last_underrun = g_i2s_underrun_count;
            inst.onAudioUnderrun();
        }

#if defined(PICOFACE_BOARD_PICO_TEST_SYNTH)
        picoface::panel::poll(time_us_32());
#endif

        const uint32_t now = to_ms_since_boot(get_absolute_time());

        // 4. UI tick, at most every 20 ms and only while the display is not being pushed out
        // uiTick draws into the u8g2 buffer only; Display::flush() just arms the incremental push.
        if (picoface_ui_flush_mask == 0 && (now - last_ui_ms) >= 20) {
            pf_build_input(input, now);
#if defined(PICOFACE_BOARD_PICO_TEST_SYNTH) && !PICOFACE_TOUCH_DIAG
            pf_touch_settings_input(input);
#endif
            const bool edited = input.encoderDelta[0] || input.encoderDelta[1] || input.encoderDelta[2] || input.buttonPressed[0] || input.buttonPressed[1] || input.buttonPressed[2];
            // The three-button gesture owns the screen while it is held, so the
            // instrument does not draw over the countdown.
#if defined(PICOFACE_BOARD_PICO_TEST_SYNTH) && PICOFACE_TOUCH_DIAG
            // Touch diagnostics (-DPICOFACE_EXTRA_DEFINES=PICOFACE_TOUCH_DIAG=1):
            // the instrument still plays, but the screen shows every pad's raw
            // count over its baseline, inverted while it reads as touched, with
            // the velocity of its note in place of the baseline.
            if (!pf_firmware_update(&inst, input, now)) {
                g_display.clear();
                g_display.setFont(u8g2_font_5x7_tf);
                for (int i = 0; i < 16; ++i) {
                    char cell[12];
                    snprintf(cell, sizeof cell, "%lu", (unsigned long)picoface::panel::padRaw(i));
                    const int16_t x = (int16_t)((i % 4) * 32), y = (int16_t)((i / 4) * 16);
                    if (picoface::panel::padTouched(i)) g_display.drawBox(x, y, 31, 15);
                    u8g2_SetDrawColor(&g_u8g2, picoface::panel::padTouched(i) ? 0 : 1);
                    g_display.drawText((int16_t)(x + 1), (int16_t)(y + 7), cell);
                    if (picoface::panel::padTouched(i))
                        snprintf(cell, sizeof cell, "v%u", (unsigned)picoface::panel::padVelocity(i));
                    else
                        snprintf(cell, sizeof cell, "%lu", (unsigned long)picoface::panel::padBaseline(i));
                    g_display.drawText((int16_t)(x + 1), (int16_t)(y + 14), cell);
                    u8g2_SetDrawColor(&g_u8g2, 1);
                }
                g_display.flush();
            }
#else
#if defined(PICOFACE_BOARD_PICO_TEST_SYNTH)
            // The countdown overwrites the frame; put the copy back after it
            // (only there is one while the octave is showing).
            static bool fwOwned = false;
            if (pf_firmware_update(&inst, input, now)) {
                fwOwned = true;
            } else {
                pf_overlay_begin();
                if (fwOwned && g_overlaid) picoface_ui_flush_mask = 0xFFFFu;
                fwOwned = false;
                inst.uiTick(g_display, input);
                pf_overlay_end(now);
            }
#else
            if (!pf_firmware_update(&inst, input, now)) inst.uiTick(g_display, input);
#endif
#endif
            last_ui_ms = now;
            if (edited) { settings_dirty = true; last_edit_ms = now; }
        }

#if defined(PICOFACE_BOARD_PICO_TEST_SYNTH)
        pf_touch_settings_save(inst, now);
#endif

        // 5. Debounced settings save while idle, 2000 ms after the last operation
        // Only encoder and button operation marks the state dirty - changes arriving over MIDI stay deliberately transient.
        // An instrument can postpone the write, e.g. while notes are still sounding.
        static uint8_t save_retries = 0;
        if (settings_dirty && (now - last_edit_ms) > 2000u && inst.settingsSaveAllowed()) {
            const size_t need = inst.settingsSize();
            if (need > 0 && need <= VEEPROM_MAX_PAYLOAD) {
                static uint8_t buf[VEEPROM_MAX_PAYLOAD];
                inst.settingsSave(buf, need);
                if (veeprom_save(buf, (uint16_t) need, inst.settingsVersion())) {
                    settings_dirty = false;
                    save_retries = 0;
                } else {
                    // A failed write must not drop the edit; the failed slot is
                    // non-blank, so the veeprom sector-jump rule routes the retry
                    // to the other sector. Giving up after three attempts avoids
                    // hammering bad flash every two seconds.
                    if (++save_retries >= 3u) {
                        settings_dirty = false;
                        save_retries = 0;
                    } else {
                        last_edit_ms = now; // retry after another 2000 ms
                    }
                }
            } else {
                settings_dirty = false;
            }
            // Swallow the save-induced underrun delta so the instrument's
            // underrun hook does not fire on the next pass.
            last_underrun = g_i2s_underrun_count;
        }
    }

    return 0;
}
