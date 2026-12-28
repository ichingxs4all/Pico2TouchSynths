# ROM data in its own flash region

Five instruments play from a synthesizer's ROMs: D5, CM, JV, RD and M1. Their
firmware contains none of that data. It is read from a reserved part of the
flash, which you write once from a `.uf2` you build from your own ROM files. So
the firmware builds without ROMs and can be distributed; the ROM image is yours
and stays with you.

## Using it

1. Put your ROM files in `instruments/PicoFace<X>/roms/` (the instrument's
   README lists them), or name any folder with `--roms`.
2. Build the ROM image. Python 3.9 or later, nothing to install:

   ```bash
   python3 tools/rom_region/make_rom_uf2.py d5
   ```

   The others are `cm`, `m1`, `jv`, `rd --model MKS20`, `rd --model MK80`. For a 16 MB
   board add `--flash 16` (`jv`, `rd` and `m1`; `d5` and `cm` are the same on
   both). It writes to `installer/rom_images/`, which git ignores.
3. Flash the firmware and the ROM image, in either order, each by dropping the
   `.uf2` on the board in BOOTSEL mode. The board restarts after each.

The ROM image has to be flashed once. Updating the firmware leaves it alone.

**D5, images built before December 2026:** build and flash the ROM image once
more. Seven parameter tables (portamento, pitch envelope, vibrato depth and
others) are no longer in the firmware; they are read from your program EPROM
into the image. With an older image the D5 still plays, on approximate curves,
and sounds slightly different. v2.22 is the EPROM version known to hold all
seven; `make_rom_uf2.py` says if yours lacks any.

If the data is not there, the display says so and names the file it wants. The
bootloader gesture works on that screen.

| On the display | Meaning |
|---|---|
| No ROM data in flash | never flashed, or overwritten at the start |
| ROM data is damaged | overwritten in part, usually by a larger firmware |
| ROM is for another synth | another instrument's image lies there (JV, RD, M1) |
| ROM image: wrong model | MKS-20 and MK-80 image swapped, or a JV or M1 image for another board size |
| ROM image: wrong version | built by an older or newer `make_rom_uf2.py`; build it again |

## What keeps what on a Pico 2 (4 MB)

| Image | Flash, from the start of the chip |
|---|---|
| any firmware but CP | below 0.5 MB |
| D5 ROM | 0.50 - 1.25 MB |
| CM ROM | 1.25 - 2.38 MB |
| RD ROM (one model) | 0.50 - 3.94 MB |
| M1 ROM (packed) | 0.50 - 3.94 MB |
| JV ROM (banks A and B) | 0.25 - 3.99 MB |

- **D5 and CM keep their ROM data** while you switch between D5, CM, DX, J6, MD,
  OB, SM, VS, YC, AMB-1, Samsara and FM1-800.
- **CP is 3.8 MB** and overwrites every ROM region. Flash the ROM image again
  afterwards.
- **RD, M1 and JV** each need most of the chip. Their images overwrite D5's and CM's,
  and the other way round; the two RD models also share one place. JV's region
  starts at 0.25 MB, so VS, AMB-1, Samsara and FM1-800 overwrite its beginning.
- A settings store or program bank at the end of flash (VS) is outside the
  D5 and CM regions.

Nothing plays from half-overwritten data: the whole region is checksummed at
every start.

The M1's PCM alone is 4 MB, so its 4 MB image holds it packed: lossless, 4.19 to
3.05 million bytes, the whole machine with all multisounds and drums. The engine
decodes it as it plays, about 1 million samples a second at worst (sixteen voices,
high), from a small window per voice; a short loop is decoded once per note.
Rendered on the host, all 100 programs, 100 combinations and 100 multisounds over
the keyboard come out bit for bit as from the unpacked PCM. A 16 MB board reads it
unpacked, as before.

On 16 MB, D5, CM, JV and one of RD and M1 fit side by side.

## How it works

`tools/rom_region/layout.json` is the one place that says where each region is.
The firmware build reads it (`cmake/PicoFaceRomRegion.cmake`) and so does the
image builder. The linker refuses a firmware that would reach into its region.

Data at a fixed place gets an absolute linker symbol, so the engines address it
as they addressed the linked-in blob, with no pointer to load. Data whose length
varies (patch banks, RD packs, JV wave data) is found through the section table
in the region's header. The format is in `core/include/picoface/rom_region.h`.

The `.uf2` has the RP2350's "absolute" family id. The bootrom then writes the
blocks where they say and does not take them for a program. No partition table is
used: the stock Pico 2 boot path and the double-reset and bootloader gestures
stay as they are.

A new instrument calls `picoface_use_rom_region()` after
`picoface_add_instrument()`, gets a line in `layout.json` and a builder in
`make_rom_uf2.py`. Increase `version` in `layout.json` whenever the firmware
could no longer read an image built before.

## What is checked, and what is not

- `tools/host_tests/rom_region`: the writer, the container and the boot check,
  with synthetic data. Part of `run_all.sh`.
- D5 and M1 images: compared byte for byte with what the linked-in builds held.
- CM: control and PCM ROM are recognised by SHA-1, so only the real pair builds.
- JV: built from real ROMs (rom2 1.0.1); all 128 patches of banks A and B from the
  4 MB image, and all 192 from the 16 MB image, render as from the full ROMs.
- Not tested with real ROMs: CM and RD images.
- Not tested on hardware: any of it.
