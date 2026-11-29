// SPDX-License-Identifier: GPL-3.0-or-later
//
// The ROM image of an instrument that plays from one: checking the file and
// joining it with the firmware into one .uf2. All of it happens in the browser;
// nothing is uploaded. The image's format is core/include/picoface/rom_region.h
// of the ROM region build, the .uf2 writer tools/rom_region/make_rom_uf2.py.
"use strict";

const RomImage = (() => {
  const UF2 = [0x0A324655, 0x9E5D5157, 0x0AB16F30];
  const FAMILY_ARM_S = 0xE48BFF59, FAMILY_ABSOLUTE = 0xE48BFF57;
  const FLASH = 0x10000000, SECTOR = 4096, PAGE = 256, HEADER = 4096;

  const fail = text => { throw new Error(text); };
  const u32 = (b, at) => (b[at] | b[at + 1] << 8 | b[at + 2] << 16 | b[at + 3] << 24) >>> 0;
  const text = (b, at, n) => String.fromCharCode(...b.subarray(at, at + n)).replace(/\0+$/, "");

  const table = new Uint32Array(256).map((_, i) => {
    let c = i;
    for (let k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320 ^ (c >>> 1) : c >>> 1;
    return c >>> 0;
  });
  function crc32(parts) {
    let c = 0xFFFFFFFF;
    for (const p of parts) for (let i = 0; i < p.length; i++) c = table[(c ^ p[i]) & 255] ^ (c >>> 8);
    return (c ^ 0xFFFFFFFF) >>> 0;
  }

  // The blocks of one family: Map of page address -> 256 bytes. others: the
  // blocks of any other family, as they are (the bootrom workaround block the
  // SDK puts in front of a firmware).
  function read(data, family) {
    if (!data.length || data.length % 512) fail("This is not a complete .uf2 file.");
    const pages = new Map(), others = [];
    for (let o = 0; o < data.length; o += 512) {
      const b = data.subarray(o, o + 512);
      if (u32(b, 0) !== UF2[0] || u32(b, 4) !== UF2[1] || u32(b, 508) !== UF2[2]) fail("This is not a .uf2 file.");
      if (u32(b, 28) !== family) { others.push(b); continue; }
      if (u32(b, 16) !== PAGE || u32(b, 12) % PAGE) fail("This .uf2 is not made for flash.");
      pages.set(u32(b, 12), b.subarray(32, 32 + PAGE));
    }
    const total = (data.length / 512) - others.length;
    if (!total || pages.size !== total) fail("This .uf2 has no data for this board.");
    return { pages, others };
  }

  function contiguous(pages) {
    const at = [...pages.keys()].sort((a, b) => a - b);
    const out = new Uint8Array(at.length * PAGE);
    at.forEach((a, i) => {
      if (a !== at[0] + i * PAGE) fail("Part of this .uf2 is missing.");
      out.set(pages.get(a), i * PAGE);
    });
    return { start: at[0], bytes: out };
  }

  // want: { id, version, variant, base, size, label }. Throws what to tell the user.
  function checkRom(data, want) {
    let pages;
    if (data.length >= 512 && data.length % 512 === 0 && u32(data, 0) === UF2[0]
        && (u32(data, 28) === FAMILY_ARM_S || (u32(data, 28) === FAMILY_ABSOLUTE && data.length > 512
            && u32(data, 512 + 28) === FAMILY_ARM_S)))
      fail("This is a firmware, not a ROM image.");
    pages = read(data, FAMILY_ABSOLUTE).pages;
    const { start, bytes } = contiguous(pages);
    if (bytes.length < HEADER || text(bytes, 0, 8) !== "PICOROM1") fail("This is not a ROM image from make_rom_uf2.py.");
    const id = text(bytes, 8, 4), total = u32(bytes, 20);
    if (id !== want.id) fail(`This ROM image is for the ${id}, not the ${want.id}.`);
    if (u32(bytes, 12) !== want.version) fail("This ROM image is from another version of make_rom_uf2.py. Build it again.");
    if (u32(bytes, 16) !== want.variant || start !== want.base)
      fail(`This ROM image is for another board size or model. This one needs ${want.file}.`);
    if (total > bytes.length || total < HEADER || total > want.size
        || crc32([bytes.subarray(0, 24), bytes.subarray(28, total)]) !== u32(bytes, 24))
      fail("This ROM image is damaged. Build it again.");
    return pages;
  }

  function checkFirmware(data, want) {
    const { pages, others } = read(data, FAMILY_ARM_S);
    const { start, bytes } = contiguous(pages);
    if (start !== FLASH) fail("This is not a firmware for this board.");
    if (start + bytes.length > want.base)
      fail("This firmware reaches into the place of the ROM data. It is probably a build with the ROMs inside, which needs no ROM image.");
    // The firmware holds the name of the ROM image it asks for.
    const name = [...want.file].map(c => c.charCodeAt(0));
    let at = -1;
    while ((at = bytes.indexOf(name[0], at + 1)) >= 0) {
      let k = 1;
      while (k < name.length && bytes[at + k] === name[k]) k++;
      if (k === name.length) break;
    }
    if (at < 0) fail(`This firmware does not use ${want.file}, so it is another instrument's, or not a touch-board build.`);
    return { pages, others };
  }

  // One .uf2 that writes the firmware and the ROM image in one go. All blocks
  // are of the firmware's family, because the bootrom restarts the board when
  // one family is complete. Whole sectors, lined up with the block numbers:
  // that is how the bootrom decides what to erase.
  function join(fw, rom) {
    const sectors = new Map();
    for (const pages of [fw.pages, rom]) for (const [addr, page] of pages) {
      const s = addr - addr % SECTOR;
      if (!sectors.has(s)) sectors.set(s, new Uint8Array(SECTOR).fill(0xFF));
      sectors.get(s).set(page, addr - s);
    }
    const order = [...sectors.keys()].sort((a, b) => a - b);
    const n = order.length * (SECTOR / PAGE);
    const out = new Uint8Array((fw.others.length + n) * 512), dv = new DataView(out.buffer);
    fw.others.forEach((b, i) => out.set(b, i * 512));
    let no = 0;
    for (const s of order) for (let p = 0; p < SECTOR; p += PAGE, no++) {
      const o = (fw.others.length + no) * 512;
      [UF2[0], UF2[1], 0x2000, s + p, PAGE, no, n, FAMILY_ARM_S].forEach((v, i) => dv.setUint32(o + 4 * i, v, true));
      out.set(sectors.get(s).subarray(p, p + PAGE), o + 32);
      dv.setUint32(o + 508, UF2[2], true);
    }
    return out;
  }

  return { checkRom, checkFirmware, join };
})();

if (typeof module !== "undefined") module.exports = RomImage;
