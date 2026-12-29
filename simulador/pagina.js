import { Carro, Relogio, Sensor } from './emu.js';
import { FONTE } from './fonte.js';
import HEX from './firmware.hex';

const $ = (id) => document.getElementById(id);
const local = new Date(Date.now() - new Date().getTimezoneOffset() * 60000).toISOString().slice(0, 19);
const sensores = [new Sensor(0x22, 26), new Sensor(0x11, 32.5)];
const carro = new Carro(HEX, { relogio: new Relogio(local), sensores });
let ligado = true, roteiro = null;

// ---- Display
const tela = $('lcd'), g = tela.getContext('2d');
const P = 5, VX = 6 * P, VY = 9 * P; // ponto, passo entre letras
tela.width = 20 * VX + 6 * P;
tela.height = 4 * VY + 5 * P;
const CORES = { azul: ['#1436c8', '#2549dd', '#f1f6ff'], verde: ['#9cc71c', '#93bc1a', '#1d2b10'] };

function pontos(codigo, linha) { // 5 bits da linha pedida
  if (codigo < 16) return carro.lcd.cgram[(codigo & 7) * 8 + linha] & 31;
  if (codigo === 255) return 31;
  if (codigo === 0xdf) return [28, 20, 28, 0, 0, 0, 0, 0][linha];
  if (codigo === 0x7e) return [0, 4, 2, 31, 2, 4, 0, 0][linha]; // setas do HD44780
  if (codigo === 0x7f) return [0, 4, 8, 31, 8, 4, 0, 0][linha];
  if (codigo < 32 || codigo > 126) return 0;
  let bits = 0;
  for (let c = 0; c < 5; c++) {
    const coluna = parseInt(FONTE.substr(((codigo - 32) * 5 + c) * 2, 2), 16);
    bits |= ((coluna >> linha) & 1) << (4 - c);
  }
  return bits;
}

function pinta() {
  const [fundo, celula, letra] = CORES[$('cor').value];
  const luz = ligado ? 0.18 + 0.82 * Math.sqrt(carro.brilho()) : 0.08;
  g.fillStyle = fundo;
  g.fillRect(0, 0, tela.width, tela.height);
  const linhas = carro.lcd.celulas();
  for (let l = 0; l < 4; l++) for (let c = 0; c < 20; c++) for (let y = 0; y < 8; y++) {
    const bits = ligado ? pontos(linhas[l][c], y) : 0;
    for (let x = 0; x < 5; x++) {
      g.fillStyle = (bits >> (4 - x)) & 1 ? letra : celula;
      g.fillRect(3.5 * P + c * VX + x * P, 3 * P + l * VY + y * P, P - 0.7, P - 0.7);
    }
  }
  g.fillStyle = `rgba(4,6,10,${1 - luz})`;
  g.fillRect(0, 0, tela.width, tela.height);
}

// ---- Controles
const numero = (v, casas = 1) => v.toFixed(casas).replace('.', ',');
function leControles() {
  carro.volts = +$('volts').value;
  carro.farol = $('farol').checked ? carro.volts : 0;
  sensores[0].graus = +$('ext').value;
  sensores[1].graus = +$('int').value;
  sensores[0].presente = !$('solto').checked;
  $('volts-v').value = numero(carro.volts) + ' V';
  $('ext-v').value = numero(sensores[0].graus) + ' °C';
  $('int-v').value = numero(sensores[1].graus) + ' °C';
}
function volts(v) { $('volts').value = v; leControles(); }

function chave(on) {
  if (on && !ligado) carro.liga();
  ligado = on;
  $('chave').textContent = on ? 'Desligar a chave' : 'Ligar a chave';
  $('chave').setAttribute('aria-pressed', on);
}

const CENAS = {
  partida() {
    volts(12.5);
    chave(false);
    chave(true);
    roteiro = [[2.5, 10.2], [3.2, 11.4], [3.6, 14.2]];
  },
  alternador() { roteiro = [[0, 14.2], [4, 12.3]]; },
  gelo() { $('ext').value = 2; $('solto').checked = false; leControles(); },
  hora() { carro.relogio.s += 3600; },
};
const NOTAS = {
  partida: 'O motor pega e a tensão sobe. Veja a menor tensão na tela Bateria.',
  alternador: 'O motor carrega e para. O aviso sai uns 15 segundos depois.',
  gelo: 'Sensor externo a 2 °C. O aviso sai em uns 10 segundos.',
  hora: 'O relógio andou uma hora. A luz baixa das 18h às 6h.',
};
for (const nome in CENAS) $(nome).onclick = () => { roteiro = null; CENAS[nome](); $('nota').textContent = NOTAS[nome]; };
$('chave').onclick = () => { roteiro = null; chave(!ligado); };
for (const id of ['volts', 'ext', 'int', 'solto', 'farol']) $(id).oninput = () => { if (id === 'volts') roteiro = null; leControles(); };

const TECLAS = { 1: 'anterior', 2: 'ok', 3: 'proximo' };
function botao(nome, on) { $(nome).classList.toggle('on', on); carro.botao(nome, on); }
for (const nome of Object.values(TECLAS)) {
  const b = $(nome);
  b.onpointerdown = (e) => { b.setPointerCapture(e.pointerId); botao(nome, true); };
  b.onpointerup = b.onpointercancel = b.onlostpointercapture = () => botao(nome, false);
  b.oncontextmenu = (e) => e.preventDefault();
  b.onkeydown = (e) => { if (e.key === ' ' || e.key === 'Enter') { e.preventDefault(); botao(nome, true); } };
  b.onkeyup = b.onblur = () => botao(nome, false);
}
addEventListener('keydown', (e) => { if (TECLAS[e.key]) botao(TECLAS[e.key], true); });
addEventListener('keyup', (e) => { if (TECLAS[e.key]) botao(TECLAS[e.key], false); });

// ---- Laço: roda o programa em tempo real; se o aparelho não acompanhar, anda mais devagar
let antes = performance.now();
function quadro(agora) {
  let falta = Math.min((agora - antes) / 1000, 0.1);
  antes = agora;
  if (ligado) {
    const limite = performance.now() + 24;
    while (falta > 0 && performance.now() < limite) { carro.roda(0.004); falta -= 0.004; }
    const t = carro.cpu.cycles / 16e6;
    if (roteiro) {
      roteiro.t0 ??= t;
      while (roteiro?.length && t - roteiro.t0 >= roteiro[0][0]) volts(roteiro.shift()[1]);
      if (!roteiro.length) roteiro = null;
    }
  }
  pinta();
  requestAnimationFrame(quadro);
}
leControles();
requestAnimationFrame(quadro);
