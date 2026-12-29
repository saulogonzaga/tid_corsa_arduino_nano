// TID para Corsa: Arduino Nano, LCD 20x4 I2C, DS3231/DS1307, 2x DS18B20 e 3 botões.
// Ligações e uso: README.md. Pinos: config.h.
//
// Não ative o watchdog: o bootloader antigo dos Nanos trava em laço depois de
// um reset por watchdog. Quem evita travamento por ruído no I2C é o timeout do Wire.

#include <EEPROM.h>
#include <OneWire.h>
#include <Wire.h>
#include <hd44780.h>
#include <hd44780ioClass/hd44780_I2Cexp.h>
#include "config.h"
#include "hardware.h"

hd44780_I2Cexp lcd; // acha sozinho o endereço (0x27, 0x3F...)

// ------------------------------------------------------------ Configuração

enum { C_HORA, C_MINUTO, C_DIA, C_MES, C_ANO, C_BRILHO_DIA, C_BRILHO_NOITE, C_FAROL,
       C_NOITE_INI, C_NOITE_FIM, C_DESCANSO, C_GELO, C_OLEO_H, C_OLEO_M, C_BIPE,
       C_TROCA, C_CALIBRA, N_CONFIG };

struct Item { char nome[21]; int minimo, maximo, passo, padrao; char unidade[4]; };

const Item ITENS[N_CONFIG] PROGMEM = {
  { "Hora",                 0,   23,  1,   12, "h"   },
  { "Minuto",               0,   59,  1,    0, "min" },
  { "Dia",                  1,   31,  1,    1, ""    },
  { "Mes",                  1,   12,  1,    1, ""    },
  { "Ano",               2025, 2099,  1, 2026, ""    },
  { "Brilho de dia",        1,   10,  1,   10, ""    },
  { "Brilho de noite",      1,   10,  1,    3, ""    },
  { "Noite pelo farol",     0,    1,  1,    0, ""    },
  { "Noite comeca as",      0,   23,  1,   18, "h"   },
  { "Noite termina as",     0,   23,  1,    6, "h"   },
  { "Avisar descanso",     30,  300, 15,  120, "min" },
  { "Aviso de gelo",        0,    1,  1,    1, ""    },
  { "Oleo: horas de uso",  50,  500, 10,  150, "h"   },
  { "Oleo: meses",          1,   24,  1,    6, ""    },
  { "Bipe",                 0,    1,  1,    1, ""    },
  { "Inverter sensores",    0,    1,  1,    0, ""    },
  { "Calibrar tensao",    850, 1150,  1, 1000, ""    },
};

const uint8_t MARCA = 0xC5; // mude se alterar a estrutura Salvo
struct Salvo {
  uint8_t marca;
  int config[N_CONFIG];
  uint8_t sensores[2][8];
  uint32_t oleoHorimetro; // minutos de motor na última troca
  uint16_t oleoDia;       // dia da última troca, desde 2000 (0 = ainda não marcado)
} salvo;
int *cfg = salvo.config;

// O que muda a cada minuto roda por 44 posições da EEPROM, para não gastar uma só.
struct Registro {
  uint32_t minuto;    // relógio no momento da gravação
  uint32_t horimetro; // minutos de motor ligado
  uint16_t viagem;    // minutos
  int minima[2], maxima[2]; // do dia, na ordem de temperatura[]
  uint8_t seq, crc;
} reg;
const int REG_BASE = 128;
const uint8_t REG_QTD = 44;
uint8_t regPosicao = REG_QTD - 1;

uint8_t crcRegistro(const Registro &r) {
  return OneWire::crc8((const uint8_t *)&r, sizeof(r) - 1) ^ 0x5A;
}

bool leRegistro(uint8_t i, Registro &r) {
  EEPROM.get(REG_BASE + i * (int)sizeof(Registro), r);
  return crcRegistro(r) == r.crc;
}

void zeraMinMax() {
  for (uint8_t i = 0; i < 2; i++) reg.minima[i] = reg.maxima[i] = SEM_TEMP;
}

void carregaRegistro() {
  Registro a, b;
  for (uint8_t i = 0; i < REG_QTD; i++) {
    if (!leRegistro(i, a)) continue;
    if (leRegistro((i + 1) % REG_QTD, b) && b.seq == (uint8_t)(a.seq + 1)) continue;
    reg = a;
    regPosicao = i;
    return;
  }
  zeraMinMax();
}

void gravaRegistro() {
  regPosicao = (regPosicao + 1) % REG_QTD;
  reg.seq++;
  reg.crc = crcRegistro(reg);
  EEPROM.put(REG_BASE + regPosicao * (int)sizeof(Registro), reg);
}

void carregaSalvo() {
  EEPROM.get(0, salvo);
  if (salvo.marca != MARCA) {
    memset(&salvo, 0, sizeof(salvo));
    salvo.marca = MARCA;
    for (uint8_t i = 0; i < N_CONFIG; i++) cfg[i] = pgm_read_word(&ITENS[i].padrao);
  }
  memcpy(enderecoTemp, salvo.sensores, sizeof(enderecoTemp));
}

void gravaSalvo() {
  memcpy(salvo.sensores, enderecoTemp, sizeof(enderecoTemp));
  EEPROM.put(0, salvo); // put só escreve os bytes que mudaram
}

// ------------------------------------------------------------------ Estado

Hora agora = { 26, 1, 1, 12, 0, 0 };
EstadoRelogio relogio = RELOGIO_AUSENTE;
bool horaSuspeita = false;  // relógio estava sem hora; falta o motorista conferir

bool motorLigado = false, jaCarregou = false;
int menorTensao = 9999;     // antes de o motor pegar
int tensaoPartida = 0;      // congelada quando o motor pega
bool lcdOk = false, redesenha = true;
uint16_t segundosGravacao = 0, segundosViagem = 0, segundosMotor = 0;

Botao bAnterior, bOk, bProximo;

bool cronoRodando = false;
uint32_t cronoInicio = 0, cronoSoma = 0; // ms
uint32_t cronometro() { return cronoSoma + (cronoRodando ? millis() - cronoInicio : 0); }

uint8_t sensorExterno() { return cfg[C_TROCA] ? 1 : 0; }
int tempExterna() { return temperatura[sensorExterno()]; }
int tempInterna() { return temperatura[!sensorExterno()]; }
bool temTensao() { return tensao >= V_SEM_DIVISOR; }

long oleoFaltamHoras() {
  return cfg[C_OLEO_H] - (long)((reg.horimetro - salvo.oleoHorimetro) / 60);
}
long oleoFaltamDias() {
  return (long)salvo.oleoDia + cfg[C_OLEO_M] * 30L - diasDesde2000(agora);
}

bool ehNoite() {
  if (cfg[C_FAROL]) return tensaoFarol > V_FAROL;
  int i = cfg[C_NOITE_INI], f = cfg[C_NOITE_FIM], h = agora.hora;
  return i <= f ? (h >= i && h < f) : (h >= i || h < f);
}

bool luzApagada = false; // pelo botão; um aviso acende enquanto está na tela
bool noMenu = false, editando = false;
uint8_t itemMenu = 0;

const uint8_t ABERTURA = 254, NENHUM = 255; // popup: um aviso ou um destes
uint8_t popup = ABERTURA;
uint32_t popupInicio = 0;
bool temAviso() { return popup != NENHUM && popup != ABERTURA; }

void aplicaBrilho() {
  static int anterior = -1;
  int b = cfg[ehNoite() ? C_BRILHO_NOITE : C_BRILHO_DIA];
  if (editando && (itemMenu == C_BRILHO_DIA || itemMenu == C_BRILHO_NOITE)) b = cfg[itemMenu]; // prévia
  if (luzApagada && !temAviso()) b = 0;
  if (b == anterior && !redesenha) return;
  anterior = b;
  // Transistor PNP: pino em 0 acende. O quadrado deixa os passos parecidos ao olho.
  analogWrite(PINO_BRILHO, 255 - (b * b * 255L + 50) / 100);
  if (b) lcd.backlight(); else lcd.noBacklight();
}

void bipe(uint16_t ms) { if (cfg[C_BIPE]) tone(PINO_BUZZER, 2400, ms); }

// ----------------------------------------------------------------- Display

char tela[4][20], mostrado[4][20];

const uint8_t FONTE[8][8] PROGMEM = { // pedaços dos algarismos grandes
  { 7, 15, 31, 31, 31, 31, 31, 31 },  { 31, 31, 31, 0, 0, 0, 0, 0 },
  { 28, 30, 31, 31, 31, 31, 31, 31 }, { 31, 31, 31, 31, 31, 31, 15, 7 },
  { 0, 0, 0, 0, 0, 31, 31, 31 },      { 31, 31, 31, 31, 31, 31, 30, 28 },
  { 31, 31, 31, 0, 0, 0, 31, 31 },    { 31, 0, 0, 0, 0, 31, 31, 31 },
};
const uint8_t GRANDES[11][6] PROGMEM = { // 3 em cima, 3 embaixo
  { 0, 1, 2, 3, 4, 5 },     { 1, 2, 32, 4, 255, 4 },   { 6, 6, 2, 3, 7, 7 },
  { 6, 6, 2, 7, 7, 5 },     { 3, 4, 5, 32, 32, 255 },  { 255, 6, 6, 7, 7, 5 },
  { 0, 6, 6, 3, 7, 5 },     { 1, 1, 2, 32, 0, 32 },    { 0, 6, 2, 3, 7, 5 },
  { 0, 6, 2, 32, 32, 255 }, { 4, 4, 4, 32, 32, 32 },
};

bool lcdResponde() {
  for (uint8_t e = 0x20; e <= 0x3F; e++) {
    if (e == 0x28) e = 0x38; // PCF8574: 0x20 a 0x27; PCF8574A: 0x38 a 0x3F
    Wire.beginTransmission(e);
    if (!Wire.endTransmission()) return true;
  }
  return false;
}

void iniciaLcd() {
  // Sem display no barramento, cada begin() faria a biblioteca procurar o
  // "próximo" display, e ela nunca mais acharia o primeiro.
  lcdOk = lcdResponde() && lcd.begin(20, 4) == 0;
  if (!lcdOk) return;
  for (uint8_t i = 0; i < 8; i++) {
    uint8_t c[8];
    memcpy_P(c, FONTE[i], 8);
    lcd.createChar(i, c);
  }
  redesenha = true;
}

void escreve(uint8_t l, uint8_t c, const char *formato, ...) { // formato em PROGMEM
  char b[21];
  va_list a;
  va_start(a, formato);
  vsnprintf_P(b, sizeof(b), formato, a);
  va_end(a);
  for (char *p = b; *p && c < 20; p++) tela[l][c++] = *p;
}
#define ESCREVE(l, c, f, ...) escreve(l, c, PSTR(f), ##__VA_ARGS__)

void centraliza(uint8_t l, const char *texto) { // texto em PROGMEM
  uint8_t n = strlen_P(texto);
  escreve(l, n < 20 ? (20 - n) / 2 : 0, texto);
}

void escreveTemp(uint8_t l, uint8_t c, int t) { // sempre 6 colunas
  char s[6] = " --.-";
  if (t != SEM_TEMP) {
    char n[6];
    snprintf_P(n, sizeof(n), PSTR("%s%d.%d"), t < 0 ? "-" : "", abs(t) / 10, abs(t) % 10);
    snprintf_P(s, sizeof(s), PSTR("%5s"), n);
  }
  ESCREVE(l, c, "%s\xDF", s);
}

void escreveTensao(uint8_t l, uint8_t c, int v) { // 5 colunas: "13.9V"
  if (v < V_SEM_DIVISOR) { ESCREVE(l, c, "--.-V"); return; }
  v = (v + 5) / 10;
  ESCREVE(l, c, "%2d.%dV", v / 10, v % 10);
}

void grande(uint8_t c, uint8_t n) {
  for (uint8_t i = 0; i < 3; i++) {
    tela[1][c + i] = pgm_read_byte(&GRANDES[n][i]);
    tela[2][c + i] = pgm_read_byte(&GRANDES[n][i + 3]);
  }
}

void enviaTela() { // manda só o que mudou
  if (!lcdOk) return;
  for (uint8_t l = 0; l < 4; l++) {
    bool seguido = false;
    for (uint8_t c = 0; c < 20; c++) {
      if (!redesenha && tela[l][c] == mostrado[l][c]) { seguido = false; continue; }
      if (!seguido) lcd.setCursor(c, l);
      lcd.write((uint8_t)tela[l][c]);
      mostrado[l][c] = tela[l][c];
      seguido = true;
    }
  }
  redesenha = false;
}

// ------------------------------------------------------------------ Avisos

enum { A_RELOGIO, A_SOBRECARGA, A_BATERIA, A_ALTERNADOR, A_GELO, A_DESCANSO, A_OLEO, N_AVISOS };

struct Aviso { char titulo[21], detalhe[21]; uint8_t segundos; }; // tempo até valer
const Aviso AVISOS[N_AVISOS] PROGMEM = {
  { "AJUSTE O RELOGIO",   "Segure OK",            1 },
  { "TENSAO ALTA",        "Regulador de tensao?", 5 },
  { "BATERIA FRACA",      "Ligue o motor",       15 },
  { "SEM CARGA",          "Motor/alternador?",   15 },
  { "PISTA ESCORREGADIA", "Risco de gelo",       10 },
  { "HORA DE DESCANSAR",  "Faca uma pausa",       1 },
  { "TROCAR O OLEO",      "Prazo vencido",        5 },
};
uint8_t contaAviso[N_AVISOS];
uint8_t avisosAtivos = 0, avisosNovos = 0;

bool condicao(uint8_t a) {
  bool ativo = avisosAtivos & (1 << a);
  switch (a) {
    case A_RELOGIO:    return relogio != RELOGIO_OK || horaSuspeita;
    case A_SOBRECARGA: return tensao > V_SOBRECARGA;
    case A_BATERIA:    return temTensao() && tensao < V_BATERIA_BAIXA;
    case A_ALTERNADOR: return temTensao() && jaCarregou && !motorLigado && tensao >= V_BATERIA_BAIXA;
    case A_GELO:       return cfg[C_GELO] && tempExterna() <= (ativo ? 40 : 30);
    case A_DESCANSO:   // reaparece a cada 30 min enquanto não houver pausa
      return reg.viagem >= (unsigned)cfg[C_DESCANSO] && (reg.viagem - cfg[C_DESCANSO]) % 30 < 5;
    case A_OLEO:
      return oleoFaltamHoras() <= 0 || (relogio == RELOGIO_OK && salvo.oleoDia && oleoFaltamDias() <= 0);
  }
  return false;
}

void verificaAvisos() { // uma vez por segundo
  for (uint8_t a = 0; a < N_AVISOS; a++) {
    uint8_t bit = 1 << a;
    if (!condicao(a)) {
      contaAviso[a] = 0;
      avisosAtivos &= ~bit;
      avisosNovos &= ~bit;
      continue;
    }
    if (avisosAtivos & bit) continue;
    if (++contaAviso[a] >= pgm_read_byte(&AVISOS[a].segundos)) {
      avisosAtivos |= bit;
      avisosNovos |= bit;
    }
  }
}

// ------------------------------------------------------------------- Telas

enum { T_PRINCIPAL, T_TEMPERATURA, T_BATERIA, T_VIAGEM, T_CRONOMETRO, T_OLEO, T_SISTEMA, N_TELAS };
uint8_t telaAtual = T_PRINCIPAL;
uint32_t ultimoToque = 0;

void telaPrincipal() {
  static const char DIAS[] PROGMEM = "SabDomSegTerQuaQuiSex"; // 01/01/2000 foi sábado
  if (relogio == RELOGIO_AUSENTE) {
    ESCREVE(0, 0, "Sem relogio");
    grande(0, 10); grande(4, 10); grande(8, 10); grande(12, 10);
  } else {
    char d[4] = "";
    memcpy_P(d, DIAS + diasDesde2000(agora) % 7 * 3, 3);
    ESCREVE(0, 0, "%s %02d/%02d/%02d", d, agora.dia, agora.mes, agora.ano);
    grande(0, agora.hora / 10);
    grande(4, agora.hora % 10);
    grande(8, agora.minuto / 10);
    grande(12, agora.minuto % 10);
    if (agora.segundo % 2 == 0) tela[1][7] = tela[2][7] = '.';
  }
  escreveTensao(0, 15, tensao);

  // Rodapé: temperaturas, alternando com os avisos ativos.
  static uint8_t passo;
  static uint32_t troca;
  if (millis() - troca >= 3000) {
    troca = millis();
    do passo = (passo + 1) % (N_AVISOS + 1);
    while (passo && !(avisosAtivos & (1 << (passo - 1))));
  }
  if (passo && (avisosAtivos & (1 << (passo - 1)))) {
    centraliza(3, AVISOS[passo - 1].titulo);
  } else {
    ESCREVE(3, 0, "Ext");
    escreveTemp(3, 3, tempExterna());
    ESCREVE(3, 11, "Int");
    escreveTemp(3, 14, tempInterna());
  }
}

void escreveGraus(uint8_t l, uint8_t c, int t) { // 3 colunas, sem decimal
  if (t == SEM_TEMP) ESCREVE(l, c, " --");
  else ESCREVE(l, c, "%3d", (t + (t < 0 ? -5 : 5)) / 10);
}

void linhaTemperatura(uint8_t l, uint8_t sensor) {
  escreveTemp(l, 7, temperatura[sensor]);
  tela[l][12] = ' '; // sem o símbolo de grau
  escreveGraus(l, 13, reg.minima[sensor]);
  escreveGraus(l, 17, reg.maxima[sensor]);
}

void telaTemperatura() {
  ESCREVE(0, 0, "TEMPERATURA");
  ESCREVE(1, 7, "Agora Min Max");
  ESCREVE(2, 0, "Dentro");
  linhaTemperatura(2, !sensorExterno());
  ESCREVE(3, 0, "Fora");
  linhaTemperatura(3, sensorExterno());
}

void telaBateria() {
  ESCREVE(0, 0, "Bateria");
  escreveTensao(0, 15, tensao);
  if (!temTensao()) { ESCREVE(2, 0, "Sem leitura em A0"); return; }
  int cheio = constrain((tensao - 1100) / 20, 0, 20); // 11 a 15 V
  for (uint8_t c = 0; c < 20; c++) tela[1][c] = c < cheio ? 255 : 4;
  centraliza(2, tensao > V_SOBRECARGA ? PSTR("Tensao alta") :
                motorLigado ? PSTR("Carregando") :
                tensao >= 1240 ? PSTR("Carga boa") :
                tensao >= V_BATERIA_BAIXA ? PSTR("Carga media") : PSTR("Carga baixa"));
  ESCREVE(3, 0, "Partida");
  if (tensaoPartida) {
    escreveTensao(3, 8, tensaoPartida);
    ESCREVE(3, 14, "%S", tensaoPartida >= 1050 ? PSTR("boa") : tensaoPartida >= 960 ? PSTR("media") : PSTR("fraca"));
  } else ESCREVE(3, 8, "--.-V");
}

void telaViagem() {
  ESCREVE(0, 0, "Viagem");
  ESCREVE(0, 14, "%3uh%02u", reg.viagem / 60, reg.viagem % 60);
  int falta = cfg[C_DESCANSO] - (int)reg.viagem;
  if (falta > 0) ESCREVE(1, 0, "Descanso em%6dh%02d", falta / 60, falta % 60);
  else ESCREVE(1, 0, "Faca uma pausa!");
  ESCREVE(2, 0, "Motor total%8luh", reg.horimetro / 60);
  ESCREVE(3, 0, "Segure \x7F para zerar");
}

void telaCronometro() {
  uint32_t t = cronometro() / 100; // décimos
  uint16_t s = t / 10 % 3600;
  ESCREVE(0, 0, "Cronometro");
  if (t >= 36000) ESCREVE(0, 15, "%3luh", t / 36000);
  grande(1, s / 600);
  grande(5, s / 60 % 10);
  grande(9, s % 60 / 10);
  grande(13, s % 10);
  tela[1][8] = tela[2][8] = '.';
  ESCREVE(2, 16, ".%d", (int)(t % 10));
  ESCREVE(3, 0, "OK:%S", cronoRodando ? PSTR("para") : PSTR("inicia"));
  if (t && !cronoRodando) ESCREVE(3, 12, "\x7F:zera");
}

void telaOleo() {
  ESCREVE(0, 0, "Troca de oleo");
  ESCREVE(1, 0, "Faltam %4ldh de motor", oleoFaltamHoras());
  if (salvo.oleoDia) ESCREVE(2, 0, "ou     %4ld dias", oleoFaltamDias());
  ESCREVE(3, 0, "Trocou? Segure \x7F");
}

void telaSistema() {
  ESCREVE(0, 0, "Sistema");
  ESCREVE(1, 0, "Relogio %S", relogio == RELOGIO_OK ? PSTR("ok") :
                relogio == RELOGIO_AUSENTE ? PSTR("nao achado") : PSTR("sem hora"));
  ESCREVE(2, 0, "Sensor 1 %S  2 %S", temperatura[0] == SEM_TEMP ? PSTR("--") : PSTR("ok"),
                temperatura[1] == SEM_TEMP ? PSTR("--") : PSTR("ok"));
  ESCREVE(3, 0, "Bat ");
  escreveTensao(3, 4, tensao);
  ESCREVE(3, 10, "Farol %S", tensaoFarol > V_FAROL ? PSTR("on") : PSTR("off"));
}

void relogioNoMenu() {
  cfg[C_HORA] = agora.hora;
  cfg[C_MINUTO] = agora.minuto;
  cfg[C_DIA] = agora.dia;
  cfg[C_MES] = agora.mes;
  cfg[C_ANO] = 2000 + agora.ano;
}

void telaMenu() {
  Item i;
  memcpy_P(&i, &ITENS[itemMenu], sizeof(i));
  if (!editando) relogioNoMenu();
  ESCREVE(0, 0, "Ajustes");
  ESCREVE(0, 15, "%2d/%d", itemMenu + 1, N_CONFIG);
  ESCREVE(1, 0, "%s", i.nome);
  int v = cfg[itemMenu];
  if (editando) ESCREVE(2, 0, "\x7F\x7E"); // setas para a esquerda e a direita
  if (i.maximo == 1) ESCREVE(2, 3, "%S", v ? PSTR("Sim") : PSTR("Nao"));
  else ESCREVE(2, 3, "%d %s", v, i.unidade);
  if (itemMenu == C_CALIBRA) escreveTensao(2, 15, tensao);
  if (itemMenu == C_TROCA) { ESCREVE(2, 10, "Ext"); escreveTemp(2, 13, tempExterna()); }
  if (editando) ESCREVE(3, 0, "OK:grava segure:canc");
  else ESCREVE(3, 0, "OK:muda  segure:sai");
}

void desenha() {
  memset(tela, ' ', sizeof(tela));
  if (popup == ABERTURA) {
    centraliza(1, PSTR("C O R S A"));
    centraliza(2, agora.hora >= 18 || agora.hora < 5 ? PSTR("Boa noite") :
                  agora.hora >= 12 ? PSTR("Boa tarde") : PSTR("Bom dia"));
  } else if (popup != NENHUM) {
    memset(tela[0], 255, 20);
    memset(tela[3], 255, 20);
    centraliza(1, AVISOS[popup].titulo);
    centraliza(2, AVISOS[popup].detalhe);
  } else if (noMenu) telaMenu();
  else switch (telaAtual) {
    case T_PRINCIPAL:   telaPrincipal(); break;
    case T_TEMPERATURA: telaTemperatura(); break;
    case T_BATERIA:     telaBateria(); break;
    case T_VIAGEM:      telaViagem(); break;
    case T_CRONOMETRO:  telaCronometro(); break;
    case T_OLEO:        telaOleo(); break;
    case T_SISTEMA:     telaSistema(); break;
  }
}

// ------------------------------------------------------------------ Botões

int valorAntes; // para cancelar a edição

void gravaItem() {
  if (itemMenu <= C_ANO) { // muda só esse campo do relógio
    Hora h = agora;
    if (itemMenu == C_HORA) h.hora = cfg[C_HORA];
    if (itemMenu == C_MINUTO) { h.minuto = cfg[C_MINUTO]; h.segundo = 0; }
    if (itemMenu == C_DIA) h.dia = cfg[C_DIA];
    if (itemMenu == C_MES) h.mes = cfg[C_MES];
    if (itemMenu == C_ANO) h.ano = cfg[C_ANO] - 2000;
    h.dia = min(h.dia, diasNoMes(h.mes, h.ano));
    gravaRelogio(h);
    leAgora();
    horaSuspeita = false;
  } else gravaSalvo();
  editando = false;
}

void ajusta(int sentido) {
  Item i;
  memcpy_P(&i, &ITENS[itemMenu], sizeof(i));
  int v = cfg[itemMenu] + sentido * i.passo;
  if (itemMenu <= C_MES || i.maximo == 1) { // dá a volta
    if (v > i.maximo) v = i.minimo;
    if (v < i.minimo) v = i.maximo;
  }
  cfg[itemMenu] = constrain(v, i.minimo, i.maximo);
}

void botoesMenu(Evento anterior, Evento ok, Evento proximo) {
  int sentido = (proximo != NADA) - (anterior != NADA);
  if (sentido) {
    if (editando) ajusta(sentido);
    else itemMenu = (itemMenu + N_CONFIG + sentido) % N_CONFIG;
  }
  if (ok == CLIQUE) {
    if (editando) { gravaItem(); bipe(60); }
    else { editando = true; valorAntes = cfg[itemMenu]; }
  }
  bool esqueceu = millis() - ultimoToque > 20000;
  if (ok == LONGO || esqueceu) {
    if (!editando || esqueceu) noMenu = false;
    if (editando) cfg[itemMenu] = valorAntes;
    editando = false;
    bipe(60);
  }
}

void zeraTela() {
  switch (telaAtual) {
    case T_TEMPERATURA:
      for (uint8_t i = 0; i < 2; i++) reg.minima[i] = reg.maxima[i] = temperatura[i];
      break;
    case T_VIAGEM:
      reg.viagem = 0;
      segundosViagem = 0;
      break;
    case T_CRONOMETRO:
      cronoRodando = false;
      cronoSoma = 0;
      break;
    case T_OLEO:
      salvo.oleoHorimetro = reg.horimetro;
      salvo.oleoDia = relogio == RELOGIO_OK ? diasDesde2000(agora) : 0;
      gravaSalvo();
      break;
    default: return;
  }
  gravaRegistro();
  bipe(300);
}

void trataBotoes() {
  Evento anterior = bAnterior.le(), ok = bOk.le(), proximo = bProximo.le();
  bool algum = bAnterior.apertado || bOk.apertado || bProximo.apertado;
  if (algum || anterior || ok || proximo) ultimoToque = millis();

  static bool engole = false; // o toque que acende a luz ou fecha um aviso não faz mais nada
  if (engole) { if (!algum) engole = false; return; }
  if (algum && (luzApagada || temAviso())) {
    if (luzApagada) iniciaLcd(); // de quebra, conserta tela embaralhada por ruído
    luzApagada = false;
    if (temAviso()) popup = NENHUM;
    engole = true;
    return;
  }

  if (noMenu) { botoesMenu(anterior, ok, proximo); return; }

  if (anterior == CLIQUE) telaAtual = (telaAtual + N_TELAS - 1) % N_TELAS;
  if (proximo == CLIQUE) telaAtual = (telaAtual + 1) % N_TELAS;
  if (ok == CLIQUE) {
    if (telaAtual == T_CRONOMETRO) {
      cronoSoma = cronometro();
      cronoInicio = millis();
      cronoRodando = !cronoRodando;
    } else telaAtual = T_PRINCIPAL;
  }
  if (anterior == LONGO) zeraTela();
  if (proximo == LONGO) { luzApagada = true; engole = true; }
  if (ok == LONGO) { noMenu = true; itemMenu = 0; bipe(60); }
}

// ------------------------------------------------------- Rotinas periódicas

void leAgora() {
  static uint8_t falhas = 0;
  EstadoRelogio r = leRelogio(agora);
  if (r == RELOGIO_OK) falhas = 0;
  else if (relogio == RELOGIO_OK && ++falhas < 5) return; // tolera ruído passageiro
  relogio = r;
}

void acompanhaMotor() { // a cada nova tensaoRapida
  static uint8_t acima = 0;
  if (tensaoRapida < V_SEM_DIVISOR) return;
  if (!jaCarregou) menorTensao = min(menorTensao, tensaoRapida);
  if (motorLigado) {
    if (tensao < V_MOTOR_PARADO) { motorLigado = false; acima = 0; }
    return;
  }
  acima = tensaoRapida >= V_MOTOR_LIGADO ? acima + 1 : 0;
  if (acima < 60) return; // uns 2 s
  motorLigado = true;
  if (!jaCarregou) {
    jaCarregou = true;
    if (menorTensao < 1220) tensaoPartida = menorTensao; // senão, ligou já com o motor girando
    iniciaLcd(); // a partida é quando o display mais embaralha
  }
}

void cadaSegundo() {
  uint16_t ontem = diasDesde2000(agora);
  leAgora();
  if (++segundosViagem >= 60) { segundosViagem = 0; reg.viagem++; }
  if ((motorLigado || !temTensao()) && ++segundosMotor >= 60) { segundosMotor = 0; reg.horimetro++; }

  if (relogio == RELOGIO_OK) {
    if (diasDesde2000(agora) != ontem) zeraMinMax();
    if (!salvo.oleoDia) { salvo.oleoDia = diasDesde2000(agora); gravaSalvo(); }
    reg.minuto = minutosDesde2000(agora);
  }
  for (uint8_t i = 0; i < 2; i++) {
    int t = temperatura[i];
    if (t == SEM_TEMP) continue;
    if (reg.minima[i] == SEM_TEMP || t < reg.minima[i]) reg.minima[i] = t;
    if (reg.maxima[i] == SEM_TEMP || t > reg.maxima[i]) reg.maxima[i] = t;
  }
  if (++segundosGravacao >= 60) { segundosGravacao = 0; gravaRegistro(); }
  if (enderecosMudaram && !noMenu) { enderecosMudaram = false; gravaSalvo(); }
  verificaAvisos();
  if (!lcdOk || !lcdResponde()) iniciaLcd();
}

void setup() {
  pinMode(PINO_BRILHO, OUTPUT);
  pinMode(PINO_BUZZER, OUTPUT);
  bAnterior.inicia(PINO_ANTERIOR);
  bOk.inicia(PINO_OK);
  bProximo.inicia(PINO_PROXIMO);
  analogReference(INTERNAL);
  Wire.begin();
  Wire.setWireTimeout(5000, true);
  carregaSalvo();
  carregaRegistro();
  iniciaLcd();

  relogio = leRelogio(agora);
  if (relogio == RELOGIO_SEM_HORA) {
    gravaRelogio(horaDaCompilacao());
    relogio = leRelogio(agora);
    horaSuspeita = true;
  }
  if (relogio == RELOGIO_OK) {
    uint32_t m = minutosDesde2000(agora);
    if (m < reg.minuto || m - reg.minuto > PAUSA_ZERA_VIAGEM) reg.viagem = 0;
    if (m / 1440 != reg.minuto / 1440) zeraMinMax();
  } else reg.viagem = 0;

  procuraSensores();
  popupInicio = millis();
}

void loop() {
  static uint32_t segundo, quadro;
  if (atualizaTensao(cfg[C_CALIBRA])) acompanhaMotor();
  atualizaTemperaturas();
  trataBotoes();
  if (millis() - segundo >= 1000) { segundo += 1000; cadaSegundo(); }

  if (popup != NENHUM && millis() - popupInicio >= (popup == ABERTURA ? 2000UL : 5000UL)) popup = NENHUM;
  if (popup < N_AVISOS && !(avisosAtivos & (1 << popup))) popup = NENHUM;
  if (popup == NENHUM && avisosNovos && !noMenu) {
    popup = 0;
    while (!(avisosNovos & (1 << popup))) popup++;
    avisosNovos &= ~(1 << popup);
    popupInicio = millis();
    bipe(400);
  }

  if (millis() - quadro >= 100) {
    quadro = millis();
    aplicaBrilho();
    desenha();
    enviaTela();
  }
}
