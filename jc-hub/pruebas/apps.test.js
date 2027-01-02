const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('fs');
const os = require('os');
const path = require('path');
const http = require('http');
const crypto = require('crypto');
const { once } = require('events');
const { execFileSync } = require('child_process');
const { Catalogo, catalogo, leerCatalogo, hub } = require('../src/catalogo');
const { Apps, compararVersiones, leerManifiesto, leerPublicaciones } = require('../src/apps');

function carpetaTemporal(t) {
  const carpeta = fs.mkdtempSync(path.join(os.tmpdir(), 'jc-hub-prueba-'));
  t.after(() => fs.rmSync(carpeta, { recursive: true, force: true }));
  return carpeta;
}

/** Comprime el contenido de una carpeta con lo que haya en cada sistema. */
function comprimir(carpeta, zip) {
  if (process.platform === 'win32') execFileSync(path.join(process.env.SystemRoot, 'System32', 'tar.exe'), ['-a', '-cf', zip, '-C', carpeta, '.']);
  else execFileSync('zip', ['-qr', zip, '.'], { cwd: carpeta });
}

test('compara versiones por número', () => {
  assert.ok(compararVersiones('0.14.1', '0.9.0') > 0);
  assert.equal(compararVersiones('1.0', '1.0.0'), 0);
});

test('lee el latest.yml de JC Lyrics', () => {
  const m = leerManifiesto("version: 0.14.1\nfiles:\n  - url: JC.exe\n    sha512: otra\npath: JC-Lyrics-0.14.1-Windows.exe\nsha512: abc==\nreleaseDate: 'x'\n", 'https://ejemplo.com/a/latest.yml');
  assert.deepEqual(m, { version: '0.14.1', archivo: 'JC-Lyrics-0.14.1-Windows.exe', huella: { tipo: 'sha512', forma: 'base64', valor: 'abc==' }, url: 'https://ejemplo.com/a/JC-Lyrics-0.14.1-Windows.exe' });
  assert.throws(() => leerManifiesto('version: 1\npath: ../x.exe\nsha512: a', 'https://ejemplo.com/'));
});

test('elige la versión publicada más nueva de JC Stream', () => {
  const { fuente } = catalogo.find(a => a.id === 'stream');
  const publicacion = (tag_name, name, extra) => ({ tag_name, draft: false, prerelease: false, assets: [{ name, digest: `sha256:${'a'.repeat(64)}`, browser_download_url: `https://ejemplo.com/${name}` }], ...extra });
  const lista = [
    publicacion('jc-hub-v0.9.0', 'JC-Hub-0.9.0-Windows.exe'),
    publicacion('jc-stream-v0.2.0', 'jc-stream-0.2.0-windows-x64.zip'),
    publicacion('jc-stream-v0.10.0', 'jc-stream-0.10.0-windows-x64.zip'),
    publicacion('jc-stream-v0.11.0', 'jc-stream-0.11.0-windows-x64.zip', { prerelease: true }),
    publicacion('v0.1.0-prueba', 'jc-stream-33.0.3-windows-x64.zip'),
  ];
  assert.equal(leerPublicaciones(lista, fuente).version, '0.10.0');
  assert.equal(leerPublicaciones(lista.slice(3), fuente), null);
  assert.equal(leerPublicaciones(lista, hub.fuente).archivo, 'JC-Hub-0.9.0-Windows.exe');
});

const NUEVA = {
  id: 'anuncios', nombre: 'JC Anuncios', descripcion: 'Prueba', icono: 'jc-anuncios.png', programa: 'JCAnuncios.exe', nombreWindows: 'JC Anuncios',
  fuente: { manifiesto: 'https://github.com/ejcervantesejce-ux/jc-anuncios/releases/latest/download/latest.yml' },
};

test('no acepta apps de otra cuenta ni rutas fuera de su carpeta', () => {
  const con = cambio => ({ formato: 1, apps: [NUEVA, { ...NUEVA, ...cambio }] });
  const zip = { publicaciones: 'https://api.github.com/repos/ejcervantesejce-ux/x/releases', etiqueta: 'x-v', archivo: 'x-{version}.zip' };
  assert.equal(leerCatalogo(con({ fuente: { ...zip, dentro: 'bin/x.exe' } })).length, 2);
  for (const malo of [
    { fuente: { manifiesto: 'https://github.com/otra/x/latest.yml' } },
    { fuente: { manifiesto: 'https://github.com/ejcervantesejce-ux/../otra/latest.yml' } },
    { fuente: { ...zip, dentro: '../../x.exe' } }, { nombre: '..' }, { programa: 'a/b.exe' }, { icono: '../x.png' }, { fuente: undefined },
  ]) assert.equal(leerCatalogo(con(malo)).length, 1, JSON.stringify(malo));
  assert.throws(() => leerCatalogo({ formato: 2, apps: [NUEVA] }));
});

test('una app nueva del catálogo publicado aparece sola y se recuerda sin internet', async t => {
  let codigo = 404;
  const servidor = http.createServer((p, r) => {
    r.statusCode = codigo;
    r.end(p.url === '/catalogo.json' ? JSON.stringify({ formato: 1, apps: [NUEVA] }) : p.url === '/ui/jc-anuncios.png' ? 'png' : '');
  });
  await once(servidor.listen(0, '127.0.0.1'), 'listening');
  t.after(() => { servidor.closeAllConnections(); servidor.close(); });
  const opciones = { carpeta: path.join(carpetaTemporal(t), 'catalogo'), origen: `http://127.0.0.1:${servidor.address().port}/` };
  const c = new Catalogo(opciones);
  await c.actualizar();
  assert.deepEqual(c.apps.map(a => a.id), ['lyrics', 'stream', 'backstage']);
  codigo = 200;
  await c.actualizar();
  assert.equal(c.apps[0].imagen, `data:image/png;base64,${Buffer.from('png').toString('base64')}`);
  codigo = 500;
  await assert.rejects(c.actualizar());
  assert.deepEqual(new Catalogo(opciones).apps.map(a => a.id), ['anuncios']);
});

test('dice qué apps no pudo revisar y cuáles no tienen descarga', async t => {
  const servidor = http.createServer((p, r) => { r.statusCode = p.url === '/falla' ? 500 : 200; r.end('[]'); });
  await once(servidor.listen(0, '127.0.0.1'), 'listening');
  t.after(() => { servidor.closeAllConnections(); servidor.close(); });
  const de = (id, ruta) => ({ id, nombre: id, fuente: { publicaciones: `http://127.0.0.1:${servidor.address().port}/${ruta}`, etiqueta: 'v', archivo: /x/ } });
  const apps = new Apps({ catalogo: [de('a', 'falla'), de('b', 'vacia')], carpeta: '', temporal: '' });
  assert.deepEqual(await apps.revisarVersiones(), ['a']);
  assert.deepEqual([...apps.sinPublicar], ['b']);
});

test('rechaza una descarga dañada', async t => {
  const servidor = http.createServer((_, r) => r.end('hola'));
  await once(servidor.listen(0, '127.0.0.1'), 'listening');
  t.after(() => { servidor.closeAllConnections(); servidor.close(); });
  const apps = new Apps({ catalogo, carpeta: '', temporal: '' });
  const url = `http://127.0.0.1:${servidor.address().port}/`;
  const archivo = path.join(carpetaTemporal(t), 'x');
  await apps.descargar(url, archivo, { tipo: 'sha512', forma: 'base64', valor: crypto.createHash('sha512').update('hola').digest('base64') }, () => {});
  assert.equal(fs.readFileSync(archivo, 'utf8'), 'hola');
  await assert.rejects(apps.descargar(url, archivo, { tipo: 'sha256', forma: 'hex', valor: 'otra' }, () => {}), /dañada/);
});

test('instala JC Stream desde su zip, desde el de GitHub, y conserva el anterior si el archivo no sirve', async t => {
  const base = carpetaTemporal(t);
  const carpeta = path.join(base, 'Programas con ñ');
  const apps = new Apps({ catalogo, carpeta, temporal: base });
  const instalado = path.join(carpeta, 'JC Stream', 'bin', '64bit', 'JCStream.exe');

  const hacer = (nombre, contenido) => {
    const origen = fs.mkdtempSync(path.join(base, 'origen-'));
    for (const [archivo, texto] of Object.entries(contenido)) {
      fs.mkdirSync(path.dirname(path.join(origen, archivo)), { recursive: true });
      fs.writeFileSync(path.join(origen, archivo), texto);
    }
    const zip = path.join(base, nombre);
    comprimir(origen, zip);
    return zip;
  };

  const directo = hacer('jc-stream-0.1.0-windows-x64.zip', { 'bin/64bit/JCStream.exe': 'uno' });
  await apps.instalarZip('stream', directo);
  assert.equal(apps.instaladas.get('stream').version, '0.1.0');

  const app2 = hacer('jc-stream-0.2.0-windows-x64.zip', { 'bin/64bit/JCStream.exe': 'dos' });
  const github = hacer('jc-stream-windows-x64.zip', { 'jc-stream-0.2.0-windows-x64.zip': fs.readFileSync(app2), 'captura.png': '' });
  await apps.instalarZip('stream', github);
  assert.equal(fs.readFileSync(instalado, 'utf8'), 'dos');
  assert.equal(apps.instaladas.get('stream').version, '0.2.0');

  await assert.rejects(apps.instalarZip('stream', hacer('fotos.zip', { 'foto.png': '' })), /no es JC Stream/);
  assert.equal(fs.readFileSync(instalado, 'utf8'), 'dos');
  assert.deepEqual(fs.readdirSync(carpeta), ['JC Stream']);
});

test('Backstage Tracks: dice sus dispositivos, trae cada descarga y no reemplaza la versión privada', async t => {
  const backstage = catalogo.find(a => a.id === 'backstage');
  assert.deepEqual(backstage.dispositivos.map(d => d.para), ['Mac', 'Android']);
  for (const malo of [{ instalador: 'otro' }, { privadaSiTrae: '../x' }, { dispositivos: [{ para: 'Mac', pasos: '', manifiesto: 'https://github.com/otra/x.yml' }] }]) {
    assert.equal(leerCatalogo({ formato: 1, apps: [NUEVA, { ...NUEVA, ...malo }] }).length, 1, JSON.stringify(malo));
  }

  const servidor = http.createServer((p, r) => {
    r.statusCode = p.url === '/falla.yml' ? 500 : 200;
    r.end('version: 9.0.0\npath: App-9.0.0.bin\nsha512: abc==\n');
  });
  await once(servidor.listen(0, '127.0.0.1'), 'listening');
  t.after(() => { servidor.closeAllConnections(); servidor.close(); });
  const origen = `http://127.0.0.1:${servidor.address().port}`;
  const base = carpetaTemporal(t);
  const app = { ...backstage, fuente: { manifiesto: `${origen}/windows.yml` },
    dispositivos: [{ para: 'Mac', pasos: '', manifiesto: `${origen}/falla.yml` }, { para: 'Android', pasos: 'p', manifiesto: `${origen}/android.yml` }] };
  const apps = new Apps({ catalogo: [app], carpeta: base, temporal: base });
  assert.deepEqual(await apps.revisarVersiones(), ['Backstage Tracks para Mac']);
  assert.deepEqual(apps.otras.get('backstage'), [{ para: 'Android', pasos: 'p', version: '9.0.0', url: `${origen}/App-9.0.0.bin` }]);

  fs.writeFileSync(path.join(base, app.programa), '');
  apps.leerRegistro = async () => [{ DisplayName: 'Backstage Tracks versión 0.8.3', DisplayVersion: '0.8.3', DisplayIcon: path.join(base, app.programa) }];
  await apps.detectar();
  assert.equal(apps.hayNueva('backstage'), true);
  fs.mkdirSync(path.join(base, 'Pads'));
  await apps.detectar();
  assert.equal(apps.hayNueva('backstage'), false);
  assert.equal(apps.instaladas.get('backstage').privada, true);
});
