/* JC Hub: instala y abre las apps JC, y conecta JC Stream con el JC Lyrics de otra computadora. */
const { app, BrowserWindow, Tray, Menu, ipcMain, dialog, nativeImage, shell } = require('electron');
const fs = require('fs');
const os = require('os');
const path = require('path');
const crypto = require('crypto');
const { Catalogo, hub } = require('./catalogo');
const { Apps, compararVersiones } = require('./apps');
const { Red } = require('./red');
const { Puente } = require('./puente');
const { codigoQr } = require('./qr');
const { AQUI, PUERTO_LYRICS, versionLyrics } = require('./protocolo');

const REVISAR_APPS_CADA = 4000;
const REVISAR_VERSIONES_CADA = 3600 * 1000;
const ENLACES = ['https://github.com/ejcervantesejce-ux/', 'https://obsproject.com/'];
const ICONO = path.join(__dirname, '..', 'recursos', 'icono.png');

if (!app.requestSingleInstanceLock()) { app.quit(); return; }

let ventana = null, bandeja = null, saliendo = false;
let apps, catalogo, red, puente, ajustes;
let abiertas = new Set();
let lyricsAqui = null;          // versión de JC Lyrics abierta en esta computadora
let preparando = true;
let hubNuevo = null;            // versión publicada de JC Hub, si es más nueva que esta
let revision = null;            // la búsqueda de versiones en marcha
let revisado = null;            // { hora, fallaron } de la última búsqueda
const tareas = new Map();       // id de app → { progreso } mientras se instala

// ------------------------------------------------ ajustes
const archivoAjustes = () => path.join(app.getPath('userData'), 'jc-hub.json');
function leerAjustes() {
  let guardados = {};
  try { guardados = JSON.parse(fs.readFileSync(archivoAjustes(), 'utf8')); } catch { /* primera vez */ }
  ajustes = { id: crypto.randomUUID(), nombre: os.hostname(), lyricsDe: null, avisoBandeja: false, ...guardados };
  guardarAjustes();
}
function guardarAjustes() {
  const temporal = `${archivoAjustes()}.nuevo`;
  fs.writeFileSync(temporal, JSON.stringify(ajustes, null, 2));
  fs.renameSync(temporal, archivoAjustes());
}

// ------------------------------------------------ estado para la ventana
function estado() {
  return {
    preparando,
    nombre: ajustes.nombre,
    windows: process.platform === 'win32',
    apps: apps.catalogo.map(a => ({
      id: a.id, nombre: a.nombre, descripcion: a.descripcion, icono: a.imagen,
      desdeArchivo: !!a.fuente.dentro && !apps.disponibles.has(a.id),
      instalada: apps.instaladas.has(a.id),
      version: (apps.instaladas.get(a.id) || {}).version || '',
      nueva: apps.hayNueva(a.id) ? apps.disponibles.get(a.id) : null,
      disponible: apps.disponibles.get(a.id) || null,
      sinPublicar: apps.sinPublicar.has(a.id),
      abierta: abiertas.has(a.id) || (a.id === 'lyrics' && !!lyricsAqui),
      tarea: tareas.get(a.id) || null,
      privada: !!(apps.instaladas.get(a.id) || {}).privada,
      dispositivos: ['Windows', ...(a.dispositivos || []).map(d => d.para)],
      otras: (apps.otras.get(a.id) || []).map(d => ({ ...d, qr: d.para === 'Android' ? codigoQr(d.url) : null })),
    })),
    revisando: !!revision,
    revisado,
    lyricsAqui,
    puente: { estado: puente.estado, destino: puente.destino },
    computadoras: red.computadoras(),
    buscando: !!red.buscando,
    visible: red.visible,
    miId: ajustes.id,
    hub: { version: app.getVersion(), nueva: hubNuevo, tarea: tareas.get(hub.id) || null },
  };
}

let avisoPendiente = null;
function avisar() {
  avisoPendiente ??= setTimeout(() => {
    avisoPendiente = null;
    if (ventana && !ventana.isDestroyed()) ventana.webContents.send('estado', estado());
  }, 60);
}

async function revisarApps() {
  try { abiertas = await apps.abiertas(); } catch { /* se intenta en la próxima vuelta */ }
  lyricsAqui = await versionLyrics(AQUI, PUERTO_LYRICS);
  avisar();
}

// ------------------------------------------------ versiones nuevas
/** Busca apps nuevas en el catálogo y la última versión de cada una y de JC Hub. Solo avisa: instalar lo decide la persona. */
function revisarVersiones() {
  revision ??= (async () => {
    const fallaron = [];
    // Con una instalación en marcha no se cambia la lista de apps
    if (!tareas.size) {
      try {
        await catalogo.actualizar();
        apps.catalogo = catalogo.apps;
      } catch { fallaron.push('la lista de apps'); }
      // JC Lyrics también se actualiza por su cuenta: la versión instalada pudo cambiar
      try { await apps.detectar(); } catch (e) { console.error('No se pudo revisar qué apps están instaladas:', e); }
      preparando = false;
      avisar();
    }
    fallaron.push(...await apps.revisarVersiones());
    try {
      const publicada = await apps.publicada(hub);
      hubNuevo = publicada && compararVersiones(publicada.version, app.getVersion()) > 0 ? publicada.version : null;
    } catch { fallaron.push(hub.nombre); }
    revisado = { hora: Date.now(), fallaron };
  })().finally(() => { revision = null; avisar(); });
  avisar();
  return revision;
}

// ------------------------------------------------ conexión con JC Lyrics
async function conectar(clave) {
  const pc = red.computadoras().find(c => c.clave === clave && c.lyrics);
  if (!pc) throw new Error('Esa computadora ya no contesta. Presiona Buscar.');
  await puente.conectar({ clave: pc.clave, nombre: pc.nombre, ip: pc.ips[0] });
}

async function desconectar() {
  await puente.desconectar();
  ajustes.lyricsDe = null;
  guardarAjustes();
}

/** La computadora elegida se recuerda para la próxima vez, con su dirección más reciente. */
function recordarDestino() {
  if (puente.destino && JSON.stringify(puente.destino) !== JSON.stringify(ajustes.lyricsDe)) {
    ajustes.lyricsDe = { ...puente.destino };
    guardarAjustes();
  }
}

// ------------------------------------------------ acciones de la ventana
const acciones = {
  async actualizarHub() {
    await conTarea(hub.id, progreso => apps.actualizarHub(hub, progreso));
    app.quit();
  },
  estado: () => estado(),
  buscar: () => { red.buscar(); },
  buscarVersiones: () => revisarVersiones(),
  conectar,
  desconectar,
  nombre(nombre) {
    ajustes.nombre = String(nombre).trim().slice(0, 60) || os.hostname();
    guardarAjustes();
  },
  async abrir(id) {
    // JC Lyrics necesita el puerto que usa el puente
    if (id === 'lyrics' && puente.destino) await desconectar();
    await apps.abrir(id);
    setTimeout(revisarApps, 1500);
  },
  instalar: id => conTarea(id, progreso => apps.instalar(id, progreso)),
  async instalarArchivo(id) {
    const { nombre } = apps.app(id);
    const elegido = await dialog.showOpenDialog(ventana, {
      title: `Elige el archivo de ${nombre}`, buttonLabel: 'Instalar', filters: [{ name: nombre, extensions: ['zip'] }], properties: ['openFile'],
    });
    if (!elegido.canceled) await conTarea(id, () => apps.instalarZip(id, elegido.filePaths[0]));
  },
};

async function conTarea(id, trabajo) {
  if (tareas.has(id)) return;
  tareas.set(id, { progreso: null });
  avisar();
  try {
    await trabajo(progreso => { tareas.set(id, { progreso }); avisar(); });
  } finally {
    tareas.delete(id);
  }
}

ipcMain.handle('accion', async (_, nombre, dato) => {
  if (!Object.hasOwn(acciones, nombre)) return { error: 'Acción desconocida.' };
  try { return { ok: await acciones[nombre](dato) }; } catch (e) { return { error: e.message }; } finally { avisar(); }
});

// ------------------------------------------------ ventana y bandeja
function mostrar() {
  if (ventana) { if (ventana.isMinimized()) ventana.restore(); ventana.show(); ventana.focus(); return; }
  ventana = new BrowserWindow({
    width: 1000, height: 760, minWidth: 640, minHeight: 520, backgroundColor: '#0e1114', title: 'JC Hub', icon: ICONO, autoHideMenuBar: true,
    webPreferences: { preload: path.join(__dirname, 'preload.js'), contextIsolation: true, sandbox: true },
  });
  ventana.webContents.setWindowOpenHandler(({ url }) => {
    if (ENLACES.some(e => url.startsWith(e))) shell.openExternal(url);
    return { action: 'deny' };
  });
  ventana.webContents.on('will-navigate', e => e.preventDefault());
  ventana.loadFile(path.join(__dirname, '..', 'ui', 'index.html'));
  // Al cerrar la ventana sigue en la bandeja, para no cortar la letra a mitad del culto
  ventana.on('close', e => {
    if (saliendo) return;
    e.preventDefault();
    ventana.hide();
    if (!ajustes.avisoBandeja && process.platform === 'win32') {
      bandeja.displayBalloon({ title: 'JC Hub sigue abierto', content: 'Mantiene la conexión entre las computadoras. Para cerrarlo, haz clic derecho en este ícono y elige Salir.', icon: nativeImage.createFromPath(ICONO) });
      ajustes.avisoBandeja = true;
      guardarAjustes();
    }
  });
  ventana.on('closed', () => { ventana = null; });
}

function ponerBandeja() {
  bandeja = new Tray(nativeImage.createFromPath(ICONO).resize({ width: 32, height: 32 }));
  bandeja.setToolTip('JC Hub');
  bandeja.setContextMenu(Menu.buildFromTemplate([{ label: 'Abrir JC Hub', click: mostrar }, { type: 'separator' }, { label: 'Salir', click: () => app.quit() }]));
  bandeja.on('click', mostrar);
}

app.on('second-instance', mostrar);
app.on('before-quit', () => { saliendo = true; });
app.on('window-all-closed', () => {});

app.whenReady().then(async () => {
  Menu.setApplicationMenu(null);
  leerAjustes();
  catalogo = new Catalogo({ carpeta: path.join(app.getPath('userData'), 'catalogo'), origen: process.env.JC_HUB_CATALOGO });
  apps = new Apps({ catalogo: catalogo.apps, carpeta: path.join(process.env.LOCALAPPDATA || app.getPath('userData'), 'Programs'), temporal: app.getPath('temp') });
  red = new Red({
    id: ajustes.id,
    ficha: () => ({ nombre: ajustes.nombre, lyrics: lyricsAqui, stream: abiertas.has('stream'), usaLyricsDe: puente.destino ? puente.destino.clave : null }),
  });
  puente = new Puente({ red });
  red.on('cambio', avisar);
  puente.on('cambio', () => { recordarDestino(); avisar(); });
  ponerBandeja();
  mostrar();

  await red.iniciar();
  await revisarApps();
  setInterval(revisarApps, REVISAR_APPS_CADA);
  // Si JC Lyrics está abierto aquí, se usa ese
  if (ajustes.lyricsDe && !lyricsAqui) puente.conectar(ajustes.lyricsDe);
  red.buscar();
  try { await apps.detectar(); } catch (e) { console.error('No se pudo revisar qué apps están instaladas:', e); }
  preparando = false;
  avisar();
  revisarVersiones();
  setInterval(revisarVersiones, REVISAR_VERSIONES_CADA);
});
