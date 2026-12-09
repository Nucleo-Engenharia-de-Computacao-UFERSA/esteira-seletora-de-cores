# Códigos do Projeto — Unidade Esteira Seletora (ES-02)

Todos os códigos do projeto não utilizam bibliotecas externas (apenas `Wire.h`, `Servo.h` e `EEPROM.h` nativas da Arduino IDE), operam a **`115200 bps`** no Monitor Serial e estão sincronizados com a **versão final de produção em `esteira_seletora/esteira_seletora.ino`** (derivada do legado `esteira/esteira.ino`).

## Hardware de Potência e Pinout Final (Arduino UNO)

- **Fonte 24 V CC:** **`ASTRALED FA-6041`** (`100–240 V CA` → `24 V CC · 2,5 A · 100 W`) alimentando o borne `12V / VMS` da Ponte H `L298N`.
- **Driver do Motor:** **`Módulo Ponte H Dupla L298N`** com **jumper regulador `5V-EN` REMOVIDO (desligado)** para operação segura em 24 V CC; borne **`5V (Vlogic)`** alimentado pelo pino **`5V` do Arduino UNO**; `GND` interligado em terra comum com a fonte 24 V, a fonte 5 V dos sensores/servos e o Arduino UNO.
- **Sensores IR (`E18-D80NK`):** potenciômetros (trimpots traseiros) ajustados fisicamente para a geometria das caixas na esteira (`DEBOUNCE_MS = 50 ms`).

| Pino (Arduino UNO) | Tag | Componente | Função / Parâmetro Padrão Final |
| :--- | :--- | :--- | :--- |
| `5V` / `GND` | `UY-100` | Ponte H `L298N` (`5V-EN` removido) | Alimentação lógica `5V (Vlogic)` e `GND` comum |
| **`SDA`** (`A4`) | `AT-101` | `TCS34725` | `SDA` (I²C hardware `Wire.h`, `50 kHz`, `0x29`) |
| **`SCL`** (`A5`) | `AT-101` | `TCS34725` | `SCL` (I²C hardware `Wire.h`, `50 kHz`, `16×`, `100 ms`) |
| **`D2`** | `ZV-102C` | Servo 3 — Estágio 3 **Verm.Desb.** (`MG90S`) | `0° → 60°` (rampa `1500 ms` + segura `2200 ms` → `0°`) |
| **`D3`** | `ZV-102B` | Servo 2 — Estágio 2 **Azul** (`MG90S`) | `0° → 60°` (rampa `1500 ms` + segura `2200 ms` → `0°`) |
| **`D4`** | `ZV-102A` | Servo 1 — Estágio 1 **Verde** (`MG90S`) | `0° → 60°` (rampa `1500 ms` + segura `2200 ms` → `0°`) |
| **`D5`** | `ZT-101` | IR 1 — Entrada / Posição do Sensor de Cor | `INPUT_PULLUP` (ativo `LOW`, debounce `50 ms`) |
| **`D6`** | `ZT-102A` | IR 2 — Estágio 1 (**Verde**) | `INPUT_PULLUP` (ativo `LOW`, debounce `50 ms`) |
| **`D7`** | `ZT-102B` | IR 3 — Estágio 2 (**Azul**) | `INPUT_PULLUP` (ativo `LOW`, debounce `50 ms`) |
| **`D8`** | `ZT-102C` | IR 4 — Estágio 3 (**Vermelho Desbotado**) | `INPUT_PULLUP` (ativo `LOW`, debounce `50 ms`) |
| **`D11`** (PWM) | `UY-100` / `M` | Ponte H `L298N` — `ENA` (sem jumper) | PWM motor 24 V (`Timer2`, padrão `255/255`) |
| **`D12`** | `UY-100` / `M` | Ponte H `L298N` — `IN1` | Direção / habilitação (`HIGH` ligado, `LOW` parado) |
| **`D13`** | `UY-100` / `M` | Ponte H `L298N` — `IN2` | Direção (`LOW` — sentido único / parada livre) |

## Pastas em `codigos/`

1. **`esteira_seletora/` (Versão Final de Produção)** — `esteira_seletora.ino`: firmware definitivo de produção com todas as configurações validadas do legado (`L298N D11/D12/D13`, `PWM` padrão `255`, `TCS34725` log-ratio, 4 IRs `D5–D8`, 3 servos `D4/D3/D2` com rampa `0°→60°` em `1500 ms` + `2200 ms`, calibração `C` e **EEPROM v5**) + **auto-start em 5 s** no modo default se não houver mensagem na Serial. Inclui `calibracao.txt` e `README.md`.
2. **`esteira/` (Legado)** — `esteira.ino`: versão legado original validada em bancada (sem auto-start de 5 s), mantida como referência histórica.
3. **`01_teste_sensor_cor/`** — Teste e calibração isolada do `TCS34725` (`SDA`/`SCL` + `IR D5`), já configurado com o classificador log-ratio (`TOLERANCIA_COR=0.15`, `MARGEM_MINIMA=0.03`), as 3 cores finais e **EEPROM v5** compatível com `esteira_seletora.ino`.
4. **`02_teste_infravermelhos/`** — Teste em tempo real isolado (`1..4`) ou simultâneo (`T`) dos 4 sensores `E18-D80NK` (`D5` Entrada, `D6` Verde, `D7` Azul, `D8` Vermelho) com `DEBOUNCE_MS = 50 ms`.
5. **`03_teste_servos/`** — Teste isolado 1 por vez dos 3 servos `MG90S` (`D4`, `D3`, `D2`), com descanso padrão `0°`, alvo `+60°`, tempo `2200 ms` e comando `RAMPA` reproduzindo o perfil final (`1500 ms` + `2200 ms`).
6. **`04_melhoria_servos/`** — Bancada de ajuste de ejeção com Ponte H `L298N` (`D11/D12/D13`), IRs (`D6–D8`) e servos (`D4/D3/D2`), já iniciando no **`MODO:4` (Rampa Suave `0° → 60°`, `1500 ms` + `2200 ms`)** validado no código final + registro em `melhorias_servos.md`.
