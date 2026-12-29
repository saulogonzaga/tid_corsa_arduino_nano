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
    if (c.linhas()[0][0] !== 'S') c.aperta('proximo');
  }
});

test('tela de temperatura no formato pedido', () => {
  const c = novo({ sensores: [new Sensor(1, 26), new Sensor(2, 31.5)] });
  c.roda(5);
  c.aperta('proximo');
  const l = c.linhas();
  assert.equal(l[0].trimEnd(), 'TEMPERATURA');
  assert.equal(l[1], '       Agora Min Max');
  assert.equal(l[2], 'Dentro  26.0  26  26');
  assert.equal(l[3], 'Fora    31.5  32  32');
});

test('temperaturas negativas, extremas e sensor solto', () => {
  const s = [new Sensor(1, -0.5), new Sensor(2, -10.5)], c = novo({ sensores: s });
  c.roda(5);
  c.aperta('proximo');
  assert.equal(c.linhas()[2], 'Dentro  -0.5  -1  -1');
  assert.equal(c.linhas()[3], 'Fora   -10.5 -11 -11');
  s[1].graus = 110; s[0].presente = false;
  c.roda(7);
  assert.equal(c.linhas()[2], 'Dentro  --.-  -1  -1');
  assert.equal(c.linhas()[3], 'Fora   110.0 -11 110');
  s[0].presente = true; s[0].graus = 25;
  c.roda(3);
  assert.equal(c.linhas()[2], 'Dentro  25.0  -1  25');
  c.aperta('anterior', 1.2); // segurar recomeça as duas
  assert.equal(c.linhas()[2], 'Dentro  25.0  25  25');
  assert.equal(c.linhas()[3], 'Fora   110.0 110 110');
});

test('cada sensor mantém o lugar mesmo se o outro faltar ao ligar', () => {
  const s = [new Sensor(1, 10), new Sensor(2, 40)], c = novo({ sensores: s });
  c.roda(5);
  c.aperta('proximo');
  const [, , dentro, fora] = c.linhas();
  s[fora.includes('10.0') ? 0 : 1].presente = false; // some o externo
  c.liga();
  c.roda(4);
  c.aperta('proximo');
  assert.match(c.linhas()[3], /Fora +--\.-/);
  assert.equal(c.linhas()[2], dentro);
});
