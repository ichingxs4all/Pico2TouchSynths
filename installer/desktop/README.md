# PicoFace Installer, desktop app

The installer page (`installer/index.html`) as an app for macOS and Windows. It
needs no browser and no local server: it finds a board in BOOTSEL by itself
(a drive with `INFO_UF2.TXT`) and writes the chosen image straight onto it.

The app carries the images from `installer/release/` (including `romfree/`).
It never carries ROM images or builds with ROMs inside (`rom_images/`,
`rom_builds/`); for the ROM instruments the user picks their own ROM image in
the app, as on the web page. `prepare.js` refuses a `*_ROM.uf2` in `release/`.

## Getting it

Ready-made zips are on the Releases page of this repository. Opening them on
a Mac or on Windows is described in section 6.1 of the
[build guide](../../BUILD_GUIDE.md#61-the-desktop-installer).

## Building

Needs Node.js 20 or newer.

```bash
cd installer/desktop
npm install
node prepare.js ..      # copies index.html, rom_image.js and release/ into page/
npm start               # try it
node build.js           # dist/: macOS arm64, macOS x64, Windows x64
```

The builds are not signed. On a Mac, after unzipping:

```bash
xattr -cr "PicoFace Installer.app"
codesign --force --deep -s - "PicoFace Installer.app"
```

For testing without a board, `PICOFACE_DRIVE_ROOTS=/some/folder npm start`
looks for the drive in the folders under `/some/folder` instead.
