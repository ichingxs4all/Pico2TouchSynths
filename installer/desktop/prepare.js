// SPDX-License-Identifier: GPL-3.0-or-later
//
// Copies the installer page and its release/ images into page/ and makes the
// few changes the desktop app needs. ROM images and builds with ROMs inside
// (rom_images/, rom_builds/) are never copied: the user picks their own.
//
//   node prepare.js <path to the installer folder>
"use strict";
const fs = require("fs");
const path = require("path");

const src = path.resolve(process.argv[2] || "..");
const out = path.join(__dirname, "page");
fs.rmSync(out, { recursive: true, force: true });
fs.mkdirSync(out, { recursive: true });

function copyUf2s(from, to) {
  fs.mkdirSync(to, { recursive: true });
  for (const d of fs.readdirSync(from, { withFileTypes: true })) {
    const a = path.join(from, d.name), b = path.join(to, d.name);
    if (d.isDirectory()) copyUf2s(a, b);
    else if (d.name.toLowerCase().endsWith(".uf2")) {
      if (/_ROM\.uf2$/i.test(d.name)) throw new Error(`${a} looks like a ROM image; it must not be in release/.`);
      fs.copyFileSync(a, b);
    }
  }
}
copyUf2s(path.join(src, "release"), path.join(out, "release"));
fs.copyFileSync(path.join(src, "rom_image.js"), path.join(out, "rom_image.js"));
fs.copyFileSync(path.join(__dirname, "src", "native.js"), path.join(out, "native.js"));
fs.copyFileSync(path.join(__dirname, "src", "autodrive.js"), path.join(out, "autodrive.js"));

let html = fs.readFileSync(path.join(src, "index.html"), "utf8");
const swaps = [
  ['<script src="rom_image.js"></script>', '<script src="native.js"></script>\n<script src="rom_image.js"></script>'],
  ["pickBtn.addEventListener(\"click\", pickDrive);\nrender();\n</script>",
   "pickBtn.addEventListener(\"click\", pickDrive);\nrender();\n</script>\n<script src=\"autodrive.js\"></script>"],
  ["Click “Choose RP2350 drive” and pick that drive. Chrome and Edge only; other browsers get a download instead.",
   "The app finds the drive by itself. If it does not, click “Find RP2350 drive” and pick it."],
  [">Choose RP2350 drive</button>", ">Find RP2350 drive</button>"],
  ["Start the page with installer/serve.sh.", "The app was built without it."],
];
for (const [a, b] of swaps) {
  if (!html.includes(a)) throw new Error("index.html has changed; not found: " + a.slice(0, 60));
  html = html.replace(a, b);
}
fs.writeFileSync(path.join(out, "index.html"), html);
console.log("page/ ready from", src);
