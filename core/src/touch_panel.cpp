// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71

// touch_panel.cpp - pads, knobs and button of the pico_test_synth.
// What the controls do is in touch_panel.h; how the pads are read is below.
#include "touch_panel.h"

#if defined(PICOFACE_BOARD_PICO_TEST_SYNTH)

#include "pico/stdlib.h"
#include "hardware/adc.h"
#include "hardware/gpio.h"
#include "hardware/sync.h"

#include "project_config.h"

// ---------------------------------------------------------------------------
// How a pad is read
//
// Each pad is a copper area on a GPIO with a 1M pull-up to 3V3. Driven low and
// then let go, the pin climbs back through that resistor at a rate set by the
// pad's capacitance, and a finger adds capacitance. The time until the input
// reads high is the measurement -- the same principle as CircuitPython's
// touchio, which the board's own examples use with Pull.UP.
//
// All sixteen are measured at once: they are discharged together, released
// together, and one loop polls the input register and notes, per pin, the
// iteration in which it went high. The unit is "loop iterations", which
// depends on the core clock (444 or 480 MHz), so nothing below is absolute:
// every threshold is relative to a baseline learned at boot and tracked
// afterwards.
//
// Interrupts are off for the polling loop only -- an interrupt in the middle
// would stretch a count and read as a touch. The loop is capped at a few times
// the largest baseline, which on the reference build is a few tens of
// microseconds every 2 ms; the audio pipeline has milliseconds of lead.
//
// Why pull-UP matters on this chip: the RP2350's erratum E9 lets a GPIO with
// its input enabled hold itself at about 2 V against a weak pull-down, so a
// pad that is meant to decay through 1M to ground never gets there. That is
// why todbot's first pico_test_synth (pull-downs) cannot work with a Pico 2
// and the pico_test_synth2 has pull-ups. A pad that never rises during the
// calibration -- no pull-up fitted, or the first board -- is switched off
// rather than allowed to cost the full cap on every scan.
// ---------------------------------------------------------------------------

namespace {

constexpr int      kPads      = PICOFACE_TOUCH_PAD_COUNT;
constexpr uint32_t kPadMask   = ((1u << kPads) - 1u) << PIN_TOUCH_FIRST;
constexpr uint32_t kScanUs    = 2000;
constexpr uint32_t kCalCap    = 60000;   // ~1 ms at 444 MHz: only during calibration
constexpr uint32_t kMinCap    = 500;
constexpr uint32_t kMaxCap    = 30000;

// Touch thresholds, percent of the baseline, plus a floor in counts so a pad
// with a very short baseline does not trigger on noise. Overridable for a
// board whose pads come out more or less sensitive.
#ifndef PICOFACE_TOUCH_ON_PCT
#define PICOFACE_TOUCH_ON_PCT 120
#endif
#ifndef PICOFACE_TOUCH_OFF_PCT
#define PICOFACE_TOUCH_OFF_PCT 110
#endif
#ifndef PICOFACE_TOUCH_MIN_DELTA
#define PICOFACE_TOUCH_MIN_DELTA 24
#endif

// Velocity. The pads sense no pressure, only capacitance, so the velocity is
// read from how far over its baseline a pad already is by the time its touch
// is confirmed (the larger of the two confirming scans, 2 and 4 ms after the
// count first crossed the on-threshold). A finger that strikes fast and flat
// covers the pad at once and reads high; one that creeps on, or only grazes
// it with a fingertip, is still close to the threshold. Just over the
// threshold is PICOFACE_TOUCH_VEL_MIN, PICOFACE_TOUCH_VEL_FULL_PCT of the
// baseline (or more) is 127, with a square-root curve between them so that
// the middle of the range is easy to reach. PICOFACE_TOUCH_VELOCITY=0 plays
// every pad at the fixed velocity of 100 as before.
#ifndef PICOFACE_TOUCH_VELOCITY
#define PICOFACE_TOUCH_VELOCITY 1
#endif
#ifndef PICOFACE_TOUCH_VEL_FULL_PCT
#define PICOFACE_TOUCH_VEL_FULL_PCT 180
#endif
#ifndef PICOFACE_TOUCH_VEL_MIN
#define PICOFACE_TOUCH_VEL_MIN 20
#endif

// Aftertouch. A finger pressed harder flattens and covers more of its pad, so
// the count goes on rising after the strike. The reference is the highest
// smoothed count of the first kPressSettleMs -- a hard strike alone is not
// aftertouch -- and follows the finger down when it eases off. The count has to
// rise PICOFACE_TOUCH_AT_DEAD_PCT of the baseline over it before anything is
// sent, and PICOFACE_TOUCH_AT_FULL_PCT is 127. PICOFACE_TOUCH_AFTERTOUCH=0
// leaves it out.
#ifndef PICOFACE_TOUCH_AFTERTOUCH
#define PICOFACE_TOUCH_AFTERTOUCH 1
#endif
#ifndef PICOFACE_TOUCH_AT_DEAD_PCT
#define PICOFACE_TOUCH_AT_DEAD_PCT 6
#endif
#ifndef PICOFACE_TOUCH_AT_FULL_PCT
#define PICOFACE_TOUCH_AT_FULL_PCT 40
#endif
static_assert(PICOFACE_TOUCH_AT_FULL_PCT > PICOFACE_TOUCH_AT_DEAD_PCT, "aftertouch range");
constexpr uint32_t kPressSettleMs = 120;
constexpr uint32_t kPressSendMs   = 20;

constexpr uint8_t  kKeyboardBase = 48;   // pad 1 = C3, as in the board's examples
constexpr int      kOctaveMin    = -3;
constexpr int      kOctaveMax    = 3;
constexpr int      kPadOctDown   = 0;    // with the button: the outermost pads
constexpr int      kPadOctUp     = kPads - 1;
constexpr int      kPadFuncA     = 1;    // with the button: ParamA button
constexpr int      kPadFuncB     = 2;    // with the button: ParamB button
constexpr int      kPadSettings  = 3;    // with the button: touch settings
constexpr int      kPadFirmware  = 1;    // together with kPadOctDown: firmware update
constexpr uint8_t  kFixedVelocity = 100; // PICOFACE_TOUCH_VELOCITY=0
constexpr uint32_t kLongPressMs  = 600;  // same as the encoder buttons

enum class Role : uint8_t { None, Note, Func, Gesture };

uint32_t s_mask = kPadMask;              // pads that passed the calibration
uint32_t s_cap  = kCalCap;
uint32_t s_raw[kPads];
uint32_t s_base16[kPads];                // baseline, 1/16 counts
uint8_t  s_streak[kPads];
bool     s_touched[kPads];
Role     s_role[kPads];
uint8_t  s_note[kPads];
uint32_t s_peak[kPads];                  // highest count while a touch is being confirmed
uint8_t  s_vel[kPads];                   // velocity of the pad's last note
int      s_octave = 0;
uint32_t s_octEvents = 0;
bool     s_octLowered = false;           // the octave-down pad's touch moved s_octave
uint32_t s_lastScanUs = 0;

int32_t  s_press16[kPads];               // smoothed count, 1/16
int32_t  s_pressRef16[kPads];            // .. and where the finger settled
uint32_t s_noteSinceMs[kPads];
uint8_t  s_pressure = 0;                 // last one reported
uint32_t s_pressSentMs = 0;

picoface::panel::NoteFn s_onNote = nullptr;
picoface::panel::PressureFn s_onPressure = nullptr;

// Button, debounced at the scan rate.
bool     s_btn         = false;
uint8_t  s_btnStreak   = 0;
bool     s_btnLatch    = false;          // a press happened since the last UI tick
uint32_t s_btnSinceMs  = 0;
bool     s_shiftUsed   = false;          // a knob or pad was used during this press

// Function pads (A, B) as buttons.
bool     s_funcLatch[2]  = {false, false};
uint32_t s_funcSinceMs[2] = {0, 0};
bool     s_funcLongDone[2] = {false, false};

// Sensitivity: what every distance from the baseline is multiplied by, percent.
constexpr uint8_t kSensPct[picoface::panel::kSensMax] = {200, 170, 145, 120, 100, 85, 72, 60, 50};
int      s_sens       = picoface::panel::kSensDefault;
uint32_t s_sensPct    = 100;
bool     s_at         = true;
bool     s_setLatch   = false;
uint8_t  s_lastVel    = 0;

uint32_t onThreshold(uint32_t base)
{
    uint32_t d = base * (PICOFACE_TOUCH_ON_PCT - 100) * s_sensPct / 10000;
    const uint32_t lo = PICOFACE_TOUCH_MIN_DELTA * s_sensPct / 100;
    if (d < lo) d = lo;
    return base + d;
}

uint32_t offThreshold(uint32_t base)
{
    uint32_t d = base * (PICOFACE_TOUCH_OFF_PCT - 100) * s_sensPct / 10000;
    const uint32_t lo = PICOFACE_TOUCH_MIN_DELTA / 2 * s_sensPct / 100;
    if (d < lo) d = lo;
    return base + d;
}

// The velocity of a touch whose highest count during the confirmation was
// 'peak'. Integer square root of the position between the on-threshold and
// the full-scale count, in 1/4096.
uint8_t velocityOf(uint32_t base, uint32_t peak)
{
#if PICOFACE_TOUCH_VELOCITY
    const uint32_t on = onThreshold(base);
    uint32_t full = base + base * (PICOFACE_TOUCH_VEL_FULL_PCT - 100) * s_sensPct / 10000;
    if (full < on + PICOFACE_TOUCH_MIN_DELTA) full = on + PICOFACE_TOUCH_MIN_DELTA;
    if (peak <= on) return PICOFACE_TOUCH_VEL_MIN;
    if (peak >= full) return 127;
    const uint32_t x = (peak - on) * 4096u / (full - on);   // 0..4095
    uint32_t r = 0;                                          // sqrt(x * 4096), 0..4095
    for (uint32_t bit = 1u << 11; bit; bit >>= 1) {
        const uint32_t t = r | bit;
        if (t * t <= x * 4096u) r = t;
    }
    return (uint8_t)(PICOFACE_TOUCH_VEL_MIN + (127 - PICOFACE_TOUCH_VEL_MIN) * r / 4096u);
#else
    (void) base; (void) peak;
    return kFixedVelocity;
#endif
}

// One measurement of every pad in 'mask'. RAM resident: an XIP cache miss in
// the loop would be a count. Pads that do not rise within 'cap' read 'cap'.
void __not_in_flash_func(measure)(uint32_t mask, uint32_t cap, uint32_t* out)
{
    // Output latch is low (set once in init); enable the drivers to discharge.
    gpio_set_dir_out_masked(mask);
    busy_wait_at_least_cycles(500);

    const uint32_t irq = save_and_disable_interrupts();
    gpio_set_dir_in_masked(mask);
    uint32_t pending = mask;
    uint32_t n = 0;
    while (pending && n < cap) {
        const uint32_t high = gpio_get_all() & pending;
        if (high) {
            pending &= ~high;
            uint32_t h = high;
            while (h) {
                out[__builtin_ctz(h) - PIN_TOUCH_FIRST] = n;
                h &= h - 1;
            }
        }
        ++n;
    }
    restore_interrupts(irq);

    while (pending) {
        out[__builtin_ctz(pending) - PIN_TOUCH_FIRST] = cap;
        pending &= pending - 1;
    }
}

void padDown(int i, uint32_t nowMs, uint8_t velocity)
{
    if (s_btn) {
        // With the button held the pads are function keys, and using one
        // means the button press was a shift, not a SEL press.
        s_role[i]   = Role::Func;
        s_shiftUsed = true;
        // The firmware gesture's two pads are octave-down and ParamA on their
        // own. Once both are down neither does its own job: an octave step
        // already taken is taken back, ParamA is let go.
        if (i == kPadOctDown || i == kPadFirmware) {
            const int o = (i == kPadOctDown) ? kPadFirmware : kPadOctDown;
            if (s_touched[o] && (s_role[o] == Role::Func || s_role[o] == Role::Gesture)) {
                if (s_octLowered) { ++s_octave; ++s_octEvents; }
                s_octLowered = false;
                s_role[i] = s_role[o] = Role::Gesture;
                return;
            }
        }
        if (i == kPadOctDown) {
            s_octLowered = s_octave > kOctaveMin;
            if (s_octLowered) --s_octave;
            ++s_octEvents;
        }
        if (i == kPadSettings) s_setLatch = true;
        if (i == kPadOctUp) {
            if (s_octave < kOctaveMax) ++s_octave;
            ++s_octEvents;
        }
        if (i == kPadFuncA || i == kPadFuncB) {
            const int k = (i == kPadFuncA) ? 0 : 1;
            s_funcLatch[k]    = true;
            s_funcSinceMs[k]  = nowMs;
            s_funcLongDone[k] = false;
        }
        return;
    }
    int note = kKeyboardBase + 12 * s_octave + i;
    if (note < 0) note = 0;
    if (note > 127) note = 127;
    s_role[i] = Role::Note;
    s_note[i] = (uint8_t) note;
    s_vel[i]  = velocity;
    s_lastVel = velocity;
    s_press16[i] = s_pressRef16[i] = (int32_t)(s_raw[i] << 4);
    s_noteSinceMs[i] = nowMs;
    if (s_onNote) s_onNote(s_note[i], velocity, true);
}

void padUp(int i)
{
    if (s_role[i] == Role::Note && s_onNote) s_onNote(s_note[i], 0, false);
    s_role[i] = Role::None;
}

#if PICOFACE_TOUCH_AFTERTOUCH
void pressure(uint32_t nowMs)
{
    bool any = false;
    int32_t best = 0;
    for (int i = 0; i < kPads; ++i) {
        if (!s_touched[i] || s_role[i] != Role::Note) continue;
        any = s_at;
        s_press16[i] += ((int32_t)(s_raw[i] << 4) - s_press16[i]) / 8;   // ~16 ms
        const int32_t p = s_press16[i];
        if ((uint32_t)(nowMs - s_noteSinceMs[i]) < kPressSettleMs) {
            if (p > s_pressRef16[i]) s_pressRef16[i] = p;
            continue;
        }
        if (p < s_pressRef16[i]) s_pressRef16[i] += (p - s_pressRef16[i]) / 32;   // ~64 ms
        const int32_t base = (int32_t) s_base16[i];
        const int32_t dead = (int32_t)((int64_t) base * PICOFACE_TOUCH_AT_DEAD_PCT * (int32_t) s_sensPct / 10000);
        const int32_t span = (int32_t)((int64_t) base * (PICOFACE_TOUCH_AT_FULL_PCT - PICOFACE_TOUCH_AT_DEAD_PCT) *
                                       (int32_t) s_sensPct / 10000);
        const int32_t over = p - s_pressRef16[i] - dead;
        if (over <= 0 || span <= 0 || !s_at) continue;
        int32_t v = over >= span ? 127 : (int32_t)((int64_t) over * 127 / span);
        if (v > best) best = v;
    }
    if (best == s_pressure) return;
    // Steps of one are noise, except at the two ends. Letting go is at once.
    const int32_t d = best - (int32_t) s_pressure;
    if (d >= -1 && d <= 1 && best != 0 && best != 127) return;
    if (any && (uint32_t)(nowMs - s_pressSentMs) < kPressSendMs) return;
    s_pressSentMs = nowMs;
    s_pressure = (uint8_t) best;
    if (s_onPressure) s_onPressure(s_pressure);
}
#endif

void scan(uint32_t nowMs)
{
    if (s_mask) measure(s_mask, s_cap, s_raw);

    uint32_t maxOn = 0, maxBase = 0;
    for (int i = 0; i < kPads; ++i) {
        if (!(s_mask & (1u << (i + PIN_TOUCH_FIRST)))) continue;
        const uint32_t base = s_base16[i] >> 4;
        const uint32_t on   = onThreshold(base);
        const uint32_t off  = offThreshold(base);
        const uint32_t raw  = s_raw[i];
        if (on > maxOn) maxOn = on;
        if (base > maxBase) maxBase = base;

        if (!s_touched[i]) {
            if (raw > on) {
                if (s_streak[i] == 0 || raw > s_peak[i]) s_peak[i] = raw;
                if (++s_streak[i] >= 2) {
                    s_touched[i] = true;
                    s_streak[i]  = 0;
                    padDown(i, nowMs, velocityOf(base, s_peak[i]));
                }
            } else {
                s_streak[i] = 0;
                // Track the baseline while untouched: down quickly (a pad held
                // during calibration, or warming up), up slowly (drift).
                const int32_t r16 = (int32_t)(raw << 4);
                const int32_t b16 = (int32_t) s_base16[i];
                if (r16 < b16)      s_base16[i] = (uint32_t)(b16 + ((r16 - b16) >> 2));
                else if (raw < off) s_base16[i] = (uint32_t)(b16 + ((r16 - b16) >> 7));
            }
        } else {
            if (raw < off) {
                if (++s_streak[i] >= 2) { s_touched[i] = false; s_streak[i] = 0; padUp(i); }
            } else {
                s_streak[i] = 0;
            }
        }
    }
#if PICOFACE_TOUCH_AFTERTOUCH
    pressure(nowMs);
#endif

    // Room for the softest setting's full velocity and pressure, whatever the
    // sensitivity makes of the threshold.
    uint32_t cap = maxBase * 7 / 2;
    if (cap < maxOn * 2) cap = maxOn * 2;
    if (cap < kMinCap) cap = kMinCap;
    if (cap > kMaxCap) cap = kMaxCap;
    s_cap = cap;

    // Button: three equal reads in a row (6 ms) to change state.
    const bool raw = !gpio_get(PIN_PANEL_BUTTON);
    if (raw != s_btn) {
        if (++s_btnStreak >= 3) {
            s_btn = raw;
            s_btnStreak = 0;
            if (raw) {
                s_btnLatch  = true;
                s_btnSinceMs = nowMs;
                s_shiftUsed = false;
            }
        }
    } else {
        s_btnStreak = 0;
    }
}

// --- knobs -------------------------------------------------------------------
// A pot is absolute and the encoder it replaces is relative, so the travel is
// cut into steps and a step change is reported as a delta. The steps have
// hysteresis (a quarter step either way), so a pot resting on a boundary does
// not chatter. Fast movement counts double, which is the closest a pot gets to
// an encoder's second turn.
struct Knob {
    uint8_t adc;
    int32_t f16;     // filtered reading, 1/16 LSB
    int32_t pos;     // current step
};
constexpr int32_t kStep16 = 40 * 16;        // ~102 steps over 0..4095
constexpr int32_t kHyst16 = kStep16 / 4;
Knob s_knob[2] = {{0, 0, 0}, {1, 0, 0}};    // left = ADC0 (GP26), right = ADC1 (GP27)

int32_t readAdc(uint8_t ch)
{
    adc_select_input(ch);
    uint32_t sum = 0;
    for (int k = 0; k < 8; ++k) sum += adc_read();
    return (int32_t)(sum >> 3);
}

int8_t knobDelta(Knob& k)
{
    const int32_t v16 = readAdc(k.adc) << 4;
    k.f16 += (v16 - k.f16) >> 1;
    const int32_t before = k.pos;
    while (k.f16 > (k.pos + 1) * kStep16 + kHyst16) ++k.pos;
    while (k.f16 < k.pos * kStep16 - kHyst16)       --k.pos;
    int32_t d = k.pos - before;
    if (d >= 3 || d <= -3) d *= 2;
    if (d > 127) d = 127;
    if (d < -127) d = -127;
    return (int8_t) d;
}

// --- SEL from the button -------------------------------------------------------
// The instruments read SEL's level as well as its edges (VS and M1 count a
// click on release, CP acts on release), so SEL must not go down at all when
// the button turns out to be a shift. Its press is therefore decided late: on
// release (a tap: down for one tick, up the next), or after 0.6 s of holding
// with nothing else touched (a long press, down until release).
enum class Sel : uint8_t { Idle, Pending, Shift, Long, TapUp };
Sel      s_sel = Sel::Idle;

} // namespace

namespace picoface {
namespace panel {

void init(NoteFn onNote, PressureFn onPressure)
{
    s_onNote = onNote;
    s_onPressure = onPressure;

    gpio_init(PIN_PANEL_BUTTON);
    gpio_set_dir(PIN_PANEL_BUTTON, GPIO_IN);
    gpio_pull_up(PIN_PANEL_BUTTON);

    adc_init();
    adc_gpio_init(PIN_KNOB_LEFT);
    adc_gpio_init(PIN_KNOB_RIGHT);
    for (Knob& k : s_knob) {
        k.f16 = readAdc(k.adc) << 4;
        k.pos = k.f16 / kStep16;
    }

    // The pads: plain SIO inputs with the output latch low. The internal
    // pull-down the RP2350 enables on every pad at reset has to go -- 50k
    // against the 1M pull-up would hold the pad low for good.
    for (int i = 0; i < kPads; ++i) {
        const uint pin = (uint)(PIN_TOUCH_FIRST + i);
        gpio_init(pin);
        gpio_disable_pulls(pin);
        gpio_set_dir(pin, GPIO_IN);
        s_role[i] = Role::None;
    }
    gpio_clr_mask(kPadMask);
    sleep_ms(5);    // let the pads charge up through their pull-ups

    // Baseline: a few scans to settle, then the mean of sixteen.
    uint32_t sum[kPads] = {};
    for (int r = 0; r < 4; ++r)  measure(kPadMask, kCalCap, s_raw);
    for (int r = 0; r < 16; ++r) {
        measure(kPadMask, kCalCap, s_raw);
        for (int i = 0; i < kPads; ++i) sum[i] += s_raw[i];
    }
    s_mask = 0;
    uint32_t maxOn = 0;
    for (int i = 0; i < kPads; ++i) {
        const uint32_t base = sum[i] / 16;
        s_base16[i] = base << 4;
        // A pad that never rose has no pull-up (or is the pull-down board):
        // leave it out instead of paying the cap on every scan.
        if (base < kCalCap / 2) {
            s_mask |= 1u << (i + PIN_TOUCH_FIRST);
            if (onThreshold(base) > maxOn) maxOn = onThreshold(base);
        }
    }
    uint32_t cap = maxOn * 2;
    if (cap < kMinCap) cap = kMinCap;
    if (cap > kMaxCap) cap = kMaxCap;
    s_cap = cap;
    s_lastScanUs = time_us_32();
}

void poll(uint32_t nowUs)
{
    if ((uint32_t)(nowUs - s_lastScanUs) < kScanUs) return;
    s_lastScanUs = nowUs;
    scan(nowUs / 1000u);
}

void buildInput(ui::InputState& in, uint32_t nowMs, bool& firmwareGesture)
{
    in = ui::InputState{};
    in.nowMs = nowMs;

    const int8_t dl = knobDelta(s_knob[0]);
    const int8_t dr = knobDelta(s_knob[1]);
    const bool   btn = s_btn;
    in.pot = (uint16_t)(s_knob[0].f16 >> 4);

    if (btn && (dl || dr)) s_shiftUsed = true;

    // Knobs: SEL with the button, ParamA/ParamB without.
    const int Sel_ = static_cast<int>(ui::Encoder::Sel);
    const int A_   = static_cast<int>(ui::Encoder::ParamA);
    const int B_   = static_cast<int>(ui::Encoder::ParamB);
    if (btn) {
        int s = dl + dr;
        if (s > 127) s = 127;
        if (s < -127) s = -127;
        in.encoderDelta[Sel_] = (int8_t) s;
    } else {
        in.encoderDelta[A_] = dl;
        in.encoderDelta[B_] = dr;
    }

    // SEL button.
    const int bs = static_cast<int>(ui::Button::Sel);
    if (s_sel == Sel::TapUp) s_sel = Sel::Idle;          // the tap's up tick
    if (s_sel == Sel::Idle && (btn || s_btnLatch)) s_sel = Sel::Pending;
    s_btnLatch = false;
    switch (s_sel) {
    case Sel::Pending:
        if (s_shiftUsed) {
            s_sel = btn ? Sel::Shift : Sel::Idle;
        } else if (!btn) {
            s_sel = Sel::TapUp;
            in.buttonDown[bs] = in.buttonPressed[bs] = true;
        } else if ((uint32_t)(nowMs - s_btnSinceMs) >= kLongPressMs) {
            s_sel = Sel::Long;
            in.buttonDown[bs] = in.buttonPressed[bs] = in.buttonLongPress[bs] = true;
        }
        break;
    case Sel::Long:
        if (!btn) s_sel = Sel::Idle;
        else in.buttonDown[bs] = true;
        break;
    case Sel::Shift:
        if (!btn) s_sel = Sel::Idle;
        break;
    default:
        break;
    }

    // ParamA / ParamB buttons from pads 2 and 3 under the button.
    const int padOf[2] = {kPadFuncA, kPadFuncB};
    const int btnOf[2] = {static_cast<int>(ui::Button::ParamA), static_cast<int>(ui::Button::ParamB)};
    bool funcDown[2];
    for (int k = 0; k < 2; ++k) {
        const int p = padOf[k];
        funcDown[k] = s_touched[p] && s_role[p] == Role::Func;
        in.buttonDown[btnOf[k]]    = funcDown[k];
        in.buttonPressed[btnOf[k]] = s_funcLatch[k];
        s_funcLatch[k] = false;
        if (funcDown[k] && !s_funcLongDone[k] &&
            (uint32_t)(nowMs - s_funcSinceMs[k]) >= kLongPressMs) {
            in.buttonLongPress[btnOf[k]] = true;
            s_funcLongDone[k] = true;
        }
    }

    firmwareGesture = btn && s_role[kPadOctDown] == Role::Gesture &&
                      s_role[kPadFirmware] == Role::Gesture;
}

uint32_t padRaw(int pad)      { return (pad >= 0 && pad < kPads) ? s_raw[pad] : 0; }
uint32_t padBaseline(int pad) { return (pad >= 0 && pad < kPads) ? (s_base16[pad] >> 4) : 0; }
bool     padTouched(int pad)  { return (pad >= 0 && pad < kPads) ? s_touched[pad] : false; }
void setSensitivity(int level)
{
    if (level < kSensMin) level = kSensMin;
    if (level > kSensMax) level = kSensMax;
    s_sens = level;
    s_sensPct = kSensPct[level - 1];
}
int     sensitivity()       { return s_sens; }
void    setAftertouch(bool on) { s_at = on; }
bool    aftertouch()        { return s_at; }
uint8_t pressure()          { return s_pressure; }
uint8_t lastVelocity()      { return s_lastVel; }
bool    takeSettingsPress() { const bool p = s_setLatch; s_setLatch = false; return p; }

int      octave()             { return s_octave; }
uint32_t octaveEvents()       { return s_octEvents; }
uint8_t  padVelocity(int pad) { return (pad >= 0 && pad < kPads) ? s_vel[pad] : 0; }

} // namespace panel
} // namespace picoface

#endif // PICOFACE_BOARD_PICO_TEST_SYNTH
