// Relógio, sensores de temperatura, tensão e botões.
#pragma once
#include <OneWire.h>
#include <Wire.h>
#include "config.h"

// ---------------------------------------------------------------- Relógio
// DS3231 e DS1307 têm o mesmo endereço e os mesmos registradores de hora.

struct Hora { uint8_t ano, mes, dia, hora, minuto, segundo; }; // ano: 0 = 2000

uint8_t diasNoMes(uint8_t mes, uint8_t ano) {
  if (mes == 2) return ano % 4 ? 28 : 29;
  return (mes == 4 || mes == 6 || mes == 9 || mes == 11) ? 30 : 31;
}

uint16_t diasDesde2000(const Hora &h) {
  uint16_t d = h.ano * 365U + (h.ano + 3) / 4 + h.dia - 1;
  for (uint8_t m = 1; m < h.mes; m++) d += diasNoMes(m, h.ano);
  return d;
}

uint32_t minutosDesde2000(const Hora &h) {
  return diasDesde2000(h) * 1440UL + h.hora * 60 + h.minuto;
}

uint8_t deBcd(uint8_t v) { return (v >> 4) * 10 + (v & 15); }
uint8_t paraBcd(uint8_t v) { return ((v / 10) << 4) | (v % 10); }

enum EstadoRelogio : uint8_t { RELOGIO_AUSENTE, RELOGIO_SEM_HORA, RELOGIO_OK };

EstadoRelogio leRelogio(Hora &h) {
  Wire.beginTransmission(0x68);
  Wire.write(0);
  if (Wire.endTransmission() || Wire.requestFrom(0x68, 7) != 7) return RELOGIO_AUSENTE;
  uint8_t r[7];
  for (uint8_t i = 0; i < 7; i++) r[i] = Wire.read();
  Hora n = { deBcd(r[6]), deBcd(r[5] & 0x1F), deBcd(r[4] & 0x3F),
             deBcd(r[2] & 0x3F), deBcd(r[1] & 0x7F), deBcd(r[0] & 0x7F) };
  // Bit 7 dos segundos: DS1307 parado. Sem bateria, os dois voltam ao ano 2000.
  bool valida = !(r[0] & 0x80) && n.ano >= 25 && n.ano <= 99 && n.mes >= 1 && n.mes <= 12 &&
                n.dia >= 1 && n.dia <= diasNoMes(n.mes, n.ano) &&
                n.hora < 24 && n.minuto < 60 && n.segundo < 60;
  if (!valida) return RELOGIO_SEM_HORA;
  h = n;
  return RELOGIO_OK;
}

void gravaRelogio(const Hora &h) {
  Wire.beginTransmission(0x68);
  Wire.write(0);
  Wire.write(paraBcd(h.segundo));
  Wire.write(paraBcd(h.minuto));
  Wire.write(paraBcd(h.hora));
  Wire.write(diasDesde2000(h) % 7 + 1);
  Wire.write(paraBcd(h.dia));
  Wire.write(paraBcd(h.mes));
  Wire.write(paraBcd(h.ano));
  Wire.endTransmission();
}

// Data e hora em que o programa foi compilado, para o primeiro uso.
Hora horaDaCompilacao() {
  const char *d = __DATE__, *t = __TIME__; // "Dec 28 2026", "14:05:09"
  auto n = [](const char *p) -> uint8_t { return (p[0] == ' ' ? 0 : p[0] - '0') * 10 + p[1] - '0'; };
  uint8_t mes = d[0] == 'J' ? (d[1] == 'a' ? 1 : d[2] == 'n' ? 6 : 7) :
                d[0] == 'F' ? 2 : d[0] == 'M' ? (d[2] == 'r' ? 3 : 5) :
                d[0] == 'A' ? (d[1] == 'p' ? 4 : 8) : d[0] == 'S' ? 9 :
                d[0] == 'O' ? 10 : d[0] == 'N' ? 11 : 12;
  return { n(d + 9), mes, n(d + 4), n(t), n(t + 3), n(t + 6) };
}

// ----------------------------------------------------- Temperatura (DS18B20)

const int SEM_TEMP = 32767;
OneWire fioTemp(PINO_TEMP);
int temperatura[2] = { SEM_TEMP, SEM_TEMP }; // décimos de grau
uint8_t enderecoTemp[2][8];                  // zerado = posição sem sensor
bool enderecosMudaram = false;               // o programa principal grava na EEPROM

bool respondeu[2];

// Cada sensor mantém seu papel (externo/interno) pelo endereço gravado. Um
// endereço novo só ocupa a posição vazia ou a do sensor que parou de responder.
void procuraSensores() {
  uint8_t novos[2][8], qtdNovos = 0, a[8];
  bool presente[2] = { false, false };
  fioTemp.reset_search();
  while (fioTemp.search(a)) {
    if (OneWire::crc8(a, 7) != a[7] || a[0] != 0x28) continue;
    if (!memcmp(a, enderecoTemp[0], 8)) presente[0] = true;
    else if (!memcmp(a, enderecoTemp[1], 8)) presente[1] = true;
    else if (qtdNovos < 2) memcpy(novos[qtdNovos++], a, 8);
  }
  uint8_t usado = 0;
  for (uint8_t i = 0; i < 2 && usado < qtdNovos; i++) {
    if (presente[i]) continue;
    memcpy(enderecoTemp[i], novos[usado++], 8);
    enderecosMudaram = true;
  }
}

int leSensor(uint8_t i) {
  uint8_t d[9];
  if (!enderecoTemp[i][0] || !fioTemp.reset()) return SEM_TEMP;
  fioTemp.select(enderecoTemp[i]);
  fioTemp.write(0xBE);
  fioTemp.read_bytes(d, 9);
  if (OneWire::crc8(d, 8) != d[8] || !d[4]) return SEM_TEMP;
  int bruto = (d[1] << 8) | d[0];                 // 1/16 de grau
  if (bruto == 85 * 16) return temperatura[i];    // valor de partida, não é leitura
  long x = bruto * 10L;
  return (x + (x < 0 ? -8 : 8)) / 16;
}

void atualizaTemperaturas() {
  static uint32_t inicio;
  static bool convertendo = false;
  static uint8_t falhas[2], ciclosSemBusca = 0;
  if (convertendo) {
    if (millis() - inicio < 1000) return;
    bool falta = false;
    for (uint8_t i = 0; i < 2; i++) {
      int t = leSensor(i);
      if (t != SEM_TEMP) { temperatura[i] = t; falhas[i] = 0; }
      else if (falhas[i] < 3) falhas[i]++;         // tolera ruído passageiro
      else { temperatura[i] = SEM_TEMP; falta = true; }
    }
    if (falta && ++ciclosSemBusca >= 10) { ciclosSemBusca = 0; procuraSensores(); }
  }
  convertendo = true;
  inicio = millis();
  if (fioTemp.reset()) { fioTemp.skip(); fioTemp.write(0x44); }
}

// ----------------------------------------------------------------- Tensão

int tensao = 0;        // centésimos de volt, filtrada
int tensaoRapida = 0;  // média de ~30 ms, para pegar a queda da partida
int tensaoFarol = 0;

// Devolve true quando há uma nova tensaoRapida.
bool atualizaTensao(int calibracao) {
  static uint32_t ultima;
  static uint16_t soma, somaFarol;
  static uint8_t n;
  static float filtro = -1;
  if (millis() < 200 || millis() - ultima < 2) return false; // espera a referência estabilizar
  ultima = millis();
  soma += analogRead(PINO_BATERIA);
  somaFarol += analogRead(PINO_FAROL);
  if (++n < 16) return false;
  const float escala = 110.0 / 1024 / 16 * (R1 + R2) / R2;
  float v = soma * escala * calibracao / 1000;
  tensaoRapida = v + 0.5;
  tensaoFarol = somaFarol * escala;
  filtro = filtro < 0 ? v : filtro + (v - filtro) / 16;
  tensao = filtro + 0.5;
  soma = somaFarol = n = 0;
  return true;
}

// ----------------------------------------------------------------- Botões

enum Evento : uint8_t { NADA, CLIQUE, REPETE, LONGO, MUITO_LONGO };

struct Botao {
  uint8_t pino;
  bool apertado, ultimo;
  uint8_t fase;
  uint32_t mudou, repetiu;

  void inicia(uint8_t p) { pino = p; pinMode(p, INPUT_PULLUP); }

  // CLIQUE sai ao soltar; LONGO aos 0,7 s; MUITO_LONGO aos 2 s; REPETE enquanto segura.
  Evento le() {
    uint32_t agora = millis();
    bool b = !digitalRead(pino);
    if (b != ultimo) { ultimo = b; mudou = agora; return NADA; }
    if (b != apertado) {
      if (agora - mudou < 25) return NADA;
      apertado = b;
      if (b) { fase = 0; return NADA; }
      return fase ? NADA : CLIQUE;
    }
    if (!apertado) return NADA;
    if (fase == 0 && agora - mudou >= 700) { fase = 1; repetiu = agora; return LONGO; }
    if (fase == 1 && agora - mudou >= 2000) { fase = 2; return MUITO_LONGO; }
    if (fase && agora - repetiu >= 120) { repetiu = agora; return REPETE; }
    return NADA;
  }
};
