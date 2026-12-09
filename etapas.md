# Etapas de Aferição e Integração — Unidade Esteira Seletora (ES-02)

Registro das etapas de bancada concluídas até o firmware definitivo de produção em **`codigos/esteira_seletora/esteira_seletora.ino`** (derivado do legado `codigos/esteira/esteira.ino`). Todos os sketches de teste (`01` a `04`) foram atualizados para já iniciarem com os **valores padrão finais** validados fisicamente.

> **Hardware e Pinout Final (Arduino UNO — `115200 bps`, `NL` ou `CR+NL`):**
> - **Potência 24 V:** Fonte chaveada **`ASTRALED FA-6041`** (`24 V CC · 2,5 A · 100 W`) → **`Módulo Ponte H L298N`** (**jumper `5V-EN` removido**, lógica `5V` vinda do Arduino UNO, `GND` comum) → **`ENA=D11`** (PWM), **`IN1=D12`**, **`IN2=D13`** (`PWM` padrão de produção `255`).
> - **Sensor de Cor (`AT-101` — `TCS34725`):** I²C hardware (`Wire.h`, `50 kHz`) em **`SDA`/`SCL`** (`A4`/`A5`).
> - **4 Sensores IR (`E18-D80NK`, potenciômetros traseiros ajustados fisicamente, `DEBOUNCE=50 ms`):** `D5`=Entrada/Cor (`ZT-101`), `D6`=Estágio 1 **Verde** (`ZT-102A`), `D7`=Estágio 2 **Azul** (`ZT-102B`), `D8`=Estágio 3 **Vermelho Desbotado** (`ZT-102C`).
> - **3 Servomotores (`MG90S`):** `D4`=Estágio 1 **Verde** (`ZV-102A`), `D3`=Estágio 2 **Azul** (`ZV-102B`), `D2`=Estágio 3 **Vermelho Desbotado** (`ZV-102C`) — rampa `0° → 60°` em `1500 ms` + `2200 ms` → `0°`.

---

## Etapa 1 — Sensor de Cor e Calibração (`01_teste_sensor_cor`) — Concluída

**Projeto:** `codigos/01_teste_sensor_cor/01_teste_sensor_cor.ino`

### Resultados validados (agora valores padrão)
- Migração definitiva para **I²C em hardware (`Wire.h`, `50 kHz`)** em `SDA`/`SCL` (`A4`/`A5`), `ATIME = 0xD5` (~100 ms), `AGAIN = 0x02` (`16×`), com filtro óptico `leituraRGBCValida`, disparo de amostra fresca (`tcsAmostraNova`) e mediana de 7 amostras na calibração.
- **3 cores ativas** (Branco desabilitado), classificadas no espaço **log-ratio** $(\ln(r/g), \ln(b/g))$ com `TOLERANCIA_COR = 0.15` e `MARGEM_MINIMA = 0.03`:
  - **`1 = AZUL`** → `norm=(0.3247, 0.3424, 0.3330)`, `cMin=1118` → Estágio 2 (`IR D7` / `Servo D3`)
  - **`2 = VERDE`** → `norm=(0.3648, 0.3630, 0.2722)`, `cMin=952` → Estágio 1 (`IR D6` / `Servo D4`)
  - **`3 = VERM.DESB`** → `norm=(0.4512, 0.3004, 0.2485)`, `cMin=976` → Estágio 3 (`IR D8` / `Servo D2`)
- **EEPROM v5** compartilhada com `esteira_seletora.ino` / `esteira.ino` (com migração automática da v4) e backup em `codigos/esteira_seletora/calibracao.txt`.

---

## Etapa 2 — Sensores Infravermelhos (`02_teste_infravermelhos`) — Concluída

**Projeto:** `codigos/02_teste_infravermelhos/02_teste_infravermelhos.ino`

### Resultados validados (agora valores padrão)
- **Mudança física realizada:** ajuste fino nos **potenciômetros (trimpots traseiros)** dos 4 sensores `E18-D80NK` para detectar exclusivamente a passagem das caixas sobre a correia sem falsos disparos.
- **`GND` comum validado** entre o Arduino UNO, o barramento 5 V dos sensores/servos, a Ponte H `L298N` e a fonte 24 V `ASTRALED FA-6041` (eliminando quedas aleatórias dos IRs e disparos indevidos de servos).
- Mapeamento físico final confirmado: `D5` (Entrada/Cor), `D6` (E1 — Verde), `D7` (E2 — Azul), `D8` (E3 — Vermelho Desbotado) com **`DEBOUNCE_MS = 50 ms`**.

---

## Etapa 3 — Teste Isolado dos Servomotores (`03_teste_servos`) — Concluída

**Projeto:** `codigos/03_teste_servos/03_teste_servos.ino`

### Resultados validados (agora valores padrão)
- Realocação dos 3 micro servos `MG90S` para os pinos **`D4` (E1 — Verde)**, **`D3` (E2 — Azul)** e **`D2` (E3 — Vermelho Desbotado)**, liberando `D11/D12/D13` para a Ponte H `L298N`.
- Posição de repouso definitiva: **`0°`** (`ANG_ORIGEM = 0`).
- Posição ativa de desvio definitiva: **`60°`** (`ANG_ATIVO = 60`), com comando `RAMPA` incorporado ao teste para reproduzir o ciclo final (`0° → 60°` em `1500 ms` + `2200 ms` → `0°`).

---

## Etapa 4 — Melhoria de Ejeção na Esteira (`04_melhoria_servos`) — Concluída

**Projeto:** `codigos/04_melhoria_servos/04_melhoria_servos.ino` (+ `melhorias_servos.md`)

### Resultados validados (agora valores padrão)
- Substituição do acionamento anterior pela **Ponte H L298N** (`ENA=D11`, `IN1=D12`, `IN2=D13`) alimentada em **24 V CC** pela fonte **`ASTRALED FA-6041`** (`PWM = 180`), com jumper `5V-EN` removido e lógica `5V` vinda do Arduino UNO.
- Solução mecânica/software para o deslizamento lento das caixas de papel na haste: **`MODO:4` (Rampa Suave)** definido como padrão final — movimento progressivo linear de **`0° → 60°` em `1500 ms`** seguido de permanência de **`2200 ms`** em `60°` e retorno a **`0°`**.

---

## Etapa 5 — Firmware Final de Produção (`esteira_seletora/esteira_seletora.ino`) — Concluída

**Projeto final de produção:** `codigos/esteira_seletora/esteira_seletora.ino`  
**Projeto legado (referência de bancada):** `codigos/esteira/esteira.ino`

### Operação no Monitor Serial (`115200 bps`) e Auto-Start (5 s)
- Inicia com o motor parado (`STOP`) e os 3 servos em `0°`, carregando a **EEPROM v5** e validando o `TCS34725` no boot.
- **Auto-start em 5 s:** caso o usuário não envie nenhuma mensagem na porta Serial em `5 s`, a esteira **ativa automaticamente no modo default** (`PWM = 255` / valor salvo na EEPROM) sem necessidade de comando manual. Qualquer comando enviado antes dos 5 s cancela o auto-start.
- Comandos principais:
  - `START` / `STOP` — liga e desliga a esteira via Ponte H L298N (`D11`/`D12`/`D13`);
  - `PWM <0..255>` (ou valor direto `0..255`, padrão `255`) — regula a velocidade;
  - `SV <4|3|2> <0..180>` — testa manualmente qualquer um dos 3 servos;
  - `L` / `M` — leitura única ou monitor contínuo de cor (`TCS34725`);
  - `C` (`1`..`3`, `L`, `S`, `SAIR`) — recalibração das 3 cores com salvamento na EEPROM v5;
  - `SALVAR` / `H` — gravação em EEPROM e exibição do menu.
