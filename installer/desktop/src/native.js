// SPDX-License-Identifier: GPL-3.0-or-later
//
// Loaded before the installer page's own script, only in the desktop app. It
// gives the page the folder API it uses in Chrome (showDirectoryPicker), backed
// by the app: the RP2350 drive is found by itself, and only if it is not there
// does a folder dialog open.
"use strict";

(() => {
  const n = window.picoNative;
  if (!n) return;

  function handle(dir) {
    const name = n.platform === "win32" ? `RP2350 (${dir.replace(/\\$/, "")})` : dir.split("/").filter(Boolean).pop();
    return {
      kind: "directory", name, path: dir,
      async getFileHandle(file) {
        return {
          kind: "file", name: file,
          async getFile() { const t = await n.readText(dir, file); return { text: async () => t }; },
          async createWritable() {
            const id = await n.open(dir, file);
            return { write: data => n.write(id, data), close: () => n.close(id) };
          },
        };
      },
    };
  }

  window.showDirectoryPicker = async () => {
    const dir = (await n.findDrive()) || (await n.pickFolder());
    if (!dir) throw new DOMException("No drive chosen", "AbortError");
    return handle(dir);
  };
})();
