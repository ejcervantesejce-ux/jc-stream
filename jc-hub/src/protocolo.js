/* Lo que JC Hub y JC Lyrics se preguntan por la red local. */
const http = require('http');
const net = require('net');
const os = require('os');

const PUERTO_LYRICS = 4000;
const PUERTO_HUB = 4050;
/* Aquí contesta el JC Lyrics de esta computadora, que escucha en todas las direcciones, pero no el puente, que
   solo escucha en 127.0.0.1. Hace falta porque Windows deja abrir el mismo puerto a los dos a la vez. */
const AQUI = '127.0.0.2';
const RESPUESTA_MAX = 16 * 1024;

/** Pide un JSON a otra computadora. Devuelve null si no contesta o no contesta bien. */
function pedirJson(ip, puerto, ruta, espera = 2000) {
  return new Promise(resolver => {
    const peticion = http.get({ host: ip, port: puerto, path: ruta, agent: false, signal: AbortSignal.timeout(espera) }, respuesta => {
      let texto = '';
      respuesta.setEncoding('utf8');
      respuesta.on('data', trozo => {
        texto += trozo;
        if (texto.length > RESPUESTA_MAX) { respuesta.destroy(); resolver(null); }
      });
      respuesta.on('end', () => {
        try { resolver(respuesta.statusCode === 200 ? JSON.parse(texto) : null); } catch { resolver(null); }
      });
      respuesta.on('error', () => resolver(null));
    });
    peticion.on('error', () => resolver(null));
  });
}

/** Versión de JC Lyrics que contesta en esa dirección, o null. */
async function versionLyrics(ip, puerto = PUERTO_LYRICS, espera) {
  const r = await pedirJson(ip, puerto, '/api/ping', espera);
  return r && r.ok === true && typeof r.version === 'string' ? r.version.slice(0, 20) : null;
}

const texto = (valor, max) => (typeof valor === 'string' ? valor.slice(0, max) : '');

/** Ficha del JC Hub que contesta en esa dirección, o null. */
async function fichaHub(ip, puerto = PUERTO_HUB, espera) {
  const r = await pedirJson(ip, puerto, '/jc-hub', espera);
  if (!r || r.jcHub !== 1 || !/^[0-9a-f-]{36}$/.test(r.id)) return null;
  return {
    id: r.id,
    nombre: texto(r.nombre, 60) || ip,
    lyrics: texto(r.lyrics, 20) || null,
    stream: r.stream === true,
    usaLyricsDe: texto(r.usaLyricsDe, 36) || null,
  };
}

function esPrivada(ip) {
  if (!net.isIPv4(ip)) return false;
  const [a, b] = ip.split('.').map(Number);
  return a === 10 || a === 127 || (a === 172 && b >= 16 && b < 32) || (a === 192 && b === 168) || (a === 169 && b === 254);
}

const aNumero = ip => ip.split('.').reduce((n, parte) => n * 256 + Number(parte), 0);
const aIp = n => [24, 16, 8, 0].map(bits => (n >>> bits) & 255).join('.');

/** Redes locales de esta computadora: su dirección, la de difusión y las vecinas (como mucho 254 por red). */
function redes(tarjetas = os.networkInterfaces()) {
  const lista = [];
  for (const direcciones of Object.values(tarjetas)) {
    for (const d of direcciones || []) {
      if (d.internal || d.family !== 'IPv4' || !esPrivada(d.address)) continue;
      const mascara = aNumero(d.netmask);
      const yo = aNumero(d.address);
      const difusion = aIp(((yo & mascara) | ~mascara) >>> 0);
      // Las redes más grandes solo se revisan alrededor de esta computadora
      const cerca = (mascara | 0xffffff00) >>> 0;
      const primera = (yo & cerca) >>> 0;
      const total = (~cerca >>> 0) + 1;
      const vecinas = [];
      for (let i = 1; i < total - 1; i++) if (primera + i !== yo) vecinas.push(aIp(primera + i));
      lista.push({ ip: d.address, difusion, vecinas });
    }
  }
  return lista;
}

module.exports = { PUERTO_LYRICS, PUERTO_HUB, AQUI, pedirJson, versionLyrics, fichaHub, esPrivada, redes };
