// Desktop shell. Serves the built game from disk through a private scheme so saves persist per user.
const { app, BrowserWindow, protocol, net, shell, ipcMain } = require('electron');
const path = require('path'), fs = require('fs'), { pathToFileURL } = require('url');
const dist = path.join(__dirname, '..', 'dist');
protocol.registerSchemesAsPrivileged([{ scheme: 'game', privileges: { standard: true, secure: true, supportFetchAPI: true, stream: true } }]);
app.commandLine.appendSwitch('autoplay-policy', 'no-user-gesture-required');
app.commandLine.appendSwitch('force_high_performance_gpu');
// Plain files in one folder: point Steam Auto-Cloud at userData/saves.
const saves = () => { const d = path.join(app.getPath('userData'), 'saves'); fs.mkdirSync(d, { recursive: true }); return d; };
const safe = k => /^[\w.-]{1,64}$/.test(k) ? path.join(saves(), k + '.txt') : null;
ipcMain.on('save:write', (e, k, v) => { const f = safe(k); if (f) { fs.writeFileSync(f + '.tmp', v); fs.renameSync(f + '.tmp', f); } e.returnValue = !!f; });
ipcMain.on('save:all', e => { const o = {}; for (const f of fs.readdirSync(saves())) if (f.endsWith('.txt')) o[f.slice(0, -4)] = fs.readFileSync(path.join(saves(), f), 'utf8'); e.returnValue = o; });
ipcMain.on('save:remove', (e, k) => { const f = safe(k); if (f && fs.existsSync(f)) fs.unlinkSync(f); e.returnValue = true; });
// Steamworks integration point: replace with steamworks.js once you have an app id.
ipcMain.on('achievement', (_e, id) => console.log('achievement', id));
app.whenReady().then(() => {
  protocol.handle('game', q => { const u = new URL(q.url), f = path.normalize(path.join(dist, decodeURIComponent(u.pathname === '/' ? '/index.html' : u.pathname))); return f.startsWith(dist) ? net.fetch(pathToFileURL(f).toString()) : new Response('', { status: 403 }); });
  const w = new BrowserWindow({ width: 1600, height: 900, fullscreen: !process.argv.includes('--windowed'), backgroundColor: '#0a0818', autoHideMenuBar: true, title: 'Nine Lives', webPreferences: { preload: path.join(__dirname, 'preload.cjs'), contextIsolation: true, sandbox: true } });
  w.loadURL('game://nine-lives/index.html');
  w.webContents.on('before-input-event', (_e, i) => { if (i.type === 'keyDown' && i.key === 'F11') w.setFullScreen(!w.isFullScreen()); });
  w.webContents.setWindowOpenHandler(({ url }) => { if (/^https:/.test(url)) shell.openExternal(url); return { action: 'deny' }; });
});
app.on('window-all-closed', () => app.quit());
