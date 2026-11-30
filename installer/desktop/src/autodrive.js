// SPDX-License-Identifier: GPL-3.0-or-later
//
// Loaded after the installer page's script, only in the desktop app. It watches
// for the board: when a drive in BOOTSEL appears it is connected, and when it
// goes away the page is told. `drive`, `pickDrive` and `setDrive` are the page's.
"use strict";

(() => {
  if (!window.picoNative) return;
  let busy = false, quietUntil = 0;
  async function tick() {
    if (busy) return;
    busy = true;
    try {
      if (drive && drive.path) {
        if (!(await window.picoNative.stillThere(drive.path))) {
          drive = null;
          setDrive("No board in BOOTSEL. Put it in BOOTSEL and it is found by itself.", "");
          quietUntil = Date.now() + 1500;
        }
      } else if (!drive && Date.now() > quietUntil && (await window.picoNative.findDrive())) {
        await pickDrive();
      }
    } catch (e) { /* try again next time */ }
    busy = false;
  }
  setDrive("Looking for a board in BOOTSEL…", "");
  setInterval(tick, 1200);
  tick();
})();
