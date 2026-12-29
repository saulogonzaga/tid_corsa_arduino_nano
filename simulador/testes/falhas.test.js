import test from 'node:test';
import assert from 'node:assert/strict';
import { novo, tela, Relogio } from './base.js';

test('relógio ausente não trava o resto', () => {
  const r = new Relogio('2026-12-28T14:05:00');
  r.presente = false;
  const c = novo({ relogio: r });
  c.roda(8);
  assert.match(tela(c), /Sem relogio/);
  assert.match(tela(c), /12\.6V/);
});

test('nada ligado além do display (teste de bancada)', () => {
  const r = new Relogio('2026-12-28T14:05:00');
  r.presente = false;
  const c = novo({ relogio: r, sensores: [], volts: 0 });
  c.roda(8);
  assert.match(c.linhas()[0], /--\.-V/);
  assert.doesNotMatch(tela(c), /BATERIA/);
});

test('display ligado depois, ou embaralhado, volta a funcionar', () => {
  const c = novo();
  c.semLcd = true;
  c.roda(3);
  c.semLcd = false;
  c.roda(3);
  assert.match(tela(c), /28\/12\/26/);
  c.semLcd = true; // mau contato com o carro andando: o display perde tudo
  c.lcd.oito = true;
  c.lcd.ddram.fill(32);
  c.roda(1.5);
  c.semLcd = false;
  c.roda(2);
  assert.match(tela(c), /28\/12\/26/);
  c.lcd.alto = 5; // perde o sincronismo de meio byte
  c.lcd.ddram.fill(63);
  c.roda(2);
  assert.doesNotMatch(tela(c), /28\/12\/26/);
  c.aperta('proximo', 1.2); // apagar e acender a luz reinicia o display
  c.aperta('ok');
  c.roda(0.5);
  assert.match(tela(c), /28\/12\/26/);
});
