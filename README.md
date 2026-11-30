# Pico2TouchSynths build guide

How to build a pocket synthesizer on todbot's pico_test_synth2 board and put any of the firmwares in this folder on it: the fourteen PicoFace instruments, FM1-800, AMB-1, Samsara and Niagara Drift. Numbers in square brackets, such as [1], refer to the [reference list](#9-references).

![The finished board running PicoFace D5](images/board_playing.jpg)

*The finished board. From left to right: the Pico 2 W, the OLED, MIDI in, MIDI out, and the PCM5102 module with the audio output. Below them are POT1, SW1 and POT2, and the sixteen touch pads. The screen shows a patch page with the structure label "P+S", which only PicoFace D5 has.*

## Contents

1. [What you get](#1-what-you-get)
2. [Parts](#2-parts)
3. [Assembling the board](#3-assembling-the-board)
4. [Building the firmware](#4-building-the-firmware)
5. [ROM images](#5-rom-images)
6. [Installing the firmware](#6-installing-the-firmware)
7. [Playing](#7-playing)
8. [Troubleshooting and what is not verified](#8-troubleshooting-and-what-is-not-verified)
9. [References](#9-references)

**The short way.** The images in `installer/release/` are already built. If the board is assembled and you don't want to change any code, skip section 4: download the desktop installer for your computer and follow [section 6](#6-installing-the-firmware).

## 1. What you get

| Firmware | Modelled on | ROMs needed | Fits a Pico 2 (4 MB) |
|---|---|---|---|
| PicoFace YC | Yamaha reface YC | no | yes |
| PicoFace CP | Yamaha reface CP | no | yes |
| PicoFace DX | Yamaha reface DX | no | yes |
| PicoFace J6 | Roland Juno-6/60 | no | yes |
| PicoFace MD | Moog Minimoog Model D | no | yes |
| PicoFace SM | ARP/Eminent Solina String Ensemble | no | yes |
| PicoFace OB | Oberheim OB-X | no | yes |
| PicoFace VS | Sequential Prophet VS | optional | yes |
| PicoFace MT | Mellotron-style tape keyboard | no | **no**, needs 16 MB |
| PicoFace D5 | Roland D-50 | **yes** | yes |
| PicoFace CM | Roland CM-32L | **yes** | yes |
| PicoFace JV | Roland JV-880 | **yes** | yes, banks A and B |
| PicoFace M1 | Korg M1 | **yes** | yes, PCM packed losslessly |
| PicoFace RD | Roland MKS-20 / MK-80 | **yes** | yes, one machine at a time |
| FM1-800 | Korg Poly-800 | no | yes |
| AMB-1 | ambient generator | no | yes |
| Samsara | ambient generator, a fork of AMB-1 | no | yes |
| Niagara Drift | drone synth | no | yes |

One firmware is on the board at a time. Changing to another takes a few seconds and needs no tools ([section 6](#6-installing-the-firmware)).

What is where in this folder:

| Folder | Contents |
|---|---|
| `core/`, `instruments/` | source of the PicoFace instruments |
| `ports/` | source of FM1-800, AMB-1, Samsara and Niagara Drift |
| `tools/rom_region/` | the ROM image builder |
| `installer/` | the web installer (`serve.sh`) |
| `installer/desktop/` | source of the desktop installer, the same page as an app |
| `installer/release/` | ready-made firmware; `romfree/` holds the firmware of the ROM synths |
| `installer/rom_images/`, `installer/rom_builds/` | your own ROM images and builds; never shared, ignored by git |

## 2. Parts

The board is **pico_test_synth2** by todbot (Tod Kurt) [1]. The values below are from its KiCad files [2].

| Ref | Part | Notes |
|---|---|---|
| PCB | pico_test_synth**2** | Not the first pico_test_synth: its README [1] says that one does not work with a Pico 2 |
| U1 | Raspberry Pi Pico 2 W (or Pico 2) | The photos show a Pico 2 W. The firmware does not use its radio |
| DISP1 | 128 x 64 SSD1306 OLED, I2C, 4 pins | Pin order **GND, VCC, SCL, SDA**; address 0x3C |
| MODULE1 | PCM5102 I2S DAC module | Has its own 3.5 mm audio output |
| POT1, POT2 | 10k potentiometer, 9 mm, D shaft, no detent | |
| SW1 | 6 mm push button | |
| J1, J2 | 3.5 mm jack, PJ-320D | J1 is MIDI out, J2 is MIDI in |
| IC1 | H11L1 optocoupler | MIDI in |
| D1 | 1N4148, SOD-123 | MIDI in |
| C1 | 100 nF, 0603 | MIDI in |
| R1 to R16 | 1 MΩ, 0603 | one for each touch pad |
| R17 | 10 Ω, 0603 | MIDI out, tip |
| R18 | 33 Ω, 0603 | MIDI out, ring 1 |
| R19 | 4.7 kΩ, 0603 | MIDI in, pull-up |
| R20 | 200 Ω, 0603 | MIDI in, series; the parts list printed on the board says 220 Ω |
| R21, R22 | 4.7 kΩ, 0603 | I2C pull-ups |

You also need a micro-USB **data** cable, headphones or a line cable, and a TRS MIDI cable if you use the jacks. todbot's README [1] links to a printable enclosure and to where the board is sold. The board snaps into that enclosure, or you can fix it with M2.5 screws and nuts.

### Pin map

Checked against the schematic [2], todbot's README [1] and `core/include/project_config.h`. The four ports use the same pins (each port's `pico2w-panel/README.md`).

| GPIO | Connected to |
|---|---|
| GP0 to GP15 | touch pads 1 to 16 (GP0 is pad 1) |
| GP16 | TRS MIDI out (UART0 TX) |
| GP17 | TRS MIDI in (UART0 RX) |
| GP18 | OLED SDA (I2C1) |
| GP19 | OLED SCL (I2C1) |
| GP20 | PCM5102 bit clock (BCK) |
| GP21 | PCM5102 word clock (LCK) |
| GP22 | PCM5102 data (DIN) |
| GP26 | POT1, the left knob (ADC0) |
| GP27 | POT2, the right knob (ADC1) |
| GP28 | SW1, to ground |
| 3V3 | OLED, pots, optocoupler, I2C pull-ups |
| VSYS (about 5 V) | PCM5102 VIN |
| GND | PCM5102 SCK (the module makes its own system clock) |

The TRS wiring is data on the tip and 3.3 V on ring 1 of MIDI out, which is **type A**. todbot's README [1] says TRS-A too.

On a Pico 2 W the green LED hangs on the wireless chip, and GP25, which the firmware uses as the LED, is that chip's select line. The LED therefore stays dark. This is normal.

## 3. Assembling the board

todbot's repository gives no assembly order. This one is a suggestion: lowest parts first.

1. **SMD parts**, if your board doesn't come with them fitted: R1 to R22, C1, D1 (mind its stripe) and IC1 (mind pin 1), then the jacks J1 and J2.
2. **Check the touch jumpers on the back.** Two solder jumpers set which way R1 to R16 pull the pads:

   - **JP1** connects them to **3V3**: for the Pico 2 (RP2350). **Closed.**
   - **JP2** connects them to **GND**: for the original Pico (RP2040). **Open.**

   This is how the current KiCad design [2] has them as delivered, and how the working board in the photos is set: JP1 at 3.3 V, JP2 open. So normally there is nothing to change. **Never close both**: that shorts 3V3 to ground. If your board differs, go by the "gnd" and "3v3" printed next to the jumpers, and check with a multimeter.

   The schematic PDF in todbot's repository is older than the board. It calls the jumpers JP3 (3V3) and JP2 (GND) and shows the GND one closed. Don't go by it for the jumpers.
3. **SW1, POT1 and POT2.**
4. **The OLED.** Check the pin order printed on your module against GND, VCC, SCL, SDA. Some modules swap GND and VCC. The module sits upside down on this board, and the firmware turns the picture.
5. **The PCM5102 module.** Match the labels on its six-pin edge with the board: SCK, BCK, DIN, LCK, GND, VIN. If your module has configuration pads on the back, set them as its seller says for normal I2S operation, unmuted. todbot's files don't say how.
6. **The Pico 2 W**, with its USB connector facing the left edge, as in the photo.
7. **Before connecting power**, measure again: no short between 3V3 and GND, nor between VSYS and GND.

Why the jumper matters: the RP2350 has a hardware erratum (E9). A pin with its input switched on can hold itself at about 2 V against a weak pull-**down**, so a pad pulled to ground never reads correctly. With pull-**ups** it works. PicoFace needs the pull-ups, so JP1 closed. The four ports find out at boot which way the resistors pull.

**Heat and clock.** The PicoFace instruments run the RP2350 at 444 MHz (480 MHz for RD) at a core voltage of 1.60 V. That is far above its rated 150 MHz and 1.10 V, so run it at your own risk. Not every RP2350 board reaches it; a Raspberry Pi Pico 2 is listed as known good in the [original README](README_ORG.md#hardware). The four ports run at 250 MHz. In the photo the heatsink is on the Pico 2 W's radio module. The chip that gets overclocked is the RP2350, the square black one with the raspberry on it, so a heatsink is more useful there.

## 4. Building the firmware

You need this section only if you change the code or build from source.

### 4.1 PicoFace instruments

Needed: CMake 3.22 or later, an `arm-none-eabi` GCC toolchain, Python 3, and the submodules pico-sdk, pico-extras and u8g2 under `lib/`. PicoFace VS also needs `numpy`; without it VS is skipped with a note.

In a fresh clone, fetch the submodules first:

```bash
git submodule update --init --recursive
```

Configure for this board and build:

```bash
cmake -S . -B build-pts -DCMAKE_BUILD_TYPE=Release -DPICOFACE_BOARD=pico_test_synth
```

```bash
cmake --build build-pts
```

The images are `build-pts/PicoFace*.uf2`. Don't leave out `-DPICOFACE_BOARD=pico_test_synth`: the default is a different board with other pins and no touch pads.

- **One instrument only:** add `-DPICOFACE_INSTRUMENTS_FILTER=PicoFaceMD` to the first command.
- **4 MB:** this is the default, and the linker refuses an image that doesn't fit. PicoFace MT is skipped.
- **A 16 MB board in the socket:** add, for example, `-DPICO_BOARD=pimoroni_pico_plus2_rp2350`.
- **The ROM synths** (D5, CM, JV, M1, RD) build without any ROMs. The data comes separately, see [section 5](#5-rom-images).
- **Careful with VS:** if your own files are in `instruments/PicoFaceVS/roms/`, they go **into** the image. Such an image is yours alone: keep it in `installer/rom_builds/` and don't share it. For an image you can share, build from a clean copy without that folder.
- **Touch diagnostics:** add `-DPICOFACE_EXTRA_DEFINES=PICOFACE_TOUCH_DIAG=1` for an image that shows each pad's reading on the screen.

Every board detail is in [docs/PICO_TEST_SYNTH.md](docs/PICO_TEST_SYNTH.md).

### 4.2 FM1-800, AMB-1, Samsara and Niagara Drift

Needed: `arduino-cli` with Earle Philhower's arduino-pico core (`rp2040:rp2040`) [30]. This guide was checked with core 6.4.0. The target is the Pico 2 W.

```bash
ports/FM1-800-0.12.5/pico2w-panel/build.sh
```

```bash
ports/fm1-samsara/pico2w-panel/build.sh
```

```bash
ports/niagara-drift/pico2w-panel/build.sh
```

AMB-1 uses the copy of fm1-base that comes with Samsara:

```bash
FM1_BASE="$PWD/ports/fm1-samsara/base" ports/fm1-amb/pico2w-panel/build.sh
```

Each image lands in that port's `pico2w-panel/build/`, as `fm1800.ino.uf2`, `samsara.ino.uf2`, `niagara.ino.uf2` and `amb1.ino.uf2`. `FREQ=300` in front of a command builds for 300 MHz. Keep the folder in a path without spaces: only Niagara Drift's script copes with one.

### 4.3 Putting new images on the installer page

Copy ROM-free images to `installer/release/`, and the firmware of D5, CM, JV, M1 and RD to `installer/release/romfree/`. Nothing that contains ROM data belongs in `installer/release/`.

### 4.4 Building the desktop installer

The desktop installer carries a copy of `installer/release/`, so build it again after the images there change. It needs Node.js 20 or newer:

```bash
cd installer/desktop
npm install
node prepare.js ..   # copies the page and installer/release/ into the app
npm start            # tries it on this computer
node build.js        # dist/: macOS Apple Silicon, macOS Intel, Windows
```

`prepare.js` never copies `installer/rom_images/` or `installer/rom_builds/`, and it stops if a `*_ROM.uf2` is in `installer/release/`. Zip each folder in `dist/` to hand it out. More: [installer/desktop/README.md](installer/desktop/README.md).

## 5. ROM images

D5, CM, JV, M1 and RD play the original machines' data. **You supply the ROM files yourself, from hardware you own.** They are copyrighted by Roland and Korg. This project contains none of them and never distributes them. A ROM image you build is for your own board only. Don't upload it, publish it or pass it on. Git ignores the `roms/`, `rom_images/` and `rom_builds/` folders for that reason.

### 5.1 The files

Put them in `instruments/PicoFace<X>/roms/`, or name another folder with `--roms`.

| Synth | Files |
|---|---|
| D5 | PCM ROMs IC30 and IC29, 256 KB each (or the combined 512 KB chip), and the program EPROM IC22, 64 KB. Recognised by content, any name. Optional: D-50 bank dumps as `*.syx`; without one it plays eight built-in presets |
| CM | Control ROM v1.02 (64 KB) and PCM ROM (1 MB). Recognised by SHA-1, any name |
| JV | `jv880_rom2*.bin` (256 KB), `jv880_waverom1.bin` and `jv880_waverom2.bin` (2 MB each) |
| M1 | `IC36.bin` to `IC43.bin` (512 KB each), `IC30.bin` (64 KB), both halves of the OS (tested with Rev 19, recognised by content) and an ALL DATA dump, normally `M1preld.syx` |
| RD, MKS-20 | `mks20_15179736.BIN` to `mks20_15179741.BIN` (128 KB each) and `pack_p0.rdp` to `pack_p7.rdp` |
| RD, MK-80 | `MK80_IC5.bin`, `MK80_IC6.bin`, `MK80_IC7.bin` (128 KB each) and `pack_p8.rdp` to `pack_p15.rdp` |
| VS (optional) | Prophet VS OS r1.2 ROM and `.syx` banks; compiled into your own image, not a ROM image |

Checksums and accepted versions are in each instrument's README. RD's `.rdp` packs are computed once from your ROMs, which takes three more ROM files: see [instruments/PicoFaceRD/README.md](instruments/PicoFaceRD/README.md#where-the-packs-come-from).

### 5.2 Building an image

Python 3.9 or later, nothing to install. Run the line for your synth:

```bash
python3 tools/rom_region/make_rom_uf2.py d5
```

```bash
python3 tools/rom_region/make_rom_uf2.py cm
```

```bash
python3 tools/rom_region/make_rom_uf2.py jv
```

```bash
python3 tools/rom_region/make_rom_uf2.py m1
```

```bash
python3 tools/rom_region/make_rom_uf2.py rd --model MKS20
```

```bash
python3 tools/rom_region/make_rom_uf2.py rd --model MK80
```

The result is written to `installer/rom_images/`. To check an image:

```bash
python3 tools/rom_region/make_rom_uf2.py --check installer/rom_images/PicoFaceD5_ROM.uf2
```

For a 16 MB board add `--flash 16` (for `rd` without `--model`). `d5` and `cm` are the same on both.

### 5.3 Which data survives on a 4 MB board

| Image | Its place in the flash |
|---|---|
| firmware, except CP and Niagara Drift | below 0.5 MB |
| D5 ROM | 0.50 to 1.25 MB |
| CM ROM | 1.25 to 2.38 MB |
| RD ROM (one model) | 0.50 to 3.94 MB |
| M1 ROM (packed) | 0.50 to 3.94 MB |
| JV ROM (banks A and B) | 0.25 to 3.99 MB |

- D5 and CM data lie side by side. They stay while you switch between D5, CM and the small firmwares.
- JV, M1 and RD each overwrite the others, and D5's and CM's data too.
- **CP is 3.8 MB and overwrites all ROM data.**
- JV's data begins at 0.25 MB, so VS, AMB-1, Samsara and FM1-800 overwrite its start. Niagara Drift is larger than those and overwrites it too; its image also reaches just past 0.5 MB, into the region where D5, M1 and RD data begin.
- The ports keep their programs, scenes and settings near the end of the flash. A large image that reaches there (CP, JV, M1 or RD ROM) and that data can overwrite each other.

Nothing plays from damaged data: the region is checksummed at every start, and the screen names the image to flash. Details are in [docs/ROM_REGION.md](docs/ROM_REGION.md).

## 6. Installing the firmware

There are two ways to put a firmware on the board. Both show the same list of instruments and do the same work.

- **The desktop installer** is an app for macOS and Windows. It needs nothing else: no browser, no Python, no server.
- **The web installer** is the page in `installer/`, served by `installer/serve.sh`. It needs Python 3 and Chrome or Edge.

### 6.1 The desktop installer

Download the file for your computer from the [Releases page](https://github.com/ichingxs4all/Pico2TouchSynths/releases), or build it yourself (section 4.4):

| Computer | File |
|---|---|
| Mac with Apple Silicon (M1 or newer) | `PicoFace-Installer-Mac-AppleSilicon.zip` |
| Mac with an Intel processor | `PicoFace-Installer-Mac-Intel.zip` |
| Windows 10 or 11, 64-bit | `PicoFace-Installer-Windows.zip` |

On a Mac, the Apple menu > About This Mac shows which one you have: "Chip: Apple M…" is Apple Silicon, "Processor: … Intel" is Intel.

**On a Mac:**

1. Double-click the `.zip`. It unpacks to **PicoFace Installer**.
2. Drag **PicoFace Installer** into the Applications folder.
3. The app is not signed by Apple, so macOS refuses to open it at first. Open Terminal and run these two lines once:
   ```bash
   xattr -cr "/Applications/PicoFace Installer.app"
   codesign --force --deep -s - "/Applications/PicoFace Installer.app"
   ```
4. Open **PicoFace Installer**. If macOS asks whether it may access files on a removable volume, click **Allow**; that is how it reaches the board.

**On Windows:**

1. Right-click the `.zip` and choose **Extract All…**.
2. Open the **PicoFace Installer** folder and double-click **PicoFace Installer.exe**.
3. The app is not signed, so Windows may show "Windows protected your PC". Click **More info**, then **Run anyway**.

**Installing:**

1. **Put the board in BOOTSEL mode.** On a board that already has one of these firmwares, hold SW1, touch pads 1 and 2 and keep holding for 2.5 s. On a new board, hold the BOOTSEL button on the Pico while you plug in USB. A drive called `RP2350` appears.
2. **Wait for "Connected".** The app finds the drive by itself (it looks for `INFO_UF2.TXT`). If it doesn't, click **Find RP2350 drive** and pick the drive.
3. **Click "Install"** on an instrument. The card shows the progress, then the board restarts into it and the drive disappears. The system may complain that the drive was not ejected; that is normal. Put the board back in BOOTSEL to install another; the app notices it again.

The instrument images are inside the app. ROM data is not: for the ROM synths, the app asks for your own ROM image, as described below. Nothing is uploaded anywhere.

### 6.2 The web installer

Needed: Python 3, and Chrome or Edge. Other browsers can only download the files.

```bash
installer/serve.sh
```

It opens `http://127.0.0.1:8765/`, a page only your computer can reach. Nothing is uploaded. Another port can be given as an argument, and Ctrl-C stops it.

1. **Put the board in BOOTSEL mode**, as above.
2. **Click "Choose RP2350 drive"** and pick that drive. The page checks for `INFO_UF2.TXT`, so a wrong folder is refused.
3. **Click "Install"** on an instrument. The card shows the progress, then the board restarts into it and the drive disappears. The system may complain that the drive was not ejected; that is normal.

![The installer page with an install in progress](images/installer_list.png)

*The instrument list, with the drive connected and PicoFace D5 being written: 77 % of 1.5 MB. The desktop installer looks the same.*

### Instruments that need ROMs

This works the same in the desktop app and on the page. Cards marked **needs ROMs** have an **Install…** button that asks for two files: the firmware, which comes with the installer, and your own ROM image from `installer/rom_images/`. The installer checks that the image belongs to this instrument and is undamaged, joins the two in the browser and writes them in one go.

![The two-file dialog of PicoFace D5](images/installer_rom_dialog.png)

*The D5 dialog: firmware from the page, ROM image chosen and checked.*

| Button | Use it |
|---|---|
| Install both | the first time, or after the ROM data was overwritten |
| Firmware only | to update a board that still has the ROM data |
| Download both as one file | to keep the joined file, or without Chrome or Edge: drag it onto the drive |

### Without the installer

Drag the `.uf2` onto the `RP2350` drive in Finder or Explorer. For a ROM synth do it twice, firmware and ROM image, in either order. The board restarts after each, so go back to BOOTSEL in between.

### The firmware-update gesture

**Hold SW1, touch pads 1 and 2, and keep holding for 2.5 s.** It works in every firmware here, so you don't need the BOOTSEL button to change instruments. In PicoFace the screen takes over after half a second with a countdown; let go to cancel. Then the sound stops and this appears:

![The bootloader screen](images/board_bootloader.jpg)

*The board in bootloader mode, ready for the next `.uf2`.*

If a firmware doesn't start at all, use the BOOTSEL button while plugging in USB. That always works.

## 7. Playing

Keep your fingers off the pads while the board starts: it measures them then.

### 7.1 The keyboard

The pads are laid out as a piano octave and a third, from C3 (MIDI note 48) to D#4:

```text
       [ 2 ]  [ 4 ]         [ 7 ]  [ 9 ]  [11 ]         [14 ]  [16 ]
        C#     D#            F#     G#     A#            C#     D#

    [ 1 ]  [ 3 ]  [ 5 ]  [ 6 ]  [ 8 ]  [10 ]  [12 ]  [13 ]  [15 ]
      C      D      E      F      G      A      B      C      D
```

### 7.2 Controls of the PicoFace instruments

The instruments were written for three encoders. Here the knobs, SW1 and some pads stand in for them.

| Do this | What it does |
|---|---|
| Touch pads | play notes |
| Left knob / right knob | change the left / right value on the screen (ParamA / ParamB) |
| Hold SW1 and turn either knob | navigate (the SEL encoder) |
| Tap SW1 | SEL press |
| Hold SW1 for 0.6 s, touching nothing else | SEL long press |
| Hold SW1 + pad 2 / pad 3 | ParamA / ParamB button; 0.6 s for a long press |
| Hold SW1 + pad 1 / pad 16 | octave down / up |
| Hold SW1 + pad 4 | touch settings |
| Hold SW1 + pads 1 and 2 for 2.5 s | firmware update |

Start the second part of a move within 0.6 s of pressing SW1. After that it counts as a long press. The knobs act as relative controls: a knob at the end of its travel can only be turned back. What the pages do is in each instrument's README under `instruments/`.

**Velocity.** The pads have no pressure sensor. Velocity comes from how much of the pad your finger covers when the touch registers: a fast, flat strike is loud, a light or slow touch is soft. The range is 20 to 127, and it goes out on MIDI too.

**Octave switch.** SW1 + pad 1 goes down, SW1 + pad 16 goes up, three octaves each way. A popup shows the octave, and a badge stays in the title row while it is not 0. It is back at 0 after a restart.

**Aftertouch.** Press harder after the note has started, so your finger flattens and covers more of the pad. The hardest-pressed pad counts. All instruments send it on USB and TRS MIDI as channel pressure. Inside the instrument it does this:

| Instrument | Effect |
|---|---|
| D5, JV, M1, VS | channel aftertouch, as the patch uses it |
| DX, OB, CM | as the modulation wheel |
| MD | as the modulation wheel, up to a third of its travel |
| CP, J6, MT, RD, SM, YC | none; MIDI out only |

**Touch settings (SW1 + pad 4).** The left knob switches the aftertouch on or off. The right knob sets the sensitivity from 1 to 9; 5 is normal, and higher needs less finger. The title shows the last velocity and the pressure, and the pads keep playing so you can try it. Tap SW1, or press SW1 + pad 4 again, to leave. It is saved two seconds after a change, for each instrument separately.

**MIDI.** Pad notes go to the instrument on channel 1 and out on TRS and USB MIDI. An instrument set to receive on another channel doesn't answer the pads.

### 7.3 FM1-800

| Do this | What it does |
|---|---|
| Touch pads | play, up to 4 at once, with velocity |
| Left knob / right knob | volume / value of the parameter on the screen |
| Hold SW1, left / right knob | choose the page / the parameter |
| Tap SW1 | play or stop the sequence |
| Hold SW1 for 2 s | save the program |
| Hold SW1 + pad 1 / pad 16 | octave down / up (pad 3: back to 0) |
| Hold SW1 + pad 4 / pad 5 | program down / up |
| Hold SW1 + pads 1 and 2 for 2.5 s | firmware update |

Pad 4 is program down here. **Aftertouch and touch sensitivity are on the GLOBAL page**, and the aftertouch works as the modulation wheel. All pad functions, pages and MIDI are in [its README](ports/FM1-800-0.12.5/pico2w-panel/README.md).

### 7.4 AMB-1 and Samsara

They play themselves. You tend them.

| Do this | AMB-1 | Samsara |
|---|---|---|
| Tap SW1 | start or stop | start or stop |
| Touch a pad | add its note to the scale, or take it out | the same, for the home scale |
| Hold SW1 + a pad | pads 1 to 8: piece 1 to 8 | pads 1 to 4: piece; 13: freeze; 14 / 15: bells octave down / up; 16: next chord |
| Left knob / right knob | volume / value | volume / value |
| Hold SW1, left / right knob | page / parameter | page / parameter |
| Hold SW1 for 2 s | save | save |
| Hold SW1 + pads 1 and 2 for 2.5 s | firmware update | firmware update |

More: [AMB-1](ports/fm1-amb/pico2w-panel/README.md), [Samsara](ports/fm1-samsara/pico2w-panel/README.md). There is no velocity, octave switch or touch settings page here.

### 7.5 Niagara Drift

It starts silent. **Tap SW1** and the drones fade in.

| Do this | What it does |
|---|---|
| Pads 1 to 8 | recall a scene (hold: only while held) |
| Pads 9 to 16 | gestures: Tick, Chord, Snarl, Stutter, Weight, Shift, Clean, Wash |
| Left knob / right knob | volume / value |
| Hold SW1, left / right knob | page / parameter |
| Hold SW1 for 2 s | save |
| Hold SW1 + pad 1 / pad 16 | the bank before / after |
| Hold SW1 + pads 1 and 2 for 2.5 s | firmware update |

Touch sensitivity and pad pressure are on the SYSTEM page. If the CPU load there gets close to 100 %, use `installer/release/extra/niagara-300MHz.uf2`. More: [its README](ports/niagara-drift/pico2w-panel/README.md).

In these four ports the knobs work by pick-up: after you change the parameter, the right knob does nothing until it passes the current value. The screen shows `turn >` or `< turn`.

## 8. Troubleshooting and what is not verified

| Symptom | Check |
|---|---|
| Pads dead in PicoFace | JP1 closed (3V3) and JP2 open (section 3); fingers off the pads at start |
| Pads too sensitive or not enough | SW1 + pad 4; on FM1-800 the GLOBAL page, on Niagara Drift the SYSTEM page |
| Pads play, but there is no sound | the instrument's MIDI channel must be 1 or Omni; check the module's BCK, DIN and LCK |
| Screen dark | OLED pin order; try a build with `-DPICOFACE_OLED_I2C_HZ=400000` |
| Board returns to BOOTSEL after flashing | image too large for the chip (MT, or a 16 MB build on a Pico 2) |
| "No ROM data in flash" | flash the ROM image |
| "ROM data is damaged" | flash the ROM image again; another firmware wrote over it |
| "ROM is for another synth" | another synth's ROM image is there; flash this one's |
| "ROM image: wrong model" or "wrong version" | MKS-20 and MK-80 swapped, image for another flash size, or built by another version of the tool |
| `RP2350` drive does not appear | use a data cable, hold BOOTSEL while plugging in |
| Mac: "PicoFace Installer is damaged" or "can't be opened" | run the two Terminal lines of section 6.1 |
| Desktop installer never says "Connected" | click **Find RP2350 drive** and pick the drive; on a Mac, allow access to removable volumes in System Settings > Privacy & Security > Files and Folders |

The main build commands of section 4 (the default build and the four ports, not the options) were run for this guide on a Mac, in a clean copy without ROMs and with the submodules already present, and they finish: fourteen PicoFace images (MT skipped, RD as two) and the four ports.

What is known about testing: the photos show a PicoFace instrument running on this board and its bootloader screen, and the screenshot shows a D5 install in progress. Beyond that, the source documents record the following as not yet verified on this hardware:

- the touch thresholds, the velocity range and the aftertouch range (they are estimates);
- the CPU load of the PicoFace instruments with the touch scan running;
- the ROM region. D5, M1 and JV images were compared with the originals on a computer, the CM image was built from ROMs recognised by SHA-1, and RD images have never been built from real ROMs;
- FM1-800, AMB-1, Samsara and Niagara Drift: their READMEs say none of it has run on the hardware;
- the desktop installer. It was tested on Linux against a folder standing in for the drive (found by itself, image written byte for byte, ROM dialog opens); the macOS and Windows builds have not yet installed onto a real board.

## 9. References

Authors and licences are taken from the READMEs and licence files in this folder, and for [1] and [2] from todbot's repository (read 2026-11-29). The full texts stay with the code; `LICENSE` in the root is the GPL-3.0.

### Hardware

1. **pico_test_synth / pico_test_synth2**, Tod Kurt (todbot). MIT, Copyright (c) 2023 Tod Kurt. <https://github.com/todbot/pico_test_synth>
2. **pico_test_synth2 KiCad files**, in the same repository: the schematic (`.kicad_sch`, dated 2025-05-15), the board (`.kicad_pcb`, marked 5 Jun 2025) and a schematic PDF whose jumpers are out of date. <https://github.com/todbot/pico_test_synth/tree/main/schematics/pico_test_synth2>

### The PicoFace collection

3. **PicoVintageSynthCollection**, Michi71. GPL-3.0-or-later, Copyright (C) 2026 Michi71. The base of the core, all fourteen instruments, and most of the tools. <https://github.com/Michi71/PicoVintageSynthCollection>

### Sources of the PicoFace instruments

4. **setBfree** / OpenB3 / BeatrixCPP, the concepts behind YC. AGPL-3.0 upstream; no code of it is used. <https://github.com/pantherb/setBfree>
5. **mda-EPiano**, the engine of CP. GPL-3.0-or-later. <https://sourceforge.net/projects/mda-vst/>
6. **RDX-Reface-DX-emu**, the project the engine of DX was ported from. The original README states no licence for it ("see that project"). <https://github.com/copych/RDX-Reface-DX-emu>
7. **junox**, patches and parameter scaling of J6. GPL-3.0. <https://github.com/dzannotti/junox>
8. **Juno60**, measurements used by J6. MIT. <https://github.com/pendragon-andyh/Juno60>
9. **BelaMiniMoogEmulation**, the ladder filter of MD (Aaron Krajeski's variant of the Huovilainen model). Stated by its author to be under no copyright. <https://github.com/lbros96/BelaMiniMoogEmulation>
10. **moogvst**, the block structure of MD. The original README states no licence for it. <https://github.com/grimtraveller/moogvst>
11. **string-machine**, Jean-Pierre Cimalando, the DSP models of SM, which build on a model by Peter Whiting. Boost Software License 1.0. <https://github.com/jpcima/string-machine>
12. **OB-Xf**, the engine of OB. GPL-3.0-or-later (`instruments/PicoFaceOB/LICENSE`). <https://github.com/surge-synthesizer/OB-Xf>
13. **Mellotron M400S recordings** by Taijiguy, used by MT, cut and thinned. CC BY 4.0. <https://creativecommons.org/licenses/by/4.0/>
14. **munt / mt32emu 2.8.6** (commit 91d2205), the engine of CM as a modified copy in `instruments/PicoFaceCM/mt32emu`, with its `COPYING.LESSER.txt` and `AUTHORS.txt`. LGPL-2.1-or-later. D5 follows its documentation of the LA32 chip and the Boss reverb, with no code from it. <https://github.com/munt/munt>
15. **jv880_juce**, Giulio Zausa, the reference emulator JV was measured against, on a computer only. Non-commercial licence; not included. <https://github.com/giulioz/jv880_juce>
16. **Nuked-SC55**, NukeYKT, which [15] derives from. Not included. <https://github.com/nukeykt/Nuked-SC55>
17. **roland-dsps**, Giulio Zausa, a survey used for JV. Not included. <https://github.com/giulioz/roland-dsps>
18. **rdpiano**, Giulio Zausa (giulioz), with MAME, the reference emulator of RD. GPL; not included. <https://github.com/giulioz/rdpiano>
19. **librdpiano**, the adapted emulator of the RD capture tools. Not included. <https://github.com/Michi71/librdpiano>

D5's engine also comes from a disassembly of the D-50's own firmware, and the engines of M1 and VS from disassemblies of theirs, with no third-party code. The D-50, CM-32L, JV-880, MKS-20 and MK-80 ROMs are Roland's and the M1's are Korg's: not included, not distributed.

### The ports in `ports/`

20. **FM1-800 0.12.5**, morbious22. GPL-3.0-only, Copyright (C) 2026 morbious22. Built on [24]. Its full list of sources is in [CREDITS.md](ports/FM1-800-0.12.5/CREDITS.md) and [LICENSING.md](ports/FM1-800-0.12.5/LICENSING.md). <https://github.com/morbious22/FM1-800>
21. **AMB-1**, Charles Vestal. MPL-2.0. Built on [25] and [26]. <https://github.com/charlesvestal/fm1-amb>
22. **SAMSARA**, Tomorrow's Man. MPL-2.0. A fork of AMB-1 1.3.2 [21]; the exact commits are in [UPSTREAM.md](ports/fm1-samsara/UPSTREAM.md). Its choir uses harmonics of Adventure Kid Waveforms by Kristoffer Ekstrand, CC0 1.0 (<https://github.com/KristofferKarlAxelEkstrand/AKWF-FREE>). <https://github.com/tomorrowsman/fm1-samsara>
23. **Niagara Drift**, evanyerburgh, at commit 887c3d7. GPL-3.0-only, with files under MPL-2.0. It starts from FoMni by Charles Vestal (<https://github.com/charlesvestal/fm1-fomni>) and uses parts of X0X, MONK-1, ChoralRoot, Melodee and others; all are named in [LICENSING.md](ports/niagara-drift/LICENSING.md). <https://github.com/evanyerburgh/niagara-drift>
24. **Felucca**, Leo Kuroshita (@kurogedelic), Hügelton Instruments. GPL-3.0-only; its engines (Felucca-Engines) are MIT. <https://github.com/hugelton/Felucca>
25. **fm1-base**, Charles Vestal. MPL-2.0. <https://github.com/charlesvestal/fm1-base>
26. **felucca-bsp**, Leo Kuroshita, Charles Vestal and Kerem Kilic (keremimo). MPL-2.0. <https://github.com/hugelton/felucca-bsp>

The Pico 2 W panel ports of these four firmwares (`pico2w-panel/` in each) are by Michel Gutlich, under each project's own licence. They are independent ports, not made or endorsed by the original authors.

### Platform and libraries

27. **Raspberry Pi Pico SDK** 2.3.0. BSD-3-Clause. <https://github.com/raspberrypi/pico-sdk>
28. **Pico Extras** sdk-2.3.0. BSD-3-Clause. <https://github.com/raspberrypi/pico-extras>
29. **u8g2**, olikraus, the display driver. Two-clause BSD for its code. <https://github.com/olikraus/u8g2>
30. **arduino-pico**, Earle Philhower, the Arduino core the four ports build with; not part of this folder. <https://github.com/earlephilhower/arduino-pico>

### This folder's documents

31. [README_ORG.md](README_ORG.md), [docs/PICO_TEST_SYNTH.md](docs/PICO_TEST_SYNTH.md), [docs/ROM_REGION.md](docs/ROM_REGION.md), [installer/README.md](installer/README.md), [installer/desktop/README.md](installer/desktop/README.md) and [ports/README.md](ports/README.md).

Yamaha, Roland, Korg, Moog, ARP, Oberheim, Sequential, Mellotron, M-VAVE and the other names are trademarks of their owners, used only to say what each instrument is modelled on.
