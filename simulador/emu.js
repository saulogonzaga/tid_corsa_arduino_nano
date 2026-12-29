// Emula o Nano (avr8js) e o que está ligado nele, para rodar o firmware.hex real:
// LCD 20x4 com PCF8574, DS3231, dois DS18B20, divisores de tensão, botões e buzzer.
import {
  CPU, AVRTimer, timer0Config, timer1Config, timer2Config, AVRIOPort, portBConfig, portDConfig,
  AVRTWI, twiConfig, AVRADC, adcConfig, AVREEPROM, EEPROMMemoryBackend, avrInstruction, PinState,
} from 'avr8js';

const HZ = 16e6, US = 16;
const bcd = (n) => ((n / 10 | 0) << 4) | n % 10;
const deBcd = (b) => (b >> 4) * 10 + (b & 15);

function crc8(bytes) {
  let c = 0;
  for (let b of bytes) for (let i = 0; i < 8; i++, b >>= 1) c = (c ^ b) & 1 ? (c >> 1) ^ 0x8c : c >> 1;
  return c;
}

export function leHex(texto) {
  const flash = new Uint8Array(32768).fill(0xff);
  for (const linha of texto.split(/\r?\n/)) {
    if (linha.slice(7, 9) !== '00') continue;
    const n = parseInt(linha.slice(1, 3), 16), base = parseInt(linha.slice(3, 7), 16);
    for (let i = 0; i < n; i++) flash[base + i] = parseInt(linha.substr(9 + i * 2, 2), 16);
  }
  return new Uint16Array(flash.buffer);
}

class Lcd { // HD44780 atrás de um PCF8574
  ddram = new Uint8Array(128).fill(32);
  cgram = new Uint8Array(64);
  porta = 0xff; ac = 0; emCgram = false; oito = true; alto = null; leBaixo = false; luz = true;
  escreve(v) {
    const caiu = (this.porta & 4) && !(v & 4), antes = this.porta;
    this.porta = v;
    this.luz = !!(v & 8);
    if (!caiu) return;
    if (antes & 2) { // leitura: um pulso de E por nibble
      if (this.leBaixo && (antes & 1)) this.avanca();
      this.leBaixo = !this.leBaixo;
      return;
    }
    const nib = antes >> 4, rs = antes & 1;
    if (this.oito) return this.executa(rs, nib << 4);
    if (this.alto === null) { this.alto = nib; return; }
    const byte = (this.alto << 4) | nib;
    this.alto = null;
    this.executa(rs, byte);
  }
  le() {
    let dados = 0xf0;
    if ((this.porta & 6) === 6) {
      const b = this.porta & 1 ? (this.emCgram ? this.cgram[this.ac & 63] : this.ddram[this.ac]) : this.ac;
      dados = this.leBaixo ? (b & 15) << 4 : b & 0xf0;
    }
    return this.porta & (dados | 0x07);
  }
  avanca() {
    this.ac = this.emCgram ? (this.ac + 1) & 63 : this.ac === 0x27 ? 0x40 : this.ac === 0x67 ? 0 : (this.ac + 1) & 127;
  }
  executa(rs, b) {
    if (rs) {
      if (this.emCgram) this.cgram[this.ac & 63] = b; else this.ddram[this.ac] = b;
      this.avanca();
    } else if (b & 0x80) { this.ac = b & 127; this.emCgram = false; }
    else if (b & 0x40) { this.ac = b & 63; this.emCgram = true; }
    else if (b & 0x20) { this.oito = !!(b & 0x10); this.alto = null; }
    else if (b === 1) { this.ddram.fill(32); this.ac = 0; this.emCgram = false; }
    else if ((b & 0xfe) === 2) { this.ac = 0; this.emCgram = false; }
  }
  celulas() { return [0, 0x40, 0x14, 0x54].map((e) => [...this.ddram.slice(e, e + 20)]); }
}

export class Relogio { // DS3231; continua contando com o Nano desligado, como a bateria faria
  constructor(iso, valido = true) { this.base = Date.parse(iso + 'Z'); this.valido = valido; this.s = 0; this.presente = true; }
  registradores() {
    if (!this.valido) return [0, 0, 0, 1, 1, 1, 0];
    const d = new Date(this.base + Math.floor(this.s) * 1000);
    return [d.getUTCSeconds(), d.getUTCMinutes(), d.getUTCHours(), d.getUTCDay() + 1,
      d.getUTCDate(), d.getUTCMonth() + 1, d.getUTCFullYear() - 2000].map(bcd);
  }
  grava(r) {
    const [s, m, h, , d, mes, a] = r.map(deBcd);
    this.base = Date.UTC(2000 + a, mes - 1, d, h, m, s);
    this.s = 0;
    this.valido = true;
  }
  texto() { return new Date(this.base + Math.floor(this.s) * 1000).toISOString().slice(0, 19); }
}

export class Sensor { // DS18B20
  constructor(serie, graus) {
    this.rom = [0x28, serie, 2, 3, 4, 5, 6];
    this.rom.push(crc8(this.rom));
    this.graus = graus; this.lida = 85; this.presente = true; this.modo = 'nada';
  }
  bitRom(i) { return (this.rom[i >> 3] >> (i & 7)) & 1; }
  reset() { this.modo = 'rom'; this.n = 0; this.v = 0; }
  // Bit que o sensor põe no fio neste slot (1 = solta), ou null se está ouvindo.
  saida() {
    if (this.modo === 'busca' && this.passo < 2) return this.bitRom(this.n) ^ this.passo;
    if (this.modo === 'envia') return this.n < 72 ? (this.dados[this.n >> 3] >> (this.n & 7)) & 1 : 1;
    return null;
  }
  slot(bit) {
    if (this.modo === 'busca') {
      if (this.passo < 2) { this.passo++; return; }
      this.passo = 0;
      if (bit !== this.bitRom(this.n)) this.modo = 'nada';
      else if (++this.n === 64) this.modo = 'nada';
    } else if (this.modo === 'envia') this.n++;
    else if (this.modo === 'casa') {
      if (bit !== this.bitRom(this.n)) this.modo = 'nada';
      else if (++this.n === 64) { this.modo = 'funcao'; this.n = this.v = 0; }
    } else if (this.modo === 'rom' || this.modo === 'funcao') {
      this.v |= bit << this.n;
      if (++this.n < 8) return;
      const c = this.v, era = this.modo;
      this.n = this.v = this.passo = 0;
      this.modo = 'nada';
      if (era === 'rom') this.modo = { 0xf0: 'busca', 0x55: 'casa', 0xcc: 'funcao' }[c] ?? 'nada';
      else if (c === 0x44) this.lida = this.graus;
      else if (c === 0xbe) {
        const t = Math.round(this.lida * 16) & 0xffff;
        this.dados = [t & 255, t >> 8, 0x4b, 0x46, 0x7f, 0xff, 0x0c, 0x10];
        this.dados.push(crc8(this.dados));
        this.modo = 'envia';
      }
    }
  }
}

export class Carro {
  constructor(hex, { relogio, sensores, volts = 12.6, farol = 0, eeprom } = {}) {
    this.programa = leHex(hex);
    this.relogio = relogio ?? new Relogio('2026-12-28T14:05:00');
    this.sensores = sensores ?? [new Sensor(0x11, 32.5), new Sensor(0x22, 28)];
    this.volts = volts;
    this.farol = farol;
    this.eeprom = eeprom ?? new EEPROMMemoryBackend(1024);
    this.liga();
  }

  liga() { // chave ligada: Nano e display começam do zero; relógio e EEPROM ficam
    const cpu = this.cpu = new CPU(this.programa);
    this.lcd = new Lcd();
    for (const c of [timer0Config, timer1Config, timer2Config]) new AVRTimer(cpu, c);
    this.pb = new AVRIOPort(cpu, portBConfig);
    this.pd = new AVRIOPort(cpu, portDConfig);
    new AVREEPROM(cpu, this.eeprom);
    this.adc = new AVRADC(cpu, adcConfig);
    for (const p of [4, 5, 6, 7]) this.pd.setPin(p, true);
    this.toquesBuzzer = 0;
    this.pb.addListener((v, a) => { if ((v ^ a) & 1) this.toquesBuzzer++; });
    for (const s of this.sensores) { s.lida = 85; s.modo = 'nada'; }
    this.ligaI2c();
    this.ligaUmFio();
    this.tensoes();
  }

  tensoes() {
    this.adc.channelValues[0] = this.volts * 5.6 / 105.6;
    this.adc.channelValues[1] = this.farol * 5.6 / 105.6;
  }

  ligaI2c() {
    const twi = new AVRTWI(this.cpu, twiConfig, HZ), { lcd, relogio } = this;
    let alvo = null, ponteiro = 0, escritos = [];
    const fecha = () => {
      if (alvo === relogio && escritos.length === 8 && escritos[0] === 0) relogio.grava(escritos.slice(1));
      escritos = [];
    };
    twi.eventHandler = {
      start: () => { fecha(); twi.completeStart(); },
      stop: () => { fecha(); twi.completeStop(); },
      connectToSlave: (e) => {
        alvo = e === 0x27 && !this.semLcd ? lcd : e === 0x68 && relogio.presente ? relogio : null;
        twi.completeConnect(!!alvo);
      },
      writeByte: (v) => {
        if (alvo === lcd) lcd.escreve(v);
        else { if (!escritos.length) ponteiro = v; escritos.push(v); }
        twi.completeWrite(true);
      },
      readByte: () => twi.completeRead(alvo === lcd ? lcd.le() : relogio.registradores()[ponteiro++] ?? 0),
    };
  }

  ligaUmFio() {
    const { cpu, pd } = this;
    let baixo = false, desceu = 0;
    const vivos = () => this.sensores.filter((s) => s.presente);
    const segura = (us) => { pd.setPin(4, false); cpu.addClockEvent(() => pd.setPin(4, !baixo), us * US); };
    const olha = () => {
      const agora = pd.pinState(4) === PinState.Low;
      if (agora === baixo) return;
      baixo = agora;
      if (baixo) {
        desceu = cpu.cycles;
        pd.setPin(4, false);
        this.zero = vivos().some((s) => s.saida() === 0);
        return;
      }
      const us = (cpu.cycles - desceu) / US;
      pd.setPin(4, true);
      if (us > 400) {
        vivos().forEach((s) => s.reset());
        if (vivos().length) cpu.addClockEvent(() => segura(120), 20 * US);
        return;
      }
      if (this.zero) segura(30);
      vivos().forEach((s) => s.slot(us < 30 ? 1 : 0));
    };
    for (const reg of [portDConfig.DDR, portDConfig.PORT]) {
      const antes = cpu.writeHooks[reg];
      cpu.writeHooks[reg] = (...a) => { const r = antes(...a); olha(); return r; };
    }
  }

  roda(segundos) {
    const { cpu } = this, fim = cpu.cycles + segundos * HZ;
    this.tensoes();
    while (cpu.cycles < fim) { // em fatias de 10 ms, para o relógio andar junto
      const inicio = cpu.cycles, ate = Math.min(fim, inicio + HZ / 100);
      while (cpu.cycles < ate) { avrInstruction(cpu); cpu.tick(); }
      this.relogio.s += (cpu.cycles - inicio) / HZ;
    }
  }

  aperta(botao, segundos = 0.1) {
    this.botao(botao, true);
    this.roda(segundos);
    this.botao(botao, false);
    this.roda(0.25);
  }
  botao(nome, apertado) { this.pd.setPin({ anterior: 5, ok: 6, proximo: 7 }[nome], !apertado); }

  // 0 a 1: fração do tempo em que o transistor PNP acende o backlight.
  brilho() {
    const { data } = this.cpu;
    if (!this.lcd.luz) return 0;
    if (data[0x80] & 0x80) return 1 - (data[0x88] | (data[0x89] << 8)) / 255;
    return this.pb.pinState(1) === PinState.High ? 0 : 1;
  }

  linhas() { // texto do display; algarismos grandes viram '#' e '_'
    return this.lcd.celulas().map((l) => l.map((c) =>
      c === 0xdf ? '°' : c === 0x7e ? '→' : c === 0x7f ? '←' : c === 4 ? '_' : c === 255 || c < 8 ? '#' : String.fromCharCode(c)).join(''));
  }
}
