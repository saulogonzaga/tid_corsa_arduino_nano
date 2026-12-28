import fs from 'node:fs';
import { Carro, Relogio, Sensor } from '../emu.js';
export { Relogio, Sensor };
const hex = fs.readFileSync(new URL('../firmware.hex', import.meta.url), 'utf8');
export const novo = (opcoes) => new Carro(hex, opcoes);
export const tela = (c) => c.linhas().join('\n');

function crc8(bytes) {
  let c = 0;
  for (let b of bytes) for (let i = 0; i < 8; i++, b >>= 1) c = (c ^ b) & 1 ? (c >> 1) ^ 0x8c : c >> 1;
  return c;
}
// Grava um Registro na EEPROM, no mesmo formato do firmware.
export function semeia(c, posicao, { iso, horimetro = 0, viagem = 0, min = 32767, max = 32767, seq = 1 }) {
  const b = new Uint8Array(16), d = new DataView(b.buffer);
  d.setUint32(0, (Date.parse(iso + 'Z') - Date.UTC(2000, 0, 1)) / 60000, true);
  d.setUint32(4, horimetro, true);
  d.setUint16(8, viagem, true);
  d.setInt16(10, min, true);
  d.setInt16(12, max, true);
  b[14] = seq;
  b[15] = crc8(b.slice(0, 15)) ^ 0x5a;
  c.eeprom.memory.set(b, 256 + posicao * 16);
}
