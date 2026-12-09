# Unidade Esteira Seletora de Cores — Modelo ES-02 (v2)

> **Segunda versão** do projeto da esteira seletora automatizada de blocos coloridos.

![Unidade Esteira Seletora de Cores — Modelo ES-02 (Segunda Versão)](assets/img/esteira_final.jpeg)

### Demonstração em Funcionamento

<video src="assets/videos/esteira_funcionamento.mp4" controls width="720"></video>

> Caso o player não carregue no navegador, acesse diretamente: [Assistir ao vídeo da esteira em funcionamento (MP4)](assets/videos/esteira_funcionamento.mp4)

Sistema automatizado de transporte contínuo, identificação óptica cromática (RGBC) e classificação de blocos coloridos em **3 estações de desvio** (**Verde**, **Azul** e **Vermelho Desbotado**), desenvolvido com **Arduino UNO**, driver **Ponte H L298N (24 V CC)**, sensor óptico **TCS34725**, sensores infravermelhos **E18-D80NK** e micro servomotores **MG90S**.

O projeto segue as normas **ISA 5.1** (simbologia e tags de instrumentação) e **ABNT NBR 5410** (instalações elétricas de baixa tensão) e foi estruturado como planta piloto didática e referência técnica completa — reunindo firmware de produção, sketches de bancada, diagramas elétricos/P&ID, modelagem CAD, fichas técnicas, manuais e caderno de exercícios práticos.

---

## Contexto Acadêmico e Equipe

| Campo | Informação |
| :--- | :--- |
| **Instituição** | Universidade Federal Rural do Semi-Árido (UFERSA) — Campus Pau dos Ferros |
| **Curso** | Engenharia de Computação |
| **Disciplina** | Instrumentação |
| **Semestre** | 2026.2 (Dezembro/2026) |
| **Orientador** | Prof. Francisco Carlos Gurgel da Silva Segundo |
| **Modelo / Versão** | Unidade Esteira Seletora — Modelo ES-02 (2ª Versão) |

### Membros da Equipe
- **Anderson Carlos da Silva Morais**
- **Francisco Luiz Aires Silva**
- **Pablo Rubens de Moura**

---

## Visão Geral do Projeto

Cada bloco inserido na zona de entrada percorre a esteira sob tração de um motor CC 24 V com redutor sem-fim (`4632-370-CE`). Ao acionar o sensor IR de entrada (`ZT-101`), o sensor óptico `TCS34725` (`AT-101`) coleta até 3 amostras frescas RGBC e classifica a cor no espaço **log-ratio** $(\ln(r/g), \ln(b/g))$ usando referências calibradas armazenadas em **EEPROM v5**. Quando o bloco atinge o sensor IR correspondente à sua cor, o micro servo daquela estação executa uma **rampa linear suave** (`0° → 60°` em `1500 ms`, permanece `2200 ms` e retorna a `0°`), desviando a peça sem travamento. Blocos não reconhecidos seguem até a saída de descarte.

```text
[SAÍDA / DESCARTE] <=== [Estágio 3: Verm.Desb.] <=== [Estágio 2: Azul] <=== [Estágio 1: Verde] <=== [ENTRADA]
                          ZV-102C    ZT-102C          ZV-102B  ZT-102B       ZV-102A  ZT-102A        AT-101 + ZT-101 (M)
                          Servo D2   IR D8            Servo D3 IR D7         Servo D4 IR D6          Cor I²C  IR D5  L298N
```

### Arquitetura de Hardware e Pinagem (Arduino UNO)

| Pino | Tag (ISA 5.1) | Componente | Função / Configuração Padrão |
| :--- | :--- | :--- | :--- |
| `SDA` (`A4`) / `SCL` (`A5`) | `AT-101` | Sensor de Cor `TCS34725` | I²C hardware (`Wire.h`, `0x29`, `50 kHz`, ganho `16×`, integração `100 ms`) |
| `D5` | `ZT-101` | IR 1 — Entrada (`E18-D80NK`) | `INPUT_PULLUP`, ativo em `LOW`, debounce `50 ms` |
| `D6` | `ZT-102A` | IR 2 — Estágio 1 Verde (`E18-D80NK`) | `INPUT_PULLUP`, ativo em `LOW`, debounce `50 ms` |
| `D7` | `ZT-102B` | IR 3 — Estágio 2 Azul (`E18-D80NK`) | `INPUT_PULLUP`, ativo em `LOW`, debounce `50 ms` |
| `D8` | `ZT-102C` | IR 4 — Estágio 3 Verm.Desb. (`E18-D80NK`) | `INPUT_PULLUP`, ativo em `LOW`, debounce `50 ms` |
| `D4` / `D3` / `D2` | `ZV-102A` / `B` / `C` | Micro Servos `MG90S` (Verde / Azul / Verm.Desb.) | `Servo.h` (`0° → 60°` em `1500 ms` + `2200 ms` → `0°`) |
| `D11` (PWM) | `UY-100` / `M` | Ponte H `L298N` (`ENA`, sem jumper) | PWM do motor 24 V (Timer2, **padrão `255/255`**) |
| `D12` / `D13` | `UY-100` / `M` | Ponte H `L298N` (`IN1` / `IN2`) | Direção / habilitação (`HIGH`/`LOW` ligado; `LOW`/`LOW` parado) |
| `5V` / `GND` | `UY-100` / Geral | Lógica `L298N` e terra comum | `5V` do UNO alimenta `Vlogic` da `L298N`; `GND` comum com fontes 24 V e 5 V |

> **Alimentação:** Barramento de potência em **24 V CC** via fonte chaveada `ASTRALED FA-6041` (`24 V · 2,5 A · 100 W`) e barramento auxiliar regulado em **5 V CC** para sensores IR e servos `MG90S`, compartilhando referência `GND` comum.

### Diagramas

- **Fluxograma de Instrumentação (P&ID):** [assets/img/P&ID_instrumencao.drawio.png](assets/img/P%26ID_instrumencao.drawio.png) *(fonte editável em [assets/diagramas/pid-instrumentacao.drawio](assets/diagramas/pid-instrumentacao.drawio))*
- **Esquemático Elétrico:** [assets/img/Esquemático_elétrico.png](assets/img/Esquem%C3%A1tico_el%C3%A9trico.png) *(fonte editável em [assets/diagramas/esquematico-eletrico.drawio](assets/diagramas/esquematico-eletrico.drawio))*

---

## Como Usar o Projeto

### 1. Inspeção de Segurança Pré-Operacional

> [!CAUTION]
> **Jumper `5V-EN` (`Vlogic`) da Ponte H L298N:** mantenha este jumper **SEMPRE REMOVIDO** ao alimentar a placa com **24 V CC**. Recolocá-lo pode queimar o regulador linear 78M05 da L298N e danificar o Arduino UNO.

- Confirme que o **`GND` é comum** entre Arduino UNO, Ponte H `L298N`, fonte `24 V` (`ASTRALED FA-6041`) e fonte auxiliar `5 V` dos sensores/servos.
- Durante depuração via USB, **não conecte o `+5V` da fonte auxiliar ao pino `5V` do Arduino UNO**.
- Verifique se a correia e as hastes dos 3 servos estão livres de obstruções antes de energizar.

### 2. Gravação do Firmware de Produção

O firmware não depende de nenhuma biblioteca externa — utiliza apenas `Wire.h`, `Servo.h` e `EEPROM.h` (nativas da Arduino IDE).

1. Abra [codigos/esteira_seletora/esteira_seletora.ino](codigos/esteira_seletora/esteira_seletora.ino) na **Arduino IDE**.
2. Selecione a placa **Arduino Uno** e a porta serial correspondente.
3. Faça o upload do código para o microcontrolador.

### 3. Operação Autônoma (Modo Padrão)

Ao energizar o sistema:
- O firmware inicia com o motor parado, posiciona os 3 servos em `0°`, valida o sensor `TCS34725` e carrega a calibração da **EEPROM v5**.
- Se nenhum comando for recebido pela porta Serial em **`5 segundos`** (`AUTO_START_MS = 5000 ms`), a esteira **inicia automaticamente em modo default com `PWM = 255`** (ou o valor salvo em EEPROM).
- Qualquer caractere enviado pela Serial durante os 5 segundos cancela o auto-start para operação supervisionada.

### 4. Operação e Calibração via Monitor Serial

Configure o Monitor Serial para **`115200 bps`**, terminador **`Nova Linha (NL)`** ou **`CR+NL`**.

| Comando | Exemplo | Descrição |
| :--- | :--- | :--- |
| `START` | `START` | Liga a esteira no PWM atual (padrão `255`) |
| `STOP` | `STOP` | Para o motor imediatamente |
| `PWM <0..255>` | `PWM 255` ou `200` | Ajusta a velocidade do motor em `D11` (`0` desliga) |
| `SV <4\|3\|2> <0..180>` | `SV 4 60` | Move manualmente o servo do pino informado (retorna a `0°` após `2,2 s`) |
| `L` | `L` | Executa uma leitura óptica fresca (RGBC) e exibe a cor classificada |
| `M` | `M` | Liga/desliga monitoramento contínuo de cor a cada `500 ms` |
| `C` | `C` → `1`/`2`/`3` → `S` → `SAIR` | Entra no modo calibração (`1`=Azul, `2`=Verde, `3`=Verm.Desb., bloco no `IR D5`), salva na EEPROM v5 (`S`) |
| `SALVAR` | `SALVAR` | Grava a configuração atual (`PWM` e calibração) na EEPROM v5 |
| `H` | `H` | Exibe o resumo de comandos |

### 5. Comissionamento e Manutenção por Etapas (Para Futuras Turmas)

Para remontar, diagnosticar falhas ou recalibrar módulos isoladamente, execute os sketches auxiliares em ordem (detalhes em [etapas.md](etapas.md) e [codigos/README.md](codigos/README.md)):

1. **`01_teste_sensor_cor`** — Validação I²C e calibração do `TCS34725` (compartilha EEPROM v5 com o código final).
2. **`02_teste_infravermelhos`** — Monitoramento em tempo real e ajuste dos trimpots dos 4 sensores `E18-D80NK`.
3. **`03_teste_servos`** — Teste isolado dos 3 servos `MG90S` (`D4`, `D3`, `D2`) e validação da rampa `0° → 60°`.
4. **`04_melhoria_servos`** — Bancada integrada motor + IR + servos para ajuste fino do perfil de ejeção.
5. **`esteira_seletora`** — Firmware final de produção.

---

## Como Navegar no Projeto

### Estrutura do Repositório

```text
esteira-seletora-cores/
├── README.md                                  # Visão geral, equipe, uso e guia de navegação
├── especificacoes.md                          # Especificações técnicas consolidadas (ISA 5.1, pinout, firmware)
├── etapas.md                                  # Registro passo a passo da aferição e integração em bancada
├── LICENSE                                    # Licença MIT
├── codigos/                                   # Firmwares e sketches Arduino (zero bibliotecas externas)
│   ├── README.md                              # Resumo de pinout e mapa dos sketches
│   ├── esteira_seletora/                      # Firmware FINAL de produção (auto-start 5 s, PWM 255, EEPROM v5)
│   │   ├── esteira_seletora.ino
│   │   ├── calibracao.txt                     # Backup dos parâmetros ópticos e PWM validados
│   │   └── README.md
│   ├── esteira/                               # Versão legado de referência (sem auto-start)
│   ├── 01_teste_sensor_cor/                   # Etapa 1: teste e calibração isolada do TCS34725
│   ├── 02_teste_infravermelhos/               # Etapa 2: diagnóstico dos 4 sensores IR E18-D80NK
│   ├── 03_teste_servos/                       # Etapa 3: teste isolado dos 3 servos MG90S
│   └── 04_melhoria_servos/                    # Etapa 4: bancada de ajuste de rampa de ejeção + notas
├── materiais/                                 # Manuais e exercícios prontos para leitura/impressão (PDF)
│   ├── Manual-Descritivo.pdf                  # Engenharia, arquitetura, P&ID e especificações
│   ├── Manual-Utilizacao.pdf                  # Segurança, operação autônoma, comandos seriais e troubleshooting
│   ├── Manual-Manutencao-Configuracao.pdf     # Manutenção preventiva, calibração e personalização de cores
│   └── Exercicios-Praticos.pdf                # 13 questões teórico-práticas de Instrumentação, STD e Eletrônica
├── docs/                                      # Documentos editáveis do Word (*.docx)
│   ├── Manual-Descritivo.docx
│   ├── Manual-Utilizacao.docx
│   ├── Manual-Manutencao-Configuracao.docx
│   └── Exercicios-Praticos.docx
├── assets/                                    # Mídias, diagramas editáveis e modelagem CAD
│   ├── diagramas/                             # Fontes editáveis Draw.io (esquematico-eletrico.drawio, pid-instrumentacao.drawio)
│   ├── img/                                   # Foto da esteira, PNGs dos diagramas e capturas do Monitor Serial (01–05)
│   ├── videos/                                # Vídeo da esteira em funcionamento (esteira_funcionamento.mp4)
│   └── modelagem/                             # Peças paramétricas em OpenSCAD/BOSL2 (base.scad, viga.scad + PNGs)
└── datasheets/                                # Fichas técnicas (PDF) dos 6 componentes principais
```

### Guia Rápido por Perfil

| Objetivo | Por onde começar |
| :--- | :--- |
| **Operar a esteira rapidamente** | [materiais/Manual-Utilizacao.pdf](materiais/Manual-Utilizacao.pdf) e [codigos/esteira_seletora/README.md](codigos/esteira_seletora/README.md) |
| **Entender a engenharia completa** | [especificacoes.md](especificacoes.md), [materiais/Manual-Descritivo.pdf](materiais/Manual-Descritivo.pdf) e [datasheets/](datasheets/) |
| **Fazer manutenção, calibrar ou adaptar cores** | [materiais/Manual-Manutencao-Configuracao.pdf](materiais/Manual-Manutencao-Configuracao.pdf) e [codigos/README.md](codigos/README.md) |
| **Usar em aulas ou laboratório (futuras turmas)** | [materiais/Exercicios-Praticos.pdf](materiais/Exercicios-Praticos.pdf) e [etapas.md](etapas.md) |
| **Editar documentos, diagramas ou peças CAD** | [docs/](docs/), [assets/diagramas/](assets/diagramas/) e [assets/modelagem/](assets/modelagem/) |
| **Ver fotos, capturas e vídeo de funcionamento** | [assets/img/](assets/img/) e [assets/videos/esteira_funcionamento.mp4](assets/videos/esteira_funcionamento.mp4) |

---

## Melhorias Futuras

- Circuito de potência
- Rolamentos de impressão 3D mais adequados
- Fixador do sensor de cor
- Organização de cabos
- Conversor 24 V para 5 V
- Caixa/cobertura para a central de controle
- Botões de instrumentação
- Display

---

## Licença

Este projeto está licenciado sob a **Licença MIT** — consulte [LICENSE](LICENSE) para mais detalhes.
