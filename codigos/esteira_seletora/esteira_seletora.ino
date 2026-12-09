// ============================================================================
// esteira_seletora.ino — Versao Final de Producao (Unidade Esteira Seletora ES-02)
//
// Baseado integralmente na configuracao validada em bancada (legado: esteira/esteira.ino),
// com acionamento automatico em modo default apos 5 s sem atividade na porta Serial:
//   - Fonte 24 V: ASTRALED FA-6041 (24 V CC / 2,5 A) -> Ponte H L298N (5V-EN removido)
//   - Motor 24 V (L298N, logica 5 V do Arduino UNO): ENA=D11, IN1=D12, IN2=D13 (PWM=255)
//   - Sensor de cor TCS34725: I2C hardware SDA/SCL (A4/A5), 50 kHz, 16x, 100 ms, log-ratio
//   - IRs (E18-D80NK, INPUT_PULLUP, ativo LOW, debounce 50 ms):
//       D5=Entrada/Cor | D6=E1(Verde) | D7=E2(Azul) | D8=E3(Verm.Desb)
//   - Servos MG90S: D4=E1(Verde) | D3=E2(Azul) | D2=E3(Verm.Desb)
//       rampa linear 0 -> 60 deg em 1500 ms + permanencia 2200 ms -> retorno 0 deg
//   - Auto-start: se nenhuma mensagem chegar na Serial em 5 s apos o boot,
//       ativa automaticamente no modo default com as configuracoes salvas/padrao.
//
// Monitor Serial: 115200 bps, terminador Nova Linha (NL) ou CR+NL.
// ============================================================================

#include <Arduino.h>
#include <Wire.h>
#include <EEPROM.h>
#include <Servo.h>
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

constexpr uint8_t       NUM_IR                 = 4;
constexpr uint8_t       PINOS_IR[NUM_IR]       = {5, 6, 7, 8};
constexpr uint8_t       IR_ENTRADA             = 5;
constexpr uint8_t       IR_VERDE               = 6;
constexpr uint8_t       IR_AZUL                = 7;
constexpr uint8_t       IR_VERMELHO            = 8;
constexpr unsigned long DEBOUNCE_MS            = 50UL;

constexpr uint8_t       NUM_SERVOS             = 3;
constexpr uint8_t       PINOS_SERVO[NUM_SERVOS]= {4, 3, 2};
constexpr uint8_t       ANG_ORIGEM             = 0;
constexpr uint8_t       ANG_ATIVO              = 60;
constexpr unsigned long TEMPO_SUBIDA_MS        = 1500UL;
constexpr unsigned long TEMPO_SERVO_MS         = 2200UL;

constexpr uint8_t       PIN_ENA                = 11;
constexpr uint8_t       PIN_IN1                = 12;
constexpr uint8_t       PIN_IN2                = 13;
constexpr uint8_t       PWM_DEFAULT            = 255;
constexpr unsigned long AUTO_START_MS          = 5000UL;  // 5 s sem mensagem serial -> ativa modo default

constexpr uint8_t  TCS_ADDR       = 0x29;
constexpr uint8_t  NUM_CORES      = 3;
constexpr float    TOLERANCIA_COR = 0.15f;
constexpr float    MARGEM_MINIMA  = 0.03f;
constexpr uint16_t CLEAR_MIN_DEF  = 40;
constexpr uint16_t EEPROM_MAGIC   = 0xE502;
constexpr uint8_t  EEPROM_VER_V4  = 4;
constexpr uint8_t  EEPROM_VER     = 5;

struct RefCor { float r, g, b; uint16_t clearMin; };

struct CfgV4 {
  uint16_t magic;
  uint8_t  versao, pwmVelocidade;
  RefCor   cores[NUM_CORES];
  uint8_t  destinoCor[NUM_CORES];
  uint16_t tempoServoMs[NUM_SERVOS];
  uint16_t checksum;
};

struct CfgEEPROM {
  uint16_t magic;
  uint8_t  versao, pwmVelocidade;
  RefCor   cores[NUM_CORES];
  uint8_t  destinoCor[NUM_CORES];
  uint16_t tempoServoMs[NUM_SERVOS];
  uint8_t  anguloRepouso[NUM_SERVOS];
  uint8_t  anguloAtivo[NUM_SERVOS];
  uint16_t checksum;
};

CfgEEPROM     cfg;
Servo         servos[NUM_SERVOS];
uint8_t       servoEstado[NUM_SERVOS]   = {0, 0, 0};
uint8_t       servoAngAtual[NUM_SERVOS] = {ANG_ORIGEM, ANG_ORIGEM, ANG_ORIGEM};
unsigned long servoInicio[NUM_SERVOS]   = {0, 0, 0};

bool          irAnt[NUM_IR]     = {false, false, false, false};
unsigned long irDeb[NUM_IR]     = {0, 0, 0, 0};
uint8_t       corArmada         = 0;
uint8_t       irAlvo            = 0;

bool          tcsOk             = false;
bool          monAtivo          = false;
bool          calibModo         = false;
bool          autoStartPendente = true;
unsigned long bootMs            = 0;
unsigned long monMs             = 0;
char          buf[48];
uint8_t       bufLen            = 0;
uint8_t       pwmAtual          = 0;
bool          motorLigado       = false;

int8_t idxServo(int pino) {
  for (uint8_t i = 0; i < NUM_SERVOS; i++) if (PINOS_SERVO[i] == pino) return i;
  return -1;
}

void dispararServo(uint8_t idx) {
  if (idx >= NUM_SERVOS) return;
  servoEstado[idx]   = 1;
  servoInicio[idx]   = millis();
  servoAngAtual[idx] = ANG_ORIGEM;
  servos[idx].write(ANG_ORIGEM);
}

void atualizarServos() {
  unsigned long agora = millis();
  for (uint8_t i = 0; i < NUM_SERVOS; i++) {
    if (servoEstado[i] == 1) {
      unsigned long dt = agora - servoInicio[i];
      if (dt >= TEMPO_SUBIDA_MS) {
        servos[i].write(ANG_ATIVO);
        servoAngAtual[i] = ANG_ATIVO;
        servoEstado[i]   = 2;
        servoInicio[i]   = agora;
      } else {
        uint8_t ang = ANG_ORIGEM + static_cast<uint8_t>((static_cast<uint32_t>(ANG_ATIVO - ANG_ORIGEM) * dt) / TEMPO_SUBIDA_MS);
        if (ang != servoAngAtual[i]) {
          servoAngAtual[i] = ang;
          servos[i].write(ang);
        }
      }
    } else if (servoEstado[i] == 2 && (agora - servoInicio[i]) >= TEMPO_SERVO_MS) {
      servos[i].write(ANG_ORIGEM);
      servoAngAtual[i] = ANG_ORIGEM;
      servoEstado[i]   = 0;
      Serial.print(F("[SV D")); Serial.print(PINOS_SERVO[i]); Serial.println(F("] -> 0"));
    }
  }
}

void aplicarMotor() {
  if (!motorLigado || pwmAtual == 0) {
    digitalWrite(PIN_IN1, LOW); digitalWrite(PIN_IN2, LOW); analogWrite(PIN_ENA, 0);
  } else {
    digitalWrite(PIN_IN1, HIGH); digitalWrite(PIN_IN2, LOW); analogWrite(PIN_ENA, pwmAtual);
  }
}

void ativarModoDefault() {
  if (!pwmAtual) pwmAtual = cfg.pwmVelocidade ? cfg.pwmVelocidade : PWM_DEFAULT;
  motorLigado = true;
  aplicarMotor();
}

bool numStr(const char* s) {
  if (!*s) return false;
  while (*s) { if (!isdigit(static_cast<unsigned char>(*s++))) return false; }
  return true;
}

bool wr8(uint8_t r, uint8_t v) {
  Wire.beginTransmission(TCS_ADDR);
  Wire.write(0x80 | r); Wire.write(v);
  return Wire.endTransmission() == 0;
}

bool rd8(uint8_t r, uint8_t& v) {
  Wire.beginTransmission(TCS_ADDR);
  Wire.write(0x80 | r);
  if (Wire.endTransmission(false) != 0 || Wire.requestFrom(TCS_ADDR, static_cast<uint8_t>(1)) != 1) return false;
  v = Wire.read();
  return true;
}

bool rgbcOk(uint16_t r, uint16_t g, uint16_t b, uint16_t c) {
  if (!c || r > c + 20U || g > c + 20U || b > c + 20U) return false;
  uint32_t s = static_cast<uint32_t>(r) + g + b, c32 = c;
  return (s * 10UL >= c32 * 6UL) && (s * 10UL <= c32 * 15UL);
}

bool lerBruto(uint16_t& r, uint16_t& g, uint16_t& b, uint16_t& c) {
  Wire.beginTransmission(TCS_ADDR);
  Wire.write(0xA0 | 0x14);
  if (Wire.endTransmission(false) != 0 || Wire.requestFrom(TCS_ADDR, static_cast<uint8_t>(8)) != 8) return false;
  uint8_t cl = Wire.read(), ch = Wire.read(), rl = Wire.read(), rh = Wire.read();
  uint8_t gl = Wire.read(), gh = Wire.read(), bl = Wire.read(), bh = Wire.read();
  c = (static_cast<uint16_t>(ch) << 8) | cl;
  r = (static_cast<uint16_t>(rh) << 8) | rl;
  g = (static_cast<uint16_t>(gh) << 8) | gl;
  b = (static_cast<uint16_t>(bh) << 8) | bl;
  return true;
}

bool lerRGBC(uint16_t& r, uint16_t& g, uint16_t& b, uint16_t& c) {
  if (!tcsOk) return false;
  for (uint8_t t = 0; t < 4; t++) {
    uint16_t tr, tg, tb, tc;
    if (lerBruto(tr, tg, tb, tc) && rgbcOk(tr, tg, tb, tc)) { r = tr; g = tg; b = tb; c = tc; return true; }
    delay(2);
  }
  return false;
}

bool amostraNova(uint16_t& r, uint16_t& g, uint16_t& b, uint16_t& c) {
  if (!tcsOk || !wr8(0x00, 0x01)) return false;
  delay(3);
  if (!wr8(0x00, 0x03)) return false;
  unsigned long t0 = millis();
  while ((millis() - t0) < 105UL) { atualizarServos(); delay(5); }
  uint8_t st = 0;
  for (uint8_t i = 0; i < 15; i++) {
    atualizarServos();
    if (rd8(0x13, st) && (st & 0x01U)) break;
    delay(4);
  }
  return lerRGBC(r, g, b, c);
}

uint16_t medU16(uint16_t* v, uint8_t n) {
  for (uint8_t i = 1; i < n; i++) {
    uint16_t k = v[i]; int8_t j = i - 1;
    while (j >= 0 && v[j] > k) { v[j + 1] = v[j]; j--; }
    v[j + 1] = k;
  }
  return (n >= 2 && !(n & 1))
             ? static_cast<uint16_t>((static_cast<uint32_t>(v[n / 2 - 1]) + v[n / 2]) / 2UL)
             : v[n / 2];
}

bool lerMediana(uint16_t& r, uint16_t& g, uint16_t& b, uint16_t& c, uint8_t maxA, bool irReq) {
  if (!tcsOk) return false;
  uint16_t vR[7], vG[7], vB[7], vC[7];
  if (maxA > 7) maxA = 7;
  uint8_t n = 0;
  for (uint8_t i = 0; i < maxA; i++) {
    if (i > 0 && irReq && digitalRead(IR_ENTRADA) != LOW) break;
    uint16_t tr, tg, tb, tc;
    if (amostraNova(tr, tg, tb, tc)) { vR[n] = tr; vG[n] = tg; vB[n] = tb; vC[n] = tc; n++; }
  }
  if (!n) return false;
  r = medU16(vR, n); g = medU16(vG, n); b = medU16(vB, n); c = medU16(vC, n);
  return true;
}

bool iniciarTCS(uint8_t* idOut = nullptr) {
  Wire.begin();
  Wire.setClock(50000UL);
#ifdef WIRE_HAS_TIMEOUT
  Wire.setWireTimeout(3000, true);
#endif
  for (uint8_t t = 0; t < 3; t++) {
    uint8_t id = 0;
    if (!rd8(0x12, id)) { delay(10); continue; }
    if (idOut) *idOut = id;
    if ((id == 0x44 || id == 0x4D) && wr8(0x01, 0xD5) && wr8(0x0F, 0x02) && wr8(0x00, 0x01)) {
      delay(5);
      if (wr8(0x00, 0x03)) return true;
    }
    delay(10);
  }
  return false;
}

const __FlashStringHelper* nomeCor(uint8_t c) {
  switch (c) {
    case 1: return F("AZUL");
    case 2: return F("VERDE");
    case 3: return F("VERM.DESB");
    default: return F("?");
  }
}

void csumAcc(uint16_t& s, const void* d, size_t n) {
  const uint8_t* p = reinterpret_cast<const uint8_t*>(d);
  for (size_t i = 0; i < n; i++) s = static_cast<uint16_t>((s * 33U) ^ p[i]);
}

uint16_t calcCsumV4(const CfgV4& c) {
  uint16_t s = 0xA55A;
  csumAcc(s, &c.magic, sizeof(c.magic)); csumAcc(s, &c.versao, sizeof(c.versao));
  csumAcc(s, &c.pwmVelocidade, sizeof(c.pwmVelocidade));
  for (uint8_t i = 0; i < NUM_CORES; i++) {
    csumAcc(s, &c.cores[i], sizeof(c.cores[i].r) * 3 + sizeof(c.cores[i].clearMin));
  }
  csumAcc(s, c.destinoCor, sizeof(c.destinoCor)); csumAcc(s, c.tempoServoMs, sizeof(c.tempoServoMs));
  return s;
}

uint16_t calcCsum(const CfgEEPROM& c) {
  uint16_t s = 0xA55A;
  csumAcc(s, &c.magic, sizeof(c.magic)); csumAcc(s, &c.versao, sizeof(c.versao));
  csumAcc(s, &c.pwmVelocidade, sizeof(c.pwmVelocidade));
  for (uint8_t i = 0; i < NUM_CORES; i++) {
    csumAcc(s, &c.cores[i], sizeof(c.cores[i].r) * 3 + sizeof(c.cores[i].clearMin));
  }
  csumAcc(s, c.destinoCor, sizeof(c.destinoCor)); csumAcc(s, c.tempoServoMs, sizeof(c.tempoServoMs));
  csumAcc(s, c.anguloRepouso, sizeof(c.anguloRepouso)); csumAcc(s, c.anguloAtivo, sizeof(c.anguloAtivo));
  return s;
}

void padraoCfg() {
  memset(&cfg, 0, sizeof(cfg));
  cfg.magic = EEPROM_MAGIC; cfg.versao = EEPROM_VER; cfg.pwmVelocidade = PWM_DEFAULT;
  cfg.cores[0] = {0.3247f, 0.3424f, 0.3330f, 1118};
  cfg.cores[1] = {0.3648f, 0.3630f, 0.2722f,  952};
  cfg.cores[2] = {0.4512f, 0.3004f, 0.2485f,  976};
  cfg.destinoCor[0] = 1; cfg.destinoCor[1] = 2; cfg.destinoCor[2] = 3;
  for (uint8_t i = 0; i < NUM_SERVOS; i++) {
    cfg.tempoServoMs[i]  = TEMPO_SERVO_MS;
    cfg.anguloRepouso[i] = ANG_ORIGEM;
    cfg.anguloAtivo[i]   = ANG_ATIVO;
  }
  cfg.checksum = calcCsum(cfg);
}

bool loadEEPROM() {
  CfgEEPROM l; EEPROM.get(0, l);
  if (l.magic == EEPROM_MAGIC && l.versao == EEPROM_VER && l.checksum == calcCsum(l)) { cfg = l; return true; }
  CfgV4 a; EEPROM.get(0, a);
  if (a.magic == EEPROM_MAGIC && a.versao == EEPROM_VER_V4 && a.checksum == calcCsumV4(a)) {
    padraoCfg(); cfg.pwmVelocidade = a.pwmVelocidade;
    for (uint8_t i = 0; i < NUM_CORES; i++) { cfg.cores[i] = a.cores[i]; cfg.destinoCor[i] = a.destinoCor[i]; }
    cfg.checksum = calcCsum(cfg); EEPROM.put(0, cfg); return true;
  }
  padraoCfg(); return false;
}

void saveEEPROM() {
  cfg.magic = EEPROM_MAGIC; cfg.versao = EEPROM_VER; cfg.checksum = calcCsum(cfg);
  EEPROM.put(0, cfg);
  Serial.println(F("[EEPROM] Salvo."));
}

bool normRGB(uint16_t r, uint16_t g, uint16_t b, uint16_t c, float& rn, float& gn, float& bn) {
  if (!c) return false;
  float s = static_cast<float>(r) + g + b;
  if (s <= 0.0f) return false;
  rn = r / s; gn = g / s; bn = b / s;
  return true;
}

uint16_t cMinGlobal() {
  uint16_t m = 65535U;
  for (uint8_t i = 0; i < NUM_CORES; i++) if (cfg.cores[i].clearMin < m) m = cfg.cores[i].clearMin;
  uint16_t lim = static_cast<uint16_t>((static_cast<uint32_t>(m) * 7UL) / 10UL);
  return lim < CLEAR_MIN_DEF ? CLEAR_MIN_DEF : lim;
}

uint8_t classificar(uint16_t r, uint16_t g, uint16_t b, uint16_t c, float& distOut) {
  distOut = 9.99f;
  float rn, gn, bn;
  if (c < cMinGlobal() || !normRGB(r, g, b, c, rn, gn, bn)) return 0;
  if (rn <= 1e-3f || gn <= 1e-3f || bn <= 1e-3f) return 0;
  float lr = logf(rn / gn), lb = logf(bn / gn), d2 = 9.99f;
  uint8_t best = 0;
  for (uint8_t i = 0; i < NUM_CORES; i++) {
    float cr = cfg.cores[i].r, cg = cfg.cores[i].g, cb = cfg.cores[i].b;
    if (cr <= 1e-3f || cg <= 1e-3f || cb <= 1e-3f) continue;
    float dlr = lr - logf(cr / cg), dlb = lb - logf(cb / cg), d = sqrtf(dlr * dlr + dlb * dlb);
    if (d < distOut) { d2 = distOut; distOut = d; best = i + 1; }
    else if (d < d2) { d2 = d; }
  }
  return (best && distOut <= TOLERANCIA_COR && (d2 - distOut) >= MARGEM_MINIMA) ? best : 0;
}

uint8_t irParaCor(uint8_t cor) {
  return (cor == 2) ? IR_VERDE : (cor == 1) ? IR_AZUL : (cor == 3) ? IR_VERMELHO : 0;
}

int8_t servoParaIR(uint8_t pinoIr) {
  return (pinoIr == IR_VERDE) ? 0 : (pinoIr == IR_AZUL) ? 1 : (pinoIr == IR_VERMELHO) ? 2 : -1;
}

void acaoIR(uint8_t pino) {
  if (pino == IR_ENTRADA) {
    unsigned long t0 = millis();
    while ((millis() - t0) < 35UL) { atualizarServos(); delay(5); }
    uint16_t r, g, b, c;
    if (!lerMediana(r, g, b, c, 3, true)) { Serial.println(F("[ERR] TCS")); return; }
    float d;
    corArmada = classificar(r, g, b, c, d);
    irAlvo = irParaCor(corArmada);
    Serial.print(F("[COR] ")); Serial.print(nomeCor(corArmada));
    Serial.print(F(" d=")); Serial.print(d, 2);
    if (irAlvo) { Serial.print(F(" -> IR D")); Serial.println(irAlvo); }
    else { Serial.println(F(" -> ?")); }
    return;
  }

  int8_t sIdx = servoParaIR(pino);
  if (pino == irAlvo && sIdx >= 0) {
    dispararServo(sIdx);
    Serial.print(F("[MATCH IR D")); Serial.print(pino);
    Serial.print(F("] SV D")); Serial.print(PINOS_SERVO[sIdx]);
    Serial.println(F(" -> 60g (2,2s)"));
    irAlvo = 0; corArmada = 0;
  }
}

void lerIRs(unsigned long agora) {
  for (uint8_t i = 0; i < NUM_IR; i++) {
    bool det = (digitalRead(PINOS_IR[i]) == LOW);
    if (det != irAnt[i] && (agora - irDeb[i]) >= DEBOUNCE_MS) {
      irDeb[i] = agora; irAnt[i] = det;
      Serial.print(F("IR D")); Serial.print(PINOS_IR[i]);
      Serial.println(det ? F(": ON") : F(": OFF"));
      if (det && !calibModo) acaoIR(PINOS_IR[i]);
    }
  }
}

void leituraUnica() {
  uint16_t r, g, b, c;
  if (!amostraNova(r, g, b, c)) { Serial.println(F("[ERR] TCS")); return; }
  float rn, gn, bn, d;
  normRGB(r, g, b, c, rn, gn, bn);
  uint8_t cor = classificar(r, g, b, c, d);
  Serial.print(F("RGBC=")); Serial.print(r); Serial.print(','); Serial.print(g); Serial.print(',');
  Serial.print(b); Serial.print(','); Serial.print(c); Serial.print(F(" => "));
  Serial.print(nomeCor(cor)); Serial.print(F(" d=")); Serial.println(d, 2);
}

void calibCor(uint8_t cor) {
  if (cor < 1 || cor > NUM_CORES || !tcsOk) return;
  if (digitalRead(IR_ENTRADA) != LOW) { Serial.println(F("[IR D5 vazio]")); return; }
  uint16_t r, g, b, c;
  if (!lerMediana(r, g, b, c, 7, false)) { Serial.println(F("[ERR] calib")); return; }
  float rn, gn, bn;
  if (!normRGB(r, g, b, c, rn, gn, bn)) return;
  uint16_t cMin = static_cast<uint16_t>((static_cast<uint32_t>(c) * 2UL) / 3UL);
  if (cMin < CLEAR_MIN_DEF) cMin = CLEAR_MIN_DEF;
  cfg.cores[cor - 1] = {rn, gn, bn, cMin};
  Serial.print(F("[OK ")); Serial.print(nomeCor(cor)); Serial.println(F("] envie S p/ salvar"));
}

void menu() {
  Serial.println(F("START|STOP|PWM 0..255|SV <4|3|2> <0..180>|L|M|C(1..3,S,SAIR)|SALVAR|H"));
}

void execCmd(char* cmd) {
  for (char* p = cmd; *p; p++) *p = static_cast<char>(toupper(static_cast<unsigned char>(*p)));
  while (*cmd == ' ') cmd++;
  size_t n = strlen(cmd);
  while (n && cmd[n - 1] == ' ') cmd[--n] = 0;
  if (!n) return;

  autoStartPendente = false;

  if (!strcmp(cmd, "STOP")) { motorLigado = false; aplicarMotor(); Serial.println(F("STOP")); return; }

  if (calibModo) {
    if (!strcmp(cmd, "SAIR")) { calibModo = false; menu(); }
    else if (!strcmp(cmd, "S")) saveEEPROM();
    else if (!strcmp(cmd, "L")) leituraUnica();
    else if (!strcmp(cmd, "1")) calibCor(1);
    else if (!strcmp(cmd, "2")) calibCor(2);
    else if (!strcmp(cmd, "3")) calibCor(3);
    return;
  }

  if (!strcmp(cmd, "START")) {
    ativarModoDefault();
    Serial.print(F("START PWM=")); Serial.println(pwmAtual);
  } else if (!strncmp(cmd, "SV ", 3)) {
    int p = 0, g = -1;
    int8_t idx = (sscanf(cmd + 3, "%d %d", &p, &g) == 2 && g >= 0 && g <= 180) ? idxServo(p) : -1;
    if (idx >= 0) {
      servos[idx].write(g);
      servoAngAtual[idx] = static_cast<uint8_t>(g);
      servoEstado[idx]   = (g != ANG_ORIGEM) ? 2 : 0;
      servoInicio[idx]   = millis();
      Serial.print(F("SV D")); Serial.print(p); Serial.print(F("->")); Serial.println(g);
    }
  } else if (!strncmp(cmd, "PWM", 3)) {
    const char* p = cmd + 3; while (*p == ' ' || *p == '=') p++;
    if (numStr(p)) {
      pwmAtual = static_cast<uint8_t>(constrain(atoi(p), 0, 255));
      if (pwmAtual) cfg.pwmVelocidade = pwmAtual; else motorLigado = false;
      aplicarMotor();
    }
    Serial.print(F("PWM=")); Serial.println(pwmAtual);
  } else if (numStr(cmd)) {
    pwmAtual = static_cast<uint8_t>(constrain(atoi(cmd), 0, 255));
    if (pwmAtual) { cfg.pwmVelocidade = pwmAtual; motorLigado = true; } else motorLigado = false;
    aplicarMotor();
    Serial.print(F("PWM=")); Serial.println(pwmAtual);
  } else if (!strcmp(cmd, "SALVAR")) { saveEEPROM(); }
  else if (!strcmp(cmd, "L")) { leituraUnica(); }
  else if (!strcmp(cmd, "M")) { monAtivo = !monAtivo; Serial.println(monAtivo ? F("MON ON") : F("MON OFF")); }
  else if (!strcmp(cmd, "C")) { monAtivo = false; motorLigado = false; aplicarMotor(); calibModo = true; Serial.println(F("CALIB: 1=AZUL 2=VERDE 3=VERM S SAIR")); }
  else if (!strcmp(cmd, "H")) { menu(); }
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_ENA, OUTPUT); pinMode(PIN_IN1, OUTPUT); pinMode(PIN_IN2, OUTPUT);
  aplicarMotor();

  for (uint8_t i = 0; i < NUM_SERVOS; i++) {
    servos[i].write(ANG_ORIGEM);
    servos[i].attach(PINOS_SERVO[i]);
  }
  for (uint8_t i = 0; i < NUM_IR; i++) {
    pinMode(PINOS_IR[i], INPUT_PULLUP);
    irAnt[i] = (digitalRead(PINOS_IR[i]) == LOW);
  }

  delay(50);
  loadEEPROM();
  pwmAtual = cfg.pwmVelocidade;
  uint8_t id = 0;
  tcsOk = iniciarTCS(&id);

  bootMs = millis();
  autoStartPendente = true;

  Serial.print(F("BOOT TCS=")); Serial.println(tcsOk ? F("OK") : F("ERR"));
  Serial.println(F("AUTO-START em 5s (envie qualquer comando na Serial para cancelar)"));
  menu();
}

void loop() {
  unsigned long agora = millis();
  while (Serial.available()) {
    char c = static_cast<char>(Serial.read());
    if (c == '\r' || c == '\n') {
      if (bufLen) { buf[bufLen] = 0; execCmd(buf); bufLen = 0; }
    } else {
      if (autoStartPendente && c != ' ' && c != '\t') {
        autoStartPendente = false;
        Serial.println(F("[AUTO-START] Cancelado por comando serial."));
      }
      if (static_cast<size_t>(bufLen + 1) < sizeof(buf)) {
        buf[bufLen++] = c;
      }
    }
  }

  // Ativacao automatica em modo default se nenhuma mensagem serial chegar em 5 s
  if (autoStartPendente && !motorLigado && !calibModo && (agora - bootMs) >= AUTO_START_MS) {
    autoStartPendente = false;
    ativarModoDefault();
    Serial.print(F("[AUTO-START 5s] Modo default ativado | PWM="));
    Serial.println(pwmAtual);
  }

  lerIRs(agora);
  atualizarServos();
  if (monAtivo && (agora - monMs) >= 500UL) { monMs = agora; leituraUnica(); }
}
