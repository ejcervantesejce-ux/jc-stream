/* La lista de apps está en catalogo.json. JC Hub trae una copia y busca la más reciente en GitHub, así una app nueva
   aparece sin reinstalar JC Hub. En el README está cómo agregar una.
   fuente.manifiesto: latest.yml que publica electron-builder junto al instalador.
   fuente.publicaciones: versiones de GitHub cuya etiqueta empieza con fuente.etiqueta y que traen fuente.archivo.
   Si ese archivo es un .zip, fuente.dentro es el programa que trae.
   instalador: 'inno' si el de Windows está hecho con Inno Setup; sin esto, es de electron-builder.
   privadaSiTrae: carpeta que solo trae la versión privada. Si está junto al programa, JC Hub no lo actualiza.
   dispositivos: las descargas para lo que no es Windows, cada una con su propio latest.yml. */
const fs = require('fs');
const path = require('path');
const incluido = require('../catalogo.json');

const PUBLICADO = 'https://raw.githubusercontent.com/ejcervantesejce-ux/jc-stream/main/jc-hub/';
const ICONOS = path.join(__dirname, '..', 'ui');
// El catálogo decide qué programas se instalan: solo valen los que se publican en esta cuenta
const ORIGENES = ['https://github.com/ejcervantesejce-ux/', 'https://api.github.com/repos/ejcervantesejce-ux/'];

const deLaCuenta = url => ORIGENES.some(o => new URL(url).href.startsWith(o));

/** 'jc-stream-{version}*.zip' → expresión que reconoce el archivo y saca la versión. */
function patron(archivo) {
  const partes = archivo.split(/(\{version\}|\*)/).map(p => (
    p === '{version}' ? '(\\d+(?:\\.\\d+)+)' : p === '*' ? '.*' : p.replace(/[.+?^${}()|[\]\\]/g, '\\$&')));
  return new RegExp(`^${partes.join('')}$`, 'i');
}

const texto = (v, forma) => typeof v === 'string' && forma.test(v);
const NOMBRE = /^[^\\/:*?"<>|]*[^\\/:*?"<>|. ]$/;   // sirve como nombre de archivo o carpeta en Windows

/** La app lista para usar, o null si le falta algo o no se puede confiar en ella. */
function leerApp(a) {
  try {
    const { manifiesto, publicaciones, etiqueta, archivo, dentro } = a.fuente;
    const bien = texto(a.id, /^[a-z0-9-]+$/) && texto(a.nombre, NOMBRE) && typeof a.descripcion === 'string'
      && texto(a.icono, /^[\w-]+\.png$/) && texto(a.programa, NOMBRE) && deLaCuenta(manifiesto || publicaciones)
      && (manifiesto || (texto(etiqueta, /./) && texto(archivo, /\{version\}/)))
      && (dentro === undefined ? texto(a.nombreWindows, /./) : !manifiesto && dentro.split('/').every(p => NOMBRE.test(p)));
    const instalador = [undefined, 'inno'].includes(a.instalador) && (a.privadaSiTrae === undefined || texto(a.privadaSiTrae, NOMBRE));
    const otros = (a.dispositivos || []).every(d => texto(d.para, /./) && typeof d.pasos === 'string' && deLaCuenta(d.manifiesto));
    return bien && instalador && otros ? { ...a, fuente: { ...a.fuente, archivo: archivo && patron(archivo) } } : null;
  } catch { return null; }
}

function leerCatalogo({ formato, apps }) {
  if (formato !== 1 || !Array.isArray(apps)) throw new Error('No entiendo ese catálogo.');
  const validas = apps.map(leerApp).filter(Boolean);
  if (!validas.length) throw new Error('El catálogo está vacío.');
  return validas;
}

async function bajar(url) {
  const r = await fetch(url, { signal: AbortSignal.timeout(15000), cache: 'no-store' });
  if (!r.ok) throw Object.assign(new Error(`No se pudo leer ${url} (${r.status}).`), { estado: r.status });
  return Buffer.from(await r.arrayBuffer());
}

/** Lee el catálogo publicado y guarda en la carpeta la copia y los íconos que JC Hub no trae. */
class Catalogo {
  constructor({ carpeta, origen = PUBLICADO }) {
    Object.assign(this, { carpeta, origen });
    this.apps = leerCatalogo(incluido);
    try { this.apps = leerCatalogo(JSON.parse(fs.readFileSync(path.join(carpeta, 'catalogo.json'), 'utf8'))); } catch { /* aún no hay copia */ }
    this.ponerIconos();
  }

  ponerIconos() {
    for (const app of this.apps) {
      const guardado = path.join(this.carpeta, app.icono);
      app.imagen = fs.existsSync(path.join(ICONOS, app.icono)) ? app.icono
        : fs.existsSync(guardado) ? `data:image/png;base64,${fs.readFileSync(guardado, 'base64')}` : '';
    }
  }

  async actualizar() {
    let datos;
    try { datos = await bajar(`${this.origen}catalogo.json`); } catch (e) {
      if (e.estado === 404) return;   // todavía no está publicado: sirve la copia que trae JC Hub
      throw e;
    }
    const apps = leerCatalogo(JSON.parse(datos));
    fs.mkdirSync(this.carpeta, { recursive: true });
    for (const { icono } of apps) {
      const guardado = path.join(this.carpeta, icono);
      if (fs.existsSync(path.join(ICONOS, icono)) || fs.existsSync(guardado)) continue;
      try { fs.writeFileSync(guardado, await bajar(`${this.origen}ui/${icono}`)); } catch { /* sale sin ícono; se intenta la próxima vez */ }
    }
    fs.writeFileSync(path.join(this.carpeta, 'catalogo.json'), datos);
    this.apps = apps;
    this.ponerIconos();
  }
}

/* JC Hub mismo, para actualizarse. */
const hub = {
  id: 'hub',
  nombre: 'JC Hub',
  fuente: {
    publicaciones: 'https://api.github.com/repos/ejcervantesejce-ux/jc-stream/releases?per_page=30',
    etiqueta: 'jc-hub-v',
    archivo: patron('JC-Hub-{version}-Windows.exe'),
  },
};

module.exports = { Catalogo, catalogo: leerCatalogo(incluido), leerCatalogo, hub };
