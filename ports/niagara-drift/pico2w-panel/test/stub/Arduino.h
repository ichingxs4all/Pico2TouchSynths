// SPDX-License-Identifier: GPL-3.0-only
// The little of Arduino the panel uses, for test/panel_test.cpp.
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>
#define LOW 0
#define INPUT_PULLUP 2
uint32_t millis();
int analogRead(int pin);
int digitalRead(int pin);
inline void analogReadResolution(int) {}
inline void pinMode(int, int) {}
struct Print { template <class... A> void printf(const char *f, A... a) { ::printf(f, a...); } };
extern Print Serial;
struct Rp { void rebootToBootloader(); };
extern Rp rp2040;
