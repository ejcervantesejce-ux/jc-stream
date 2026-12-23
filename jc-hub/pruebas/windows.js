/* Maneja la ventana de JC Hub ya instalado, por el puerto de depuración. Lo lanza windows.ps1. */
const assert = require('assert/strict');
const fs = require('fs');
const path = require('path');
const http = require('http');
const crypto = require('crypto');
const { execFileSync } = require('child_process');
const { Apps } = require('../src/apps');
const catalogo = require('../src/catalogo');
const { AQUI, versionLyrics } = require('../src/protocolo');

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
  const estado = async id => { const e = (await evaluar("hub.accion('estado')")).ok; return id ? e.apps.find(a => a.id === id) : e; };

  await esperar('termina de revisar las apps', async () => !(await estado()).preparando, 60);
  await foto('1-inicio.png');

  await evaluar("document.getElementById('instalar-lyrics').click()");
  await pausa(3000);
  await foto('2-instalando.png');
  await esperar('JC Lyrics queda instalado', async () => { const a = await estado('lyrics'); return a.instalada && !a.tarea; }, 240);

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
}

main().then(() => process.exit(0), e => { console.error(e); process.exit(1); });
