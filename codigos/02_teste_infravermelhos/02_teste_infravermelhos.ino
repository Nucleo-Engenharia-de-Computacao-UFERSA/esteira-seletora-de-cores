// ============================================================================
// 02_teste_infravermelhos.ino — Teste em Tempo Real dos 4 Sensores IR (E18-D80NK)
//
// Pinout e parametros padrao alinhados ao codigo final (esteira_seletora/esteira_seletora.ino):
//   - Sensor 1 (Entrada / Sensor de cor — ZT-101)  : D5
//   - Sensor 2 (Estagio 1 / Verde       — ZT-102A) : D6
//   - Sensor 3 (Estagio 2 / Azul        — ZT-102B) : D7
//   - Sensor 4 (Estagio 3 / Verm.Desb.  — ZT-102C) : D8
//   - DEBOUNCE_MS = 50 ms (INPUT_PULLUP, saida NPN NO ativa em LOW)
//
// Nota fisica: os trimpots (potenciometros) traseiros dos sensores E18-D80NK
// foram ajustados na bancada para a distancia real das caixas sobre a esteira.
// Monitor Serial: 115200 bps, terminador Nova Linha (NL) ou CR+NL.
// ============================================================================

#include <Arduino.h>
#include <ctype.h>
#include <string.h>

constexpr uint8_t       NUM_SENSORES       = 4;
constexpr unsigned long DEBOUNCE_MS        = 50UL;   // Padrao final (esteira_seletora.ino)
constexpr unsigned long INTERVALO_LIVE_MS  = 150UL;  // Atualizacao constante no Serial
constexpr uint8_t       PINOS_IR[4]        = { 5, 6, 7, 8 };

struct CanalIR {
  bool          brutoAnt;
  bool          estavel;
  unsigned long ultMudancaMs;
  unsigned long inicioDetMs;
  unsigned long ultDuracaoMs;
  uint16_t      contagem;
};

CanalIR       irs[NUM_SENSORES];
int8_t        modoTeste   = -1;  // -1=menu, 0..3=tempo real 1 sensor, 4=tempo real todos os 4
unsigned long ultPrintMs  = 0;
char          cmdBuf[32];
uint8_t       cmdLen      = 0;

const __FlashStringHelper* nomeCurto(uint8_t idx) {
  switch (idx) {
    case 0:  return F("IR1(D5/Ent)");
    case 1:  return F("IR2(D6/E1-VD)");
    case 2:  return F("IR3(D7/E2-AZ)");
    case 3:  return F("IR4(D8/E3-VM)");
    default: return F("?");
  }
}

void imprimirMenu() {
  Serial.println(F("========== 02 — TESTE EM TEMPO REAL DOS 4 SENSORES IR =========="));
  Serial.println(F("  1 : Tempo real — IR 1 Entrada / Cor    (D5)"));
  Serial.println(F("  2 : Tempo real — IR 2 Estagio 1 Verde  (D6)"));
  Serial.println(F("  3 : Tempo real — IR 3 Estagio 2 Azul   (D7)"));
  Serial.println(F("  4 : Tempo real — IR 4 Estagio 3 Verm.  (D8)"));
  Serial.println(F("  T : Tempo real — TODOS os 4 sensores constantemente"));
  Serial.println(F("  S : Foto instantanea dos 4 sensores (1 leitura)"));
  Serial.println(F("  P : Parar atualizacao e voltar ao menu"));
  Serial.println(F("  Z : Zerar contadores e duracoes"));
  Serial.println(F("  (Debounce padrao final: 50 ms)"));
  Serial.println(F("================================================================"));
}

void imprimirSnapshot() {
  unsigned long agora = millis();
  Serial.println(F("--- LEITURA INSTANTANEA DOS 4 SENSORES IR ---"));
  for (uint8_t i = 0; i < NUM_SENSORES; i++) {
    Serial.print(F("  ")); Serial.print(nomeCurto(i)); Serial.print(F(" => "));
    if (irs[i].estavel) {
      Serial.print(F("[OBJETO DETECTADO ")); Serial.print(agora - irs[i].inicioDetMs); Serial.print(F(" ms]"));
    } else {
      Serial.print(F("[LIVRE]"));
    }
    Serial.print(F(" | det=")); Serial.print(irs[i].contagem);
    Serial.print(F(" | ultDur=")); Serial.print(irs[i].ultDuracaoMs); Serial.println(F(" ms"));
  }
}

void imprimirLinhaTempoReal(unsigned long agora) {
  if (modoTeste >= 0 && modoTeste < NUM_SENSORES) {
    uint8_t i = static_cast<uint8_t>(modoTeste);
    Serial.print(nomeCurto(i)); Serial.print(F(" => "));
    if (irs[i].estavel) {
      Serial.print(F("[OBJETO DETECTADO | tempo="));
      Serial.print(agora - irs[i].inicioDetMs);
      Serial.print(F(" ms]"));
    } else {
      Serial.print(F("[LIVRE]"));
    }
    Serial.print(F(" | det=")); Serial.print(irs[i].contagem);
    Serial.print(F(" | ultDur=")); Serial.print(irs[i].ultDuracaoMs); Serial.println(F(" ms"));
    return;
  }

  if (modoTeste == 4) {
    for (uint8_t i = 0; i < NUM_SENSORES; i++) {
      if (i > 0) Serial.print(F(" | "));
      Serial.print(nomeCurto(i)); Serial.print(':');
      if (irs[i].estavel) {
        Serial.print(F("[DET ")); Serial.print(agora - irs[i].inicioDetMs); Serial.print(F("ms]"));
      } else {
        Serial.print(F("[LIVRE]"));
      }
    }
    Serial.println();
  }
}

void processarLinha(const char* bruta) {
  char cmd[32];
  uint8_t len = 0;
  while (*bruta == ' ' || *bruta == '\t') bruta++;
  while (*bruta != '\0' && static_cast<size_t>(len + 1) < sizeof(cmd)) {
    cmd[len++] = static_cast<char>(toupper(static_cast<unsigned char>(*bruta++)));
  }
  while (len > 0 && (cmd[len - 1] == ' ' || cmd[len - 1] == '\t')) len--;
  cmd[len] = '\0';
  if (len == 0) return;

  if (len == 1 && cmd[0] >= '1' && cmd[0] <= '4') {
    modoTeste  = static_cast<int8_t>(cmd[0] - '1');
    ultPrintMs = 0;
    Serial.print(F("[TEMPO REAL] ")); Serial.print(nomeCurto(static_cast<uint8_t>(modoTeste)));
    Serial.println(F(" (envie 'P' para parar)."));
    return;
  }
  if (!strcmp(cmd, "T") || !strcmp(cmd, "TODOS")) {
    modoTeste  = 4;
    ultPrintMs = 0;
    Serial.println(F("[TEMPO REAL] TODOS os 4 sensores (envie 'P' para parar)."));
    return;
  }
  if (!strcmp(cmd, "P") || !strcmp(cmd, "PARAR") || !strcmp(cmd, "SAIR") || !strcmp(cmd, "0")) {
    modoTeste = -1;
    imprimirMenu();
    return;
  }
  if (!strcmp(cmd, "S") || !strcmp(cmd, "STATUS")) { imprimirSnapshot(); return; }
  if (!strcmp(cmd, "Z") || !strcmp(cmd, "ZERAR")) {
    for (uint8_t i = 0; i < NUM_SENSORES; i++) { irs[i].contagem = 0; irs[i].ultDuracaoMs = 0; }
    Serial.println(F("[OK] Contadores e duracoes zerados."));
    return;
  }
  if (!strcmp(cmd, "H") || !strcmp(cmd, "?")) { imprimirMenu(); return; }
  Serial.println(F("[ERRO] Use 1, 2, 3, 4, T, S, P ou Z."));
}

void setup() {
  Serial.begin(115200);
  unsigned long agora = millis();
  for (uint8_t i = 0; i < NUM_SENSORES; i++) {
    pinMode(PINOS_IR[i], INPUT_PULLUP);
    bool det = (digitalRead(PINOS_IR[i]) == LOW);
    irs[i]   = { det, det, agora, agora, 0, 0 };
  }
  Serial.println();
  imprimirMenu();
  imprimirSnapshot();
}

void loop() {
  while (Serial.available() > 0) {
    char c = static_cast<char>(Serial.read());
    if (c == '\r' || c == '\n') {
      if (cmdLen > 0) { cmdBuf[cmdLen] = '\0'; processarLinha(cmdBuf); cmdLen = 0; }
    } else if (static_cast<size_t>(cmdLen + 1) < sizeof(cmdBuf)) {
      cmdBuf[cmdLen++] = c;
    }
  }

  unsigned long agora = millis();
  bool houveMudancaNoModo = false;

  for (uint8_t i = 0; i < NUM_SENSORES; i++) {
    bool bruto = (digitalRead(PINOS_IR[i]) == LOW);
    if (bruto != irs[i].brutoAnt) {
      irs[i].brutoAnt     = bruto;
      irs[i].ultMudancaMs = agora;
    }
    if ((agora - irs[i].ultMudancaMs) >= DEBOUNCE_MS && bruto != irs[i].estavel) {
      irs[i].estavel = bruto;
      if (bruto) {
        irs[i].contagem++;
        irs[i].inicioDetMs = agora;
      } else {
        irs[i].ultDuracaoMs = agora - irs[i].inicioDetMs;
        if (modoTeste == static_cast<int8_t>(i) || modoTeste == 4) {
          Serial.print(F("  >>> [PASSAGEM] ")); Serial.print(nomeCurto(i));
          Serial.print(F(" ficou detectado por ")); Serial.print(irs[i].ultDuracaoMs);
          Serial.print(F(" ms (total=")); Serial.print(irs[i].contagem); Serial.println(')');
        }
      }
      if (modoTeste == static_cast<int8_t>(i) || modoTeste == 4) {
        houveMudancaNoModo = true;
      }
    }
  }

  if (modoTeste >= 0 && (houveMudancaNoModo || (agora - ultPrintMs) >= INTERVALO_LIVE_MS)) {
    ultPrintMs = agora;
    imprimirLinhaTempoReal(agora);
  }
}
