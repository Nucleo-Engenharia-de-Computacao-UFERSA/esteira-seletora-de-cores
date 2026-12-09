// ============================================================================
// 03_teste_servos.ino — Teste Isolado dos 3 Micro Servos MG90S
//
// Pinout e valores padrao alinhados ao codigo final (esteira_seletora/esteira_seletora.ino):
//   - Servo 1 (Estagio 1 / Verde     — ZV-102A) : D4
//   - Servo 2 (Estagio 2 / Azul      — ZV-102B) : D3
//   - Servo 3 (Estagio 3 / Verm.Desb — ZV-102C) : D2
//   - Descanso padrao (ANG_ORIGEM) : 0 deg
//   - Ativo padrao    (ANG_ATIVO)  : 60 deg (+60 relativo ao descanso)
//   - Tempo padrao de permanencia  : 2200 ms (rampa final: 1500 ms)
//
// Permite selecionar 1 servo por vez, visualizar sua posicao de descanso atual
// e comandar deslocamentos relativos ou pulsos (inclusive rampa final 'RAMPA').
// Monitor Serial: 115200 bps, terminador Nova Linha (NL) ou CR+NL.
// ============================================================================

#include <Arduino.h>
#include <Servo.h>
#include <ctype.h>
#include <stdlib.h>
#include <string.h>

constexpr uint8_t  NUM_SERVOS          = 3;
constexpr uint8_t  PINOS_SERVO[3]      = { 4, 3, 2 };  // E1=D4(Verde), E2=D3(Azul), E3=D2(Verm.)
constexpr uint8_t  ANG_ORIGEM_PADRAO   = 0;
constexpr uint8_t  ANG_ATIVO_PADRAO    = 60;
constexpr uint16_t TEMPO_SUBIDA_PADRAO = 1500;
constexpr uint16_t TEMPO_SEGURA_PADRAO = 2200;

Servo   servos[NUM_SERVOS];
uint8_t descanso[NUM_SERVOS] = { ANG_ORIGEM_PADRAO, ANG_ORIGEM_PADRAO, ANG_ORIGEM_PADRAO };
uint8_t atual[NUM_SERVOS]    = { ANG_ORIGEM_PADRAO, ANG_ORIGEM_PADRAO, ANG_ORIGEM_PADRAO };
int8_t  servoSel             = -1;  // -1=menu principal, 0..2=servo em teste
char    cmdBuf[32];
uint8_t cmdLen = 0;

const __FlashStringHelper* labelEstagio(uint8_t idx) {
  switch (idx) {
    case 0:  return F("E1-Verde");
    case 1:  return F("E2-Azul");
    case 2:  return F("E3-Verm.");
    default: return F("?");
  }
}

void moverServoAbsoluto(uint8_t idx, uint8_t ang) {
  if (ang > 180) ang = 180;
  servos[idx].write(ang);
  atual[idx] = ang;
}

void executarRampaFinal(uint8_t idx) {
  uint8_t ini = descanso[idx];
  uint8_t fim = ANG_ATIVO_PADRAO;
  Serial.print(F("[SERVO ")); Serial.print(idx + 1);
  Serial.print(F("] Rampa final ")); Serial.print(ini); Serial.print(F(" -> "));
  Serial.print(fim); Serial.print(F(" deg (")); Serial.print(TEMPO_SUBIDA_PADRAO);
  Serial.print(F(" ms) + segura ")); Serial.print(TEMPO_SEGURA_PADRAO); Serial.println(F(" ms..."));

  unsigned long t0 = millis();
  while ((millis() - t0) < TEMPO_SUBIDA_PADRAO) {
    unsigned long dt = millis() - t0;
    int16_t diff = static_cast<int16_t>(fim) - static_cast<int16_t>(ini);
    uint8_t ang  = static_cast<uint8_t>(static_cast<int16_t>(ini) +
                     (static_cast<int32_t>(diff) * static_cast<int32_t>(dt)) / TEMPO_SUBIDA_PADRAO);
    if (ang != atual[idx]) moverServoAbsoluto(idx, ang);
    delay(5);
  }
  moverServoAbsoluto(idx, fim);
  delay(TEMPO_SEGURA_PADRAO);
  moverServoAbsoluto(idx, ini);
  Serial.print(F("[SERVO ")); Serial.print(idx + 1);
  Serial.print(F("] Retornou ao descanso (")); Serial.print(ini); Serial.println(F(" deg)."));
}

void imprimirMenuPrincipal() {
  Serial.println(F("============= 03 — TESTE DE SERVO MOTORES (MG90S) ============="));
  for (uint8_t i = 0; i < NUM_SERVOS; i++) {
    Serial.print(F("  ")); Serial.print(i + 1);
    Serial.print(F(" : Testar Servo ")); Serial.print(i + 1);
    Serial.print(F(" [")); Serial.print(labelEstagio(i));
    Serial.print(F(" — D")); Serial.print(PINOS_SERVO[i]);
    Serial.print(F("] | descanso=")); Serial.print(descanso[i]);
    Serial.print(F(" deg | atual=")); Serial.print(atual[i]); Serial.println(F(" deg"));
  }
  Serial.println(F("  Padrao final (esteira_seletora.ino): 0 -> 60 deg (rampa 1500 ms + 2200 ms)."));
  Serial.println(F("  Regra: apenas 1 servo e testado por vez (demais ficam em descanso)."));
  Serial.println(F("==============================================================="));
}

void imprimirStatusServoSelecionado() {
  uint8_t i   = static_cast<uint8_t>(servoSel);
  int16_t rel = static_cast<int16_t>(atual[i]) - static_cast<int16_t>(descanso[i]);

  Serial.println(F("---------------------------------------------------------------"));
  Serial.print(F("[SERVO ")); Serial.print(i + 1);
  Serial.print(F(" — ")); Serial.print(labelEstagio(i));
  Serial.print(F(" — Pino D")); Serial.print(PINOS_SERVO[i]); Serial.println(']');
  Serial.print(F("  Posicao de DESCANSO atual : ")); Serial.print(descanso[i]); Serial.println(F(" deg"));
  Serial.print(F("  Posicao ATUAL do eixo     : ")); Serial.print(atual[i]);
  Serial.print(F(" deg (relativo ao descanso: "));
  if (rel > 0) Serial.print('+');
  Serial.print(rel); Serial.println(F(" deg)"));
  Serial.print(F("  Faixa relativa disponivel : "));
  Serial.print(-static_cast<int16_t>(descanso[i])); Serial.print(F(" deg ate +"));
  Serial.print(180 - descanso[i]); Serial.println(F(" deg (limites fisicos 0..180)"));
  Serial.println(F("  Comandos:"));
  Serial.println(F("    0 | +30 | +45 | +60 | +90 (ou delta) : gira relativo ao descanso"));
  Serial.println(F("    RAMPA         : ciclo padrao final (0->60 em 1500ms + 2200ms -> 0)"));
  Serial.println(F("    DESC:<0..180> : define nova posicao de descanso (padrao final: 0)"));
  Serial.println(F("    ABS:<0..180>  : move para angulo absoluto direto (ex.: ABS:60)"));
  Serial.println(F("    PULSO:<delta>[,<ms>] : vai ao angulo, segura <ms> (padrao 2200) e volta"));
  Serial.println(F("    SAIR          : retorna o servo ao descanso e volta ao menu"));
  Serial.println(F("---------------------------------------------------------------"));
}

void aplicarDeslocamento(uint8_t idx, int16_t delta, bool pulsoRetorno, uint16_t tempoMs = TEMPO_SEGURA_PADRAO) {
  int16_t alvo = static_cast<int16_t>(descanso[idx]) + delta;

  if (alvo < 0 || alvo > 180) {
    Serial.print(F("[LIMITE FISICO] Com descanso=")); Serial.print(descanso[idx]);
    Serial.print(F(" deg, o deslocamento "));
    if (delta > 0) Serial.print('+');
    Serial.print(delta);
    Serial.print(F(" deg resulta em ")); Serial.print(alvo);
    Serial.println(F(" deg (fora da faixa 0..180 deg do MG90S)."));
    if (descanso[idx] == 0 && delta < 0) {
      Serial.println(F("  Dica: como o descanso esta em 0 deg, so ha curso positivo (+30, +60, +90...)."));
    }
    return;
  }

  moverServoAbsoluto(idx, static_cast<uint8_t>(alvo));
  Serial.print(F("[SERVO ")); Serial.print(idx + 1);
  Serial.print(F("] Descanso=")); Serial.print(descanso[idx]);
  Serial.print(F(" deg | Delta="));
  if (delta > 0) Serial.print('+');
  Serial.print(delta);
  Serial.print(F(" deg => Posicao absoluta=")); Serial.print(alvo); Serial.println(F(" deg"));

  if (pulsoRetorno) {
    delay(tempoMs);
    moverServoAbsoluto(idx, descanso[idx]);
    Serial.print(F("[SERVO ")); Serial.print(idx + 1);
    Serial.print(F("] Segurou ")); Serial.print(tempoMs);
    Serial.print(F(" ms e retornou ao descanso (")); Serial.print(descanso[idx]); Serial.println(F(" deg)."));
  }
}

bool pareceNumeroComSinal(const char* s) {
  if (s == nullptr || s[0] == '\0') return false;
  if (*s == '+' || *s == '-') s++;
  if (*s == '\0') return false;
  while (*s != '\0') {
    if (!isdigit(static_cast<unsigned char>(*s))) return false;
    s++;
  }
  return true;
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

  if (servoSel < 0) {
    if (len == 1 && cmd[0] >= '1' && cmd[0] <= '3') {
      servoSel = static_cast<int8_t>(cmd[0] - '1');
      for (uint8_t i = 0; i < NUM_SERVOS; i++) moverServoAbsoluto(i, descanso[i]);
      imprimirStatusServoSelecionado();
      return;
    }
    imprimirMenuPrincipal();
    return;
  }

  uint8_t idx = static_cast<uint8_t>(servoSel);

  if (!strcmp(cmd, "SAIR") || !strcmp(cmd, "V") || !strcmp(cmd, "VOLTAR")) {
    moverServoAbsoluto(idx, descanso[idx]);
    servoSel = -1;
    imprimirMenuPrincipal();
    return;
  }
  if (!strcmp(cmd, "RAMPA")) {
    executarRampaFinal(idx);
    return;
  }
  if (!strncmp(cmd, "DESC:", 5)) {
    int v = atoi(cmd + 5);
    if (v < 0 || v > 180) { Serial.println(F("[ERRO] Descanso deve ser entre 0 e 180.")); return; }
    descanso[idx] = static_cast<uint8_t>(v);
    moverServoAbsoluto(idx, descanso[idx]);
    imprimirStatusServoSelecionado();
    return;
  }
  if (!strncmp(cmd, "ABS:", 4)) {
    int v = atoi(cmd + 4);
    if (v < 0 || v > 180) { Serial.println(F("[ERRO] Angulo absoluto deve ser 0..180.")); return; }
    moverServoAbsoluto(idx, static_cast<uint8_t>(v));
    imprimirStatusServoSelecionado();
    return;
  }
  if (!strncmp(cmd, "PULSO:", 6)) {
    const char* vg = strchr(cmd + 6, ',');
    uint16_t ms = (vg != nullptr) ? static_cast<uint16_t>(atol(vg + 1)) : TEMPO_SEGURA_PADRAO;
    if (ms < 50) ms = 50;
    if (ms > 5000) ms = 5000;
    aplicarDeslocamento(idx, static_cast<int16_t>(atoi(cmd + 6)), true, ms);
    return;
  }
  if (pareceNumeroComSinal(cmd)) {
    aplicarDeslocamento(idx, static_cast<int16_t>(atoi(cmd)), false);
    return;
  }
  if (!strcmp(cmd, "H") || !strcmp(cmd, "?")) {
    imprimirStatusServoSelecionado();
    return;
  }
  Serial.println(F("[ERRO] Digite +60, 0, RAMPA, DESC:<ang>, ABS:<ang>, PULSO:<delta>[,<ms>] ou SAIR."));
}

void setup() {
  Serial.begin(115200);
  for (uint8_t i = 0; i < NUM_SERVOS; i++) {
    servos[i].write(descanso[i]);
    servos[i].attach(PINOS_SERVO[i]);
  }
  Serial.println();
  imprimirMenuPrincipal();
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
}
