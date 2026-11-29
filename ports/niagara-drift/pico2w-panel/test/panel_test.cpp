// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Michel Gutlich
// The port on this computer: panel.h, app.c and engine.c with the board simulated (a clock, pads, knobs, the button,
// the flash). Checks what the controls do, and that the sound is the FM-1 engine's, sample for sample.
#include <Arduino.h>
#include "config.h"
#include "nd_app.h"
#include <vector>
#include <string>
#include <math.h>

static uint32_t now_ms, b_pads, boots;
static int k_l = 2048, k_r = 2048, b_btn = 1;
static uint8_t b_press;
uint32_t millis() { return now_ms; }
int analogRead(int pin) { return pin == ND_KNOB_L ? k_l : k_r; }
int digitalRead(int) { return b_btn; }
Print Serial;
Rp rp2040;
void Rp::rebootToBootloader() { boots++; }
volatile uint32_t nd_peak_pct;
extern "C" {
volatile uint32_t nd_now_pct, nd_late;
uint32_t nd_millis(void) { return now_ms; }
uint32_t nd_micros(void) { return now_ms * 1000u; }
}
static std::vector<uint8_t> flash_[OBJ_NOBJ];
static int writes;
extern "C" int plat_store_load(uint32_t o, void *d, uint32_t m)
{
    if (flash_[o].empty() || flash_[o].size() > m) return -1;
    memcpy(d, flash_[o].data(), flash_[o].size());
    return (int)flash_[o].size();
}
extern "C" int plat_store_save(uint32_t o, const void *s, uint32_t n)
{
    if (n > PLAT_STORE_MAX || n > 4096 - 16) return -1;
    flash_[o].assign((const uint8_t *)s, (const uint8_t *)s + n);
    writes++;
    return 0;
}
#include "panel.h"
bool oled_begin() { return true; }
bool oled_present() { return true; }
void oled_mark() {}
bool oled_busy() { return false; }
void oled_send_one() {}
void touch_begin() {}
uint32_t touch_poll() { return b_pads; }
uint8_t touch_pressure(uint32_t p) { return b_pads & p ? b_press : 0; }
void touch_sensitivity(int) {}
void touch_report(Print &) {}
void touch_diag(Print &) {}
void touch_log(Print &, int) {}

static int fails;
#define OK(c) do { if (!(c)) { fails++; printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); } } while (0)

static uint32_t done;                            // audio samples so far
static float peak;
static int bad;
static void run(int ms)
{
    static int32_t buf[512];
    static uint32_t fr;
    while (ms--) {
        now_ms++;
        panel_poll();
        if (now_ms - fr >= 16) { fr = now_ms; nd_frame(); } else nd_input();
        while (done + 256 <= (uint64_t)now_ms * 44100 / 1000) {
            dr_render(buf, 256, nd_master);
            done += 256;
            for (int32_t s : buf) {
                float a = fabsf((float)s / 8388608.0f);
                if (a > peak) peak = a;
                if (a > 1.0001f) bad++;
            }
        }
    }
}
static void shot(const char *f)
{
    FILE *o = fopen(f, "wb");
    if (!o) return;
    fprintf(o, "P5 384 192 255\n");
    for (int y = 0; y < 192; y++)
        for (int x = 0; x < 384; x++)
            fputc(scr_fb[(y / 3 >> 3) * 128 + x / 3] >> (y / 3 & 7) & 1 ? 255 : 10, o);
    fclose(o);
}
static void tap(int pad, int ms = 120) { b_pads |= 1u << pad; run(ms); b_pads &= ~(1u << pad); run(60); }
static void held(int pad) { b_btn = 0; run(60); tap(pad, 80); b_btn = 1; run(60); }
static std::string where() { char t[32]; nd_where(t, sizeof t); return t; }
static float level(int ms) { peak = 0; run(ms); return peak; }
static void knob(int &k, int to) { k = to; run(150); }   // (raw ADC; 12 ms to settle)
static void select(const char *page, int item)
{
    int p = 0;
    while (strcmp(PAGES[p].name, page)) p++;
    b_btn = 0; run(60);
    knob(k_l, k_l > 2048 ? 100 : 4000);          // a real turn first
    knob(k_l, (8 + (2 * p + 1) * 1008 / (2 * NPAGES)) * 4);
    knob(k_r, k_r > 2048 ? 100 : 4000);
    knob(k_r, (8 + (2 * item + 1) * 1008 / (2 * PAGES[p].n)) * 4);
    b_btn = 1; run(60);
    OK(pn.page == p && pn.item == item);
}

int main(int argc, char **argv)
{
    std::string out = argc > 1 ? argv[1] : ".";
    panel_begin(); nd_boot(); panel_settings();
    run(300);
    OK(!nd_playing() && level(500) == 0.0f);     // silent until PLAY, as the FM-1
    shot((out + "/stop.pgm").c_str());
    b_btn = 0; run(100); b_btn = 1; run(100);    // a tap plays
    OK(nd_playing());
    run(4000);
    OK(level(1000) > 0.02f);
    shot((out + "/play.pgm").c_str());

    // scenes: the Presets, the second bank; every one sounds and stays in range
    for (int i = 0; i < 16; i++) {
        if (i == 0 || i == 8) held(i ? 15 : 0);
        if (i == 0) { held(15); while (nd_bank_at() != 6) held(nd_bank_at() < 6 ? 15 : 0); }
        tap(i % 8);
        run(9000);
        char n[4]; snprintf(n, sizeof n, "P%d", i + 1);
        OK(where().substr(0, strlen(n)) == n);
        float l = level(3000);
        printf("%-16s peak %.3f\n", where().c_str(), l);
        OK(l > 0.005f);
    }
    OK(!bad);
    held(0);
    OK(nd_bank_at() == 6);
    tap(0); run(9000);
    shot((out + "/scene.pgm").c_str());

    // a hold is a visit; kept by the button
    b_pads = 4; run(900); b_pads = 0; run(9000);
    OK(where().substr(0, 3) == "P1 ");
    b_pads = 4; run(900);
    b_btn = 0; run(60); b_btn = 1; run(60);
    OK(nd_playing());                            // (keeping it isn't PLAY)
    b_pads = 0; run(9000);
    OK(where().substr(0, 3) == "P3 " || where().substr(0, 2) != "P1");
    held(6); run(6000);                          // undo

    // gestures: a tap latches, a tap lets go; held with the button's keep
    tap(12); run(9000);
    OK(nd_par(P_GL_0) == 100);
    tap(12); run(100);
    OK(nd_par(P_GL_0) == 0);
    run(9000);
    b_pads = 1u << 10; run(1200);                // Snarl, held: comes in by time (no pressure)
    char g[24]; OK(nd_gest(g, sizeof g) && !strncmp(g, "SNARL", 5));
    shot((out + "/gesture.pgm").c_str());
    b_btn = 0; run(60); b_btn = 1; run(60);
    b_pads = 0; run(100);
    OK(nd_par(P_GL_6) > 0 && nd_playing());
    tap(10); run(100);
    OK(nd_par(P_GL_6) == 0);
    run(5000);
    // with pressure
    nd_pressure = 1; b_press = 70;
    b_pads = 1u << 8; run(9000);
    OK(nd_gest(g, sizeof g) && strncmp(g, "TICK 100", 8) && strncmp(g, "TICK 0", 6));
    b_pads = 0; run(6000); nd_pressure = 0;

    // the held pads
    int v = nd_par(P_PULSE); held(4); OK(nd_par(P_PULSE) == !v);
    v = nd_par(P_II_OUT); held(2); OK(nd_par(P_II_OUT) == (v ^ 2)); held(2);
    held(3); OK(nd_par(P_II_OUT) == (v ^ 1)); held(3);
    v = nd_par(P_LFO_W1); held(8); OK(nd_par(P_LFO_W1) == (v + 1) % DR_LFO_NSHAPES);
    v = nd_par(P_XMOD); held(14); OK(nd_par(P_XMOD) == (v + 1) % 4);
    v = nd_par(P_PLOCK); held(11); OK(nd_par(P_PLOCK) == !v);
    v = nd_par(P_SYNC); held(13); OK(nd_par(P_SYNC) == !v); held(13);
    int p2 = nd_par(DR_GP(1, GP_PITCH)), p1 = nd_par(DR_GP(0, GP_PITCH));
    held(12); OK(nd_par(P_PLINK) == 1 && nd_par(P_PLINK_OFF) == p2 - p1); held(12); OK(nd_par(P_PLINK) == 0);
    held(5); OK(nd_loop_state() == 1); held(4); tap(9); held(5); OK(nd_loop_state() == 2); held(5); OK(!nd_loop_state());
    OK(nd_playing());

    // the knobs
    select("DRONES", 1);
    shot((out + "/cutoff.pgm").c_str());
    knob(k_r, 0); knob(k_r, 4095);
    OK(nd_par(DR_GP(0, GP_CUTOFF)) == 1000);
    select("PITCH", 0);
    knob(k_r, 0); knob(k_r, 4095); knob(k_r, 2048);
    OK((nd_par(DR_GP(0, GP_PITCH)) + 2400) % 100 == 0);
    shot((out + "/pitch.pgm").c_str());
    v = nd_par(DR_GP(0, GP_PITCH));
    select("PITCH", 1);
    knob(k_r, 0); knob(k_r, 4095);
    OK(nd_fine(0) == 50 && nd_par(DR_GP(0, GP_PITCH)) == v + 50);
    for (int p = 0; p < NPAGES; p++)             // every item, end to end
        for (int i = 0; i < PAGES[p].n; i++) {
            int lo, hi;
            const item_t *it = &PAGES[p].it[i];
            if (it->kind == I_CPU) continue;
            select(PAGES[p].name, i);
            item_range(it, &lo, &hi);
            knob(k_r, 0); knob(k_r, 4095);
            if (it->kind == I_PITCH) continue;
            if (item_get(it) != hi) { fails++; printf("FAIL %s %s: %d, not %d\n", PAGES[p].name, it->label, item_get(it), hi); }
            knob(k_r, 0);
            if (item_get(it) != lo) { fails++; printf("FAIL %s %s: %d, not %d\n", PAGES[p].name, it->label, item_get(it), lo); }
            char t[40]; item_text(it, lo, t, sizeof t);
            if (scr_text_w(t, 1) > SCR_W) { fails++; printf("FAIL %s too wide\n", t); }
        }
    OK(!bad);
    // the volume
    b_btn = 1;
    knob(k_l, 0); knob(k_l, 4095); knob(k_l, 0);
    OK(nd_master == 0 && level(300) == 0.0f);
    knob(k_l, 4095);
    OK(nd_master >= 4080);
    shot((out + "/volume.pgm").c_str());

    // STORE, SAVE, and a restart
    ps.pressure = nd_pressure = 0;
    for (int i = 0; i < 9; i++) held(0);
    OK(nd_bank_at() == 0);
    nd_preset(4); run(9000);
    nd_bank_to(0); run(50);
    int keep = nd_par(DR_GP(0, GP_CUTOFF));
    held(7); run(100);
    shot((out + "/store.pgm").c_str());
    tap(2); run(500);
    OK(nd_scene_has(2) && writes > 0);
    b_btn = 0; run(2400); shot((out + "/save.pgm").c_str()); b_btn = 1; run(400);
    OK(nd_playing() && !nd_dirty());
    nd_boot(); panel_settings(); run(50);
    OK(!nd_playing() && nd_scene_has(2) && nd_par(DR_GP(0, GP_CUTOFF)) == keep && nd_bank_at() == 0);

    // MIDI: a note on channel 2, the clock
    nd_note(1, 60); run(20);
    OK(nd_par(DR_GP(1, GP_PITCH)) == 6000);
    nd_par_set(P_CLK_SYNC, 1);
    for (int i = 0; i < 200; i++) { const uint8_t pk[4] = {15, 0xF8, 0, 0}; nd_midi_packet(pk, now_ms * 1000u); run(20); }
    OK(abs(nd_clock_bpm() - 125) <= 1);
    OK(nd_clocked(P_PULSE_RATE) == P_PULSE_DIV);

    // the firmware update: 2.5 s of the button and pads 1 and 2; let go before that cancels; the bank as it was
    nd_bank_to(3); run(50);
    b_btn = 0; run(60); b_pads = 1; run(100); b_pads = 3; run(1500);
    shot((out + "/boot.pgm").c_str());
    OK(!boots && nd_bank_at() == 3);
    b_pads = 1; run(100); b_pads = 3; run(1400);
    OK(!boots);
    b_pads = 0; run(50); b_pads = 3; run(2400); OK(!boots);
    run(400); OK(boots && nd_master == 0);
    printf(fails ? "%d FAILED\n" : "panel: ok\n", fails);
    return fails != 0;
}
