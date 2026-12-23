const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('fs');
const os = require('os');
const path = require('path');
const http = require('http');
const crypto = require('crypto');
const { once } = require('events');
const { execFileSync } = require('child_process');
const { catalogo, hub } = require('../src/catalogo');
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
