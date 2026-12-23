const { contextBridge, ipcRenderer } = require('electron');

contextBridge.exposeInMainWorld('hub', {
  accion: (nombre, dato) => ipcRenderer.invoke('accion', nombre, dato),
  alCambiar: avisar => ipcRenderer.on('estado', (_, estado) => avisar(estado)),
});
