import test from 'node:test';
import assert from 'node:assert/strict';
import { novo, tela, vaiPara, Sensor } from './base.js';

test('anterior e próximo dão a volta nas telas; OK volta ao relógio', () => {
  const c = novo();
  c.roda(3);
  c.aperta('anterior');
  assert.match(tela(c), /Sistema/);
  c.aperta('proximo');
  assert.match(tela(c), /28\/12\/26/);
  vaiPara(c, 2);
  assert.match(tela(c), /Bateria/);
  c.aperta('ok');
  assert.match(tela(c), /28\/12\/26/);
});

test('segurar próximo apaga a luz; o toque que acende não troca de tela', () => {
  const c = novo();
  c.roda(3);
  c.aperta('proximo', 1.5);
  assert.equal(c.brilho(), 0);
  c.roda(2);
  assert.equal(c.brilho(), 0);
  for (const b of ['anterior', 'ok', 'proximo']) {
    c.aperta(b);
    assert.equal(c.brilho(), 1);
    assert.match(tela(c), /28\/12\/26/);
    c.aperta('proximo', 1.5);
    assert.equal(c.brilho(), 0);
  }
});

test('com a luz apagada, um aviso acende e depois apaga', () => {
  const s = [new Sensor(1, 20), new Sensor(2, 20)], c = novo({ sensores: s });
  c.roda(3);
  c.aperta('proximo', 1.5);
  s.forEach((x) => { x.graus = 2; });
  let aceso = false;
  for (let i = 0; i < 40 && !aceso; i++) { c.roda(0.5); aceso = c.brilho() > 0; }
  assert.ok(aceso);
  assert.match(tela(c), /Risco de gelo/);
  c.roda(6);
  assert.equal(c.brilho(), 0);
});

test('cronômetro: inicia, para, continua em outra tela e zera', () => {
  const c = novo();
  c.roda(3);
  vaiPara(c, 4);
  assert.match(tela(c), /Cronometro[^]*OK:inicia/);
  const decimo = () => c.linhas()[2].slice(16, 18);
  c.aperta('ok'); // começa a contar ao soltar
  assert.match(tela(c), /OK:para/);
  c.aperta('proximo');
  c.roda(3);
  c.aperta('anterior');
  c.aperta('ok');
  const parado = tela(c);
  assert.match(parado, /OK:inicia +←:zera/);
  c.roda(1);
  assert.equal(tela(c), parado);
  c.aperta('anterior', 1.2);
  assert.notEqual(tela(c), parado);
  assert.equal(decimo(), '.0');
  assert.doesNotMatch(tela(c), /zera/);
});

test('segurar anterior zera só a tela atual', () => {
  const c = novo();
  c.roda(65);
  vaiPara(c, 3);
  assert.match(tela(c), /Viagem +0h01/);
  c.aperta('ok');
  c.aperta('anterior', 1.2); // no relógio não há o que zerar
  vaiPara(c, 3);
  assert.match(tela(c), /Viagem +0h01/);
  c.aperta('anterior', 1.2);
  assert.match(tela(c), /Viagem +0h00/);
});
