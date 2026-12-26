/* Con el código de JC Hub: instala la JC Stream publicada, la usa, la actualiza y vuelve a la publicada.
   Después de cada paso comprueba que siguen las claves, las escenas y los ajustes. */
const fs = require('fs');
const os = require('os');
const path = require('path');
const { execFileSync, spawn } = require('child_process');
const { Apps, leerPublicaciones } = require('../../jc-hub/src/apps');
const { catalogo } = require('../../jc-hub/src/catalogo');

const nueva = path.resolve(process.argv[2]);
const ajustes = path.join(process.env.APPDATA, 'jc-stream');
const base = fs.mkdtempSync(path.join(os.tmpdir(), 'actualizar-'));
const apps = new Apps({ catalogo, carpeta: path.join(base, 'apps'), temporal: base });
const espera = s => new Promise(r => setTimeout(r, s * 1000));
const leer = (...p) => fs.readFileSync(path.join(ajustes, ...p), 'utf8').replace(/^\uFEFF/, '');
const exigir = (bien, que) => { console.log(bien ? 'BIEN ' : 'MAL  ', que); if (!bien) process.exitCode = 1; };

function sembrar() {
  const u = n => '00000000-0000-4000-8000-' + String(n).padStart(12, '0');
  const pieza = (id, name, n) => ({ name, source_uuid: u(n), visible: true, id, pos: { x: 100, y: 50 }, scale: { x: 1, y: 1 }, align: 5 });
  const escena = (n, name, items, marca) => ({ id: 'scene', name, uuid: u(n), settings: { id_counter: items.length + 1, items }, private_settings: { jcstream_moment: marca } });
  const fuentes = [
    { id: 'color_source', versioned_id: 'color_source_v3', name: 'Mi cámara', uuid: u(1), settings: { color: 4289221180, width: 1920, height: 1080 } },
    { id: 'browser_source', name: 'Letra', uuid: u(2), settings: { url: 'http://localhost:4000/salida/jcstream-letra?camara=1&formato=horizontal&monitor=1', width: 1920, height: 1080 }, private_settings: { jcstream_lyrics: 'band' } },
    escena(11, 'Bienvenida', [pieza(1, 'Mi cámara', 1)], 'welcome'), escena(12, 'Alabanza', [pieza(1, 'Mi cámara', 1), pieza(2, 'Letra', 2)], 'worship'),
    escena(13, 'Prédica de J', [pieza(1, 'Mi cámara', 1)], 'sermon'), escena(14, 'Versículo', [], 'verse'),
  ];
  fs.mkdirSync(path.join(ajustes, 'basic', 'scenes'), { recursive: true });
  fs.writeFileSync(path.join(ajustes, 'basic', 'scenes', 'Culto.json'), JSON.stringify({ name: 'Culto', current_scene: 'Prédica de J', current_program_scene: 'Prédica de J', scene_order: fuentes.slice(2).map(f => ({ name: f.name })), sources: fuentes }));
  const destino = (id, platform, name, vertical) => ({ id, platform, name, server: 'rtmp://127.0.0.1/live', key: `clave-${id}-123`, vertical, enabled: true, key_used: true });
  fs.writeFileSync(path.join(ajustes, 'multistream.json'), JSON.stringify({ destinations: [destino('fb', 'facebook', 'Facebook', false), destino('ig', 'instagram', 'Instagram', true)], crop: true, crop_position: 0.3, quality: { encoder: 'obs_x264', horizontal_kbps: 5250, vertical_kbps: 3250, vertical_width: 1080, audio_kbps: 160 } }));
  const ini = '[General]\nFirstRun=true\nLanguage=es-ES\n\n[Basic]\nSceneCollection=Culto\nSceneCollectionFile=Culto\n';
  for (const f of ['user.ini', 'global.ini']) fs.writeFileSync(path.join(ajustes, f), ini);
}

async function usar(version) {
  const { programa } = apps.instaladas.get('stream');
  const p = spawn(programa, ['--multi'], { cwd: path.dirname(programa), stdio: 'ignore' });
  let salio = false; p.on('exit', () => { salio = true; });
  for (let i = 0; i < 60 && !salio; i++) {
    await espera(1);
    const registro = fs.readdirSync(path.join(ajustes, 'logs')).sort().at(-1);
    if (registro && leer('logs', registro).includes('Startup complete')) break;
  }
  await espera(8);
  exigir(!salio, `${version} abre y sigue abierta`);
  // Sin /F: se cierra como con la X, para que guarde
  try { execFileSync('taskkill.exe', ['/PID', String(p.pid)]); } catch (e) { console.log(e.message); }
  for (let i = 0; i < 30 && !salio; i++) await espera(1);
  exigir(salio, `${version} se cierra bien`);
  if (!salio) { execFileSync('taskkill.exe', ['/F', '/PID', String(p.pid)]); await espera(2); }
  console.log(leer('logs', fs.readdirSync(path.join(ajustes, 'logs')).sort().at(-1)).split('\n').filter(l => /version|Loaded scenes|- scene|- source|leaks/i.test(l)).join('\n'));

  const m = JSON.parse(leer('multistream.json'));
  exigir(m.destinations.length === 2 && m.destinations.every(d => d.key === `clave-${d.id}-123`), `${version}: siguen las claves`);
  exigir(m.quality.horizontal_kbps === 5250 && m.quality.vertical_width === 1080 && m.crop_position === 0.3, `${version}: siguen la calidad y el encuadre`);
  const c = JSON.parse(leer('basic', 'scenes', 'Culto.json'));
  const escenas = c.sources.filter(s => s.id === 'scene');
  exigir(['Bienvenida', 'Alabanza', 'Prédica de J', 'Versículo'].every(n => escenas.some(s => s.name === n)), `${version}: siguen las escenas`);
  exigir(escenas.find(s => s.name === 'Alabanza')?.settings.items.length === 2, `${version}: siguen las fuentes de Alabanza`);
  exigir(escenas.every(s => s.private_settings?.jcstream_moment), `${version}: siguen los botones de Servicio`);
  exigir(/^Language=es-ES/m.test(leer('user.ini')), `${version}: sigue el idioma`);
}

(async () => {
  sembrar();
  const app = apps.app('stream');
  const lista = await (await fetch(app.fuente.publicaciones, { headers: { authorization: `Bearer ${process.env.GH_TOKEN}` } })).json();
  const publicada = leerPublicaciones(lista.filter(p => p.tag_name === 'jc-stream-v0.2.0'), app.fuente);
  const vieja = path.join(base, publicada.archivo);
  await apps.descargar(publicada.url, vieja, publicada.huella, () => {});

  await apps.instalarZip('stream', vieja);
  await usar(apps.instaladas.get('stream').version);
  await apps.instalarZip('stream', path.join(nueva, fs.readdirSync(nueva).find(n => n.endsWith('.zip'))));
  exigir(apps.instaladas.get('stream').version === '0.4.0', 'JC Hub ve instalada la 0.4.0');
  exigir(fs.readdirSync(path.join(base, 'apps')).length === 1, 'no queda la anterior');
  await usar('0.4.0');
  await apps.instalarZip('stream', vieja);
  await usar('0.2.0 otra vez');
})().catch(e => { console.error(e); process.exitCode = 1; });
