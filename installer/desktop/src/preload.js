// SPDX-License-Identifier: GPL-3.0-or-later
// The few things the page asks the app for: finding the drive and writing to it.
"use strict";
const { contextBridge, ipcRenderer } = require("electron");

contextBridge.exposeInMainWorld("picoNative", {
  platform: process.platform,
  findDrive: () => ipcRenderer.invoke("drive:find"),
  stillThere: dir => ipcRenderer.invoke("drive:exists", dir),
  pickFolder: () => ipcRenderer.invoke("drive:pick"),
  readText: (dir, name) => ipcRenderer.invoke("file:readText", dir, name),
  open: (dir, name) => ipcRenderer.invoke("file:open", dir, name),
  write: (id, data) => ipcRenderer.invoke("file:write", id, data),
  close: id => ipcRenderer.invoke("file:close", id),
});
