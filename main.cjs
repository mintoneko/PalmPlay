"use strict";
const { app, BrowserWindow, Menu, protocol, session } = require("electron");
const { join } = require("node:path");
const {
  makeLocalResponse,
  allowCameraRequest,
  allowCameraCheck,
} = require("./protocol-utils.cjs");

const root = join(__dirname, "ui");
const scheme = "palmplay";
const home = scheme + "://app/index.html";
let win;
protocol.registerSchemesAsPrivileged([
  {
    scheme,
    privileges: {
      standard: true,
      secure: true,
      supportFetchAPI: true,
      stream: true,
    },
  },
]);
app.setAppUserModelId("PalmPlay.Desktop");

function openWindow() {
  Menu.setApplicationMenu(null);
  win = new BrowserWindow({
    width: 1220,
    height: 790,
    minWidth: 760,
    minHeight: 540,
    show: false,
    backgroundColor: "#101119",
    autoHideMenuBar: true,
    titleBarStyle: "hidden",
    titleBarOverlay: { color: "#151621", symbolColor: "#e7e3f6", height: 39 },
    icon: join(__dirname, "build", "palmplay.png"),
    webPreferences: {
      contextIsolation: true,
      sandbox: true,
      nodeIntegration: false,
      devTools: false,
    },
  });
  win.webContents.setWindowOpenHandler(() => ({ action: "deny" }));
  win.webContents.on("will-navigate", (e) => e.preventDefault());
  win.webContents.on("will-attach-webview", (e) => e.preventDefault());
  win.once("ready-to-show", () => win?.show());
  win.on("closed", () => {
    win = null;
  });
  win.loadURL(home);
}
app.whenReady().then(() => {
  protocol.handle(scheme, makeLocalResponse(root));
  session.defaultSession.webRequest.onBeforeRequest(
    { urls: ["http://*/*", "https://*/*"] },
    (_details, done) => done({ cancel: true }),
  );
  const own = (wc) => !!win && wc === win.webContents;
  session.defaultSession.setPermissionRequestHandler(
    (wc, permission, callback, d) => {
      callback(own(wc) && allowCameraRequest(permission, d));
    },
  );
  session.defaultSession.setPermissionCheckHandler(
    (wc, permission, origin, d) =>
      own(wc) && allowCameraCheck(permission, origin, d),
  );
  openWindow();
});
app.on("window-all-closed", () => app.quit());
