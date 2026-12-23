/* Puente hacia el JC Lyrics de otra computadora.
   Escucha en localhost:4000, donde JC Stream busca a JC Lyrics, y lo pasa a la computadora elegida.
   Así JC Stream no se entera si cambia la dirección o si se pasa de Wi-Fi a cable.
   Solo escucha en esta computadora: nadie más de la red puede usarlo. */
const net = require('net');
const { EventEmitter } = require('events');
const { PUERTO_LYRICS, AQUI, versionLyrics } = require('./protocolo');

const REVISAR_CADA = 2000;
const ESPERA = 2000;
const FALLOS_PARA_CORTAR = 2;
const BUSCAR_CADA = 15000;   // y cada vez más espaciado, hasta BUSCAR_MAX
const BUSCAR_MAX = 120000;

class Puente extends EventEmitter {
  constructor({ red, puerto = PUERTO_LYRICS, puertoLyrics = PUERTO_LYRICS }) {
    super();
    Object.assign(this, { red, puerto, puertoLyrics });
    this.destino = null;       // { clave, nombre, ip }
    this.estado = 'apagado';   // apagado | conectado | reconectando | ocupado
    this.conexiones = new Set();
    this.servidores = [];
  }

  /** Empieza a usar el JC Lyrics de esa computadora. */
  async conectar(destino) {
    await this.desconectar();
    this.destino = { ...destino };
    this.fallos = 0;
    this.proximaBusqueda = 0;
    this.pausaBusqueda = BUSCAR_CADA;
    this.poner('reconectando');
    await this.revisar();
  }

  async desconectar() {
    this.destino = null;
    clearTimeout(this.reloj);
    this.cortar();
    await this.cerrarPuerto();
    this.poner('apagado');
  }

  poner(estado) {
    if (this.estado === estado) return;
    this.estado = estado;
    this.emit('cambio');
  }

  cortar() {
    for (const conexion of this.conexiones) conexion.destroy();
    this.conexiones.clear();
  }

  async abrirPuerto() {
    if (this.servidores.length) return true;
    const escuchar = host => new Promise(resolver => {
      const servidor = net.createServer(cliente => this.pasar(cliente));
      servidor.once('error', e => resolver({ e }));
      servidor.listen({ port: this.puerto, host, exclusive: true }, () => resolver({ servidor }));
    });
    // «localhost» puede ser cualquiera de las dos; IPv6 puede no existir en esta computadora
    const v4 = await escuchar('127.0.0.1');
    if (!v4.servidor) return false;
    const v6 = await escuchar('::1');
    this.servidores = [v4.servidor, v6.servidor].filter(Boolean);
    return true;
  }

  async cerrarPuerto() {
    const servidores = this.servidores;
    this.servidores = [];
    await Promise.all(servidores.map(s => new Promise(resolver => s.close(resolver))));
  }

  pasar(cliente) {
    if (this.estado !== 'conectado') { cliente.destroy(); return; }
    const remoto = net.connect({ host: this.destino.ip, port: this.puertoLyrics });
    for (const [uno, otro] of [[cliente, remoto], [remoto, cliente]]) {
      uno.setNoDelay(true);
      this.conexiones.add(uno);
      uno.on('error', () => {});
      uno.on('close', () => { this.conexiones.delete(uno); otro.destroy(); });
      uno.pipe(otro);
    }
  }

  async revisar() {
    clearTimeout(this.reloj);
    const destino = this.destino;
    if (!destino) return;
    const [contesta, lyricsAqui] = await Promise.all([
      versionLyrics(destino.ip, this.puertoLyrics, ESPERA),
      versionLyrics(AQUI, this.puerto, ESPERA),
    ]);
    if (this.destino !== destino) return;

    if (lyricsAqui) {
      // El puerto es del JC Lyrics de esta computadora mientras esté abierto
      this.poner('ocupado');
      this.cortar();
      await this.cerrarPuerto();
      if (this.destino !== destino) return;
    } else if (contesta) {
      this.fallos = 0;
      this.pausaBusqueda = BUSCAR_CADA;
      this.reconocer(destino);
      const abierto = await this.abrirPuerto();
      if (this.destino !== destino) { if (!this.destino) await this.cerrarPuerto(); return; }
      this.poner(abierto ? 'conectado' : 'ocupado');
    } else if (++this.fallos >= FALLOS_PARA_CORTAR || this.estado !== 'conectado') {
      // Se cortan las conexiones muertas para que JC Stream vuelva a cargar la letra en cuanto regrese la red
      this.poner('reconectando');
      this.cortar();
      this.buscarOtraDireccion(destino);
    }
    this.reloj = setTimeout(() => this.revisar(), REVISAR_CADA);
  }

  /** Si se eligió por su dirección y luego abrió JC Hub, se recuerda por su identidad, que no cambia. */
  reconocer(destino) {
    const pc = this.red.computadoras().find(c => c.conHub && c.ips.includes(destino.ip));
    if (!pc || (pc.clave === destino.clave && pc.nombre === destino.nombre)) return;
    destino.clave = pc.clave;
    destino.nombre = pc.nombre;
    this.emit('cambio');
  }

  /** La misma computadora puede contestar por otra dirección: por el cable, o si el router se la cambió. */
  buscarOtraDireccion(destino) {
    const pc = this.red.computadoras().find(c => c.clave === destino.clave && c.lyrics);
    const otra = pc && pc.ips.find(ip => ip !== destino.ip);
    if (otra) {
      destino.ip = otra;
      this.emit('cambio');
      return;
    }
    if (Date.now() > this.proximaBusqueda) {
      this.proximaBusqueda = Date.now() + this.pausaBusqueda;
      this.pausaBusqueda = Math.min(this.pausaBusqueda * 2, BUSCAR_MAX);
      this.red.buscar();
    }
  }
}

module.exports = { Puente };
