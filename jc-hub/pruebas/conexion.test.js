/* Computadoras simuladas con direcciones 127.0.0.x. */
const test = require('node:test');
const assert = require('node:assert/strict');
const http = require('http');
const net = require('net');
const { once } = require('events');
const { Red } = require('../src/red');
const { Puente } = require('../src/puente');
const { redes, esPrivada, pedirJson } = require('../src/protocolo');

const ID_A = '11111111-1111-4111-8111-111111111111';
const ID_B = '22222222-2222-4222-8222-222222222222';
let siguiente = 24000;

async function esperar(condicion, ms = 12000) {
  const limite = Date.now() + ms;
  while (!condicion()) {
    if (Date.now() > limite) assert.fail(`No ocurrió a tiempo: ${condicion}`);
    await new Promise(r => setTimeout(r, 30));
  }
}

/** Una computadora con JC Lyrics y, si se pide, JC Hub. */
async function computadora(ip, { puertoHub, puertoLyrics, id, version = '0.14.1' }) {
  const lyrics = http.createServer((pedido, respuesta) => {
    if (pedido.url === '/api/eventos') { respuesta.writeHead(200, { 'Content-Type': 'text/event-stream' }); respuesta.write(`data: ${ip}\n\n`); return; }
    respuesta.end(JSON.stringify({ ok: true, version }));
  });
  const hub = http.createServer((_, respuesta) => respuesta.end(JSON.stringify({ jcHub: 1, id, nombre: 'Cabina', lyrics: version })));
  const servidores = id ? [[lyrics, puertoLyrics], [hub, puertoHub]] : [[lyrics, puertoLyrics]];
  for (const [servidor, puerto] of servidores) await once(servidor.listen(puerto, ip), 'listening');
  return { apagar: () => Promise.all(servidores.map(([s]) => { s.closeAllConnections(); return new Promise(r => s.close(r)); })) };
}

function preparar(t, vecinas) {
  const puertos = { puertoHub: siguiente++, puertoLyrics: siguiente++ };
  const red = new Red({ id: ID_B, ficha: () => ({}), ...puertos, misRedes: () => [{ ip: '127.0.0.1', difusion: '127.0.0.1', vecinas }] });
  const puente = new Puente({ red, puerto: siguiente++, puertoLyrics: puertos.puertoLyrics });
  t.after(() => puente.desconectar());
  const revisar = setInterval(() => red.revisar(), 500);
  t.after(() => clearInterval(revisar));
  return { puertos, red, puente };
}

test('encuentra a JC Lyrics con y sin JC Hub, y junta Wi-Fi y cable', async t => {
  const { puertos, red } = preparar(t, ['127.0.0.12', '127.0.0.13', '127.0.0.14', '127.0.0.15']);
  const wifi = await computadora('127.0.0.12', { ...puertos, id: ID_A });
  const cable = await computadora('127.0.0.13', { ...puertos, id: ID_A });
  const sinHub = await computadora('127.0.0.14', puertos);
  t.after(() => Promise.all([wifi, cable, sinHub].map(c => c.apagar())));

  await red.buscar();
  const pcs = red.computadoras();
  assert.deepEqual(pcs.map(c => [c.nombre, c.conHub, c.lyrics, c.ips.length]), [['127.0.0.14', false, '0.14.1', 1], ['Cabina', true, '0.14.1', 2]]);
});

test('el puente pasa la letra y sigue a la computadora cuando cambia de dirección', async t => {
  const { puertos, red, puente } = preparar(t, ['127.0.0.12', '127.0.0.13']);
  const wifi = await computadora('127.0.0.12', { ...puertos, id: ID_A });
  await red.buscar();
  await puente.conectar({ clave: ID_A, nombre: 'Cabina', ip: '127.0.0.12' });
  assert.equal(puente.estado, 'conectado');
  assert.deepEqual(await pedirJson('127.0.0.1', puente.puerto, '/api/ping'), { ok: true, version: '0.14.1' });

  // La conexión permanente de la letra
  const [eventos] = await once(http.get({ port: puente.puerto, host: '127.0.0.1', path: '/api/eventos' }), 'response');
  assert.match(String((await once(eventos, 'data'))[0]), /127\.0\.0\.12/);
  const cortada = new Promise(r => eventos.once('error', r).once('close', r));

  await wifi.apagar();
  await cortada;
  await esperar(() => puente.estado === 'reconectando');
  assert.equal(await pedirJson('127.0.0.1', puente.puerto, '/api/ping'), null);

  const cable = await computadora('127.0.0.13', { ...puertos, id: ID_A });
  t.after(() => cable.apagar());
  await red.buscar();
  await esperar(() => puente.estado === 'conectado');
  assert.equal(puente.destino.ip, '127.0.0.13');
  assert.ok(await pedirJson('127.0.0.1', puente.puerto, '/api/ping'));
});

test('el puerto es del JC Lyrics de aquí mientras esté abierto, aunque se abra después del puente', async t => {
  const { puertos, red, puente } = preparar(t, ['127.0.0.12']);
  const otra = await computadora('127.0.0.12', { ...puertos, id: ID_A });
  t.after(() => otra.apagar());
  const abrirAqui = async () => {
    const lyrics = http.createServer((_, r) => r.end('{"ok":true,"version":"aqui"}'));
    await once(lyrics.listen(puente.puerto, '0.0.0.0'), 'listening');
    return () => { lyrics.closeAllConnections(); lyrics.close(); };
  };
  let cerrarAqui = await abrirAqui();

  await red.buscar();
  await puente.conectar({ clave: ID_A, nombre: 'Cabina', ip: '127.0.0.12' });
  assert.equal(puente.estado, 'ocupado');
  assert.equal((await pedirJson('127.0.0.1', puente.puerto, '/api/ping')).version, 'aqui');
  cerrarAqui();
  await esperar(() => puente.estado === 'conectado');

  // Windows deja abrir JC Lyrics con el puente puesto; en Linux el puerto está ocupado y no hay nada que probar
  if (process.platform === 'win32') {
    cerrarAqui = await abrirAqui();
    await esperar(() => puente.estado === 'ocupado');
    assert.equal((await pedirJson('127.0.0.1', puente.puerto, '/api/ping')).version, 'aqui');
    cerrarAqui();
  }

  // Al desconectar, el puerto queda libre de inmediato para JC Lyrics
  await puente.desconectar();
  const lyrics = net.createServer();
  await once(lyrics.listen(puente.puerto, '0.0.0.0'), 'listening');
  lyrics.close();
});

test('una computadora elegida sin JC Hub se reconoce cuando lo abre', async t => {
  const { puertos, red, puente } = preparar(t, ['127.0.0.12']);
  const pc = await computadora('127.0.0.12', { ...puertos, id: ID_A });
  t.after(() => pc.apagar());
  await puente.conectar({ clave: '127.0.0.12', nombre: '127.0.0.12', ip: '127.0.0.12' });
  await red.buscar();
  await esperar(() => puente.destino.clave === ID_A);
  assert.equal(puente.destino.nombre, 'Cabina');
});

test('revisa las redes locales completas o, si son grandes, solo alrededor', () => {
  const tarjeta = (address, netmask, internal = false) => ({ x: [{ family: 'IPv4', address, netmask, internal }] });
  const [casa] = redes(tarjeta('192.168.1.20', '255.255.255.0'));
  assert.equal(casa.vecinas.length, 253);
  assert.equal(casa.difusion, '192.168.1.255');
  const [grande] = redes(tarjeta('10.0.5.7', '255.255.0.0'));
  assert.equal(grande.vecinas.length, 253);
  assert.ok(grande.vecinas.includes('10.0.5.1'));
  assert.equal(grande.difusion, '10.0.255.255');
  assert.deepEqual(redes(tarjeta('192.168.1.18', '255.255.255.252'))[0].vecinas, ['192.168.1.17']);
  assert.deepEqual(redes(tarjeta('8.8.8.8', '255.255.255.0')), []);
  assert.ok(esPrivada('172.20.1.1') && !esPrivada('172.40.1.1'));
});
