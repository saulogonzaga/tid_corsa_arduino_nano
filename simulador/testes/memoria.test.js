import test from 'node:test';
import assert from 'node:assert/strict';
import { novo, tela, semeia, Relogio } from './base.js';

test('corte de energia durante a gravação perde só o último registro', () => {
  const c = novo();
  semeia(c, 0, { iso: '2026-12-28T14:03:00', viagem: 40, seq: 7 });
  semeia(c, 1, { iso: '2026-12-28T14:04:00', viagem: 41, seq: 8 });
  semeia(c, 2, { iso: '2026-12-28T14:05:00', viagem: 42, seq: 9 });
  c.eeprom.memory[256 + 2 * 16 + 14] = 0xff; // gravação interrompida
  c.liga();
  c.roda(3);
  assert.match(tela(c), /0h41/);
});

test('registros dão a volta nas 48 posições', () => {
  const c = novo();
  for (let i = 0; i < 48; i++) semeia(c, i, { iso: '2026-12-28T14:04:00', viagem: i, seq: (i < 5 ? 250 + 48 + i : 250 + i) & 255 });
  c.liga();
  c.roda(3);
  assert.match(tela(c), /0h04/);
});

test('mínima e máxima do dia: voltam no mesmo dia e zeram à meia-noite', () => {
  const c = novo({ relogio: new Relogio('2026-12-28T23:59:50') });
  semeia(c, 0, { iso: '2026-12-28T20:00:00', min: 190, max: 391 });
  c.liga();
  c.roda(3);
  c.aperta('modo');
  assert.match(tela(c), /19\.0°[^]*39\.1°/);
  c.roda(10);
  assert.doesNotMatch(tela(c), /19\.0°|39\.1°/);
});
