import test from 'node:test';
import assert from 'node:assert/strict';
import { novo, tela, semeia, vaiPara, Sensor } from './base.js';

// Avança até o texto aparecer; devolve os segundos ou falha.
function espera(c, texto, limite) {
  for (let s = 0; s < limite; s += 0.5) { c.roda(0.5); if (tela(c).includes(texto)) return s; }
  assert.fail(`"${texto}" não apareceu em ${limite}s:\n${tela(c)}`);
}

test('gelo: avisa a 3 graus e um botão fecha o aviso sem trocar de tela', () => {
  const c = novo({ sensores: [new Sensor(1, 2.5), new Sensor(2, 2.5)] });
  espera(c, 'Risco de gelo', 20);
  c.aperta('modo');
  assert.match(tela(c), /28\/12\/26/);
});

test('descanso depois de 2 h e viagem retomada após parada curta', () => {
  const c = novo();
  semeia(c, 0, { iso: '2026-12-28T13:55:00', viagem: 119 });
  c.liga();
  c.roda(4);
  assert.doesNotMatch(tela(c), /Viag|1h59/); // a tela principal não mostra a viagem
  vaiPara(c, 3);
  assert.match(tela(c), /1h59/);
  espera(c, 'HORA DE DESCANSAR', 70);
});

test('parada de mais de 15 min começa outra viagem', () => {
  const c = novo();
  semeia(c, 0, { iso: '2026-12-28T13:45:00', viagem: 119 });
  c.liga();
  c.roda(4);
  vaiPara(c, 3);
  assert.match(tela(c), /0h00/);
});

test('óleo vencido avisa; segurar + na tela de óleo zera', () => {
  const c = novo();
  semeia(c, 0, { iso: '2026-12-28T10:00:00', horimetro: 151 * 60 });
  c.liga();
  espera(c, 'TROCAR O OLEO', 15);
  c.roda(6);
  for (let i = 0; i < 4; i++) c.aperta('modo');
  assert.match(tela(c), /Faltam +-1h/);
  c.aperta('mais', 1.2); // toque longo, mas não o bastante
  assert.match(tela(c), /Faltam +-1h/);
  c.aperta('mais', 2.3);
  assert.match(tela(c), /Faltam +150h/);
  c.liga(); c.roda(4);
  for (let i = 0; i < 4; i++) c.aperta('modo');
  assert.match(tela(c), /Faltam +150h/);
});
