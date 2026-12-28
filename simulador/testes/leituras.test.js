import test from 'node:test';
import assert from 'node:assert/strict';
import { novo, tela, Sensor } from './base.js';

test('tensão confere de 9 a 16 V', () => {
  const c = novo();
  for (const v of [9.0, 11.3, 12.6, 14.4, 16.0]) {
    c.volts = v;
    c.roda(4);
    const lida = parseFloat(c.linhas()[0].slice(15));
    if (!Number.isNaN(lida)) assert.ok(Math.abs(lida - v) <= 0.11, `${v} V lido como ${lida}`);
    else assert.fail(tela(c));
    if (c.linhas()[0][0] !== 'S') c.aperta('modo');
  }
});

test('temperaturas negativas, extremas e sensor solto', () => {
  const s = [new Sensor(1, -10.5), new Sensor(2, -0.5)], c = novo({ sensores: s });
  c.roda(5);
  c.aperta('modo');
  assert.match(tela(c), /-10\.5°/);
  assert.match(tela(c), / -0\.5°/);
  s[0].graus = 110; s[1].presente = false;
  c.roda(7);
  assert.match(tela(c), /110\.0°/);
  assert.match(tela(c), /--\.-°/);
  s[1].presente = true; s[1].graus = 25;
  c.roda(3);
  assert.match(tela(c), / 25\.0°/);
});

test('cada sensor mantém o lugar mesmo se o outro faltar ao ligar', () => {
  const s = [new Sensor(1, 10), new Sensor(2, 40)], c = novo({ sensores: s });
  c.roda(5);
  c.aperta('modo');
  const [ext, int] = c.linhas();
  s[ext.includes('10.0') ? 0 : 1].presente = false; // some o externo
  c.liga();
  c.roda(4);
  c.aperta('modo');
  assert.match(c.linhas()[0], /Externa +--\.-/);
  assert.equal(c.linhas()[1], int);
});
