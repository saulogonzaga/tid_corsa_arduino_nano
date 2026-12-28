import test from 'node:test';
import assert from 'node:assert/strict';
import { novo, tela, Relogio } from './base.js';

const abre = (c, item) => { c.aperta('modo', 0.9); for (let i = 1; i < item; i++) c.aperta('modo'); };

test('relógio sem bateria: usa a data da compilação e pede ajuste', () => {
  const c = novo({ relogio: new Relogio('2000-01-01T00:00:00', false) });
  c.roda(4);
  assert.match(tela(c), /AJUSTE O RELOGIO/);
  assert.ok(c.relogio.valido);
  c.aperta('modo');
  abre(c, 1);
  c.aperta('mais');
  c.aperta('modo', 0.9);
  c.roda(7);
  assert.doesNotMatch(tela(c), /RELOGIO/);
});

test('mudar a hora não mexe nos minutos nem na data', () => {
  const c = novo({ relogio: new Relogio('2026-12-28T23:05:00') });
  c.roda(3);
  abre(c, 1);
  c.aperta('mais'); // 23 -> 0
  assert.match(tela(c), /> 0 h/);
  c.aperta('modo', 0.9);
  assert.match(c.relogio.texto(), /^2026-12-28T00:05/);
});

test('31 vira 28 ao trocar para fevereiro, e o dia da semana acompanha', () => {
  const c = novo({ relogio: new Relogio('2027-01-31T10:00:00') });
  c.roda(3);
  abre(c, 4);
  c.aperta('mais');
  c.aperta('modo', 0.9);
  c.roda(1);
  assert.match(c.relogio.texto(), /^2027-02-28/);
  assert.match(tela(c), /Dom 28\/02\/27/);
});

test('menu fecha sozinho e salva', () => {
  const c = novo();
  c.roda(3);
  abre(c, 11);
  c.aperta('mais');
  c.roda(21);
  assert.match(tela(c), /28\/12\/26/);
  abre(c, 11);
  assert.match(tela(c), /> 135 min/);
});
