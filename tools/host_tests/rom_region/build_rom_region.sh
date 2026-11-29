#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-or-later
# The ROM region: the image writer, the .uf2 container and the boot check.
# Synthetic data, no ROMs.
set -e
cd "$(dirname "$0")"
REPO="$(cd ../../.. && pwd)"
mkdir -p out
python3 make_images.py out
c++ -std=c++17 -O1 -Wall -Wextra -I"$REPO/core/include" -I"$REPO/instruments/PicoFaceM1/include" \
    rom_region_test.cpp "$REPO/core/src/rom_region.cpp" -o out/rom_region_test
out/rom_region_test out
