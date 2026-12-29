import test from 'node:test';
import assert from 'node:assert/strict';
import { novo, tela } from './base.js';

// Avança até o texto aparecer; devolve os segundos ou falha.
function espera(c, texto, limite) {
  for (let s = 0; s < limite; s += 0.5) { c.roda(0.5); if (tela(c).includes(texto)) return s; }
  assert.fail(`"${texto}" não apareceu em ${limite}s:\n${tela(c)}`);
}

test('partida: guarda a menor tensão e reconhece o motor ligado', () => {
  const c = novo({ volts: 12.5 });
  c.roda(3);
  c.volts = 9.9; c.roda(0.6);
  c.volts = 11; c.roda(0.3);
  c.volts = 14.2; c.roda(4);
  c.aperta('proximo'); c.aperta('proximo');
  assert.match(tela(c), /Carregando/);
  assert.match(tela(c), /Partida +9\.9V media/);
});

test('alternador que para de carregar gera aviso, sobrecarga também', () => {
  const c = novo({ volts: 14.2 });
  c.roda(5);
  c.volts = 12.4;
  assert.ok(espera(c, 'SEM CARGA', 30) >= 13);
  c.volts = 15.6;
  espera(c, 'TENSAO ALTA', 15);
});

test('bateria fraca avisa, mas a queda da partida não', () => {
  const c = novo({ volts: 12.5 });
  c.roda(3);
  c.volts = 10; c.roda(5);
  c.volts = 14; c.roda(15);
  assert.doesNotMatch(tela(c), /BATERIA/);
  const d = novo({ volts: 11.5 });
  espera(d, 'BATERIA FRACA', 25);
});
