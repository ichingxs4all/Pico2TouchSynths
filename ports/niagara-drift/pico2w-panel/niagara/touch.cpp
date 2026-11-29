/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Michel Gutlich */
/* The touch pads: each a bare pad on a pin, with a high-value resistor to 3V3 (as on this panel) or to GND. A
 * finger adds capacitance, so the pad takes longer to get back to where its resistor holds it after it has been
 * driven the other way. That time is measured in steps: all the pads are driven away from rest (low, for a
 * resistor to 3V3), let go, and read after one step, then after two, and so on, until each is back.
 * touch_begin finds out which way each pad's resistor pulls, so either wiring works.
 *
 * Each read enables the pads' inputs for a moment only. On the RP2350 a pad whose input is enabled leaks enough
 * current to hold a pin with a large pull-down at about 2 V (erratum RP2350-E9), so a pad that waited with its
 * input on might never fall. With the input off while it settles, the resistor alone sets the time. */
#include <Arduino.h>
#include "hardware/gpio.h"
#include "hardware/structs/pads_bank0.h"
#include "hardware/sync.h"
#include "hardware/clocks.h"
#include "config.h"
#include "touch.h"

static const uint8_t PIN[] = ND_PADS;
#define NPAD (sizeof PIN / sizeof PIN[0])
static_assert(NPAD <= 32, "at most 32 pads");

static uint32_t live;                            /* the pads' pins, as a mask: those that settle at rest */
static uint32_t up;                              /* of those, the ones that rest high (a resistor to 3V3) */
static uint32_t step_cyc, charge_cyc;
static uint16_t raw[NPAD];                       /* the last time to settle, in steps (ND_TOUCH_STEPS: never) */
static uint32_t base[NPAD];                      /* the time at rest, x 256 */
static uint8_t cnt[NPAD];
static uint16_t peak[NPAD];                      /* the slowest time while a touch is being confirmed */
static uint8_t vel[NPAD];                        /* the velocity of the last touch */
static int32_t press[NPAD], press_ref[NPAD];     /* while touched: the time, smoothed, and where it settled (x 256) */
static uint8_t settle[NPAD];                     /* scans left until it has */
static uint32_t down;                            /* bit i: pad i is touched */
static uint32_t warm;                            /* scans so far: the first few only learn the time at rest */
#define WARM 31u                                 /* a third of a second, with the audio already running */
static uint32_t dropped;                         /* scans thrown away (see touch_poll) */

static inline __attribute__((always_inline)) void inputs(uint32_t m, bool on)
{
    for (unsigned i = 0; i < NPAD; i++)
        if (m >> PIN[i] & 1u) {
            if (on)
                hw_set_bits(&pads_bank0_hw->io[PIN[i]], PADS_BANK0_GPIO0_IE_BITS);
            else
                hw_clear_bits(&pads_bank0_hw->io[PIN[i]], PADS_BANK0_GPIO0_IE_BITS);
        }
}

/* In RAM: the scan's timing must not depend on the flash cache, which core 1 (the engine, which runs from flash)
 * keeps busy. From flash, a cache miss between letting go and reading could stall it for microseconds. */
static void __not_in_flash_func(scan)(void)
{
    uint32_t pending = live;
    for (unsigned i = 0; i < NPAD; i++)
        raw[i] = ND_TOUCH_STEPS;
    for (uint32_t s = 1; s <= ND_TOUCH_STEPS && pending; s++) {
        uint32_t irq = save_and_disable_interrupts(), in;
        gpio_put_masked(live, live & ~up);      /* away from rest: low if it rests high, and high if low */
        gpio_set_dir_out_masked(live);
        busy_wait_at_least_cycles(charge_cyc);
        gpio_set_dir_in_masked(live);            /* let go: the resistor pulls it back */
        busy_wait_at_least_cycles(s * step_cyc);
        inputs(pending, true);
        busy_wait_at_least_cycles(8);            /* the input's synchroniser */
        in = gpio_get_all() ^ up;                /* a bit set: not back yet */
        inputs(pending, false);
        restore_interrupts(irq);
        for (unsigned i = 0; i < NPAD; i++)
            if ((pending >> PIN[i] & 1u) && !(in >> PIN[i] & 1u))
                raw[i] = (uint16_t)(s - 1);
        pending &= in;
    }
}

void touch_begin(void)
{
    uint32_t sum[NPAD] = {0};
    const int N = 16;
    step_cyc = (uint32_t)((uint64_t)clock_get_hz(clk_sys) * ND_TOUCH_STEP_NS / 1000000000u);
    charge_cyc = clock_get_hz(clk_sys) / 500000u;   /* 2 us */
    for (unsigned i = 0; i < NPAD; i++) {
        gpio_init(PIN[i]);
        gpio_disable_pulls(PIN[i]);
        live |= 1u << PIN[i];
    }
    inputs(live, false);
    /* which way each pad rests: driven low, let go for 1 ms, still low (or driven high, still high): no resistor */
    {
        uint32_t lo_rest = 0, hi_rest = 0, all = live;
        for (int hi = 0; hi < 2; hi++) {
            uint32_t in;
            gpio_put_masked(all, hi ? all : 0u);
            gpio_set_dir_out_masked(all);
            delayMicroseconds(5);
            gpio_set_dir_in_masked(all);
            delay(1);
            inputs(all, true);
            busy_wait_at_least_cycles(8);
            in = gpio_get_all();
            inputs(all, false);
            if (hi)
                hi_rest = ~in & all;             /* driven high, now low: pulled down */
            else
                lo_rest = in & all;              /* driven low, now high: pulled up */
        }
        up = lo_rest & ~hi_rest;
        live = lo_rest ^ hi_rest;                /* one way or the other, not both and not neither */
    }
    for (int k = 0; k < N; k++) {                /* the time at rest (a finger on a pad now: it settles later) */
        scan();
        for (unsigned i = 0; i < NPAD; i++)
            sum[i] += raw[i];
        delay(2);
    }
    for (unsigned i = 0; i < NPAD; i++) {
        base[i] = sum[i] * 256u / N;
        if (sum[i] >= (uint32_t)(N * ND_TOUCH_STEPS) * 3u / 4u) {
            live &= ~(1u << PIN[i]);             /* never settles: no resistor, or nothing there. Left out */
            gpio_set_dir(PIN[i], GPIO_IN);
        }
    }
}

static uint32_t sens_pct = 100;                  /* the sensitivity, as a share of the distances from rest */

void touch_sensitivity(int level)
{
    static const uint8_t PCT[9] = {200, 170, 145, 120, 100, 85, 72, 60, 50};
    sens_pct = PCT[level < 1 ? 0 : level > 9 ? 8 : level - 1];
}

static uint32_t margin_of(unsigned i)             /* how much slower than at rest is a touch */
{
    uint32_t m = (base[i] >> 8) * ND_TOUCH_PCT * sens_pct / 10000u, lo = (ND_TOUCH_MIN * sens_pct + 50u) / 100u;
    return m < lo ? lo : m;
}

/* how hard a touch was, from the slowest time r while it was being confirmed: see config.h's ND_TOUCH_VELOCITY */
static uint8_t velocity_of(uint32_t b, uint32_t r, uint32_t m)
{
#if ND_TOUCH_VELOCITY
    uint32_t on = b + m, full = b + b * ND_TOUCH_VEL_PCT * sens_pct / 10000u, x, q = 0;
    if (full < on + ND_TOUCH_MIN)
        full = on + ND_TOUCH_MIN;
    if (r <= on)
        return ND_TOUCH_VEL_MIN;
    if (r >= full)
        return 127;
    x = (r - on) * 4096u / (full - on);          /* 0 .. 4095, and its square root in 1/4096 */
    for (uint32_t bit = 1u << 11; bit; bit >>= 1)
        if ((q | bit) * (q | bit) <= x * 4096u)
            q |= bit;
    return (uint8_t)(ND_TOUCH_VEL_MIN + (127u - ND_TOUCH_VEL_MIN) * q / 4096u);
#else
    (void)b, (void)r, (void)m;
    return 100;
#endif
}

uint8_t touch_velocity(int i) { return i >= 0 && i < (int)NPAD ? vel[i] : 0; }

uint8_t touch_pressure(uint32_t pads)
{
    int32_t best = 0;
#if ND_TOUCH_AT
    for (unsigned i = 0; i < NPAD; i++) {
        if (!(down & pads & 1u << i) || settle[i])
            continue;
        int32_t at = (int32_t)(base[i] * sens_pct / 100u);
        int32_t dead = at * ND_TOUCH_AT_DEAD / 100, span = at * ND_TOUCH_AT_PCT / 100 - dead;
        int32_t v = press[i] - press_ref[i] - dead;
        if (v <= 0 || span <= 0)
            continue;
        v = v >= span ? 127 : v * 127 / span;
        if (v > best)
            best = v;
    }
#else
    (void)pads;
#endif
    return (uint8_t)best;
}

static uint8_t median(uint8_t *v, int n)         /* (sorts v) */
{
    for (int a = 1; a < n; a++)
        for (int b = a; b > 0 && v[b - 1] > v[b]; b--) {
            uint8_t t = v[b];
            v[b] = v[b - 1];
            v[b - 1] = t;
        }
    return v[n / 2];
}

/* Something on the board (most likely the screen's own refresh, which beats against the scans) now and then
 * nudges every pad at once, so a whole scan reads early. A finger moves one pad, or a few. So a scan in which more
 * than ND_TOUCH_MAX_PADS pads are well away from rest, together, is thrown away; the time at rest is learnt from
 * the median of the first scans and then follows only small changes; and a pad must stay touched (or let go) for
 * a few scans in a row before it counts. */
uint32_t touch_poll(void)
{
    static uint8_t hist[NPAD][WARM];
    unsigned odd = 0, nlive = 0;
    scan();
    if (warm < WARM) {                           /* learning the time at rest, as everything now runs */
        for (unsigned i = 0; i < NPAD; i++)
            hist[i][warm] = (uint8_t)(raw[i] > 255u ? 255u : raw[i]);
        if (++warm == WARM)
            for (unsigned i = 0; i < NPAD; i++)
                base[i] = (uint32_t)median(hist[i], WARM) * 256u;
        return 0;
    }
    for (unsigned i = 0; i < NPAD; i++) {
        uint32_t b = base[i] >> 8, m = margin_of(i);
        if (!(live >> PIN[i] & 1u))
            continue;
        nlive++;
        if (raw[i] + m <= b || raw[i] >= b + m)
            odd++;
    }
    if (odd > ND_TOUCH_MAX_PADS && odd * 2u > nlive) {
        dropped++;                               /* everything moved at once: not a hand */
        return down;
    }
    for (unsigned i = 0; i < NPAD; i++) {
        uint32_t b = base[i] >> 8, r = raw[i], m = margin_of(i);
        if (!(live >> PIN[i] & 1u))
            continue;
        if (down >> i & 1u) {
            int32_t d = (int32_t)(r * 256u) - press[i];
            press[i] += d / 8;
            if (settle[i]) {
                settle[i]--;
                if (press[i] > press_ref[i])
                    press_ref[i] = press[i];
            } else if (press[i] < press_ref[i]) {  /* it eases off: the reference follows */
                press_ref[i] += (press[i] - press_ref[i]) / 16;
            }
            if (r < b + m / 2u) {
                if (++cnt[i] >= 4u) {            /* let go for 40 ms */
                    down &= ~(1u << i);
                    cnt[i] = 0;
                }
            } else {
                cnt[i] = 0;
            }
        } else if (r >= b + m) {
            if (cnt[i] == 0 || r > peak[i])
                peak[i] = (uint16_t)r;
            if (++cnt[i] >= 2u) {                /* touched for 20 ms */
                down |= 1u << i;
                cnt[i] = 0;
                vel[i] = velocity_of(b, peak[i], m);
                press[i] = press_ref[i] = (int32_t)(r * 256u);
                settle[i] = 30;                  /* 150 ms */
            }
        } else {
            cnt[i] = 0;
            /* at rest: the time follows the room, slowly, and only by what a room does (not a jolt) */
            if (r + m / 2u > b && r < b + m / 2u)
                base[i] = (uint32_t)((int32_t)base[i] + ((int32_t)(r * 256u) - (int32_t)base[i]) / 64);
        }
    }
    return down;
}

void touch_report(Print &out)
{
    out.printf("touch: steps of %d ns, at rest / now (touched at rest + %d%%, or + %d steps); %lu scans thrown away\n",
               ND_TOUCH_STEP_NS, ND_TOUCH_PCT, ND_TOUCH_MIN, (unsigned long)dropped);
    for (unsigned i = 0; i < NPAD; i++) {
        if (live >> PIN[i] & 1u)
            out.printf("  pad %2u GP%-2u %3lu / %3u  (to %s)  velocity %3u%s\n", i + 1, PIN[i],
                       (unsigned long)(base[i] >> 8), raw[i], up >> PIN[i] & 1u ? "3V3" : "GND", vel[i],
                       down >> i & 1u ? "  touched" : "");
        else
            out.printf("  pad %2u GP%-2u left out: it didn't settle back at boot (no resistor?)\n", i + 1, PIN[i]);
    }
}

/* the console's "touchdiag": how the pads behave, to see how they're wired. Each pin is driven high (then low),
 * let go with its input off, and read once after each wait: the first wait after which it reads the other way.
 * With a resistor to GND a pad falls after being driven high and stays low; with one to 3V3 the other way round. */
void touch_diag(Print &out)
{
    static const uint32_t WAIT_US[] = {1, 2, 5, 10, 20, 50, 100, 200, 500, 1000, 2000, 5000, 20000};
    const unsigned NW = sizeof WAIT_US / sizeof WAIT_US[0];
    uint32_t all = 0;
    int fell[NPAD], rose[NPAD];
    for (unsigned i = 0; i < NPAD; i++) {
        all |= 1u << PIN[i];
        fell[i] = rose[i] = -1;
    }
    for (int hi = 1; hi >= 0; hi--)
        for (unsigned w = 0; w < NW; w++) {
            uint32_t irq = save_and_disable_interrupts(), in;
            if (hi)
                gpio_set_mask(all);
            else
                gpio_clr_mask(all);
            gpio_set_dir_out_masked(all);
            busy_wait_us_32(5);
            gpio_set_dir_in_masked(all);
            if (WAIT_US[w] > 500) {
                restore_interrupts(irq);
                busy_wait_us_32(WAIT_US[w]);
                irq = save_and_disable_interrupts();
            } else {
                busy_wait_us_32(WAIT_US[w]);
            }
            inputs(all, true);
            busy_wait_at_least_cycles(8);
            in = gpio_get_all();
            inputs(all, false);
            restore_interrupts(irq);
            for (unsigned i = 0; i < NPAD; i++) {
                bool now_hi = in >> PIN[i] & 1u;
                if (hi && !now_hi && fell[i] < 0)
                    fell[i] = (int)WAIT_US[w];
                if (!hi && now_hi && rose[i] < 0)
                    rose[i] = (int)WAIT_US[w];
            }
        }
    /* and as an input left on for 20 ms: where it settles (RP2350-E9 holds a weakly pulled-down pin high) */
    inputs(all, true);
    gpio_set_dir_in_masked(all);
    delay(20);
    uint32_t settle = gpio_get_all();
    inputs(all, false);
    out.println("touchdiag: driven high, falls to low after (us) / driven low, rises after (us) / input on 20 ms");
    for (unsigned i = 0; i < NPAD; i++) {
        char f[12], r[12];
        if (fell[i] < 0) strcpy(f, "never"); else snprintf(f, sizeof f, "%d", fell[i]);
        if (rose[i] < 0) strcpy(r, "never"); else snprintf(r, sizeof r, "%d", rose[i]);
        out.printf("  pad %2u GP%-2u  falls %-6s rises %-6s settles %s\n", i + 1, PIN[i], f, r,
                   settle >> PIN[i] & 1u ? "high" : "low");
    }
}

/* the console's "touchlog": the raw times of every pad, scan after scan, 10 ms apart */
void touch_log(Print &out, int n)
{
    for (int k = 0; k < n; k++) {
        uint32_t t = micros();
        scan();
        t = micros() - t;
        out.printf("%5lu %4luus:", (unsigned long)millis() % 100000u, (unsigned long)t);
        for (unsigned i = 0; i < NPAD; i++)
            out.printf(" %3u", raw[i]);
        out.println();
        delay(10);
    }
}
