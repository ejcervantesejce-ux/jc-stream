/* Instalar, actualizar, abrir y detectar las apps en Windows. */
const fs = require('fs');
const path = require('path');
const crypto = require('crypto');
const { Transform } = require('stream');
const { pipeline } = require('stream/promises');
const { execFile, spawn } = require('child_process');

const WINDOWS = process.platform === 'win32';

function ejecutar(programa, argumentos, opciones = {}) {
  return new Promise((resolver, rechazar) => {
    execFile(programa, argumentos, { windowsHide: true, maxBuffer: 8 * 1024 * 1024, ...opciones },
      (error, salida) => (error ? rechazar(error) : resolver(salida)));
  });
}

function compararVersiones(a, b) {
  const [x, y] = [a, b].map(v => v.split('.').map(n => parseInt(n, 10) || 0));
  for (let i = 0; i < Math.max(x.length, y.length); i++) if ((x[i] || 0) !== (y[i] || 0)) return (x[i] || 0) - (y[i] || 0);
  return 0;
}

/** Lo necesario de un latest.yml: versión, archivo y su huella. */
function leerManifiesto(yml, url) {
  const campo = nombre => (yml.match(new RegExp(`^${nombre}:\\s*['"]?(.+?)['"]?\\s*$`, 'm')) || [])[1];
  const [version, archivo, sha512] = ['version', 'path', 'sha512'].map(campo);
  if (!version || !archivo || !sha512 || /[\\/]/.test(archivo)) throw new Error('La información de descarga no es válida.');
  return { version, archivo, huella: { tipo: 'sha512', forma: 'base64', valor: sha512 }, url: new URL(encodeURIComponent(archivo), url).href };
}

/** La versión más nueva de una app en la lista de versiones de GitHub, o null si no hay ninguna. */
function leerPublicaciones(lista, { etiqueta, archivo }) {
  const versiones = [];
  for (const p of lista) {
    if (p.draft || p.prerelease || !p.tag_name.startsWith(etiqueta)) continue;
    for (const a of p.assets) {
      const [, version] = a.name.match(archivo) || [];
      const [, valor] = (a.digest || '').match(/^sha256:([0-9a-f]{64})$/) || [];
      if (version && valor) versiones.push({ version, archivo: a.name, huella: { tipo: 'sha256', forma: 'hex', valor }, url: a.browser_download_url });
    }
  }
  return versiones.sort((a, b) => compararVersiones(b.version, a.version))[0] || null;
}

class Apps {
  /** carpeta: dónde se instalan las apps que vienen en .zip. */
  constructor({ catalogo, carpeta, temporal }) {
    Object.assign(this, { catalogo, carpeta, temporal });
    this.instaladas = new Map();   // id → { version, programa }
    this.disponibles = new Map();  // id → versión publicada
    this.sinPublicar = new Set();  // ids de las que todavía no tienen ninguna versión para descargar
    this.otras = new Map();        // id → [{ para, pasos, version, url }], las descargas para otros dispositivos
  }

  app(id) {
    const app = this.catalogo.find(a => a.id === id);
    if (!app) throw new Error('No conozco esa app.');
    return app;
  }

  // ------------------------------------------------ detectar
  async detectar() {
    const instaladas = new Map();
    const registradas = this.catalogo.some(a => a.nombreWindows) ? await this.leerRegistro() : [];
    for (const app of this.catalogo) {
      if (app.nombreWindows) {
        const entrada = registradas.find(r => (r.DisplayName || '').startsWith(app.nombreWindows));
        const icono = entrada && (entrada.DisplayIcon || '').replace(/,-?\d+$/, '').replace(/"/g, '');
        const programa = icono && path.join(path.dirname(icono), app.programa);
        if (programa && fs.existsSync(programa)) {
          const privada = !!app.privadaSiTrae && fs.existsSync(path.join(path.dirname(programa), app.privadaSiTrae));
          instaladas.set(app.id, { version: entrada.DisplayVersion || '', programa, privada });
        }
      } else {
        const programa = path.join(this.carpeta, app.nombre, app.fuente.dentro);
        if (!fs.existsSync(programa)) continue;
        let version = '';
        try { version = fs.readFileSync(path.join(this.carpeta, app.nombre, 'jc-hub-version.txt'), 'utf8').trim(); } catch { /* sin versión conocida */ }
        instaladas.set(app.id, { version, programa });
      }
    }
    this.instaladas = instaladas;
  }

  async leerRegistro() {
    if (!WINDOWS) return [];
    const clave = 'Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\*';
    const orden = `[Console]::OutputEncoding = [Text.Encoding]::UTF8;
      ConvertTo-Json @(Get-ItemProperty 'HKCU:\\${clave}', 'HKLM:\\${clave}' -ErrorAction SilentlyContinue |
        Where-Object DisplayName | Select-Object DisplayName, DisplayVersion, DisplayIcon)`;
    return JSON.parse(await ejecutar('powershell.exe', ['-NoProfile', '-NonInteractive', '-Command', orden])) || [];
  }

  /** ids de las apps que están abiertas en esta computadora. */
  async abiertas() {
    if (!WINDOWS) return new Set();
    const lista = (await ejecutar('tasklist.exe', ['/FO', 'CSV', '/NH'])).toLowerCase();
    return new Set(this.catalogo.filter(a => lista.includes(`"${a.programa.toLowerCase()}"`)).map(a => a.id));
  }

  // ------------------------------------------------ versiones
  /** Lo publicado de una app: versión, archivo, huella y dirección. Null si todavía no se ha publicado. */
  async publicada(app) {
    const { manifiesto, publicaciones } = app.fuente;
    const r = await fetch(manifiesto || publicaciones, { signal: AbortSignal.timeout(15000) });
    if (publicaciones && r.status === 404) return null;
    if (!r.ok) throw new Error(`La descarga de ${app.nombre} no está disponible (${r.status}).`);
    return manifiesto ? leerManifiesto(await r.text(), manifiesto) : leerPublicaciones(await r.json(), app.fuente);
  }

  /** Busca la última versión de cada app. Devuelve los nombres de las que no se pudieron revisar; esas conservan lo que había. */
  async revisarVersiones() {
    const fallaron = [];
    await Promise.all(this.catalogo.map(async app => {
      try {
        const publicada = await this.publicada(app);
        if (publicada) { this.disponibles.set(app.id, publicada.version); this.sinPublicar.delete(app.id); }
        else { this.disponibles.delete(app.id); this.sinPublicar.add(app.id); }
      } catch { fallaron.push(app.nombre); }
      if (app.dispositivos) await this.revisarOtras(app, fallaron);
    }));
    return fallaron;
  }

  async revisarOtras(app, fallaron) {
    const antes = this.otras.get(app.id) || [];
    const ahora = await Promise.all(app.dispositivos.map(async ({ para, pasos, manifiesto }) => {
      try {
        const { version, url } = await this.publicada({ nombre: app.nombre, fuente: { manifiesto } });
        return { para, pasos, version, url };
      } catch {
        fallaron.push(`${app.nombre} para ${para}`);
        return antes.find(d => d.para === para);
      }
    }));
    this.otras.set(app.id, ahora.filter(Boolean));
  }

  hayNueva(id) {
    const instalada = this.instaladas.get(id);
    const publicada = this.disponibles.get(id);
    return !!(instalada && !instalada.privada && instalada.version && publicada && compararVersiones(publicada, instalada.version) > 0);
  }

  // ------------------------------------------------ instalar
  /** Descarga la app, comprueba su huella y la instala. progreso(0..1, o null al instalar). */
  async instalar(id, progreso) {
    const app = this.app(id);
    if (!WINDOWS) throw new Error('Por ahora JC Hub instala apps solo en Windows.');
    await this.exigirCerrada(app);
    if (this.instaladas.get(id)?.privada) throw new Error(`Esta computadora tiene tu versión privada de ${app.nombre}. La de JC Hub le quitaría lo que trae de más.`);

    const publicada = await this.publicada(app);
    if (!publicada) throw new Error(`${app.nombre} todavía no tiene descarga. Instálalo desde su archivo.`);
    const carpeta = fs.mkdtempSync(path.join(this.temporal, 'jc-hub-'));
    const archivo = path.join(carpeta, path.basename(publicada.archivo));
    try {
      await this.descargar(publicada.url, archivo, publicada.huella, progreso);
      progreso(null);
      if (app.fuente.dentro) await this.instalarZip(id, archivo);
      else await ejecutar(archivo, app.instalador === 'inno' ? ['/VERYSILENT', '/SUPPRESSMSGBOXES', '/NORESTART'] : ['/S']);
    } finally {
      fs.rmSync(carpeta, { recursive: true, force: true, maxRetries: 5 });
    }
    this.disponibles.set(id, publicada.version);
    await this.detectar();
    if (!this.instaladas.has(id)) throw new Error(`El instalador de ${app.nombre} terminó, pero no encuentro el programa.`);
  }

  async descargar(url, archivo, huella, progreso) {
    const r = await fetch(url);
    if (!r.ok) throw new Error(`No se pudo descargar (${r.status}).`);
    const total = Number(r.headers.get('content-length')) || 0;
    const calculada = crypto.createHash(huella.tipo);
    let recibido = 0;
    await pipeline(r.body, new Transform({
      transform(trozo, _, listo) {
        calculada.update(trozo);
        recibido += trozo.length;
        if (total) progreso(recibido / total);
        listo(null, trozo);
      },
    }), fs.createWriteStream(archivo));
    if (calculada.digest(huella.forma) !== huella.valor) throw new Error('La descarga llegó dañada. Inténtalo otra vez.');
  }

  /** Instala una app a partir de su .zip. Si es el .zip de GitHub, que trae el de la app adentro, también sirve. */
  async instalarZip(id, zip) {
    const app = this.app(id);
    await this.exigirCerrada(app);
    fs.mkdirSync(this.carpeta, { recursive: true });
    // Se prepara al lado del destino, para que el cambio final sea solo renombrar
    const obra = fs.mkdtempSync(path.join(this.carpeta, '.instalando-'));
    try {
      let nueva = path.join(obra, 'a');
      await this.extraer(zip, nueva);
      let nombreZip = path.basename(zip);
      const interior = fs.readdirSync(nueva).find(n => app.fuente.archivo.test(n));
      if (interior) {
        await this.extraer(path.join(nueva, interior), path.join(obra, 'b'));
        nueva = path.join(obra, 'b');
        nombreZip = interior;
      }
      if (!fs.existsSync(path.join(nueva, app.fuente.dentro))) throw new Error(`Ese archivo no es ${app.nombre} para Windows.`);
      const version = (nombreZip.match(app.fuente.archivo) || [])[1] || '';
      fs.writeFileSync(path.join(nueva, 'jc-hub-version.txt'), version);

      const destino = path.join(this.carpeta, app.nombre);
      const anterior = path.join(obra, 'anterior');
      if (fs.existsSync(destino)) fs.renameSync(destino, anterior);
      try { fs.renameSync(nueva, destino); } catch (e) {
        if (fs.existsSync(anterior)) fs.renameSync(anterior, destino);
        throw e;
      }
    } finally {
      fs.rmSync(obra, { recursive: true, force: true, maxRetries: 5 });
    }
    await this.detectar();
  }

  async extraer(zip, carpeta) {
    fs.mkdirSync(carpeta);
    const [programa, argumentos] = WINDOWS
      ? [path.join(process.env.SystemRoot || 'C:\\Windows', 'System32', 'tar.exe'), ['-xf', zip, '-C', carpeta]]
      : ['unzip', ['-q', zip, '-d', carpeta]];
    try { await ejecutar(programa, argumentos); } catch { throw new Error('No se pudo abrir ese archivo. ¿Se descargó completo?'); }
  }

  // ------------------------------------------------ actualizar JC Hub
  /** Descarga el instalador nuevo de JC Hub y lo lanza. Al volver, hay que cerrar JC Hub: el instalador lo abre otra vez. */
  async actualizarHub(hub, progreso) {
    if (!WINDOWS) throw new Error('Por ahora JC Hub se actualiza solo en Windows.');
    // Actualizar corta la letra unos segundos: nunca a mitad de una transmisión
    if ((await this.abiertas()).has('stream')) throw new Error('Cierra JC Stream antes de actualizar JC Hub.');
    const publicada = await this.publicada(hub);
    if (!publicada) throw new Error('No hay una versión nueva de JC Hub.');
    const carpeta = path.join(this.temporal, 'jc-hub-actualizacion');
    fs.rmSync(carpeta, { recursive: true, force: true });
    fs.mkdirSync(carpeta, { recursive: true });
    const archivo = path.join(carpeta, publicada.archivo);
    await this.descargar(publicada.url, archivo, publicada.huella, progreso);
    await this.lanzar(archivo, ['/S', '--updated', '--force-run']);
  }

  async exigirCerrada(app) {
    if ((await this.abiertas()).has(app.id)) throw new Error(`Cierra ${app.nombre} antes de instalarlo.`);
  }

  // ------------------------------------------------ abrir
  abrir(id) {
    const instalada = this.instaladas.get(id);
    if (!instalada) throw new Error(`${this.app(id).nombre} no está instalado.`);
    return this.lanzar(instalada.programa, []);
  }

  lanzar(programa, argumentos) {
    return new Promise((resolver, rechazar) => {
      // JC Stream busca sus archivos a partir de la carpeta del programa
      const proceso = spawn(programa, argumentos, { cwd: path.dirname(programa), detached: true, stdio: 'ignore' });
      proceso.once('error', rechazar);
      proceso.once('spawn', () => { proceso.unref(); resolver(); });
    });
  }
}

module.exports = { Apps, compararVersiones, leerManifiesto, leerPublicaciones };
