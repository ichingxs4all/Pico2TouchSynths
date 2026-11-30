// SPDX-License-Identifier: GPL-3.0-or-later
//
// PicoFace Installer as a desktop app. It shows the same page as
// installer/serve.sh, but serves it from inside the app and writes straight to
// the board's BOOTSEL drive, so no browser and no local server are needed.
"use strict";

const { app, BrowserWindow, protocol, ipcMain, dialog, shell } = require("electron");
const fs = require("fs");
const fsp = fs.promises;
const path = require("path");
const os = require("os");

const PAGE = path.join(__dirname, "..", "page");

protocol.registerSchemesAsPrivileged([
  { scheme: "app", privileges: { standard: true, secure: true, supportFetchAPI: true, stream: true } },
]);

// --- the page -----------------------------------------------------------------
const TYPES = { ".html": "text/html; charset=utf-8", ".js": "text/javascript; charset=utf-8",
  ".css": "text/css; charset=utf-8", ".png": "image/png", ".svg": "image/svg+xml" };

async function serve(req) {
  const url = new URL(req.url);
  let rel = decodeURIComponent(url.pathname).replace(/^\/+/, "");
  const file = path.normalize(path.join(PAGE, rel));
  if (file !== PAGE && !file.startsWith(PAGE + path.sep)) return new Response("no", { status: 403 });
  let st;
  try { st = await fsp.stat(file); } catch (e) { return new Response("not found", { status: 404 }); }
  if (st.isDirectory()) {
    if (!rel || rel.endsWith("index.html")) return serve(new Request(new URL("index.html", url).href));
    // A listing like Python's http.server gives, which is what the page reads.
    const names = (await fsp.readdir(file, { withFileTypes: true }))
      .filter(d => d.isFile() && d.name.toLowerCase().endsWith(".uf2")).map(d => d.name).sort();
    const html = names.map(n => `<a href="${encodeURIComponent(n)}">${n}</a>`).join("\n");
    return new Response(html, { headers: { "content-type": "text/html; charset=utf-8", "cache-control": "no-store" } });
  }
  const headers = { "content-type": TYPES[path.extname(file).toLowerCase()] || "application/octet-stream",
    "content-length": String(st.size), "cache-control": "no-store" };
  if (req.method === "HEAD") return new Response(null, { headers });
  return new Response(await fsp.readFile(file), { headers });
}

// --- the BOOTSEL drive ----------------------------------------------------------
// A drive is a board in BOOTSEL when it has an INFO_UF2.TXT from the UF2 bootloader.
async function isBootsel(dir) {
  try { return /UF2 Bootloader/i.test(await fsp.readFile(path.join(dir, "INFO_UF2.TXT"), "utf8")); }
  catch (e) { return false; }
}

async function subdirs(root) {
  try { return (await fsp.readdir(root)).map(n => path.join(root, n)); } catch (e) { return []; }
}

async function candidates() {
  // For testing: a list of folders to look in instead of the real drives.
  if (process.env.PICOFACE_DRIVE_ROOTS) return (await Promise.all(process.env.PICOFACE_DRIVE_ROOTS.split(path.delimiter).map(subdirs))).flat();
  if (process.platform === "win32") {
    return "DEFGHIJKLMNOPQRSTUVWXYZ".split("").map(l => l + ":\\");
  }
  if (process.platform === "darwin") return subdirs("/Volumes");
  const user = os.userInfo().username;
  return [...await subdirs(`/media/${user}`), ...await subdirs(`/run/media/${user}`), ...await subdirs("/media"), ...await subdirs("/mnt")];
}

async function findDrive() {
  for (const d of await candidates()) if (await isBootsel(d)) return d;
  return null;
}

const open = new Map();
let nextId = 1;

function inside(dir, name) {
  const p = path.join(dir, path.basename(name));
  return p;
}

ipcMain.handle("drive:find", () => findDrive());
ipcMain.handle("drive:exists", async (_e, dir) => isBootsel(dir));
ipcMain.handle("drive:pick", async e => {
  const win = BrowserWindow.fromWebContents(e.sender);
  const r = await dialog.showOpenDialog(win, {
    title: "Choose the RP2350 drive",
    defaultPath: process.platform === "darwin" ? "/Volumes" : undefined,
    properties: ["openDirectory"],
  });
  return r.canceled || !r.filePaths.length ? null : r.filePaths[0];
});
ipcMain.handle("file:readText", (_e, dir, name) => fsp.readFile(inside(dir, name), "utf8"));
ipcMain.handle("file:open", async (_e, dir, name) => {
  const fh = await fsp.open(inside(dir, name), "w");
  const id = nextId++;
  open.set(id, fh);
  return id;
});
ipcMain.handle("file:write", async (_e, id, data) => {
  const fh = open.get(id);
  if (!fh) throw new Error("The file is not open");
  const buf = Buffer.from(data.buffer, data.byteOffset, data.byteLength);
  let off = 0;
  while (off < buf.length) off += (await fh.write(buf, off, buf.length - off)).bytesWritten;
});
ipcMain.handle("file:close", async (_e, id) => {
  const fh = open.get(id);
  open.delete(id);
  if (!fh) return;
  try { await fh.sync(); } catch (e) { /* the board may already be restarting */ }
  await fh.close();
});

// --- the window -----------------------------------------------------------------
function createWindow() {
  const win = new BrowserWindow({
    width: 1200, height: 900, minWidth: 420, minHeight: 500,
    title: "PicoFace Installer",
    backgroundColor: "#111318",
    webPreferences: { preload: path.join(__dirname, "preload.js"), contextIsolation: true, sandbox: true },
  });
  win.setMenuBarVisibility(false);
  // Links to the web open in the normal browser, not in the app.
  win.webContents.setWindowOpenHandler(({ url }) => {
    if (/^https?:/.test(url)) shell.openExternal(url);
    return { action: "deny" };
  });
  win.webContents.on("will-navigate", (ev, url) => {
    if (!url.startsWith("app://")) { ev.preventDefault(); if (/^https?:/.test(url)) shell.openExternal(url); }
  });
  win.loadURL("app://installer/index.html");
}

app.whenReady().then(() => {
  protocol.handle("app", serve);
  createWindow();
  app.on("activate", () => { if (!BrowserWindow.getAllWindows().length) createWindow(); });
});
app.on("window-all-closed", () => app.quit());
