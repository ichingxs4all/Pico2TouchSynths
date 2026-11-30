// SPDX-License-Identifier: GPL-3.0-or-later
// Builds the app for macOS (Apple Silicon and Intel) and Windows into dist/.
//   node prepare.js <installer folder> && node build.js
"use strict";
const { packager } = require("@electron/packager");
const path = require("path");

(async () => {
  for (const [platform, arch] of [["darwin", "arm64"], ["darwin", "x64"], ["win32", "x64"]]) {
    const out = await packager({
      dir: __dirname,
      out: path.join(__dirname, "dist"),
      name: "PicoFace Installer",
      executableName: platform === "win32" ? "PicoFace Installer" : undefined,
      appBundleId: "io.github.ichingxs4all.picoface-installer",
      appCategoryType: "public.app-category.utilities",
      platform, arch,
      overwrite: true,
      asar: true,
      prune: true,
      ignore: [/^\/node_modules($|\/)/, /^\/dist($|\/)/, /^\/tests($|\/)/, /^\/build\.js$/, /^\/prepare\.js$/, /^\/README\.md$/],
    });
    console.log("built", out.join(", "));
  }
})().catch(e => { console.error(e); process.exit(1); });
