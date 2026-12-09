# Esteira Seletora (ES-02) — Versão Final de Produção

Firmware definitivo de produção em [`esteira_seletora.ino`](esteira_seletora.ino) (zero bibliotecas externas; `115200 bps`), baseado integralmente nas configurações validadas em bancada no legado [`../esteira/esteira.ino`](../esteira/esteira.ino), acrescido de **acionamento automático em modo default após 5 segundos sem atividade na porta Serial**.

## Configuração Final de Produção
- **Auto-start (5 s):** ao ligar o Arduino UNO, aguarda até `5 s` por algum comando serial; se nenhuma mensagem for enviada, inicia automaticamente no modo default (`PWM = 255` ou valor salvo na EEPROM v5). Qualquer comando enviado antes de 5 s cancela o auto-start.
- **Motor 24 V (Fonte `ASTRALED FA-6041` + Ponte H `L298N` com `5V-EN` removido e lógica `5V` do UNO):** `ENA=D11`, `IN1=D12`, `IN2=D13` (`PWM=255`).
- **IRs (`E18-D80NK`, trimpots ajustados, `DEBOUNCE=50 ms`):** `D5`=Entrada/Cor, `D6`=E1 Verde, `D7`=E2 Azul, `D8`=E3 Vermelho Desbotado.
- **Servos (`MG90S`):** `D4`=E1 Verde, `D3`=E2 Azul, `D2`=E3 Vermelho Desbotado — rampa linear `0° → 60°` (`1500 ms`) + permanência `2200 ms` → `0°`.
- **Sensor de Cor (`TCS34725`):** I²C hardware `SDA`/`SCL` (`A4`/`A5`), `50 kHz`, `16×`, `100 ms`, classificador log-ratio, **EEPROM v5** (migra automaticamente da v4).

## Comandos Seriais (`115200 bps`, `NL` ou `CR+NL`)
- **`START`** — Liga o motor no PWM atual (padrão `255`)
- **`STOP`** — Para o motor imediatamente
- **`PWM <0..255>`** (ou número direto `0..255`) — Ajusta a velocidade PWM em `D11`
- **`SV <4|3|2> <0..180>`** — Move manualmente o servo do pino informado (retorna a `0°` após `2,2 s`)
- **`L`** — Leitura única fresca RGBC + classificação de cor
- **`M`** — Liga/desliga monitoramento contínuo de cor (`500 ms`)
- **`C`** — Entra em modo calibração (desliga motor; `1`=Azul, `2`=Verde, `3`=Verm.Desb., `L`=ler, `S`=salvar EEPROM v5, `SAIR`)
- **`SALVAR`** — Grava parâmetros atuais na EEPROM v5
- **`H`** — Exibe o menu

Pinout completo e sketches de teste (`01`–`04`): ver [../README.md](../README.md).
