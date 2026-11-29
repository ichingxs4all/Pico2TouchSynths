/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Michel Gutlich */
#pragma once
#include <Arduino.h>

void touch_begin(void);                          /* the pins, and each pad's time at rest (don't touch them now) */
uint32_t touch_poll(void);                       /* a scan: bit i set while pad i + 1 is touched (about 1 ms) */
uint8_t touch_velocity(int i);                   /* the velocity (1..127) of pad i + 1's last touch */
uint8_t touch_pressure(uint32_t pads);          /* aftertouch, 0..127: the hardest pressed of these pads */
void touch_sensitivity(int level);               /* 1..9, 5 as built: scales every distance from rest */
void touch_report(Print &out);                   /* each pad's times, for the console's "touch" */
void touch_diag(Print &out);                     /* how the pads are wired: the console's "touchdiag" */
void touch_log(Print &out, int n);              /* n scans of raw times: the console's "touchlog" */
