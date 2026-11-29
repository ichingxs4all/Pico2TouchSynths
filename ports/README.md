# Ports

Source of firmware images in `installer/release/` that are not built from this repository's
own tree.

- `niagara-drift/`: Niagara Drift, `installer/release/niagara.ino.uf2`. The port to the
  pico_test_synth panel is in `pico2w-panel/`; `firmware/` is the original by
  evanyerburgh, unchanged, at commit 887c3d7 of
  [niagara-drift](https://github.com/evanyerburgh/niagara-drift). GPL-3.0-only, with
  some files under MPL-2.0 (`LICENSING.md`). Build it with `pico2w-panel/build.sh`.
  An independent port, not endorsed by the original's author.
  `installer/release/extra/niagara-300MHz.uf2` is the same at a higher clock, for
  a board where the normal one runs out of CPU time.
- `FM1-800-0.12.5/`: FM1-800, `installer/release/fm1800.ino.uf2`. GPL-3.0-only
  (`LICENSING.md`), with the touch, octave, aftertouch and settings patches.
- `fm1-amb/`: AMB-1, `installer/release/amb1.ino.uf2`. MPL-2.0. Its `base/` is not
  included; build it with `FM1_BASE="$PWD/ports/fm1-samsara/base"` from the root.
- `fm1-samsara/`: Samsara, `installer/release/samsara.ino.uf2`. MPL-2.0.

Each port is built by its own `pico2w-panel/build.sh` (needs arduino-cli).
