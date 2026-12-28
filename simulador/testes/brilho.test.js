import test from 'node:test';
import assert from 'node:assert/strict';
import { novo, tela, Relogio } from './base.js';

const abre = (c, item) => { c.aperta('modo', 0.9); for (let i = 1; i < item; i++) c.aperta('modo'); };

test('brilho muda de noite, responde a + e -, e fica salvo', () => {
  const dia = novo();
  dia.roda(3);
  assert.equal(dia.brilho(), 1);
  const c = novo({ relogio: new Relogio('2026-12-28T21:00:00') });
  c.roda(3);
  const noite = c.brilho();
  assert.ok(noite > 0.05 && noite < 0.15, `brilho ${noite}`);
  c.aperta('mais');
  const maior = c.brilho();
  assert.ok(maior > noite);
  c.liga(); c.roda(3);
  assert.equal(c.brilho(), maior);
});

test('noite pelo farol segue o fio de iluminação', () => {
  const c = novo();
  c.roda(3);
  abre(c, 8);
  assert.match(tela(c), /Noite pelo farol/);
  c.aperta('mais');
  c.aperta('modo', 0.9);
  assert.equal(c.brilho(), 1);
  c.farol = 12; c.roda(1);
  assert.ok(c.brilho() < 0.2);
});
