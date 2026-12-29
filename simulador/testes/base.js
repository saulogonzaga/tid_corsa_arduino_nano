import fs from 'node:fs';
import { Carro, Relogio, Sensor } from '../emu.js';
export { Relogio, Sensor };
const hex = fs.readFileSync(new URL('../firmware.hex', import.meta.url), 'utf8');
export const novo = (opcoes) => new Carro(hex, opcoes);
export const vaiPara = (c, n) => { for (let i = 0; i < n; i++) c.aperta('proximo'); }; // 1 temperatura, 3 viagem
// Abre os ajustes no item pedido (1 = Hora), já pronto para mudar o valor.
export const abre = (c, item) => { c.aperta('ok', 1.2); for (let i = 1; i < item; i++) c.aperta('proximo'); c.aperta('ok'); };
export const tela = (c) => c.linhas().join('\n');

function crc8(bytes) {
  let c = 0;
  for (let b of bytes) for (let i = 0; i < 8; i++, b >>= 1) c = (c ^ b) & 1 ? (c >> 1) ^ 0x8c : c >> 1;
  return c;
}
// Grava um Registro na EEPROM, no mesmo formato do firmware.
export function semeia(c, posicao, { iso, horimetro = 0, viagem = 0, min = [32767, 32767], max = [32767, 32767], seq = 1 }) {
  const b = new Uint8Array(20), d = new DataView(b.buffer);
  d.setUint32(0, (Date.parse(iso + 'Z') - Date.UTC(2000, 0, 1)) / 60000, true);
  d.setUint32(4, horimetro, true);
  d.setUint16(8, viagem, true);
  min.forEach((t, i) => d.setInt16(10 + i * 2, t, true));
  max.forEach((t, i) => d.setInt16(14 + i * 2, t, true));
  b[18] = seq;
  b[19] = crc8(b.slice(0, 19)) ^ 0x5a;
  c.eeprom.memory.set(b, 128 + posicao * 20);
}
