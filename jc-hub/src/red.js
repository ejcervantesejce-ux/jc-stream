/* Las otras computadoras de la red.
   Cada JC Hub contesta quién es (solo lectura) y se anuncia por difusión. Como algunos Wi-Fi y el firewall
   de Windows bloquean esos anuncios, buscar() también pregunta una por una a las direcciones vecinas. */
const http = require('http');
const dgram = require('dgram');
const { EventEmitter } = require('events');
const { PUERTO_LYRICS, PUERTO_HUB, versionLyrics, fichaHub, esPrivada, redes } = require('./protocolo');

const ANUNCIO_CADA = 3000;
const REVISAR_CADA = 4000;
const FALLOS_PARA_OLVIDAR = 3;
const PREGUNTAS_A_LA_VEZ = 64;

class Red extends EventEmitter {
  /** ficha(): lo que esta computadora cuenta de sí misma. */
  constructor({ id, ficha, puertoHub = PUERTO_HUB, puertoLyrics = PUERTO_LYRICS, misRedes = redes }) {
    super();
    Object.assign(this, { id, ficha, puertoHub, puertoLyrics, misRedes });
    this.vistas = new Map();   // ip → { ip, hub, lyrics, fallos }
    this.buscando = null;
    this.relojes = [];
  }

  async iniciar() {
    this.servidor = http.createServer((pedido, respuesta) => {
      if (pedido.method !== 'GET' || pedido.url !== '/jc-hub') { respuesta.writeHead(404).end(); return; }
      respuesta.writeHead(200, { 'Content-Type': 'application/json; charset=utf-8' });
      respuesta.end(JSON.stringify({ jcHub: 1, id: this.id, ...this.ficha() }));
    });
    // Si el puerto está ocupado, esta computadora no se anuncia, pero sí puede encontrar a las demás
    this.visible = await new Promise(resolver => {
      this.servidor.once('error', () => resolver(false));
      this.servidor.listen(this.puertoHub, '0.0.0.0', () => resolver(true));
    });

    this.anuncios = dgram.createSocket({ type: 'udp4', reuseAddr: true });
    this.anuncios.on('error', () => {});
    this.anuncios.on('message', (mensaje, de) => this.oirAnuncio(mensaje, de.address));
    this.anuncios.bind(this.puertoHub, () => {
      this.anuncios.setBroadcast(true);
      this.anunciar();
      this.relojes.push(setInterval(() => this.anunciar(), ANUNCIO_CADA));
    });
    this.relojes.push(setInterval(() => this.revisar(), REVISAR_CADA));
  }

  detener() {
    this.relojes.forEach(clearInterval);
    try { this.anuncios.close(); } catch { /* no llegó a abrirse */ }
    this.servidor.close();
    this.servidor.closeAllConnections();
  }

  anunciar() {
    if (!this.visible) return;
    const mensaje = Buffer.from(JSON.stringify({ jcHub: 1, id: this.id }));
    for (const red of this.misRedes()) this.anuncios.send(mensaje, this.puertoHub, red.difusion, () => {});
  }

  oirAnuncio(mensaje, ip) {
    if (mensaje.length > 200 || !esPrivada(ip) || this.vistas.has(ip)) return;
    try {
      const { jcHub, id } = JSON.parse(mensaje);
      if (jcHub === 1 && id !== this.id) this.mirar(ip);
    } catch { /* no es de JC Hub */ }
  }

  /** Pregunta a una dirección qué tiene, y lo recuerda. */
  async mirar(ip, espera) {
    const [hub, lyrics] = await Promise.all([
      fichaHub(ip, this.puertoHub, espera),
      versionLyrics(ip, this.puertoLyrics, espera),
    ]);
    const antes = this.vistas.get(ip);
    if (hub && hub.id === this.id) return null;
    if (!hub && !lyrics) {
      if (antes && ++antes.fallos >= FALLOS_PARA_OLVIDAR) { this.vistas.delete(ip); this.emit('cambio'); }
      return null;
    }
    const vista = { ip, hub, lyrics, fallos: 0 };
    this.vistas.set(ip, vista);
    if (JSON.stringify(antes) !== JSON.stringify(vista)) this.emit('cambio');
    return vista;
  }

  revisar() {
    return Promise.all([...this.vistas.keys()].map(ip => this.mirar(ip)));
  }

  /** Recorre las direcciones de las redes a las que está conectada esta computadora. */
  buscar() {
    this.buscando ??= (async () => {
      this.emit('cambio');
      const pendientes = [...new Set(this.misRedes().flatMap(red => red.vecinas))];
      const trabajador = async () => { while (pendientes.length) await this.mirar(pendientes.shift(), 1500); };
      await Promise.all(Array.from({ length: PREGUNTAS_A_LA_VEZ }, trabajador));
    })().finally(() => { this.buscando = null; this.emit('cambio'); });
    return this.buscando;
  }

  /** Una entrada por computadora, aunque se vea por Wi-Fi y por cable a la vez.
      lyrics: JC Lyrics contesta desde aquí. lyricsAbierto: allá dicen que está abierto, aunque no conteste. */
  computadoras() {
    const porClave = new Map();
    for (const { ip, hub, lyrics } of this.vistas.values()) {
      const clave = hub ? hub.id : ip;
      const pc = porClave.get(clave) || { clave, nombre: hub ? hub.nombre : ip, conHub: !!hub, ips: [], lyrics: null, lyricsAbierto: false, stream: false, usaLyricsDe: null };
      pc.ips.push(ip);
      pc.lyrics ||= lyrics;
      if (hub) { pc.lyricsAbierto = !!hub.lyrics; pc.stream = hub.stream; pc.usaLyricsDe = hub.usaLyricsDe; }
      porClave.set(clave, pc);
    }
    return [...porClave.values()].sort((a, b) => a.nombre.localeCompare(b.nombre, 'es'));
  }
}

module.exports = { Red };
