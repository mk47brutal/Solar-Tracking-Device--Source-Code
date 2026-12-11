// Solvane for Windows: a window on the dashboard plus the local viewer server (server.mjs).
import { existsSync, mkdirSync, readFileSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { app, BrowserWindow, dialog, Menu, shell } from "electron";
import { isValidHost, lanAddresses, startServer } from "./server.mjs";

const PORT = 8080;
// The tracker announces itself as solar.local (mDNS) on the router, so no IP needs typing.
const DEFAULT_DEVICE = "solar.local";
const here = new URL("./", import.meta.url);
const configFile = () => join(app.getPath("userData"), "config.json");

function loadConfig() {
  try {
    const c = JSON.parse(readFileSync(configFile(), "utf8"));
    if (isValidHost(c.device)) return c;
  } catch {
    // first run or unreadable: defaults
  }
  return { device: DEFAULT_DEVICE };
}

function saveConfig(c) {
  mkdirSync(app.getPath("userData"), { recursive: true });
  writeFileSync(configFile(), JSON.stringify(c, null, 2));
}

if (!app.requestSingleInstanceLock()) app.quit();

let win;
const config = { device: DEFAULT_DEVICE };

function createWindow() {
  win = new BrowserWindow({
    width: 1100,
    height: 800,
    minWidth: 420,
    backgroundColor: "#0f172a",
    title: "Solvane",
    autoHideMenuBar: false,
    webPreferences: { contextIsolation: true, sandbox: true, nodeIntegration: false },
  });
  // Links to anything but the local server open in the normal browser.
  win.webContents.setWindowOpenHandler(({ url }) => {
    if (url.startsWith("http")) void shell.openExternal(url);
    return { action: "deny" };
  });
  win.webContents.on("will-navigate", (e, url) => {
    if (!url.startsWith(`http://localhost:${PORT}/`)) e.preventDefault();
  });
  void win.loadURL(`http://localhost:${PORT}/`);
}

function buildMenu() {
  const lan = lanAddresses();
  Menu.setApplicationMenu(
    Menu.buildFromTemplate([
      {
        label: "Tracker",
        submenu: [
          {
            label: "Dashboard",
            accelerator: "CmdOrCtrl+D",
            click: () => win?.loadURL(`http://localhost:${PORT}/`),
          },
          {
            label: "Settings (tracker address)â€¦",
            accelerator: "CmdOrCtrl+,",
            click: () => win?.loadURL(`http://localhost:${PORT}/settings`),
          },
          {
            label: "Viewer link for othersâ€¦",
            click: () =>
              dialog.showMessageBox(win, {
                type: "info",
                title: "Viewer link",
                message: "People on your network can watch the tracker at:",
                detail: `${lan.map((a) => `http://${a}:${PORT}`).join("\n") || "No network found"}\n\nThey see voltage and coordinates. The Admin button asks for the tracker's admin password.`,
              }),
          },
          { type: "separator" },
          { role: "reload" },
          { role: "toggleDevTools" },
          { type: "separator" },
          { role: "quit" },
        ],
      },
    ]),
  );
}

app.whenReady().then(async () => {
  Object.assign(config, loadConfig());
  const uiDir = new URL("./ui/", here);
  if (!existsSync(new URL("index.html.gz", uiDir))) {
    dialog.showErrorBox("Solvane", "Dashboard files are missing from this build.");
    app.quit();
    return;
  }
  try {
    await startServer({
      uiDir,
      port: PORT,
      getDevice: () => config.device,
      setDevice: (h) => {
        config.device = h;
        saveConfig(config);
      },
      settingsHtml: new URL("./settings.html", here),
    });
  } catch (e) {
    dialog.showErrorBox(
      "Solvane",
      `Could not start the viewer server on port ${PORT}: ${e.message}\nIs Solvane already running?`,
    );
    app.quit();
    return;
  }
  buildMenu();
  createWindow();
});

app.on("second-instance", () => {
  if (win) {
    if (win.isMinimized()) win.restore();
    win.focus();
  }
});
app.on("window-all-closed", () => app.quit());
