const { contextBridge, ipcRenderer } = require('electron');
contextBridge.exposeInMainWorld('desktop', { all: () => ipcRenderer.sendSync('save:all'), write: (k, v) => ipcRenderer.sendSync('save:write', k, v), remove: k => ipcRenderer.sendSync('save:remove', k), achievement: id => ipcRenderer.send('achievement', id), quit: () => window.close() });
