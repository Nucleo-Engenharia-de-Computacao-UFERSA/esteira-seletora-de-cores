# 04 — Bancada de Melhoria dos Servos (Ângulo, Rampa Suave e Empurrão)

Documento de apoio e registro final dos testes físicos de ejeção das caixinhas na esteira. Os parâmetros vencedores já estão integrados no código final de produção (**`codigos/esteira_seletora/esteira_seletora.ino`**, derivado do legado `codigos/esteira/esteira.ino`) e configurados como padrão neste sketch de bancada.

**Sketch:** `codigos/04_melhoria_servos/04_melhoria_servos.ino` (`115200 bps`, `NL` ou `CR+NL`).

**Hardware atual da bancada:**
- **Motor 24 V (`4632-370-CE`):** Ponte H `L298N` (`5V-EN` removido, `Vlogic=5V` do Arduino UNO, potência `24 V` da fonte `ASTRALED FA-6041`) — `ENA=D11`, `IN1=D12`, `IN2=D13` (`PWM` padrão `180`).
- **IRs (`E18-D80NK`, trimpots ajustados fisicamente, `DEBOUNCE=50 ms`):** `E1=D6` (Verde), `E2=D7` (Azul), `E3=D8` (Vermelho Desbotado).
- **Servos (`MG90S`):** `E1=D4` (Verde), `E2=D3` (Azul), `E3=D2` (Vermelho Desbotado).

---

## 1. Modos de Ejeção Disponíveis para Teste

| Modo | Comando | Comportamento ao IR detectar a caixa | Status |
| :--- | :--- | :--- | :--- |
| **1 — Defletor / Guia** | `MODO:1` | Abre imediatamente para `angDesvio` e segura por `TEMPO` ms | Alternativo |
| **2 — Empurrão Ativo** | `MODO:2` | Aguarda `ATRASO` ms e varre rápido até `angDesvio`, segurando `TEMPO` ms | Alternativo |
| **3 — Guia + Empurrão** | `MODO:3` | Vai para `angGuia`, aguarda `ATRASO` ms e empurra até `angDesvio` | Alternativo |
| **4 — Rampa Suave (Padrão Final)** | `MODO:4` | Deslocamento linear progressivo **`0° → 60°` em `1500 ms`**, mantém **`60°` por `2200 ms`** e retorna a **`0°`** | **Adotado em `esteira_seletora.ino`** |

---

## 2. Comandos no Monitor Serial (`115200 bps`)

- **`START`** (`L`) — Liga / desliga a esteira via Ponte H `L298N` (`D11`/`D12`/`D13`)
- **`V:<0-255>`** — Velocidade PWM da esteira (padrão final: `180`)
- **`EST:<1|2|3>`** — Seleciona o estágio (`1`: `D6`+`D4` Verde, `2`: `D7`+`D3` Azul, `3`: `D8`+`D2` Verm.Desb.)
- **`MODO:<1|2|3|4>`** — Alterna entre Defletor (`1`), Empurrão (`2`), Guia+Empurrão (`3`) e **Rampa Suave (`4`, padrão final)**
- **`ANG:<repouso>,<desvio>`** — Ajusta ângulos ao vivo (padrão final: `ANG:0,60`)
- **`SUBIDA:<ms>`** — Duração da rampa linear no `MODO:4` (padrão final: `1500 ms`)
- **`GUIA:<ang>`** — Ângulo intermediário do `MODO:3` (ex.: `GUIA:30`)
- **`ATRASO:<ms>`** — Atraso após o IR no `MODO:2` / `MODO:3` (`0` a `3000 ms`, padrão `0`)
- **`TEMPO:<ms>`** — Tempo segurando na posição final (`50` a `5000 ms`, padrão final: `2200 ms`)
- **`TESTE`** (`T`) — Dispara manualmente o ciclo atual (sem passar caixa)
- **`S`** (`STATUS`) — Exibe todos os parâmetros atuais

---

## 3. Resultados Finais Consolidados (`esteira_seletora/esteira_seletora.ino`)

| Parâmetro | Estágio 1 — Verde (`D6` / `D4`) | Estágio 2 — Azul (`D7` / `D3`) | Estágio 3 — Verm.Desb. (`D8` / `D2`) |
| :--- | :--- | :--- | :--- |
| **Modo escolhido** | `4` — Rampa Suave | `4` — Rampa Suave | `4` — Rampa Suave |
| **`angRepouso` (`ANG_ORIGEM`)** | `0°` | `0°` | `0°` |
| **`angDesvio` (`ANG_ATIVO`)** | `60°` | `60°` | `60°` |
| **`SUBIDA` (`TEMPO_SUBIDA_MS`)** | `1500 ms` | `1500 ms` | `1500 ms` |
| **`TEMPO` (`TEMPO_SERVO_MS`)** | `2200 ms` | `2200 ms` | `2200 ms` |
| **Debounce IR / Ajuste físico** | `50 ms` + trimpot ajustado | `50 ms` + trimpot ajustado | `50 ms` + trimpot ajustado |
| **PWM nominal de produção (L298N `D11`)** | `255 / 255` | `255 / 255` | `255 / 255` |
