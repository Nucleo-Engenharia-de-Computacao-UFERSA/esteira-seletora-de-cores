// ============================================================================
// 04_melhoria_servos.ino — Bancada de Ajuste de Ejecao (Angulo, Rampa e Empurrao)
//
// Pinout e parametros padrao alinhados ao codigo final (esteira_seletora/esteira_seletora.ino):
//   - Motor 24V via Ponte H L298N (5V-EN removido, Vlogic=5V do Arduino UNO):
//       ENA (PWM) = D11 | IN1 = D12 | IN2 = D13 | PWM padrao = 180
//   - IRs Estagios 1..3: D6 (Verde), D7 (Azul), D8 (Verm.Desb.) | DEBOUNCE = 50 ms
//   - Servos 1..3 (MG90S): D4 (Verde), D3 (Azul), D2 (Verm.Desb.)
//
// Modos testaveis em tempo real via Monitor Serial (115200 bps, NL ou CR+NL):
//   MODO 1 — DEFLETOR      : abre imediato no angulo de desvio e segura TEMPO ms
//   MODO 2 — EMPURRAO ATIVO: aguarda ATRASO ms apos o IR e varre rapido p/ fora
//   MODO 3 — GUIA+EMPURRAO : vai p/ angulo GUIA, aguarda ATRASO ms e empurra ate desvio
//   MODO 4 — RAMPA SUAVE   : PADRAO FINAL (esteira_seletora.ino) — rampa linear 0->60 deg
//                            em SUBIDA (1500 ms) + segura TEMPO (2200 ms) -> 0 deg
// ============================================================================

#include <Arduino.h>
#include <Servo.h>
#include <ctype.h>
#include <stdlib.h>
#include <string.h>

constexpr uint8_t       PIN_ENA         = 11;
constexpr uint8_t       PIN_IN1         = 12;
constexpr uint8_t       PIN_IN2         = 13;
constexpr uint8_t       PINOS_IR[3]     = { 6, 7, 8 };  // E1=D6(Verde), E2=D7(Azul), E3=D8(Verm.)
constexpr uint8_t       PINOS_SERVO[3]  = { 4, 3, 2 };  // E1=D4(Verde), E2=D3(Azul), E3=D2(Verm.)
constexpr unsigned long DEBOUNCE_IR_MS  = 50UL;
constexpr unsigned long RETORNO_MS      = 200UL;

Servo    servos[3];
uint8_t  estagioSel    = 1;     // Estagio em teste (1=Verde, 2=Azul, 3=Verm.)
uint8_t  modoAtual     = 4;     // Padrao final: 4=Rampa Suave (0->60 em 1500ms + 2200ms)
uint8_t  angRepouso    = 0;     // Padrao final (ANG_ORIGEM = 0 deg)
uint8_t  angGuia       = 30;    // Angulo intermediario (usado no MODO 3)
uint8_t  angDesvio     = 60;    // Padrao final (ANG_ATIVO = 60 deg)
uint16_t atrasoMs      = 0;     // Atraso apos IR antes do empurrao (MODO 2 e 3)
uint16_t tempoSubidaMs = 1500;  // Padrao final (TEMPO_SUBIDA_MS = 1500 ms, MODO 4)
uint16_t tempoSegMs    = 2200;  // Padrao final (TEMPO_SERVO_MS = 2200 ms)
uint8_t  pwmConfig     = 180;
bool     esteiraOn     = false;

// Estado do IR selecionado
bool          irBrutoAnt   = false;
bool          irEstavel    = false;
unsigned long irMudancaMs  = 0;

// Maquina de estados nao-bloqueante do servo em teste
// 0=repouso, 1=aguardando atraso ou executando rampa, 2=segurando no desvio, 3=retornando
uint8_t       faseServo    = 0;
uint8_t       angAtualSel  = 0;
unsigned long inicioFaseMs = 0;

char    cmdBuf[64];
uint8_t cmdLen = 0;

void atualizarMotor() {
  if (!esteiraOn || pwmConfig == 0) {
    digitalWrite(PIN_IN1, LOW);
    digitalWrite(PIN_IN2, LOW);
    analogWrite(PIN_ENA, 0);
  } else {
    digitalWrite(PIN_IN1, HIGH);
    digitalWrite(PIN_IN2, LOW);
    analogWrite(PIN_ENA, pwmConfig);
  }
}

void todosServosEmRepouso() {
  for (uint8_t i = 0; i < 3; i++) servos[i].write(angRepouso);
  angAtualSel = angRepouso;
  faseServo   = 0;
}

const __FlashStringHelper* nomeModo(uint8_t m) {
  switch (m) {
    case 1:  return F("1-DEFLETOR (imediato)");
    case 2:  return F("2-EMPURRAO ATIVO (atraso -> varredura)");
    case 3:  return F("3-GUIA+EMPURRAO (guia -> atraso -> empurrao)");
    case 4:  return F("4-RAMPA SUAVE [PADRAO FINAL] (rampa linear -> segura -> 0)");
    default: return F("?");
  }
}

void imprimirStatus() {
  Serial.println(F("------------------ PARAMETROS ATUAIS ------------------"));
  Serial.print(F("  Esteira : ")); Serial.print(esteiraOn ? F("LIGADA") : F("DESLIGADA"));
  Serial.print(F(" | L298N ENA=D11 IN1=D12 IN2=D13 | PWM=")); Serial.println(pwmConfig);
  Serial.print(F("  Estagio : E")); Serial.print(estagioSel);
  Serial.print(F(" (IR=D")); Serial.print(PINOS_IR[estagioSel - 1]);
  Serial.print(F(", Servo=D")); Serial.print(PINOS_SERVO[estagioSel - 1]); Serial.println(')');
  Serial.print(F("  Modo    : ")); Serial.println(nomeModo(modoAtual));
  Serial.print(F("  Angulos : repouso=")); Serial.print(angRepouso);
  Serial.print(F(" deg | guia=")); Serial.print(angGuia);
  Serial.print(F(" deg | desvio=")); Serial.print(angDesvio); Serial.println(F(" deg"));
  Serial.print(F("  Tempos  : subida=")); Serial.print(tempoSubidaMs);
  Serial.print(F(" ms | atraso=")); Serial.print(atrasoMs);
  Serial.print(F(" ms | segura=")); Serial.print(tempoSegMs); Serial.println(F(" ms"));
  Serial.println(F("-------------------------------------------------------"));
}

void imprimirMenu() {
  Serial.println(F("============ 04 — MELHORIA E AJUSTE DE SERVOS ============"));
  Serial.println(F("  START (ou L)       : Liga / Desliga a esteira (Ponte H L298N)"));
  Serial.println(F("  V:<0-255>          : Ajusta velocidade PWM (padrao: 180)"));
  Serial.println(F("  EST:<1|2|3>        : Estagio (1=D6/D4 VD | 2=D7/D3 AZ | 3=D8/D2 VM)"));
  Serial.println(F("  MODO:<1|2|3|4>     : 1=Defl | 2=Emp | 3=Guia+Emp | 4=Rampa [FINAL]"));
  Serial.println(F("  ANG:<rep>,<desv>   : Angulos repouso/desvio (padrao: ANG:0,60)"));
  Serial.println(F("  SUBIDA:<ms>        : Duracao da rampa MODO 4 (padrao: 1500 ms)"));
  Serial.println(F("  GUIA:<ang>         : Angulo intermediario MODO 3 (ex.: GUIA:30)"));
  Serial.println(F("  ATRASO:<ms>        : Atraso apos IR MODO 2/3 (0..3000 ms)"));
  Serial.println(F("  TEMPO:<ms>         : Tempo segurando no desvio (padrao: 2200 ms)"));
  Serial.println(F("  TESTE (ou T)       : Dispara ciclo manual agora"));
  Serial.println(F("  S (STATUS) | H     : Mostra parametros / menu"));
  Serial.println(F("=========================================================="));
}

void dispararCiclo(unsigned long agora, bool manual) {
  if (faseServo != 0) return;  // Apenas 1 ciclo por vez
  uint8_t idx = estagioSel - 1;

  Serial.print(manual ? F("[MANUAL E") : F("[IR E"));
  Serial.print(estagioSel); Serial.print(F("] "));

  if (modoAtual == 1) {
    servos[idx].write(angDesvio);
    angAtualSel  = angDesvio;
    faseServo    = 2;
    inicioFaseMs = agora;
    Serial.print(F("DEFLETOR -> ")); Serial.print(angDesvio);
    Serial.print(F(" deg (segurando ")); Serial.print(tempoSegMs); Serial.println(F(" ms)"));
  } else if (modoAtual == 2) {
    if (atrasoMs == 0) {
      servos[idx].write(angDesvio);
      angAtualSel  = angDesvio;
      faseServo    = 2;
      inicioFaseMs = agora;
      Serial.print(F("EMPURRAO imediato -> ")); Serial.print(angDesvio); Serial.println(F(" deg"));
    } else {
      faseServo    = 1;
      inicioFaseMs = agora;
      Serial.print(F("Aguardando ")); Serial.print(atrasoMs); Serial.println(F(" ms p/ empurrao..."));
    }
  } else if (modoAtual == 3) {
    servos[idx].write(angGuia);
    angAtualSel  = angGuia;
    faseServo    = 1;
    inicioFaseMs = agora;
    Serial.print(F("GUIA -> ")); Serial.print(angGuia);
    Serial.print(F(" deg | aguardando ")); Serial.print(atrasoMs); Serial.println(F(" ms p/ empurrao..."));
  } else {  // MODO 4: Rampa suave (padrao final esteira_seletora.ino)
    servos[idx].write(angRepouso);
    angAtualSel  = angRepouso;
    faseServo    = 1;
    inicioFaseMs = agora;
    Serial.print(F("RAMPA ")); Serial.print(angRepouso); Serial.print(F(" -> "));
    Serial.print(angDesvio); Serial.print(F(" deg em ")); Serial.print(tempoSubidaMs);
    Serial.print(F(" ms + segura ")); Serial.print(tempoSegMs); Serial.println(F(" ms"));
  }
}

void atualizarServo(unsigned long agora) {
  if (faseServo == 0) return;
  uint8_t idx = estagioSel - 1;

  if (faseServo == 1) {
    if (modoAtual == 4) {
      unsigned long dt = agora - inicioFaseMs;
      if (tempoSubidaMs == 0 || dt >= tempoSubidaMs) {
        servos[idx].write(angDesvio);
        angAtualSel  = angDesvio;
        faseServo    = 2;
        inicioFaseMs = agora;
      } else {
        int16_t diff = static_cast<int16_t>(angDesvio) - static_cast<int16_t>(angRepouso);
        uint8_t ang  = static_cast<uint8_t>(static_cast<int16_t>(angRepouso) +
                         (static_cast<int32_t>(diff) * static_cast<int32_t>(dt)) / tempoSubidaMs);
        if (ang != angAtualSel) {
          angAtualSel = ang;
          servos[idx].write(ang);
        }
      }
    } else if ((agora - inicioFaseMs) >= atrasoMs) {
      servos[idx].write(angDesvio);
      angAtualSel  = angDesvio;
      faseServo    = 2;
      inicioFaseMs = agora;
      Serial.print(F("  >> EMPURRAO -> ")); Serial.print(angDesvio);
      Serial.print(F(" deg (segurando ")); Serial.print(tempoSegMs); Serial.println(F(" ms)"));
    }
  } else if (faseServo == 2 && (agora - inicioFaseMs) >= tempoSegMs) {
    servos[idx].write(angRepouso);
    angAtualSel  = angRepouso;
    faseServo    = 3;
    inicioFaseMs = agora;
    Serial.print(F("  >> Retornando ao repouso (")); Serial.print(angRepouso); Serial.println(F(" deg)"));
  } else if (faseServo == 3 && (agora - inicioFaseMs) >= RETORNO_MS) {
    faseServo = 0;
    Serial.println(F("  >> Ciclo concluido (pronto)."));
  }
}

void processarLinha(const char* bruta, unsigned long agora) {
  char cmd[64];
  uint8_t len = 0;
  while (*bruta == ' ' || *bruta == '\t') bruta++;
  while (*bruta != '\0' && static_cast<size_t>(len + 1) < sizeof(cmd)) {
    cmd[len++] = static_cast<char>(toupper(static_cast<unsigned char>(*bruta++)));
  }
  while (len > 0 && (cmd[len - 1] == ' ' || cmd[len - 1] == '\t')) len--;
  cmd[len] = '\0';
  if (len == 0) return;

  if (!strcmp(cmd, "START") || !strcmp(cmd, "STOP") || !strcmp(cmd, "L") || !strcmp(cmd, "P")) {
    esteiraOn = !esteiraOn;
    atualizarMotor();
    Serial.println(esteiraOn ? F("[ESTEIRA] LIGADA") : F("[ESTEIRA] DESLIGADA"));
    return;
  }
  if (!strncmp(cmd, "V:", 2)) {
    long v = atol(cmd + 2);
    if (v < 0) v = 0;
    if (v > 255) v = 255;
    pwmConfig = static_cast<uint8_t>(v);
    atualizarMotor();
    Serial.print(F("[PWM] ")); Serial.println(pwmConfig);
    return;
  }
  if (!strncmp(cmd, "EST:", 4)) {
    int e = atoi(cmd + 4);
    if (e < 1 || e > 3) { Serial.println(F("[ERRO] Use EST:1, EST:2 ou EST:3.")); return; }
    todosServosEmRepouso();
    estagioSel = static_cast<uint8_t>(e);
    irEstavel  = (digitalRead(PINOS_IR[estagioSel - 1]) == LOW);
    irBrutoAnt = irEstavel;
    imprimirStatus();
    return;
  }
  if (!strncmp(cmd, "MODO:", 5)) {
    int m = atoi(cmd + 5);
    if (m < 1 || m > 4) { Serial.println(F("[ERRO] Use MODO:1, MODO:2, MODO:3 ou MODO:4.")); return; }
    todosServosEmRepouso();
    modoAtual = static_cast<uint8_t>(m);
    imprimirStatus();
    return;
  }
  if (!strncmp(cmd, "ANG:", 4)) {
    const char* vg = strchr(cmd + 4, ',');
    if (!vg) { Serial.println(F("[ERRO] Use ANG:<repouso>,<desvio> (ex.: ANG:0,60)")); return; }
    int r = atoi(cmd + 4), d = atoi(vg + 1);
    if (r < 0 || r > 180 || d < 0 || d > 180) { Serial.println(F("[ERRO] Angulos entre 0 e 180.")); return; }
    angRepouso = static_cast<uint8_t>(r);
    angDesvio  = static_cast<uint8_t>(d);
    todosServosEmRepouso();
    imprimirStatus();
    return;
  }
  if (!strncmp(cmd, "SUBIDA:", 7)) {
    long ms = atol(cmd + 7);
    if (ms < 0) ms = 0;
    if (ms > 5000) ms = 5000;
    tempoSubidaMs = static_cast<uint16_t>(ms);
    imprimirStatus();
    return;
  }
  if (!strncmp(cmd, "GUIA:", 5)) {
    int g = atoi(cmd + 5);
    if (g < 0 || g > 180) { Serial.println(F("[ERRO] GUIA entre 0 e 180.")); return; }
    angGuia = static_cast<uint8_t>(g);
    imprimirStatus();
    return;
  }
  if (!strncmp(cmd, "ATRASO:", 7)) {
    long ms = atol(cmd + 7);
    if (ms < 0) ms = 0;
    if (ms > 3000) ms = 3000;
    atrasoMs = static_cast<uint16_t>(ms);
    imprimirStatus();
    return;
  }
  if (!strncmp(cmd, "TEMPO:", 6)) {
    long ms = atol(cmd + 6);
    if (ms < 50) ms = 50;
    if (ms > 5000) ms = 5000;
    tempoSegMs = static_cast<uint16_t>(ms);
    imprimirStatus();
    return;
  }
  if (!strcmp(cmd, "TESTE") || !strcmp(cmd, "T")) { dispararCiclo(agora, true); return; }
  if (!strcmp(cmd, "S") || !strcmp(cmd, "STATUS")) { imprimirStatus(); return; }
  if (!strcmp(cmd, "H") || !strcmp(cmd, "?"))      { imprimirMenu(); return; }
  Serial.println(F("[ERRO] Comando desconhecido. Envie 'H' para ver o menu."));
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_ENA, OUTPUT);
  pinMode(PIN_IN1, OUTPUT);
  pinMode(PIN_IN2, OUTPUT);
  atualizarMotor();

  for (uint8_t i = 0; i < 3; i++) {
    pinMode(PINOS_IR[i], INPUT_PULLUP);
    servos[i].write(angRepouso);
    servos[i].attach(PINOS_SERVO[i]);
  }
  irEstavel  = (digitalRead(PINOS_IR[0]) == LOW);
  irBrutoAnt = irEstavel;

  Serial.println();
  imprimirMenu();
  imprimirStatus();
}

void loop() {
  unsigned long agora = millis();

  while (Serial.available() > 0) {
    char c = static_cast<char>(Serial.read());
    if (c == '\r' || c == '\n') {
      if (cmdLen > 0) { cmdBuf[cmdLen] = '\0'; processarLinha(cmdBuf, agora); cmdLen = 0; }
    } else if (static_cast<size_t>(cmdLen + 1) < sizeof(cmdBuf)) {
      cmdBuf[cmdLen++] = c;
    }
  }

  atualizarServo(agora);

  // Monitora o IR do estagio selecionado (dispara automaticamente ao passar caixa)
  uint8_t pinoIr = PINOS_IR[estagioSel - 1];
  bool bruto = (digitalRead(pinoIr) == LOW);
  if (bruto != irBrutoAnt) {
    irBrutoAnt  = bruto;
    irMudancaMs = agora;
  }
  if ((agora - irMudancaMs) >= DEBOUNCE_IR_MS && bruto != irEstavel) {
    irEstavel = bruto;
    if (bruto && esteiraOn) {
      dispararCiclo(agora, false);
    }
  }
}
