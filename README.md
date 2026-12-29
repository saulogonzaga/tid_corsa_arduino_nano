# TID para Corsa com Arduino Nano

Substitui o display original por um LCD 20x4 com relógio, temperaturas, tensão da bateria, tempo de viagem e avisos.

Para ver funcionando antes de montar, abra `simulador/simulador.html` no navegador: ele roda este mesmo programa num Nano emulado. O programa ainda **não foi testado em um Nano real nem no carro**. Comece pela bancada.

## Telas

◀ e ▶ passam de uma para a outra.

| Tela | Mostra |
|---|---|
| Principal | Data, hora grande, tensão, temperaturas externa e interna |
| Temperatura | Dentro e fora do carro: agora, mínima e máxima do dia |
| Bateria | Tensão, barra, estado da carga e a menor tensão durante a partida |
| Viagem | Tempo rodando, quanto falta para o descanso, horas totais de motor |
| Cronômetro | Minutos, segundos e décimos. Continua contando em outra tela; perde a contagem ao desligar a chave |
| Óleo | Horas de motor e dias até a próxima troca |
| Sistema | O que está respondendo; útil na montagem |

**Avisos na tela, com bipe:** bateria fraca, alternador sem carregar, tensão alta demais, risco de gelo (3 °C), descanso a cada 2 h, óleo vencido e relógio sem hora.

**Botões**

| Botão | Toque rápido | Segurar 1 segundo |
|---|---|---|
| ◀ | Tela anterior | Zera a tela atual (mínimas e máximas, viagem, cronômetro) ou marca a troca de óleo como feita hoje |
| ▶ | Próxima tela | Apaga a luz do display; qualquer botão acende de novo |
| OK | Volta ao relógio. No cronômetro, inicia e para | Abre os ajustes. Dentro deles, cancela ou sai |

- **Nos ajustes:** ◀ e ▶ escolhem o item, OK abre para mudar, ◀ e ▶ mudam o valor e OK grava. Sem toque por 20 s, o menu fecha sem gravar a mudança aberta.
- **Brilho:** fica nos ajustes, em "Brilho de dia" e "Brilho de noite".
- **Luz apagada:** um aviso acende a luz enquanto está na tela.
- **Display embaralhado:** apague e acenda a luz; isso reinicia o display.

Uma parada de até 15 min continua a mesma viagem. Mais que isso conta como descanso e começa outra.

## Suas peças

O programa serve para as peças compradas, sem mudança no código:

- **Nano USB-C, ATmega328P.** Se o computador não reconhecer a placa, instale o driver CH340, comum nos clones.
- **Display 20x4 azul com I2C soldado** (4 pinos: GND, VCC, SDA, SCL). O programa acha o endereço sozinho.
- **Relógio DS3231.** O modelo vendido para Raspberry Pi costuma ser uma plaquinha de 5 furos; veja "Relógio" abaixo.
- **Dois sensores DS18B20 à prova d'água.** Confira o comprimento do cabo: o externo vai até o para-choque e pode precisar de emenda soldada e isolada.
- **Regulador fixo de 5 V com saída USB.** Não precisa de ajuste, mas os modelos comuns desse tipo aceitam só até 23 ou 24 V na entrada. Confira esse limite no anúncio. A proteção abaixo foi escolhida por causa dele.
- **Botões** de pressão, que voltam ao soltar. Chave que fica travada não serve.

**Falta comprar (poucos reais):** fusível de 1 A com porta-fusível, diodo 1N5819, TVS P6KE18A, um cabo USB velho para cortar, capacitor 470 µF/35 V, dois de 100 nF, resistores 4,7 kΩ, 100 kΩ e 5,6 kΩ. Opcionais: buzzer; para o brilho, transistor BC327 e resistor 1 kΩ; para o farol, mais um resistor de 100 kΩ e um de 5,6 kΩ.

## Ligações

| Nano | Vai para |
|---|---|
| A4 | SDA do display e do relógio (letra D na plaquinha de 5 furos) |
| A5 | SCL do display e do relógio (letra C na plaquinha de 5 furos) |
| D4 | Fio de dados dos dois DS18B20, com 4,7 kΩ entre esse fio e o 5 V |
| D5, D6, D7 | Botões ◀, OK e ▶; o outro lado de cada botão no GND |
| A0 | Ponto do meio do divisor de tensão, com 100 nF para o GND |
| 5V e GND | Saída USB do regulador, pelo cabo cortado, junto com display, relógio e sensores |
| D8 | Buzzer (opcional) |
| D9 | Brilho (opcional, veja abaixo) |
| A1 | Farol (opcional, veja abaixo) |
| D2, D3 | Livres, reservados para velocidade e consumo |

### Alimentação

```
12 V pós-chave ── fusível 1 A ──┬────────┬──── diodo ──┬── regulador ── 5 V ── pino 5V do Nano
                                │        │     (─▷|─)  │
                               TVS     100 kΩ        470 µF
                                │        ├── A0        │
                                │      5,6 kΩ          │
GND do carro ───────────────────┴────────┴─────────────┴── GND de tudo
```

- O lado com a faixa do TVS vai para o positivo. O lado com a faixa do diodo aponta para o regulador.
- **Entrada do regulador:** nos furos ou bornes + e −. Esses módulos em geral não têm proteção contra inversão, então confira a polaridade.
- **Saída do regulador:** corte um cabo USB e use só os fios de 5 V e GND (em geral vermelho e preto), isolando os outros dois. **Antes de ligar o Nano, confirme com o multímetro qual fio é o positivo e se há cerca de 5 V (4,75 a 5,25 V).**
- Ligue os 5 V no pino **5V** do Nano, não no VIN. Para gravar o programa, desligue antes o regulador: nunca use os dois ao mesmo tempo.
- **O TVS tem de ser o P6KE18A.** Ele limita os picos a cerca de 25 V. O P6KE24A só limita em 33 V, demais para este regulador. Mesmo assim a margem é pequena: um pico forte, como o de um cabo de bateria solto com o motor ligado, ainda pode queimar o módulo. Um módulo LM2596HV, que aceita tensão bem maior, ajustado para 5,0 V antes de ligar o Nano, é a troca mais segura.
- Use o 1N5819, que perde menos tensão que o 1N4007. O regulador precisa de uns 6 V na entrada, e a bateria pode chegar perto disso na partida. Se o Nano reiniciar ao dar a partida, é essa a causa provável.
- Pegue 12 V **pós-chave**, assim nada consome bateria com o carro desligado. Escolha um fio que continue com 12 V durante a partida (linha de ignição). A linha do rádio costuma cortar nessa hora, e aí a tela Bateria não mede a partida.

### Relógio

Veja qual das duas placas você recebeu e siga as letras impressas nela:

- **Pequena, com 5 furos (+, D, C, NC, −)**, a mais comum para Raspberry Pi: + no 5 V, D no A4, C no A5, − no GND e NC sem ligação. A pilha costuma ser soldada, não recarregável e sem circuito de carga, então não há nada a retirar. Ela dura alguns anos; quando acabar, o TID avisa que o relógio está sem hora.
- **Maior, azul, com 6 pinos (32K, SQW, SCL, SDA, VCC, GND) e pilha removível** (ZS-042): VCC no 5 V, SDA no A4 e SCL no A5. Muitas têm um circuito que tenta **carregar** a pilha. A CR2032 comum não é recarregável e pode estufar ou vazar. Se for usar CR2032, retire antes o resistor de 200 Ω ou o diodo que ficam ao lado do conector da pilha.

### Opcionais

- **Brilho gradual:** retire o jumper da plaquinha I2C. Um dos dois pinos dele tem 5 V; o outro alimenta a luz. No BC327: emissor no 5 V, coletor no pino da luz, base no D9 através de 1 kΩ. Sem isso a luz só liga e desliga.
- **Baixar a luz com o farol:** ligue um segundo divisor igual (100 kΩ e 5,6 kΩ) do fio de iluminação do painel ao A1 e ative "Noite pelo farol". Sem isso, a luz baixa pelo horário, das 18h às 6h. Se A1 ficar sem uso, ligue-o ao GND.

## Gravação do programa

1. Na Arduino IDE, abra `tid_corsa/tid_corsa.ino`.
2. Em Gerenciar Bibliotecas, instale **hd44780** (Bill Perry) e **OneWire** (Paul Stoffregen).
3. Em Ferramentas: Placa "Arduino Nano", Processador "ATmega328P". Se der erro ao gravar, tente "ATmega328P (Old Bootloader)", comum nos clones.
4. Grave. No primeiro uso, o relógio assume a data da gravação e pede para você conferir.

## Montagem

1. **Bancada, só com USB:** display, relógio, sensores e botões. A tela Sistema deve mostrar tudo "ok". Se o display acender sem letras, gire o potenciômetro azul atrás dele.
2. Segure um sensor na mão. Se os papéis estiverem trocados, ative "Inverter sensores" nos ajustes.
3. **Bancada, com fonte de 12 V:** monte a alimentação, meça os 5 V e só depois ligue o Nano. Em "Calibrar tensao", mude o número até a leitura bater com o multímetro.
4. **No carro:** desligue o negativo da bateria antes de mexer na fiação. Se o carro tiver airbag, não toque nos conectores amarelos.
5. Ache os fios no conector do TID com o multímetro: GND (continuidade com a lataria), pós-chave (12 V só com a chave ligada) e iluminação (tensão só com a lanterna acesa). **Não achei uma pinagem confiável para o Corsa 2010**, então não confie em cor de fio nem em tabela de internet sem medir.
6. Sensor externo atrás do para-choque dianteiro, longe do radiador e do escapamento. Passe o cabo por uma borracha já existente na parede corta-fogo.

**Meça o espaço antes:** a placa de um 20x4 comum tem cerca de 98 x 60 mm, provavelmente mais alta que o vão do TID. Talvez seja preciso uma moldura nova.

**Rádio original:** ele pode usar o TID para mostrar a estação ou pedir o código. Este projeto não mostra nada do rádio. Confira se ele funciona sem o TID e tenha o código à mão antes de desligar a bateria.

## Limites

- O programa não lê velocidade nem quilometragem. A troca de óleo é contada em horas de motor e meses; o padrão é 150 h ou 6 meses. Ajuste e siga o manual do carro.
- "Motor ligado" é deduzido da tensão (acima de 13,2 V).
- As faixas de bateria e o aviso de gelo são regras gerais, não diagnóstico.

## Para quem for mexer no código

- `tid_corsa/config.h`: pinos e limites. `hardware.h`: relógio, sensores, tensão e botões. `tid_corsa.ino`: telas, avisos, ajustes e memória.
- `simulador/emu.js` emula o Nano (avr8js) e as peças. Os testes rodam o `firmware.hex` real nele.

Depois de mudar o programa, a partir desta pasta:

```bash
pio run && cp .pio/build/nano/firmware.hex simulador/
```

```bash
cd simulador && npm install && npm test && npm run monta
```
