import test from 'node:test';
import assert from 'node:assert/strict';
import { novo, tela, abre, Relogio } from './base.js';


test('relógio sem bateria: usa a data da compilação e pede ajuste', () => {
  const c = novo({ relogio: new Relogio('2000-01-01T00:00:00', false) });
  c.roda(4);
  assert.match(tela(c), /AJUSTE O RELOGIO/);
  assert.ok(c.relogio.valido);
  c.aperta('proximo');
  abre(c, 1);
  c.aperta('proximo');
  c.aperta('ok');
  c.aperta('ok', 1.2);
  c.roda(7);
  assert.doesNotMatch(tela(c), /RELOGIO/);
});

test('mudar a hora não mexe nos minutos nem na data', () => {
  const c = novo({ relogio: new Relogio('2026-12-28T23:05:00') });
  c.roda(3);
  abre(c, 1);
  c.aperta('proximo'); // 23 -> 0
  assert.match(tela(c), /←→ 0 h/);
  c.aperta('ok');
  assert.match(c.relogio.texto(), /^2026-12-28T00:05/);
});

test('31 vira 28 ao trocar para fevereiro, e o dia da semana acompanha', () => {
  const c = novo({ relogio: new Relogio('2027-01-31T10:00:00') });
  c.roda(3);
  abre(c, 4);
  c.aperta('proximo');
  c.aperta('ok');
  c.aperta('ok', 1.2);
  c.roda(1);
  assert.match(c.relogio.texto(), /^2027-02-28/);
  assert.match(tela(c), /Dom 28\/02\/27/);
});

test('OK grava; segurar OK cancela e depois sai; esquecido, fecha sem gravar', () => {
  const c = novo();
  c.roda(3);
  abre(c, 11);
  c.aperta('proximo');
  assert.match(tela(c), /←→ 135 min/);
  c.aperta('ok', 1.2); // cancela a mudança, continua no menu
  assert.match(tela(c), /   120 min[^]*OK:muda/);
  c.aperta('ok'); c.aperta('proximo'); c.aperta('ok');
  assert.match(tela(c), /   135 min/);
  c.aperta('ok'); c.aperta('proximo');
  c.roda(21);
  assert.match(tela(c), /28\/12\/26/);
  c.liga(); c.roda(3);
  abre(c, 11);
  assert.match(tela(c), /←→ 135 min/);
});

test('no menu, anterior volta um item e segurar corre o valor', () => {
  const c = novo();
  c.roda(3);
  c.aperta('ok', 1.2);
  c.aperta('anterior');
  assert.match(tela(c), /17\/17[^]*Calibrar tensao/);
  c.aperta('ok');
  c.aperta('anterior', 2);
  const v = +/←→ (\d+)/.exec(tela(c))[1];
  assert.ok(v > 985 && v < 996, `valor ${v}`);
});
