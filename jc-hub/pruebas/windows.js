/* Maneja la ventana de JC Hub ya instalado, por el puerto de depuración. Lo lanza windows.ps1. */
const assert = require('assert/strict');
const fs = require('fs');
const path = require('path');
const http = require('http');
const crypto = require('crypto');
const { execFileSync } = require('child_process');
const { Apps } = require('../src/apps');
const { catalogo, hub } = require('../src/catalogo');
const { AQUI, versionLyrics, fichaHub } = require('../src/protocolo');

const pausa = ms => new Promise(r => setTimeout(r, ms));
async function esperar(que, condicion, segundos) {
  for (let i = 0; i < segundos * 2; i++) {
    const valor = await condicion().catch(() => null);
    if (valor) { console.log('bien:', que); return valor; }
    await pausa(500);
  }
  throw new Error(`No ocurrió: ${que}`);
}

async function main() {
  const pagina = await esperar('JC Hub abre su ventana', async () =>
    (await (await fetch('http://127.0.0.1:9222/json')).json()).find(p => p.type === 'page' && p.url.endsWith('index.html')), 60);
  const cable = new WebSocket(pagina.webSocketDebuggerUrl);
  await new Promise((r, x) => { cable.onopen = r; cable.onerror = x; });
  let n = 0;
  const pedir = (method, params) => new Promise(resolver => {
    const id = ++n;
    const oir = m => { const d = JSON.parse(m.data); if (d.id === id) { cable.removeEventListener('message', oir); resolver(d.result); } };
    cable.addEventListener('message', oir);
    cable.send(JSON.stringify({ id, method, params }));
  });
  const evaluar = async expression => (await pedir('Runtime.evaluate', { expression, awaitPromise: true, returnByValue: true })).result.value;
  const foto = async nombre => fs.writeFileSync(path.join('instaladores', nombre), Buffer.from((await pedir('Page.captureScreenshot', { format: 'png' })).data, 'base64'));
  const verFoto = async n => { const d = (await pedir('Page.captureScreenshot', { format: 'jpeg', quality: 70 })).data; for (let i = 0; i < d.length; i += 4000) console.log(`FOTO ${n} ${d.slice(i, i + 4000)}`); };
  const estado = async id => { const e = (await evaluar("hub.accion('estado')")).ok; return id ? e.apps.find(a => a.id === id) : e; };

  await esperar('termina de revisar las apps', async () => !(await estado()).preparando, 60);
  await foto('1-inicio.png');

  await evaluar("document.getElementById('instalar-lyrics').click()");
  await pausa(3000);
  await foto('2-instalando.png');
  await esperar('JC Lyrics queda instalado', async () => { const a = await estado('lyrics'); return a.instalada && !a.tarea; }, 240);

  await evaluar("document.getElementById('buscar-versiones').click()");
  await esperar('busca versiones nuevas y JC Lyrics queda al día', async () => {
    const e = await estado(); const a = e.apps.find(x => x.id === 'lyrics');
    return e.revisado && !e.revisando && !e.revisado.fallaron.includes('JC Lyrics') && a.version && a.version === a.disponible;
  }, 60);

  // Backstage Tracks, desde su descarga pública y sin que su instalador pregunte nada
  const backstage = await estado('backstage');
  assert.deepEqual(backstage.dispositivos, ['Windows', 'Mac', 'Android']);
  assert.deepEqual(backstage.otras.map(d => d.para), ['Mac', 'Android']);
  await evaluar("document.getElementById('instalar-backstage').click()");
  await esperar('Backstage Tracks queda instalado', async () => { const a = await estado('backstage'); return a.instalada && !a.tarea && a.version === a.disponible; }, 240);
  await evaluar("document.getElementById('abrir-backstage').click()");
  await esperar('Backstage Tracks se abre', async () => (await estado('backstage')).abierta, 60);
  execFileSync('taskkill.exe', ['/F', '/IM', 'Backstage Tracks.exe']);
  await evaluar("window.scrollTo(0, document.body.scrollHeight)");
  await foto('5-backstage.png');
  await verFoto('5-backstage');
  await evaluar("document.getElementById('otra-backstage-Android').click()");
  await pausa(500);
  await foto('6-android.png');
  await verFoto('6-android');
  await evaluar("document.getElementById('dialogo-otra').close(); window.scrollTo(0, 0)");

  // JC Stream, con un servidor que imita las versiones publicadas en GitHub
  const zip = fs.readFileSync(path.join(process.env.TEMP, 'jc-stream-0.0.1-windows-x64.zip'));
  const github = http.createServer((pedido, r) => r.end(pedido.url === '/zip' ? zip : JSON.stringify([{
    tag_name: 'jc-stream-v0.0.1', draft: false, prerelease: false, assets: [{
      name: 'jc-stream-0.0.1-windows-x64.zip', browser_download_url: `${direccion}/zip`,
      digest: `sha256:${crypto.createHash('sha256').update(zip).digest('hex')}`,
    }],
  }])));
  await new Promise(r => github.listen(0, '127.0.0.1', r));
  const direccion = `http://127.0.0.1:${github.address().port}`;
  const deMentira = catalogo.map(a => (a.id === 'stream' ? { ...a, fuente: { ...a.fuente, publicaciones: direccion } } : a));
  const apps = new Apps({ catalogo: deMentira, carpeta: path.join(process.env.LOCALAPPDATA, 'Programs'), temporal: process.env.TEMP });
  await apps.instalar('stream', () => {});
  assert.equal(apps.instaladas.get('stream').version, '0.0.1');
  assert.ok(apps.instaladas.get('lyrics').version);
  await apps.abrir('stream');
  console.log('bien: JC Stream se descarga, se instala y se abre');

  // La primera vez, JC Lyrics pregunta si ya se usaba; con la carpeta de datos creada, no
  fs.mkdirSync(path.join(process.env.APPDATA, 'jc-lyrics', 'datos'), { recursive: true });
  await evaluar("document.getElementById('abrir-lyrics').click()");
  await esperar('JC Lyrics se abre y contesta', () => versionLyrics(AQUI), 60);
  await esperar('JC Hub lo muestra abierto', async () => (await estado()).lyricsAqui && (await estado('lyrics')).abierta, 15);
  await pausa(500);
  await foto('3-lyrics-abierto.png');

  execFileSync('taskkill.exe', ['/F', '/IM', 'J.C. Lyrics.exe']);
  await esperar('JC Hub nota que se cerró', async () => !(await estado('lyrics')).abierta, 15);
  await foto('4-instaladas.png');

  // JC Hub se actualiza: el mismo instalador hace de versión nueva, y JC Hub debe volver a abrirse solo
  const nombre = fs.readdirSync('instaladores').find(n => hub.fuente.archivo.test(n));
  const instalador = fs.readFileSync(path.join('instaladores', nombre));
  const version = nombre.match(hub.fuente.archivo)[1];
  const servidor = http.createServer((pedido, r) => r.end(pedido.url === '/exe' ? instalador : JSON.stringify([{
    tag_name: `jc-hub-v${version}`, draft: false, prerelease: false, assets: [{
      name: nombre, browser_download_url: `${origen}/exe`, digest: `sha256:${crypto.createHash('sha256').update(instalador).digest('hex')}`,
    }],
  }])));
  await new Promise(r => servidor.listen(0, '127.0.0.1', r));
  const origen = `http://127.0.0.1:${servidor.address().port}`;
  await esperar('el JC Stream de mentira ya se cerró', async () => !(await apps.abiertas()).has('stream'), 20);
  const antes = execFileSync('tasklist.exe', ['/FI', 'IMAGENAME eq JC Hub.exe', '/FO', 'CSV', '/NH'], { encoding: 'utf8' });
  await apps.actualizarHub({ ...hub, fuente: { ...hub.fuente, publicaciones: origen } }, () => {});
  cable.close();
  execFileSync('taskkill.exe', ['/F', '/IM', 'JC Hub.exe'], { stdio: 'ignore' });
  await esperar('JC Hub se actualiza y se vuelve a abrir', async () => {
    const ahora = execFileSync('tasklist.exe', ['/FI', 'IMAGENAME eq JC Hub.exe', '/FO', 'CSV', '/NH'], { encoding: 'utf8' });
    return ahora.includes('JC Hub.exe') && ahora !== antes && fichaHub('127.0.0.1');
  }, 90);
}

main().then(() => process.exit(0), e => { console.error(e); process.exit(1); });
