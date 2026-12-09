// ============================================================================
// 01_teste_sensor_cor.ino — Afericao e Calibracao do Sensor de Cor TCS34725
//
// Pinout final (Arduino UNO — I2C em hardware via Wire.h):
//   - TCS34725 SDA -> pino SDA (A4 no UNO)
//   - TCS34725 SCL -> pino SCL (A5 no UNO)
//   - IR 1 (Entrada / posicao do sensor de cor — ZT-101) -> D5 (INPUT_PULLUP, LOW)
//
// Parametros padrao alinhados ao codigo final (esteira_seletora/esteira_seletora.ino):
//   - 3 cores ativas: 1=AZUL (E2: D7/D3), 2=VERDE (E1: D6/D4), 3=VERM.DESB (E3: D8/D2)
//   - Classificador cromático log-ratio: TOLERANCIA_COR=0.15, MARGEM_MINIMA=0.03
//   - Integracao fresca: ATIME=0xD5 (~100 ms), AGAIN=0x02 (16x), mediana de 7 amostras
//   - EEPROM v5 compartilhada com esteira_seletora.ino (com migracao automatica da v4)
//
// Monitor Serial: 115200 bps, terminador Nova Linha (NL) ou CR+NL.
// ============================================================================

#include <Arduino.h>
#include <Wire.h>
#include <EEPROM.h>
#include <ctype.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

// --- Pinagem ---
constexpr uint8_t PINO_IR_ENTRADA = 5;

// --- Constantes alinhadas ao codigo final (esteira_seletora.ino / EEPROM v5) ---
constexpr uint8_t  TCS_ADDR         = 0x29;
constexpr uint8_t  NUM_CORES        = 3;      // 1=AZUL, 2=VERDE, 3=VERM.DESB
constexpr uint8_t  NUM_ESTAGIOS     = 3;
constexpr float    TOLERANCIA_COR   = 0.15f;  // Espaco log-ratio ln(r/g), ln(b/g)
constexpr float    MARGEM_MINIMA    = 0.03f;  // Separacao minima 1a vs 2a cor
constexpr uint16_t CLEAR_MIN_DEF    = 40;
constexpr uint16_t EEPROM_MAGIC     = 0xE502;
constexpr uint8_t  EEPROM_VER_V4    = 4;
constexpr uint8_t  EEPROM_VERSAO    = 5;

constexpr uint8_t  PWM_PADRAO       = 180;
constexpr uint8_t  ANG_ORIGEM_DEF   = 0;
constexpr uint8_t  ANG_ATIVO_DEF    = 60;
constexpr uint16_t TEMPO_SERVO_DEF  = 2200;

struct ReferenciaCor {
  float    r, g, b;
  uint16_t clearMin;
};

struct ConfigV4 {
  uint16_t      magic;
  uint8_t       versao;
  uint8_t       pwmVelocidade;
  ReferenciaCor cores[NUM_CORES];
  uint8_t       destinoCor[NUM_CORES];
  uint16_t      tempoServoMs[NUM_ESTAGIOS];
  uint16_t      checksum;
};

struct ConfigEEPROM {
  uint16_t      magic;
  uint8_t       versao;
  uint8_t       pwmVelocidade;
  ReferenciaCor cores[NUM_CORES];            // 0=Azul, 1=Verde, 2=Verm.Desb
  uint8_t       destinoCor[NUM_CORES];       // Estagio fisico: Azul=2, Verde=1, Verm=3
  uint16_t      tempoServoMs[NUM_ESTAGIOS];  // Padrao final: 2200 ms
  uint8_t       anguloRepouso[NUM_ESTAGIOS]; // Padrao final: 0 deg
  uint8_t       anguloAtivo[NUM_ESTAGIOS];   // Padrao final: 60 deg
  uint16_t      checksum;
};

ConfigEEPROM  cfg;
bool          tcsPresente     = false;
bool          monitorAtivo    = false;
bool          modoCalibracao  = false;
unsigned long ultimoMonitorMs = 0;
char          cmdBuf[64];
uint8_t       cmdLen = 0;

// ============================================================================
// DRIVER I2C EM HARDWARE (Wire.h, 50 kHz) — TCS34725 (0x29)
// ============================================================================

bool tcsEscrever8(uint8_t reg, uint8_t val) {
  Wire.beginTransmission(TCS_ADDR);
  Wire.write(static_cast<uint8_t>(0x80 | reg));
  Wire.write(val);
  return (Wire.endTransmission() == 0);
}

bool tcsLer8(uint8_t reg, uint8_t& val) {
  Wire.beginTransmission(TCS_ADDR);
  Wire.write(static_cast<uint8_t>(0x80 | reg));
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(TCS_ADDR, static_cast<uint8_t>(1)) != 1) return false;
  val = static_cast<uint8_t>(Wire.read());
  return true;
}

// Filtro fisico optico: no TCS34725, R+G+B ~ C e nenhum canal supera C
bool leituraRGBCValida(uint16_t r, uint16_t g, uint16_t b, uint16_t c) {
  if (c == 0) return false;
  if (r > c + 20U || g > c + 20U || b > c + 20U) return false;
  uint32_t soma = static_cast<uint32_t>(r) + static_cast<uint32_t>(g) + static_cast<uint32_t>(b);
  uint32_t c32  = static_cast<uint32_t>(c);
  return (soma * 10UL >= c32 * 6UL) && (soma * 10UL <= c32 * 15UL);
}

bool tcsLerRGBCBruto(uint16_t& r, uint16_t& g, uint16_t& b, uint16_t& c) {
  Wire.beginTransmission(TCS_ADDR);
  Wire.write(static_cast<uint8_t>(0xA0 | 0x14));  // Auto-incremento a partir de CDATAL
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(TCS_ADDR, static_cast<uint8_t>(8)) != 8) return false;

  uint8_t cl = static_cast<uint8_t>(Wire.read());
  uint8_t ch = static_cast<uint8_t>(Wire.read());
  uint8_t rl = static_cast<uint8_t>(Wire.read());
  uint8_t rh = static_cast<uint8_t>(Wire.read());
  uint8_t gl = static_cast<uint8_t>(Wire.read());
  uint8_t gh = static_cast<uint8_t>(Wire.read());
  uint8_t bl = static_cast<uint8_t>(Wire.read());
  uint8_t bh = static_cast<uint8_t>(Wire.read());

  c = static_cast<uint16_t>((static_cast<uint16_t>(ch) << 8) | cl);
  r = static_cast<uint16_t>((static_cast<uint16_t>(rh) << 8) | rl);
  g = static_cast<uint16_t>((static_cast<uint16_t>(gh) << 8) | gl);
  b = static_cast<uint16_t>((static_cast<uint16_t>(bh) << 8) | bl);
  return true;
}

bool tcsLerRGBC(uint16_t& r, uint16_t& g, uint16_t& b, uint16_t& c) {
  if (!tcsPresente) return false;
  for (uint8_t tent = 0; tent < 4; tent++) {
    uint16_t tr = 0, tg = 0, tb = 0, tc = 0;
    if (tcsLerRGBCBruto(tr, tg, tb, tc) && leituraRGBCValida(tr, tg, tb, tc)) {
      r = tr; g = tg; b = tb; c = tc;
      return true;
    }
    delay(2);
  }
  return false;
}

// Dispara uma nova integracao (~100 ms) e aguarda o bit AVALID (identico ao esteira_seletora.ino)
bool tcsAmostraNova(uint16_t& r, uint16_t& g, uint16_t& b, uint16_t& c) {
  if (!tcsPresente || !tcsEscrever8(0x00, 0x01)) return false;
  delay(3);
  if (!tcsEscrever8(0x00, 0x03)) return false;
  delay(105);
  uint8_t st = 0;
  for (uint8_t i = 0; i < 15; i++) {
    if (tcsLer8(0x13, st) && (st & 0x01U)) break;
    delay(4);
  }
  return tcsLerRGBC(r, g, b, c);
}

bool tcsIniciar(uint8_t* idLidoOut = nullptr) {
  Wire.begin();
  Wire.setClock(50000UL);  // 50 kHz: alta imunidade a ruido
#ifdef WIRE_HAS_TIMEOUT
  Wire.setWireTimeout(3000, true);
#endif

  for (uint8_t tent = 0; tent < 3; tent++) {
    uint8_t id = 0;
    if (!tcsLer8(0x12, id)) { delay(10); continue; }
    if (idLidoOut != nullptr) *idLidoOut = id;
    if (id != 0x44 && id != 0x4D) { delay(10); continue; }
    // ATIME=0xD5 (~100 ms) + AGAIN=0x02 (16x)
    if (!tcsEscrever8(0x01, 0xD5) || !tcsEscrever8(0x0F, 0x02) || !tcsEscrever8(0x00, 0x01)) {
      delay(10); continue;
    }
    delay(5);
    if (tcsEscrever8(0x00, 0x03)) return true;
  }
  return false;
}

void diagnosticarI2C() {
  Serial.println(F("-------- DIAGNOSTICO BARRAMENTO I2C (SDA / SCL) --------"));
  uint8_t encontrados = 0;
  Serial.print(F("  Scan I2C hardware: "));
  for (uint8_t addr = 0x08; addr <= 0x77; addr++) {
    Wire.beginTransmission(addr);
    if (Wire.endTransmission() == 0) {
      Serial.print(F("0x"));
      if (addr < 16) Serial.print('0');
      Serial.print(addr, HEX);
      Serial.print(' ');
      encontrados++;
    }
  }
  if (encontrados == 0) {
    Serial.println(F("nenhum dispositivo encontrado."));
    Serial.println(F("  Verifique: LED branco aceso? VIN=5V, GND comum, SDA->A4/SDA, SCL->A5/SCL."));
  } else {
    Serial.println();
    uint8_t id = 0;
    if (tcsLer8(0x12, id)) {
      Serial.print(F("  Chip ID em 0x29 reg 0x12: 0x")); Serial.println(id, HEX);
    }
  }
  Serial.println(F("--------------------------------------------------------"));
}

// ============================================================================
// CLASSIFICACAO LOG-RATIO E EEPROM v5 (compartilhada com esteira_seletora.ino)
// ============================================================================

const __FlashStringHelper* nomeCor(uint8_t cor) {
  switch (cor) {
    case 1:  return F("AZUL");
    case 2:  return F("VERDE");
    case 3:  return F("VERM.DESB");
    default: return F("DESCONHECIDA");
  }
}

void acumularChecksum(uint16_t& soma, const void* dados, size_t tam) {
  const uint8_t* bytes = reinterpret_cast<const uint8_t*>(dados);
  for (size_t i = 0; i < tam; i++) soma = static_cast<uint16_t>((soma * 33U) ^ bytes[i]);
}

uint16_t calcularChecksumV4(const ConfigV4& c) {
  uint16_t s = 0xA55A;
  acumularChecksum(s, &c.magic, sizeof(c.magic));
  acumularChecksum(s, &c.versao, sizeof(c.versao));
  acumularChecksum(s, &c.pwmVelocidade, sizeof(c.pwmVelocidade));
  for (uint8_t i = 0; i < NUM_CORES; i++) {
    acumularChecksum(s, &c.cores[i].r, sizeof(c.cores[i].r));
    acumularChecksum(s, &c.cores[i].g, sizeof(c.cores[i].g));
    acumularChecksum(s, &c.cores[i].b, sizeof(c.cores[i].b));
    acumularChecksum(s, &c.cores[i].clearMin, sizeof(c.cores[i].clearMin));
  }
  acumularChecksum(s, c.destinoCor, sizeof(c.destinoCor));
  acumularChecksum(s, c.tempoServoMs, sizeof(c.tempoServoMs));
  return s;
}

uint16_t calcularChecksum(const ConfigEEPROM& c) {
  uint16_t s = 0xA55A;
  acumularChecksum(s, &c.magic, sizeof(c.magic));
  acumularChecksum(s, &c.versao, sizeof(c.versao));
  acumularChecksum(s, &c.pwmVelocidade, sizeof(c.pwmVelocidade));
  for (uint8_t i = 0; i < NUM_CORES; i++) {
    acumularChecksum(s, &c.cores[i].r, sizeof(c.cores[i].r));
    acumularChecksum(s, &c.cores[i].g, sizeof(c.cores[i].g));
    acumularChecksum(s, &c.cores[i].b, sizeof(c.cores[i].b));
    acumularChecksum(s, &c.cores[i].clearMin, sizeof(c.cores[i].clearMin));
  }
  acumularChecksum(s, c.destinoCor, sizeof(c.destinoCor));
  acumularChecksum(s, c.tempoServoMs, sizeof(c.tempoServoMs));
  acumularChecksum(s, c.anguloRepouso, sizeof(c.anguloRepouso));
  acumularChecksum(s, c.anguloAtivo, sizeof(c.anguloAtivo));
  return s;
}

void carregarPadrao() {
  memset(&cfg, 0, sizeof(cfg));
  cfg.magic         = EEPROM_MAGIC;
  cfg.versao        = EEPROM_VERSAO;
  cfg.pwmVelocidade = PWM_PADRAO;
  cfg.cores[0]      = { 0.3247f, 0.3424f, 0.3330f, 1118 };  // Azul (calibrado)
  cfg.cores[1]      = { 0.3648f, 0.3630f, 0.2722f,  952 };  // Verde (calibrado)
  cfg.cores[2]      = { 0.4512f, 0.3004f, 0.2485f,  976 };  // Verm.Desb (calibrado)
  cfg.destinoCor[0] = 2;  // Azul      -> Estagio 2 (IR D7 / Servo D3)
  cfg.destinoCor[1] = 1;  // Verde     -> Estagio 1 (IR D6 / Servo D4)
  cfg.destinoCor[2] = 3;  // Verm.Desb -> Estagio 3 (IR D8 / Servo D2)
  for (uint8_t i = 0; i < NUM_ESTAGIOS; i++) {
    cfg.tempoServoMs[i]  = TEMPO_SERVO_DEF;
    cfg.anguloRepouso[i] = ANG_ORIGEM_DEF;
    cfg.anguloAtivo[i]   = ANG_ATIVO_DEF;
  }
  cfg.checksum = calcularChecksum(cfg);
}

bool carregarEEPROM() {
  ConfigEEPROM lida;
  EEPROM.get(0, lida);
  if (lida.magic == EEPROM_MAGIC && lida.versao == EEPROM_VERSAO &&
      lida.checksum == calcularChecksum(lida)) {
    cfg = lida;
    return true;
  }
  ConfigV4 ant;
  EEPROM.get(0, ant);
  if (ant.magic == EEPROM_MAGIC && ant.versao == EEPROM_VER_V4 &&
      ant.checksum == calcularChecksumV4(ant)) {
    carregarPadrao();
    cfg.pwmVelocidade = ant.pwmVelocidade;
    for (uint8_t i = 0; i < NUM_CORES; i++) cfg.cores[i] = ant.cores[i];
    cfg.checksum = calcularChecksum(cfg);
    EEPROM.put(0, cfg);
    return true;
  }
  carregarPadrao();
  return false;
}

void exportarTXT() {
  Serial.println(F("----- INICIO calibracao.txt -----"));
  Serial.print(F("PWM=")); Serial.println(cfg.pwmVelocidade);
  for (uint8_t i = 0; i < NUM_CORES; i++) {
    Serial.print(F("COR:")); Serial.print(i + 1); Serial.print('=');
    Serial.print(cfg.cores[i].r, 4); Serial.print(',');
    Serial.print(cfg.cores[i].g, 4); Serial.print(',');
    Serial.print(cfg.cores[i].b, 4); Serial.print(',');
    Serial.println(cfg.cores[i].clearMin);
  }
  Serial.println(F("----- FIM calibracao.txt --------"));
}

void salvarEEPROM() {
  cfg.magic    = EEPROM_MAGIC;
  cfg.versao   = EEPROM_VERSAO;
  cfg.checksum = calcularChecksum(cfg);
  EEPROM.put(0, cfg);
  Serial.println(F("[EEPROM v5] Calibracao salva permanentemente."));
  exportarTXT();
}

bool normalizar(uint16_t r, uint16_t g, uint16_t b, uint16_t c, float& rn, float& gn, float& bn) {
  if (c == 0) return false;
  float soma = static_cast<float>(r) + static_cast<float>(g) + static_cast<float>(b);
  if (soma <= 0.0f) return false;
  rn = static_cast<float>(r) / soma;
  gn = static_cast<float>(g) / soma;
  bn = static_cast<float>(b) / soma;
  return true;
}

uint16_t cMinGlobal() {
  uint16_t m = 65535U;
  for (uint8_t i = 0; i < NUM_CORES; i++) {
    if (cfg.cores[i].clearMin < m) m = cfg.cores[i].clearMin;
  }
  uint16_t lim = static_cast<uint16_t>((static_cast<uint32_t>(m) * 7UL) / 10UL);
  return (lim < CLEAR_MIN_DEF) ? CLEAR_MIN_DEF : lim;
}

// Mesmo classificador log-ratio do codigo final (esteira_seletora.ino)
uint8_t classificar(uint16_t r, uint16_t g, uint16_t b, uint16_t c, float& melhorDist) {
  melhorDist = 9.99f;
  float rn = 0.0f, gn = 0.0f, bn = 0.0f;
  if (c < cMinGlobal() || !normalizar(r, g, b, c, rn, gn, bn)) return 0;
  if (rn <= 1e-3f || gn <= 1e-3f || bn <= 1e-3f) return 0;

  float lr = logf(rn / gn), lb = logf(bn / gn), segundaDist = 9.99f;
  uint8_t melhor = 0;
  for (uint8_t i = 0; i < NUM_CORES; i++) {
    float cr = cfg.cores[i].r, cg = cfg.cores[i].g, cb = cfg.cores[i].b;
    if (cr <= 1e-3f || cg <= 1e-3f || cb <= 1e-3f) continue;
    float dlr = lr - logf(cr / cg);
    float dlb = lb - logf(cb / cg);
    float d   = sqrtf(dlr * dlr + dlb * dlb);
    if (d < melhorDist) { segundaDist = melhorDist; melhorDist = d; melhor = i + 1; }
    else if (d < segundaDist) { segundaDist = d; }
  }
  return (melhor > 0 && melhorDist <= TOLERANCIA_COR && (segundaDist - melhorDist) >= MARGEM_MINIMA) ? melhor : 0;
}

uint16_t medianaU16(uint16_t* v, uint8_t n) {
  for (uint8_t i = 1; i < n; i++) {
    uint16_t chave = v[i];
    int8_t j = static_cast<int8_t>(i - 1);
    while (j >= 0 && v[j] > chave) { v[j + 1] = v[j]; j--; }
    v[j + 1] = chave;
  }
  return (n >= 2 && !(n & 1))
             ? static_cast<uint16_t>((static_cast<uint32_t>(v[n / 2 - 1]) + v[n / 2]) / 2UL)
             : v[n / 2];
}

// ============================================================================
// INTERFACE SERIAL DO TESTE DE COR
// ============================================================================

void imprimirTabela() {
  Serial.println(F("CORES CALIBRADAS (padrao final esteira_seletora.ino):"));
  for (uint8_t i = 0; i < NUM_CORES; i++) {
    Serial.print(F("  ")); Serial.print(i + 1); Serial.print(F(") "));
    Serial.print(nomeCor(i + 1)); Serial.print(F(" (E")); Serial.print(cfg.destinoCor[i]);
    Serial.print(F(") | norm=("));
    Serial.print(cfg.cores[i].r, 4); Serial.print(',');
    Serial.print(cfg.cores[i].g, 4); Serial.print(',');
    Serial.print(cfg.cores[i].b, 4); Serial.print(F(") cMin="));
    Serial.println(cfg.cores[i].clearMin);
  }
}

void imprimirMenu() {
  Serial.println(F("======== 01 — TESTE E CALIBRACAO DO SENSOR DE COR ========"));
  Serial.println(F("  L (ou LER)     : Leitura unica fresca (RGBC + cor log-ratio)"));
  Serial.println(F("  M (ou MONITOR) : Liga/desliga leitura continua (0,5 s)"));
  Serial.println(F("  C (CALIBRAR)   : Modo calibracao (bloco no IR 1 / D5 -> 1..3)"));
  Serial.println(F("  T (TABELA)     : Mostra valores calibrados das 3 cores"));
  Serial.println(F("  E (EXPORT)     : Imprime bloco calibracao.txt"));
  Serial.println(F("  R (RESET)      : Restaura padrao final (esteira_seletora.ino)"));
  Serial.println(F("  D (DIAG)       : Scanner I2C hardware (pinos SDA / SCL)"));
  Serial.println(F("  H              : Exibe este menu"));
  Serial.println(F("=========================================================="));
}

void mostrarLeituraAtual() {
  uint16_t r = 0, g = 0, b = 0, c = 0;
  bool irDet = (digitalRead(PINO_IR_ENTRADA) == LOW);
  if (!tcsAmostraNova(r, g, b, c)) {
    Serial.println(F("[ERRO] TCS34725 nao respondeu em SDA / SCL."));
    return;
  }
  float rn = 0.0f, gn = 0.0f, bn = 0.0f, dist = 9.99f;
  normalizar(r, g, b, c, rn, gn, bn);
  uint8_t cor = classificar(r, g, b, c, dist);

  Serial.print(F("IR1(D5)=")); Serial.print(irDet ? F("DET") : F("---"));
  Serial.print(F(" | RGBC=(")); Serial.print(r); Serial.print(',');
  Serial.print(g); Serial.print(','); Serial.print(b); Serial.print(',');
  Serial.print(c); Serial.print(F(") | norm=("));
  Serial.print(rn, 3); Serial.print(','); Serial.print(gn, 3); Serial.print(',');
  Serial.print(bn, 3); Serial.print(F(") => "));
  Serial.print(nomeCor(cor));
  Serial.print(F(" (d=")); Serial.print(dist, 3); Serial.println(')');
}

void calibrarCor(uint8_t cor) {
  if (cor < 1 || cor > NUM_CORES) return;
  if (!tcsPresente) {
    Serial.println(F("[ERRO] TCS34725 nao detectado."));
    return;
  }
  if (digitalRead(PINO_IR_ENTRADA) != LOW) {
    Serial.println(F("[AVISO] IR 1 (D5) nao detectou bloco! Posicione o bloco sobre o sensor."));
    return;
  }

  constexpr uint8_t MAX_AM = 7;
  uint16_t vR[MAX_AM], vG[MAX_AM], vB[MAX_AM], vC[MAX_AM];
  uint8_t  n = 0;
  for (uint8_t i = 0; i < MAX_AM; i++) {
    uint16_t r = 0, g = 0, b = 0, c = 0;
    if (tcsAmostraNova(r, g, b, c)) {
      vR[n] = r; vG[n] = g; vB[n] = b; vC[n] = c;
      n++;
    }
  }
  if (n < 3) {
    Serial.println(F("[ERRO] Poucas leituras validas do TCS34725! Verifique SDA/SCL/VIN/GND."));
    return;
  }

  uint16_t r = medianaU16(vR, n);
  uint16_t g = medianaU16(vG, n);
  uint16_t b = medianaU16(vB, n);
  uint16_t c = medianaU16(vC, n);
  float rn = 0.0f, gn = 0.0f, bn = 0.0f;
  if (!normalizar(r, g, b, c, rn, gn, bn)) { Serial.println(F("[ERRO] Luz insuficiente.")); return; }

  uint8_t  idx  = cor - 1;
  uint16_t cMin = static_cast<uint16_t>((static_cast<uint32_t>(c) * 2UL) / 3UL);
  if (cMin < CLEAR_MIN_DEF) cMin = CLEAR_MIN_DEF;
  cfg.cores[idx] = { rn, gn, bn, cMin };

  Serial.print(F("[CALIB OK] ")); Serial.print(nomeCor(cor));
  Serial.print(F(" (")); Serial.print(n); Serial.print(F(" amostras) RGBC=("));
  Serial.print(r); Serial.print(','); Serial.print(g); Serial.print(',');
  Serial.print(b); Serial.print(','); Serial.print(c); Serial.print(F(") | norm=("));
  Serial.print(rn, 4); Serial.print(','); Serial.print(gn, 4); Serial.print(',');
  Serial.print(bn, 4); Serial.print(F(") cMin=")); Serial.println(cfg.cores[idx].clearMin);
  Serial.println(F("Envie 'S' (SALVAR) para gravar na EEPROM v5 ou posicione o proximo bloco (1..3)."));
}

void processarLinha(const char* bruta) {
  char cmd[64];
  uint8_t len = 0;
  while (*bruta == ' ' || *bruta == '\t') bruta++;
  while (*bruta != '\0' && static_cast<size_t>(len + 1) < sizeof(cmd)) {
    cmd[len++] = static_cast<char>(toupper(static_cast<unsigned char>(*bruta++)));
  }
  while (len > 0 && (cmd[len - 1] == ' ' || cmd[len - 1] == '\t')) len--;
  cmd[len] = '\0';
  if (len == 0) return;

  if (modoCalibracao) {
    if (!strcmp(cmd, "SAIR") || !strcmp(cmd, "0")) {
      modoCalibracao = false;
      Serial.println(F("[CALIB] Saindo do modo calibracao."));
      imprimirMenu();
      return;
    }
    if (!strcmp(cmd, "S") || !strcmp(cmd, "SALVAR")) { salvarEEPROM(); return; }
    if (!strcmp(cmd, "L") || !strcmp(cmd, "LER"))    { mostrarLeituraAtual(); return; }
    if (!strcmp(cmd, "1") || !strcmp(cmd, "AZUL"))     { calibrarCor(1); return; }
    if (!strcmp(cmd, "2") || !strcmp(cmd, "VERDE"))    { calibrarCor(2); return; }
    if (!strcmp(cmd, "3") || !strcmp(cmd, "VERMELHO")) { calibrarCor(3); return; }
    Serial.println(F("[CALIB] Comandos: 1=AZUL | 2=VERDE | 3=VERM.DESB | L=Ler | S=Salvar | SAIR"));
    return;
  }

  if (!strcmp(cmd, "L") || !strcmp(cmd, "LER"))     { mostrarLeituraAtual(); return; }
  if (!strcmp(cmd, "M") || !strcmp(cmd, "MONITOR")) {
    monitorAtivo = !monitorAtivo;
    Serial.println(monitorAtivo ? F("[MONITOR] Ligado (envie 'M' para parar).") : F("[MONITOR] Desligado."));
    return;
  }
  if (!strcmp(cmd, "C") || !strcmp(cmd, "CALIBRAR")) {
    monitorAtivo   = false;
    modoCalibracao = true;
    Serial.println(F("--- MODO CALIBRACAO (posicione o bloco no IR 1 / D5) ---"));
    Serial.println(F("  1=AZUL (E2) | 2=VERDE (E1) | 3=VERM.DESB (E3)"));
    Serial.println(F("  L=Ler agora | S=Salvar EEPROM v5 + .txt | SAIR=Voltar"));
    imprimirTabela();
    return;
  }
  if (!strcmp(cmd, "T") || !strcmp(cmd, "TABELA")) { imprimirTabela(); return; }
  if (!strcmp(cmd, "E") || !strcmp(cmd, "EXPORT")) { exportarTXT(); return; }
  if (!strcmp(cmd, "R") || !strcmp(cmd, "RESET"))  { carregarPadrao(); salvarEEPROM(); return; }
  if (!strcmp(cmd, "D") || !strcmp(cmd, "DIAG")) {
    diagnosticarI2C();
    tcsPresente = tcsIniciar();
    Serial.print(F("  Reinicio TCS34725: ")); Serial.println(tcsPresente ? F("OK!") : F("FALHOU"));
    return;
  }
  if (!strcmp(cmd, "H") || !strcmp(cmd, "?"))      { imprimirMenu(); return; }
  Serial.println(F("[ERRO] Comando desconhecido. Envie 'H' para ajuda."));
}

void setup() {
  Serial.begin(115200);
  pinMode(PINO_IR_ENTRADA, INPUT_PULLUP);
  delay(50);
  bool eepromOk  = carregarEEPROM();
  uint8_t chipId = 0;
  tcsPresente    = tcsIniciar(&chipId);

  Serial.println();
  Serial.print(F("[BOOT] TCS34725 (I2C SDA/SCL): "));
  if (tcsPresente) {
    Serial.print(F("OK (ID 0x")); Serial.print(chipId, HEX); Serial.println(')');
  } else {
    Serial.println(F("NAO DETECTADO!"));
    diagnosticarI2C();
  }
  Serial.print(F("[BOOT] EEPROM v5: "));
  Serial.println(eepromOk ? F("calibracao carregada") : F("valores padrao finais"));
  imprimirTabela();
  imprimirMenu();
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
  if (monitorAtivo && (agora - ultimoMonitorMs) >= 500UL) {
    ultimoMonitorMs = agora;
    mostrarLeituraAtual();
  }
}
