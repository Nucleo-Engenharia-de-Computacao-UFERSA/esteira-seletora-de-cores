# Especificações Técnicas do Projeto — Unidade Esteira Seletora (Modelo ES-02)

> Documento consolidado e atualizado conforme a **montagem física final validada em bancada**, as fichas técnicas dos componentes em `datasheets/` e o firmware definitivo de produção em `codigos/esteira_seletora/esteira_seletora.ino` (derivado do legado `codigos/esteira/esteira.ino`). Serve como referência única para o código-fonte, os sketches de aferição (`01`–`04`) e os manuais e diagramas do repositório.

---

## 1. Contexto e Identificação do Projeto

| Campo | Descrição |
| :--- | :--- |
| **Instituição / Curso** | Universidade Federal Rural do Semi-Árido (UFERSA) — Campus Pau dos Ferros — Engenharia de Computação |
| **Disciplina / Semestre** | Instrumentação — 2026.2 (Dezembro/2026) |
| **Orientador** | Prof. Francisco Carlos Gurgel da Silva Segundo |
| **Sistema / Modelo** | Sistema Automatizado de Transporte e Classificação Óptica por Cores — **Unidade Esteira Seletora (Modelo ES-02)** |
| **Equipe** | Anderson Carlos da Silva Morais, Francisco Luiz Aires Silva, Pablo Rubens de Moura |
| **Normas de Referência** | **ISA 5.1** (simbologia e tags de instrumentação) e **ABNT NBR 5410** (instalações elétricas de baixa tensão) |
| **Objetivo** | Planta piloto para transporte contínuo, identificação óptica cromática (RGB) e separação automatizada de caixas coloridas em **3 estações de desvio** (Verde, Azul e Vermelho Desbotado) |

### 1.1 Estado Atual do Projeto
- **Concluídos:**
  - Eixo de rolamento em CAD + impressão 3D, modelagem paramétrica em OpenSCAD (`assets/modelagem/`) e acoplamento do motor 24 V (`4632-370-CE`);
  - Substituição do circuito de potência discreto pelo **Módulo Driver Ponte H Dupla L298N** (jumper `5V-EN` removido para 24 V CC, lógica 5 V e PWM fornecidos pelo **Arduino UNO**);
  - Alimentação de potência definitiva com **Fonte Chaveada ASTRALED FA-6041 (24 V CC · 2,5 A · 100 W)**;
  - Levantamento completo das fichas técnicas dos 6 componentes principais (`datasheets/`);
  - **Ajuste físico dos potenciômetros (trimpots traseiros)** dos 4 sensores infravermelhos `E18-D80NK` para a distância real das caixas na esteira;
  - Calibração óptica do sensor de cor `TCS34725` (3 cores ativas em EEPROM v5), testes isolados (`01` a `04`) e definição do perfil final de ejeção com rampa suave (`0° → 60°` em `1500 ms` + `2200 ms`);
  - Firmware final de produção consolidado em **`codigos/esteira_seletora/esteira_seletora.ino`** (com **PWM padrão `255`** e **auto-start em `5 s`** no modo default caso não haja mensagem serial), mantendo o legado em **`codigos/esteira/esteira.ino`** e os sketches de teste (`01`–`04`);
  - Manuais, caderno de exercícios e diagramas (`docs/` e versões PDF prontas em `materiais/`) consolidados com a Ponte H L298N, fonte ASTRALED FA-6041, pinagem final e procedimentos de utilização e manutenção.

---

## 2. Arquitetura Física e Fluxo do Processo

### 2.1 Estrutura Mecânica
- Chassi longitudinal em **MDF** suportando a correia transportadora contínua.
- Tracionamento mecânico por motor CC 24 V com redutor sem-fim (`4632-370-CE`) acoplado a eixo de rolamento impresso em 3D.
- Três estações de desvio mecânico ao longo da esteira, cada uma composta por um sensor IR reflexivo (`E18-D80NK`, com trimpot ajustado fisicamente para as caixas) e um micro servomotor (`MG90S`) com haste desviadora direcionando a peça para sua respectiva calha coletora.
- Controle centralizado em **Arduino UNO** + **Módulo Ponte H L298N**, com cabeamento interligando alimentação de potência 24 V (`ASTRALED FA-6041`), lógica 5 V e atuadores em terra comum (`GND`).

### 2.2 Disposição Espacial (Entrada + 3 Estações de Desvio)
Cada caixa inserida na entrada percorre obrigatoriamente a sequência física abaixo (no P&ID, o sentido de transporte é da **direita para a esquerda**):

```text
  [SAÍDA / DESCARTE]  <===  [Estágio 3: Verm.Desb.]  <===  [Estágio 2: Azul]    <===  [Estágio 1: Verde]   <===  [ENTRADA]
                               ZV-102C    ZT-102C           ZV-102B   ZT-102B          ZV-102A   ZT-102A          AT-101 + ZT-101 (M)
                               Servo D2    IR D8            Servo D3   IR D7           Servo D4   IR D6           Cor I²C   IR D5  L298N
```

> **Detalhes físicos validados em bancada:**
> - **Potenciômetros dos sensores IR (`E18-D80NK`):** os trimpots traseiros passaram por **ajuste físico** para eliminar disparos falsos e garantir detecção limpa das caixas na distância exata da correia (`DEBOUNCE_MS = 50 ms`).
> - **Rampa suave de ejeção dos servos (`MG90S`):** para evitar travamento por atrito das caixinhas na haste, o acionamento final utiliza deslocamento progressivo linear de **`0° → 60°` em `1500 ms`**, mantendo a haste em **`60°` por `2200 ms`** antes de retornar a **`0°`**.

### 2.3 Etapas Operacionais e Mapeamento Definitivo de Cores
*(Branco desabilitado na configuração final — 3 cores ativas)*

| Estágio | Tag IR / Pino | Tag Servo / Pino | Cor Associada (`ID`) | Ação no Match |
| :--- | :--- | :--- | :--- | :--- |
| **Entrada** | `ZT-101` / **`D5`** | `AT-101` (`SDA`/`SCL`) | Leitura óptica RGBC | Aguarda `35 ms`, lê mediana de até 3 amostras frescas, classifica via log-ratio e arma o IR alvo |
| **Estágio 1** | `ZT-102A` / **`D6`** | `ZV-102A` / **`D4`** | **VERDE** (`COR:2`) | Rampa `0° → 60°` (`1500 ms`) + segura `2200 ms` → `0°` |
| **Estágio 2** | `ZT-102B` / **`D7`** | `ZV-102B` / **`D3`** | **AZUL** (`COR:1`) | Rampa `0° → 60°` (`1500 ms`) + segura `2200 ms` → `0°` |
| **Estágio 3** | `ZT-102C` / **`D8`** | `ZV-102C` / **`D2`** | **VERMELHO DESBOTADO** (`COR:3`) | Rampa `0° → 60°` (`1500 ms`) + segura `2200 ms` → `0°` |
| **Descarte** | — | — | **Não reconhecida** (`0`) | Segue até o fim da esteira sem acionar nenhum servo |

---

## 3. Lista de Instrumentos e Tags (ISA 5.1)

| Tag | Função (ISA 5.1) | Componente Real Confirmado | Sinal / Interface | Alimentação | Localização |
| :--- | :--- | :--- | :--- | :--- | :--- |
| **UIC-100** | Unidade Central de Controle | **Arduino UNO** (ATmega328P, 5 V) | Digital / PWM / I²C / UART (`115200 bps`) | 5 V CC (USB / regulada) — fornece `5V` lógico à L298N | Controle Central |
| **PS-24V** | Fonte de Potência | Fonte Chaveada **ASTRALED FA-6041** | Entrada `100–240 V CA` → Saída `24 V CC` | `24 V CC · 2,5 A (100 W)` | Estágio de Alimentação |
| **UY-100** | Driver de Potência do Motor | Módulo **Ponte H Dupla L298N** (`5V-EN` removido) | `ENA=D11` (PWM), `IN1=D12`, `IN2=D13` | `24 V CC` (potência `VMS`) + `5 V CC` (lógica do Arduino UNO) | Controle Central |
| **M** | Motor de Tração | Motor CC c/ redutor **4632-370-CE (JGY-370-2460)** | Saída `OUT1` / `OUT2` da Ponte H L298N | 24 V CC (PWM) | Rolete tracionador (entrada) |
| **AT-101** | Analisador / Transmissor de Cor | Módulo **TCS34725** (7 pinos com LED branco) | **I²C hardware** (`0x29`, 50 kHz — **`SDA` / `SCL`**) | 5 V CC | Zona de Entrada da Esteira |
| **ZT-101** | Transmissor de Posição / Entrada (IR 1) | Sensor IR **E18-D80NK** (trimpot ajustado) | Digital NPN NO (**ativo em `LOW`**, **`D5`**) | 5 V CC | Zona de Entrada (junto ao `AT-101`) |
| **ZT-102A** | Transmissor de Posição / Presença (IR 2) | Sensor IR **E18-D80NK** (trimpot ajustado) | Digital NPN NO (**ativo em `LOW`**, **`D6`**) | 5 V CC | Estágio 1 (**Verde**) |
| **ZT-102B** | Transmissor de Posição / Presença (IR 3) | Sensor IR **E18-D80NK** (trimpot ajustado) | Digital NPN NO (**ativo em `LOW`**, **`D7`**) | 5 V CC | Estágio 2 (**Azul**) |
| **ZT-102C** | Transmissor de Posição / Presença (IR 4) | Sensor IR **E18-D80NK** (trimpot ajustado) | Digital NPN NO (**ativo em `LOW`**, **`D8`**) | 5 V CC | Estágio 3 (**Vermelho Desbotado**) |
| **ZV-102A** | Elemento Final de Desvio (Servo 1) | Micro Servo **MG90S** | PWM 50 Hz (`Servo.h`, **`D4`**, `0° → 60°`) | 5 V CC (fonte auxiliar) | Estágio 1 (**Verde**) |
| **ZV-102B** | Elemento Final de Desvio (Servo 2) | Micro Servo **MG90S** | PWM 50 Hz (`Servo.h`, **`D3`**, `0° → 60°`) | 5 V CC (fonte auxiliar) | Estágio 2 (**Azul**) |
| **ZV-102C** | Elemento Final de Desvio (Servo 3) | Micro Servo **MG90S** | PWM 50 Hz (`Servo.h`, **`D2`**, `0° → 60°`) | 5 V CC (fonte auxiliar) | Estágio 3 (**Vermelho Desbotado**) |

---

## 4. Especificações Técnicas dos Componentes (Fichas Técnicas)

### 4.1 Fonte de Alimentação Principal 24 V — ASTRALED FA-6041
*Fonte:* `datasheets/Ficha Técnica — Fonte de Alimentação ASTRALED FA-6041.pdf`

| Parâmetro | Valor Especificado | Observação |
| :--- | :--- | :--- |
| Fabricante / Código / Lote | **ASTRALED** / **FA-6041** / Lote **2511** | Fonte driver chaveada bivolt automática |
| Tensão / Frequência de entrada (AC) | **100 – 240 V CA** · **50 / 60 Hz** | Ligada diretamente à rede elétrica alternada |
| Tensão de saída (DC) | **24 V CC** | Alimentação do barramento de potência da Ponte H L298N |
| Corrente / Potência nominal | **2,5 A · 100 W** | Atende com ampla folga o motor `4632-370-CE` (nominal `0,10 A`, *stall* `1,1 A`) |
| Ligações no circuito | **`+24 V`** → `12V / VMS` da L298N · **`0 V / GND`** → `GND` da L298N | `GND` obrigatoriamente interligado ao `GND` comum do Arduino UNO |

---

### 4.2 Módulo Driver Ponte H Dupla — L298N (Estágio de Potência do Motor)
*Fonte:* `datasheets/Ficha Técnica — Módulo Driver Ponte H L298N.pdf`

> **Substituição do circuito de potência anterior:** o projeto discreto preliminar (`TIP122`, `SB560`, `R1`, `R2`, `C1`, `F1`) foi substituído integralmente pelo **Módulo Ponte H L298N**, que já incorpora ponte completa dupla, **diodos *flyback* integrados** e **dissipador de calor**.

| Parâmetro | Valor Especificado | Condição / Configuração no Projeto |
| :--- | :--- | :--- |
| CI Base | **L298N** (STMicroelectronics) | Ponte H bipolar dupla com diodos *flyback* internos |
| Tensão de potência (`VS` / `12V / VMS`) | **5 V a 35 V CC** | No projeto: **24 V CC** da fonte `ASTRALED FA-6041` |
| **Jumper regulador `5V-EN` (`Vlogic`)** | **REMOVIDO (DESLIGADO)** | **Obrigatório acima de 12 V** — desabilita o regulador linear 78M05 interno |
| Tensão lógica (`VSS` / borne `5V`) | **5 V CC** (entrada) | Com o jumper removido, recebe **`+5 V` do Arduino UNO** |
| Corrente contínua / pico | **2 A/canal** (pico não repetitivo **3 A**) | Motor `4632-370-CE` opera com folga (`0,10 A` nominal / `1,1 A` *stall*) |
| Potência máx. / Queda interna (`V_CEsat`) | **25 W** / **~1,8 V a 3,2 V** | Queda típica de ponte H bipolar (reduz levemente a tensão eficaz no motor) |
| Nível lógico (`HIGH` / `LOW`) | **2,3–5 V** / **0–1,5 V** | Compatível diretamente com pinos digitais/PWM de 5 V do Arduino UNO |
| Ligações de controle e saída | **`ENA`=`D11`** (PWM, sem jumper), **`IN1`=`D12`**, **`IN2`=`D13`** | **`OUT1`/`OUT2`** ligados diretamente ao motor 24 V (`4632-370-CE`) |

> **Atenção crítica de segurança:** **NUNCA recolocar o jumper `5V-EN` (`Vlogic`)** enquanto a placa estiver alimentada em **24 V CC**, sob risco de queimar o regulador interno 78M05 da L298N e danificar o Arduino UNO conectado ao borne `5V`.

---

### 4.3 Motor de Tração — 4632-370-CE (DC 24 V · 150 RPM)
*Fonte:* `datasheets/Ficha Técnica — Motor 4632-370-CE (DC 24V 150 RPM).pdf`  
*Equivalente de catálogo:* Shenzhen Xinyongtai Motor (XYT) **JGY-370-2460 (redução 40:1)**.

| Parâmetro | Valor Especificado | Observação |
| :--- | :--- | :--- |
| Tipo construtivo | Motor CC escovado série 370 + redutor sem-fim 90° | **Autotravamento (*self-locking*)** quando desenergizado |
| Tensão nominal / partida | **24 V CC** / 1 V CC (sem carga) | Acionado via `OUT1`/`OUT2` da Ponte H L298N (`IN1=HIGH, IN2=LOW`) |
| Relação de redução | **40 : 1** | Motor base 6.000 RPM → 150 RPM sem carga |
| Velocidade sem carga / nominal | **150 RPM** (±10%) / **100 RPM** (±10%) | Regime nominal sob carga |
| Corrente sem carga / nominal / *stall* | **40 mA** / **100 mA** / **1,1 A** (*stall*) | Dentro da margem da L298N (2 A) e da fonte `ASTRALED FA-6041` (2,5 A) |
| Torque nominal / travamento | **1,20 kg·cm** (~0,118 N·m) / **4,0 kg·cm** (~0,392 N·m) | Evitar travamento contínuo |
| Dimensões / Eixo / Fixação | Caixa 46 × 32 mm; total 80,5 mm; ~160 g | Eixo tipo D Ø 6 mm (plano 5,5 mm, L=14 mm); 4× M3 (prof. máx. 3,5 mm) |

---

### 4.4 Módulo Sensor de Cor — TCS34725 (7 Pinos com LED Integrado) — Tag `AT-101`
*Fonte:* `datasheets/Ficha Técnica — Módulo Sensor de Cor TCS34725 (7 Pinos).pdf`  
*CI Base:* TAOS / ams-OSRAM **TCS34725FN**.

| Parâmetro | Valor Especificado | Configuração Final no Firmware |
| :--- | :--- | :--- |
| Alimentação do módulo (`VIN`) | **3,3 V a 5 V CC** | Regulador interno 3,3 V (**deixar `3V3` desconectado**) |
| Interface / Endereço I²C | **I²C hardware (`Wire.h`)**, endereço **`0x29`** | Clock **`50 kHz`** nos pinos **`SDA`/`SCL`** (`A4`/`A5` no UNO); ID **`0x44`** (ou `0x4D`); timeout `3000 µs` |
| Canais e resolução | **R, G, B e Clear (16 bits: 0–65.535)** | 4 ADCs simultâneos + filtro IR integrado + filtro óptico `rgbcOk` |
| Ganho analógico (`AGAIN`, reg. `0x0F`) | **1×, 4×, 16×, 60×** | **`0x02` (`16×`)** |
| Tempo de integração (`ATIME`, reg. `0x01`) | **2,4 ms a 614 ms** | **`0xD5` (~100 ms)** com disparo de amostra fresca (`amostraNova`) |
| Iluminação integrada | **LED branco neutro (~4150 K)** | Pino `LED` em aberto (sempre aceso) |
| Distância recomendada de leitura | **3 mm a 10 mm** | Protegido contra incidência direta de luz ambiente |
| Pinagem (7 pinos) | `VIN`, `GND`, `3V3`, `SCL`, `SDA`, `INT`, `LED` | Ligação (4 fios): `VIN`, `GND`, `SDA`, `SCL` |

---

### 4.5 Sensor de Proximidade Infravermelho — E18-D80NK (4×) — Tags `ZT-101`, `ZT-102A`, `ZT-102B`, `ZT-102C`
*Fonte:* `datasheets/Ficha Técnica — Sensor de Proximidade Infravermelho E18-D80NK.pdf`

| Parâmetro | Valor Especificado | Configuração Final no Projeto |
| :--- | :--- | :--- |
| Princípio de detecção | Fotoelétrico reflexivo difuso (**IR modulado**) | Baixa sensibilidade à luz visível |
| Alimentação | **+5 V CC** | Consumo típico 25–100 mA (máx. 150 mA/unidade) |
| Faixa de detecção | **3 cm a 80 cm** (trimpot traseiro) | **Potenciômetros traseiros ajustados fisicamente** na bancada para a largura útil da correia |
| Tipo de saída | **Digital NPN NO (ativo em `LOW`)** | `pinMode(pino, INPUT_PULLUP)` · `DEBOUNCE_MS = 50 ms` |
| Codificação de fios (padrão) | **Marrom**=`+5 V` · **Azul**=`GND` · **Preto**=`OUT` | Conferir etiqueta física em lotes antigos |

---

### 4.6 Micro Servo Motor — MG90S (3×) — Tags `ZV-102A`, `ZV-102B`, `ZV-102C`
*Fonte:* `datasheets/Ficha Técnica — Micro Servo Motor MG90S.pdf`

| Parâmetro | Valor Especificado | Configuração Final no Projeto |
| :--- | :--- | :--- |
| Construção | Engrenagens metálicas + rolamento | ~22,5 × 12 × 35,5 mm; 13,4 g |
| Alimentação | **4,8 V – 6,0 V CC** | Fonte auxiliar **5 V CC** com **`GND` comum** ao Arduino UNO |
| Torque / Velocidade | **1,8–2,2 kgf·cm** / **0,08–0,10 s/60°** | — |
| Sinal PWM | **50 Hz** (`Servo.h`, pulso 1–2 ms) | Pinos **`D4`** (Verde), **`D3`** (Azul), **`D2`** (Verm.Desb.) |
| Perfil de movimento final | Repouso **`0°`** → Ativo **`60°`** | Rampa linear **`1500 ms`** (`0° → 60°`) + permanência **`2200 ms`** → retorno **`0°`** |
| Codificação de fios | **Laranja**=`SIG` · **Vermelho**=`+5 V` · **Marrom**=`GND` | — |

---

### 4.7 Arquitetura de Alimentação e Referência Comum (`GND`)
- **Barramento de Potência (`24 V CC`):**
  - **Fonte Chaveada `ASTRALED FA-6041`** (`100–240 V CA` → `24 V CC · 2,5 A · 100 W`).
  - `+24 V` ligado ao borne `12V / VMS` da Ponte H `L298N`; `0 V (GND)` ligado ao borne `GND` da `L298N`.
- **Alimentação Lógica da Ponte H (`5 V CC` do Arduino UNO):**
  - Jumper `5V-EN` da `L298N` **removido**.
  - Pino **`5V` do Arduino UNO** conectado ao borne **`5V (Vlogic)`** da `L298N` para alimentar exclusivamente a lógica interna do CI L298N.
- **Barramento de Sensores e Servos (`5 V CC`):**
  - Fonte externa regulada de **5 V CC** alimentando os **3 micro servos `MG90S`** e os **4 sensores IR `E18-D80NK`** (evitando quedas de tensão no regulador do Arduino).
  - Durante depuração via USB, **não conectar o `+5V` da fonte externa ao pino `5V` do Arduino UNO** (manter apenas o **`GND` comum** entre Arduino, protoboard/fonte 5 V, L298N e fonte 24 V `FA-6041`).
- **Referência Comum (`GND`):**
  - Todos os retornos (`0 V` da `ASTRALED FA-6041`, `GND` da `L298N`, `GND` da fonte 5 V de sensores/servos e `GND` do Arduino UNO) obrigatoriamente interligados em referência comum.

---

## 5. Mapeamento de Pinagem Definitivo (I/O List — Arduino UNO)

> **Verificação de Timers (Arduino UNO — ATmega328P):** A biblioteca `Servo.h` utiliza o **Timer1** (que desabilita `analogWrite()` apenas em `D9` e `D10`). Os 3 servos estão em **`D4`, `D3` e `D2`**, e o PWM `ENA` da Ponte H L298N está em **`D11` (Timer2 / `OC2A`)**. **Não há nenhum conflito de timers** entre `Servo.h`, `analogWrite(11, pwm)` e `millis()`.

| Pino (Arduino UNO) | Tag | Componente | Terminal | Função / Modo no Firmware (`esteira_seletora.ino`) | Alimentação |
| :--- | :--- | :--- | :--- | :--- | :--- |
| `USB` (`D0`/`D1`) | `UIC-100` | Interface Serial | `RX` / `TX` | Supervisão, comando e calibração (`115200 bps, 8N1`) | USB (5 V) |
| `5V` | `UY-100` | Ponte H `L298N` | `5V (Vlogic)` | Alimentação lógica 5 V da L298N (**jumper `5V-EN` removido**) | `5V` do Arduino UNO |
| `GND` | Todos | Referência Comum | `GND` | Terra comum: Arduino UNO + `L298N` + Fonte `24 V` + Fonte `5 V` | `0 V` comum |
| **`SDA`** (`A4`) | `AT-101` | Sensor de Cor `TCS34725` | `SDA` | I²C hardware `Wire.h` — Dados (`0x29`) | `5 V` / `GND` |
| **`SCL`** (`A5`) | `AT-101` | Sensor de Cor `TCS34725` | `SCL` | I²C hardware `Wire.h` — Clock (`50 kHz`) | `5 V` / `GND` |
| **`D2`** | `ZV-102C` | Servo 3 — **Estágio 3 / Verm.Desb.** (`MG90S`) | `SIG` (laranja) | Saída `Servo.h` (`0° → 60°` rampa `1500 ms` + `2200 ms`) | Fonte `5 V` / `GND` |
| **`D3`** | `ZV-102B` | Servo 2 — **Estágio 2 / Azul** (`MG90S`) | `SIG` (laranja) | Saída `Servo.h` (`0° → 60°` rampa `1500 ms` + `2200 ms`) | Fonte `5 V` / `GND` |
| **`D4`** | `ZV-102A` | Servo 1 — **Estágio 1 / Verde** (`MG90S`) | `SIG` (laranja) | Saída `Servo.h` (`0° → 60°` rampa `1500 ms` + `2200 ms`) | Fonte `5 V` / `GND` |
| **`D5`** | `ZT-101` | IR 1 — **Entrada / Sensor de Cor** (`E18-D80NK`) | `OUT` (preto) | Entrada Digital (`INPUT_PULLUP`, ativo `LOW`, debounce `50 ms`) | Fonte `5 V` / `GND` |
| **`D6`** | `ZT-102A` | IR 2 — **Estágio 1 / Verde** (`E18-D80NK`) | `OUT` (preto) | Entrada Digital (`INPUT_PULLUP`, ativo `LOW`, debounce `50 ms`) | Fonte `5 V` / `GND` |
| **`D7`** | `ZT-102B` | IR 3 — **Estágio 2 / Azul** (`E18-D80NK`) | `OUT` (preto) | Entrada Digital (`INPUT_PULLUP`, ativo `LOW`, debounce `50 ms`) | Fonte `5 V` / `GND` |
| **`D8`** | `ZT-102C` | IR 4 — **Estágio 3 / Verm.Desb.** (`E18-D80NK`) | `OUT` (preto) | Entrada Digital (`INPUT_PULLUP`, ativo `LOW`, debounce `50 ms`) | Fonte `5 V` / `GND` |
| **`D11`** (PWM) | `UY-100` / `M` | Ponte H `L298N` | `ENA` (sem jumper) | Saída PWM (`analogWrite`, Timer2, padrão `255/255`) | `24 V` (`ASTRALED FA-6041`) |
| **`D12`** | `UY-100` / `M` | Ponte H `L298N` | `IN1` | Saída Digital (`HIGH` ligado / `LOW` parado) | Lógica `5 V` |
| **`D13`** | `UY-100` / `M` | Ponte H `L298N` | `IN2` | Saída Digital (`LOW` — sentido único / parada livre) | Lógica `5 V` |

*Pinos livres no Arduino UNO:* `D9`, `D10`, `A0–A3`. No módulo `TCS34725`, manter `3V3` e `INT` desconectados e `LED` em aberto.

---

## 6. Firmware Final de Produção e Protocolo de Operação (`esteira_seletora/esteira_seletora.ino`)

### 6.1 Comportamento de Inicialização, Auto-Start (5 s) e Controle
- **Boot seguro + Auto-Start em 5 s:** inicia com o **motor parado** (`IN1=LOW`, `IN2=LOW`, `ENA=0`), os 3 servos posicionados em **`0°`** (`ANG_ORIGEM`) e os parâmetros carregados da **EEPROM v5** (`magic=0xE502`, `versao=5`, com migração automática da v4). Se o usuário **não enviar nenhuma mensagem pela porta Serial em `5 s` (`AUTO_START_MS = 5000 ms`)**, o sistema **ativa automaticamente no modo default** com as configurações padrão/salvas (`PWM = 255`, servos `0° → 60°`, cores calibradas); qualquer comando enviado na Serial antes dos 5 s cancela o auto-start.
- **Motor na Ponte H L298N:**
  - Ligado: `IN1 = HIGH`, `IN2 = LOW`, `analogWrite(ENA, pwmAtual)` (padrão `255/255`).
  - Parado (`STOP` ou `PWM = 0`): `IN1 = LOW`, `IN2 = LOW`, `analogWrite(ENA, 0)`.
- **Leitura e Classificação Óptica (`IR D5` + `TCS34725`):**
  - Ao detectar caixa no `IR D5`, aguarda `35 ms` (mantendo `atualizarServos()` ativo) e coleta mediana de até **3 amostras frescas** (`amostraNova`, `ATIME=0xD5`, `AGAIN=16×`, filtro `rgbcOk`).
  - Classifica no espaço **log-ratio** $(\ln(r/g), \ln(b/g))$ contra as 3 cores calibradas com `TOLERANCIA_COR = 0.15`, `MARGEM_MINIMA = 0.03` e limiar global `cMinGlobal()` (`70%` do menor `clearMin`, mínimo `40`).
  - Referências calibradas em bancada (padrão gravado no firmware):
    - `1 = AZUL` → `norm=(0.3247, 0.3424, 0.3330)`, `cMin=1118` → Estágio 2 (`IR D7` / `Servo D3`)
    - `2 = VERDE` → `norm=(0.3648, 0.3630, 0.2722)`, `cMin=952` → Estágio 1 (`IR D6` / `Servo D4`)
    - `3 = VERM.DESB` → `norm=(0.4512, 0.3004, 0.2485)`, `cMin=976` → Estágio 3 (`IR D8` / `Servo D2`)
- **Acionamento dos Servos (`D4`, `D3`, `D2`):**
  - Ao cruzar o IR alvo (`D6`, `D7` ou `D8`), dispara rampa linear não-bloqueante de **`0° → 60°` em `1500 ms`**, sustenta **`60°` por `2200 ms`** e retorna a **`0°`**.

### 6.2 Protocolo Serial (`115200 bps, 8N1`, `NL` ou `CR+NL`) — `esteira_seletora.ino`

| Comando | Sintaxe / Exemplo | Ação |
| :--- | :--- | :--- |
| **Iniciar Esteira** | `START` | Liga o motor via L298N (`IN1=HIGH`, `IN2=LOW`, `ENA=pwmAtual`, padrão `255`) |
| **Parar Esteira** | `STOP` | Para o motor imediatamente (`IN1=LOW`, `IN2=LOW`, `ENA=0`) |
| **Ajustar Velocidade** | `PWM 255` · `PWM=200` · `180` | Define o PWM (`0..255`) em `D11` (valor > 0 atualiza `cfg.pwmVelocidade`; `0` desliga) |
| **Testar Servo Manual** | `SV <4\|3\|2> <0..180>` (ex.: `SV 4 60`) | Move o servo do pino indicado para o ângulo desejado (retorna a `0°` após `2,2 s`) |
| **Leitura Única de Cor** | `L` | Executa 1 amostra fresca RGBC do `TCS34725` e imprime cor e distância `d` |
| **Monitor de Cor** | `M` | Liga/desliga leitura contínua de cor a cada `500 ms` |
| **Modo Calibração** | `C` → `1` / `2` / `3` / `L` / `S` / `SAIR` | Para o motor e calibra `1=AZUL`, `2=VERDE`, `3=VERM.DESB` (exige bloco no `IR D5`, mediana de 7 amostras); `S` salva na EEPROM v5 |
| **Salvar EEPROM** | `SALVAR` | Grava a configuração atual (`PWM`, cores e parâmetros) na EEPROM v5 |
| **Ajuda / Menu** | `H` | Exibe o resumo de comandos no Monitor Serial |

---

## 7. Referências aos Códigos e Documentos do Repositório

### 7.1 Mapa de Códigos (`codigos/`)

| Caminho | Papel no Projeto | Resumo |
| :--- | :--- | :--- |
| `codigos/esteira_seletora/esteira_seletora.ino` | **Produção (Final)** | Firmware oficial com L298N (`D11/D12/D13`, `PWM=255`), `TCS34725` log-ratio (`SDA/SCL`), 4 IRs (`D5–D8`), 3 servos (`D4/D3/D2` com rampa `0°→60°`), EEPROM v5 e **auto-start em 5 s** |
| `codigos/esteira_seletora/calibracao.txt` | **Backup de Calibração** | Valores RGBC normalizados, `clearMin` e `PWM=255` validados em bancada |
| `codigos/esteira/esteira.ino` | **Legado (Referência)** | Versão base validada em bancada (sem auto-start), mantida como referência histórica |
| `codigos/01_teste_sensor_cor/01_teste_sensor_cor.ino` | **Teste Etapa 1** | Aferição e calibração isolada do `TCS34725` (log-ratio + EEPROM v5 compartilhada) |
| `codigos/02_teste_infravermelhos/02_teste_infravermelhos.ino` | **Teste Etapa 2** | Monitor em tempo real dos 4 sensores IR (`D5–D8`, `DEBOUNCE=50 ms`) |
| `codigos/03_teste_servos/03_teste_servos.ino` | **Teste Etapa 3** | Teste isolado 1 por vez dos 3 servos (`D4/D3/D2`, descanso `0°`, alvo `+60°`, comando `RAMPA`) |
| `codigos/04_melhoria_servos/04_melhoria_servos.ino` | **Teste Etapa 4** | Bancada de ejeção com Ponte H `L298N` e `MODO:4` (Rampa Suave `1500 ms` + `2200 ms`) como padrão |

### 7.2 Documentação, Fichas Técnicas, Modelagem e Diagramas
- **Documentação Markdown:** `README.md`, `especificacoes.md`, `etapas.md`, `codigos/README.md`, `codigos/esteira_seletora/README.md`, `codigos/04_melhoria_servos/melhorias_servos.md`
- **Manuais e Exercícios (PDF para leitura):** `materiais/Manual-Descritivo.pdf`, `materiais/Manual-Utilizacao.pdf`, `materiais/Manual-Manutencao-Configuracao.pdf`, `materiais/Exercicios-Praticos.pdf`
- **Manuais e Exercícios (DOCX editáveis):** `docs/Manual-Descritivo.docx`, `docs/Manual-Utilizacao.docx`, `docs/Manual-Manutencao-Configuracao.docx`, `docs/Exercicios-Praticos.docx`
- **Diagramas, Imagens e Vídeos:** `assets/diagramas/pid-instrumentacao.drawio`, `assets/img/P&ID_instrumencao.drawio.png`, `assets/diagramas/esquematico-eletrico.drawio`, `assets/img/Esquemático_elétrico.png`, `assets/img/esteira_final.jpeg`, `assets/img/serial_01_cor.png` a `serial_05_producao.png`, `assets/videos/esteira_funcionamento.mp4`
- **Modelagem Mecânica (OpenSCAD / BOSL2):** `assets/modelagem/base.scad`, `assets/modelagem/base.png`, `assets/modelagem/viga.scad`, `assets/modelagem/viga.png`
- **Fichas Técnicas (`datasheets/`):**
  - `datasheets/Ficha Técnica — Fonte de Alimentação ASTRALED FA-6041.pdf`
  - `datasheets/Ficha Técnica — Módulo Driver Ponte H L298N.pdf`
  - `datasheets/Ficha Técnica — Motor 4632-370-CE (DC 24V 150 RPM).pdf`
  - `datasheets/Ficha Técnica — Módulo Sensor de Cor TCS34725 (7 Pinos).pdf`
  - `datasheets/Ficha Técnica — Sensor de Proximidade Infravermelho E18-D80NK.pdf`
  - `datasheets/Ficha Técnica — Micro Servo Motor MG90S.pdf`
