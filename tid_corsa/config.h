// Pinos e constantes da montagem. O resto se ajusta no menu do próprio TID.
#pragma once

// A4 (SDA) e A5 (SCL) são do barramento I2C: display e relógio.
// D2 e D3 ficam livres: são os pinos de interrupção para velocidade e injeção.
const uint8_t PINO_TEMP   = 4;   // os dois DS18B20 no mesmo fio
const uint8_t PINO_ANTERIOR = 5; // botões ligam o pino ao GND
const uint8_t PINO_OK       = 6;
const uint8_t PINO_PROXIMO  = 7;
const uint8_t PINO_BUZZER = 8;   // opcional
const uint8_t PINO_BRILHO = 9;   // opcional: PWM do backlight, via transistor PNP
const uint8_t PINO_BATERIA = A0; // divisor resistivo
const uint8_t PINO_FAROL   = A1; // opcional: divisor igual, no fio de iluminação

// Divisor: 12 V -- R1 -- pino -- R2 -- GND. O Nano mede com a referência
// interna de 1,1 V, então estes valores aceitam até uns 20 V.
const float R1 = 100000.0;
const float R2 = 5600.0;

// Tensões em centésimos de volt.
const int V_SEM_DIVISOR   = 500;   // abaixo disso, considera A0 desconectado
const int V_MOTOR_LIGADO  = 1320;
const int V_MOTOR_PARADO  = 1290;
const int V_BATERIA_BAIXA = 1180;
const int V_SOBRECARGA    = 1500;
const int V_FAROL         = 600;

const uint8_t PAUSA_ZERA_VIAGEM = 15; // minutos desligado que encerram a viagem
