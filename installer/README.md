# PicoFace Installer

A web page that puts any image from `release/` onto a board in BOOTSEL mode.
It runs on your own computer; nothing is uploaded anywhere.

```bash
installer/serve.sh
```

This starts a local web server on `127.0.0.1:8765`, which only your computer can
reach, and opens the page. You can pass another port as the first argument. Stop
the server with Ctrl-C.

## Using it

1. Put the board in BOOTSEL mode. On the pico_test_synth, hold the middle button
   and touch pads 1 and 2 for 2.5 s. On the PicoFace board, hold all three
   encoder buttons. On any board, you can also hold BOOTSEL while plugging in
   USB. A drive called `RP2350` appears.
2. Click **Choose RP2350 drive** and pick that drive. The page checks for
   `INFO_UF2.TXT`, so a wrong folder is refused.
3. Click **Install** on an instrument. A progress bar on the card shows the
   image loading and then being written to the board. The board restarts into
   it and the drive disappears. To install another, put the board back in BOOTSEL and choose the
   drive again.

Writing straight to the drive needs the File System Access API, which means
Chrome or Edge. In Safari and Firefox, use **Download** and drag the file onto
the `RP2350` drive in Finder.

## The desktop app

The same page also comes as an app for macOS (Apple Silicon and Intel) and
Windows, which needs no browser and no server and finds the `RP2350` drive by
itself. Download it from the Releases page of this repository; how to open and
use it is in section 6.1 of the [build guide](../BUILD_GUIDE.md#61-the-desktop-installer).
Its source and how to build it are in [desktop/](desktop/README.md).

## What it shows

There is one card for each of the fourteen instruments (two for the RD), plus **AMB-1**
(`amb1.ino.uf2`), an ambient generator in the spirit of Brian Eno's ambient
music, and **Samsara** (`samsara.ino.uf2`), another ambient generator built on
slow, returning cycles. **FM1-800** (`fm1800.ino.uf2`) is modelled on the Korg
Poly-800 and gets a machine drawing like the other instruments. **Niagara Drift**
(`niagara.ino.uf2`) is a drone synth ported from evanyerburgh's firmware for the
M-VAVE FM-1, with an abstract drawing of falling water; its source is in
[ports/niagara-drift](../ports/README.md). The drawings are original illustrations of the machine each one is
modelled on, drawn in SVG by the page itself. They are not photos and carry no
logos. AMB-1 and Samsara are not modelled on a machine, so their drawings are abstract
scenes of slow, overlapping tones; it is not a portrait of anyone.

- **Available instruments:** a card is active when its `.uf2` file is in
  `release/`.
- **Instruments that need ROMs** (CM, D5, JV, M1, RD MKS-20 and RD MK-80): see
  below.
- **Images too big for a Pico 2:** any image that needs more than the Pico 2's
  4 MB is marked **needs 16 MB**. On a 4 MB board such an image flashes without
  any error and then never starts. See
  [docs/PICO_TEST_SYNTH.md](../docs/PICO_TEST_SYNTH.md#flash-4-mb-unless-you-say-otherwise).

The page cannot tell which board variant an image in `release/` was built for.
Keep one variant's images in `release/` at a time.

## Instruments that need ROMs

These play from a synthesizer's ROMs, which cannot be distributed. Their firmware
in `release/romfree/` holds no ROM data: it reads them from a reserved part of the
flash, written from a second `.uf2`, the ROM image. You build that once from your
own ROM files with `tools/rom_region/make_rom_uf2.py`, which writes it to
`installer/rom_images/` (git ignores that folder).

**Install…** asks for both files. The firmware is the one from this page, or a file
of your own. The ROM image is always a file you choose. The page checks that it
belongs to this instrument and is undamaged, joins the two in the browser and
writes them in one go, so the board has to be in BOOTSEL only once. **Firmware
only** updates a board that already has the ROM data. Without Chrome or Edge,
**Download both as one file** gives you the joined `.uf2` to drag onto the drive.

The ROM image never leaves your computer: it is not uploaded, and this repository
does not hold it. Never put a ROM image, or a build with ROMs linked in, into
`release/`. Builds with ROMs linked in go into `installer/rom_builds/`, which git
ignores too; the VS card uses `rom_builds/PicoFaceVS.uf2` if it is there. A firmware in `romfree/` must come from the ROM region build.

For a Pico 2 (4 MB). Each ROM image has its place in the flash, and some overlap:
D5 and CM keep theirs side by side, the others replace each other's.
