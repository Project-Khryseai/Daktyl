#include <Arduino.h>
#include <Wire.h>

// -------------------- Pin Definitions (Daktyl.kicad_sch) --------------------
static constexpr uint8_t PIN_JOY_SW     = 36; // VP  (input-only, ext. 10k pull-down R7)
static constexpr uint8_t PIN_LADDER_ADC = 39; // VN  (input-only, ext. 22k pull-down R6)
static constexpr uint8_t PIN_JOY_X      = 34; // D34 (input-only, ADC1_CH6)
static constexpr uint8_t PIN_JOY_Y      = 35; // D35 (input-only, ADC1_CH7)

static constexpr uint8_t PIN_ENC1_A     = 25; // D25 (SW6)
static constexpr uint8_t PIN_ENC1_B     = 26; // D26 (SW6)
static constexpr uint8_t PIN_ENC1_SW    = 23; // D23 (SW6 push)

static constexpr uint8_t PIN_ENC2_A     = 27; // D27 (SW7)
static constexpr uint8_t PIN_ENC2_B     = 32; // D32 (SW7)
static constexpr uint8_t PIN_ENC2_SW    = 33; // D33 (SW7 push)

static constexpr uint8_t PIN_RGB1_R     = 13; // D13 (R10 220 ohm)
static constexpr uint8_t PIN_RGB1_G     = 14; // D14 (R11 470 ohm)
static constexpr uint8_t PIN_RGB1_B     = 16; // RX2 (R12 330 ohm)

static constexpr uint8_t PIN_RGB2_R     = 17; // TX2 (R13 220 ohm)
static constexpr uint8_t PIN_RGB2_G     = 18; // D18 (R14 470 ohm)
static constexpr uint8_t PIN_RGB2_B     = 19; // D19 (R15 330 ohm)

static constexpr uint8_t PIN_PIEZO      = 4;  // D4  (R16 100 ohm -> BZ1)

static constexpr uint8_t PIN_SDA        = 21; // D21 (R8 4.7k pull-up)
static constexpr uint8_t PIN_SCL        = 22; // D22 (R9 4.7k pull-up)

// -------------------- Quadrature Decoder State --------------------
static constexpr int8_t QEM[16] = {
   0,  1, -1,  0,
  -1,  0,  0,  1,
   1,  0,  0, -1,
   0, -1,  1,  0
};

struct EncoderState {
  const char* name;
  uint8_t pinA;
  uint8_t pinB;
  uint8_t lastAB;
  int32_t totalSteps;
  int32_t pendingDelta;
  uint32_t lastPrintMs;
};

EncoderState enc1 = {"ENC1", PIN_ENC1_A, PIN_ENC1_B, 0, 0, 0, 0};
EncoderState enc2 = {"ENC2", PIN_ENC2_A, PIN_ENC2_B, 0, 0, 0, 0};

// -------------------- Debounced Digital Input State --------------------
struct ButtonState {
  const char* name;
  uint8_t pin;
  bool activeHigh;
  bool stablePressed;
  bool lastRawPressed;
  uint32_t lastChangeMs;
};

ButtonState buttons[] = {
  {"ENC1_SW", PIN_ENC1_SW, false, false, false, 0},
  {"ENC2_SW", PIN_ENC2_SW, false, false, false, 0},
  {"JOY_SW",  PIN_JOY_SW,  true,  false, false, 0}
};

// -------------------- Resistor Ladder State --------------------
// Expected mV at LADDER_ADC (3.3V * 22k / (Rtop + 22k)):
// NONE=0, SW5=300, SW4=595, SW4+SW5=800, SW3=1052, SW3+SW5=1196,
// SW2=1650, SW2+SW5=1729, SW1=2269, SW1+SW5=2300
enum LadderId {
  LADDER_NONE,
  LADDER_SW5,
  LADDER_SW4,
  LADDER_SW4_SW5,
  LADDER_SW3,
  LADDER_SW3_SW5,
  LADDER_SW2_GRP,
  LADDER_SW1_GRP,
  LADDER_OVER
};

static LadderId stableLadder    = LADDER_NONE;
static LadderId candidateLadder = LADDER_NONE;
static uint8_t  candidateCount  = 0;

// -------------------- Runtime Flags --------------------
static uint8_t  trackpadAddr     = 0;
static bool     streamAnalog     = false;
static bool     streamTrackpad   = false;
static uint8_t  lastTrackpad[32] = {0};
static bool     hasTrackpadFrame = false;

static uint32_t lastJoyPollMs    = 0;
static uint32_t lastLadderPollMs = 0;
static uint32_t lastStreamMs     = 0;
static uint32_t lastTpPollMs     = 0;
static uint32_t lastJoyXPrinted  = 0;
static uint32_t lastJoyYPrinted  = 0;

// -------------------- Helper Functions --------------------
uint32_t readAvgMilliVolts(uint8_t pin, uint8_t samples = 16) {
  uint32_t sum = 0;
  for (uint8_t i = 0; i < samples; ++i) {
    sum += analogReadMilliVolts(pin);
  }
  return sum / samples;
}

LadderId classifyLadder(uint32_t mv) {
  if (mv < 150)  return LADDER_NONE;
  if (mv < 448)  return LADDER_SW5;
  if (mv < 698)  return LADDER_SW4;
  if (mv < 926)  return LADDER_SW4_SW5;
  if (mv < 1124) return LADDER_SW3;
  if (mv < 1423) return LADDER_SW3_SW5;
  if (mv < 1960) return LADDER_SW2_GRP;
  if (mv < 2600) return LADDER_SW1_GRP;
  return LADDER_OVER;
}

const char* ladderName(LadderId id) {
  switch (id) {
    case LADDER_NONE:    return "NONE";
    case LADDER_SW5:     return "SW5 (220k)";
    case LADDER_SW4:     return "SW4 (100k)";
    case LADDER_SW4_SW5: return "SW4+SW5";
    case LADDER_SW3:     return "SW3 (47k)";
    case LADDER_SW3_SW5: return "SW3+SW5";
    case LADDER_SW2_GRP: return "SW2 (22k) [or SW2+SW5]";
    case LADDER_SW1_GRP: return "SW1 (10k) [or SW1+SW5]";
    case LADDER_OVER:    return "OVER_2600mV (check short to 3V3)";
  }
  return "UNKNOWN";
}

void setRgb(uint8_t rPin, uint8_t gPin, uint8_t bPin, bool r, bool g, bool b) {
  digitalWrite(rPin, r ? HIGH : LOW);
  digitalWrite(gPin, g ? HIGH : LOW);
  digitalWrite(bPin, b ? HIGH : LOW);
}

void runOutputSelfTest() {
  Serial.println("\n[OUTPUTS] Testing RGB1 (D2: R->G->B)...");
  Serial.println("  RGB1 RED   (GPIO 13, R10 220R)");
  setRgb(PIN_RGB1_R, PIN_RGB1_G, PIN_RGB1_B, true, false, false);
  delay(450);
  Serial.println("  RGB1 GREEN (GPIO 14, R11 470R)");
  setRgb(PIN_RGB1_R, PIN_RGB1_G, PIN_RGB1_B, false, true, false);
  delay(450);
  Serial.println("  RGB1 BLUE  (GPIO 16, R12 330R)");
  setRgb(PIN_RGB1_R, PIN_RGB1_G, PIN_RGB1_B, false, false, true);
  delay(450);
  setRgb(PIN_RGB1_R, PIN_RGB1_G, PIN_RGB1_B, false, false, false);

  Serial.println("[OUTPUTS] Testing RGB2 (D3: R->G->B)...");
  Serial.println("  RGB2 RED   (GPIO 17, R13 220R)");
  setRgb(PIN_RGB2_R, PIN_RGB2_G, PIN_RGB2_B, true, false, false);
  delay(450);
  Serial.println("  RGB2 GREEN (GPIO 18, R14 470R)");
  setRgb(PIN_RGB2_R, PIN_RGB2_G, PIN_RGB2_B, false, true, false);
  delay(450);
  Serial.println("  RGB2 BLUE  (GPIO 19, R15 330R)");
  setRgb(PIN_RGB2_R, PIN_RGB2_G, PIN_RGB2_B, false, false, true);
  delay(450);
  setRgb(PIN_RGB2_R, PIN_RGB2_G, PIN_RGB2_B, false, false, false);

  Serial.println("[OUTPUTS] Testing Piezo Buzzer (GPIO 4, R16 100R): 1kHz, 2kHz, 3kHz");
  const unsigned int freqs[] = {1000, 2000, 3000};
  for (unsigned int f : freqs) {
    tone(PIN_PIEZO, f, 140);
    delay(210);
  }
  noTone(PIN_PIEZO);
  Serial.println("[OUTPUTS] Done.");
}

void checkDigitalRestStates() {
  Serial.println("\n[REST CHECK] Verifying idle digital pin states...");
  auto checkHigh = [](const char* label, uint8_t pin) {
    int v = digitalRead(pin);
    Serial.printf("  %-8s (GPIO %2u): %s %s\n",
                  label, pin, v ? "HIGH" : "LOW",
                  v ? "[OK]" : "[WARN - expected HIGH at rest]");
  };

  checkHigh("ENC1_A",  PIN_ENC1_A);
  checkHigh("ENC1_B",  PIN_ENC1_B);
  checkHigh("ENC1_SW", PIN_ENC1_SW);
  checkHigh("ENC2_A",  PIN_ENC2_A);
  checkHigh("ENC2_B",  PIN_ENC2_B);
  checkHigh("ENC2_SW", PIN_ENC2_SW);

  int jsw = digitalRead(PIN_JOY_SW);
  Serial.printf("  %-8s (GPIO %2u): %s %s\n",
                "JOY_SW", PIN_JOY_SW, jsw ? "HIGH" : "LOW",
                !jsw ? "[OK - R7 pull-down working]" : "[WARN - expected LOW; check R7 / SEL wiring]");
}

void runI2cScan() {
  Serial.println("\n[I2C] Checking external 4.7k pull-ups (R8/R9) before Wire.begin...");
  Wire.end();
  pinMode(PIN_SDA, INPUT);
  pinMode(PIN_SCL, INPUT);
  delay(5);
  int sdaIdle = digitalRead(PIN_SDA);
  int sclIdle = digitalRead(PIN_SCL);
  Serial.printf("  SDA (GPIO 21) idle: %s %s\n", sdaIdle ? "HIGH" : "LOW", sdaIdle ? "[OK]" : "[FAIL - check R8 / GND short]");
  Serial.printf("  SCL (GPIO 22) idle: %s %s\n", sclIdle ? "HIGH" : "LOW", sclIdle ? "[OK]" : "[FAIL - check R9 / GND short]");

  Wire.begin(PIN_SDA, PIN_SCL, 100000);
  Wire.setTimeOut(25);

  Serial.println("[I2C] Scanning addresses 0x01 - 0x7E...");
  uint8_t found = 0;
  trackpadAddr = 0;
  for (uint8_t addr = 0x01; addr < 0x7F; ++addr) {
    Wire.beginTransmission(addr);
    uint8_t err = Wire.endTransmission();
    if (err == 0) {
      Serial.printf("  -> Found I2C device at 0x%02X\n", addr);
      if (trackpadAddr == 0) trackpadAddr = addr;
      ++found;
    }
  }
  if (found == 0) {
    Serial.println("  [FAIL] No I2C devices responded. Check SDA/SCL swap, 3V3, GND, and solder joints.");
  } else {
    Serial.printf("  [OK] %u device(s) found. Active trackpad addr = 0x%02X\n", found, trackpadAddr);
  }
}

void printHelp() {
  Serial.println("\nCommands: [l] LED+Buzzer  [i] I2C Scan  [t] Toggle 32B Trackpad Dump  [r] Toggle Live Analog  [h] Help");
}

void pollEncoder(EncoderState& e, uint32_t nowMs) {
  uint8_t ab = (uint8_t)((digitalRead(e.pinA) << 1) | digitalRead(e.pinB));
  if (ab != e.lastAB) {
    int8_t dir = QEM[(e.lastAB << 2) | ab];
    e.totalSteps   += dir;
    e.pendingDelta += dir;
    e.lastAB = ab;
  }
  if (e.pendingDelta != 0 && (nowMs - e.lastPrintMs) >= 25) {
    Serial.printf("[%s] delta=%+ld  total=%ld  (A=%d B=%d)\n",
                  e.name, (long)e.pendingDelta, (long)e.totalSteps,
                  (ab >> 1) & 1, ab & 1);
    e.pendingDelta = 0;
    e.lastPrintMs  = nowMs;
  }
}

void pollButton(ButtonState& b, uint32_t nowMs) {
  bool rawPressed = (digitalRead(b.pin) == (b.activeHigh ? HIGH : LOW));
  if (rawPressed != b.lastRawPressed) {
    b.lastRawPressed = rawPressed;
    b.lastChangeMs   = nowMs;
  }
  if ((nowMs - b.lastChangeMs) >= 20 && rawPressed != b.stablePressed) {
    b.stablePressed = rawPressed;
    Serial.printf("[%s] %s (raw pin=%d)\n",
                  b.name, b.stablePressed ? "PRESSED" : "RELEASED", digitalRead(b.pin));
  }
}

void pollLadder(uint32_t nowMs) {
  if ((nowMs - lastLadderPollMs) < 12) return;
  lastLadderPollMs = nowMs;

  uint32_t mv  = readAvgMilliVolts(PIN_LADDER_ADC, 16);
  LadderId id  = classifyLadder(mv);

  if (id == candidateLadder) {
    if (candidateCount < 3) ++candidateCount;
  } else {
    candidateLadder = id;
    candidateCount  = 1;
  }

  if (candidateCount >= 3 && candidateLadder != stableLadder) {
    stableLadder = candidateLadder;
    int raw = analogRead(PIN_LADDER_ADC);
    Serial.printf("[LADDER] %s | %lu mV (raw=%d)\n",
                  ladderName(stableLadder), (unsigned long)mv, raw);
  }
}

void pollJoystick(uint32_t nowMs) {
  if ((nowMs - lastJoyPollMs) < 50) return;
  lastJoyPollMs = nowMs;

  uint32_t xMv = readAvgMilliVolts(PIN_JOY_X, 8);
  uint32_t yMv = readAvgMilliVolts(PIN_JOY_Y, 8);

  if (abs((int32_t)xMv - (int32_t)lastJoyXPrinted) >= 80 ||
      abs((int32_t)yMv - (int32_t)lastJoyYPrinted) >= 80) {
    lastJoyXPrinted = xMv;
    lastJoyYPrinted = yMv;
    Serial.printf("[JOY] X=%4lu mV  Y=%4lu mV\n",
                  (unsigned long)xMv, (unsigned long)yMv);
  }
}

void pollTrackpadRaw(uint32_t nowMs) {
  if (!streamTrackpad || trackpadAddr == 0 || (nowMs - lastTpPollMs) < 100) return;
  lastTpPollMs = nowMs;

  uint8_t got = Wire.requestFrom(trackpadAddr, (uint8_t)32);
  if (got == 0) {
    Serial.println("[TRACKPAD] Read failed (0 bytes).");
    return;
  }

  uint8_t buf[32] = {0};
  for (uint8_t i = 0; i < got && Wire.available(); ++i) {
    buf[i] = Wire.read();
  }

  bool changed = !hasTrackpadFrame || (memcmp(buf, lastTrackpad, got) != 0);
  if (changed) {
    memcpy(lastTrackpad, buf, got);
    hasTrackpadFrame = true;
    Serial.printf("[TP 0x%02X (%uB)] ", trackpadAddr, got);
    for (uint8_t i = 0; i < got; ++i) {
      Serial.printf("%02X ", buf[i]);
    }
    Serial.println();
  }
}

void handleSerialCommands() {
  while (Serial.available()) {
    char c = (char)Serial.read();
    switch (c) {
      case 'l':
      case 'L':
        runOutputSelfTest();
        break;
      case 'i':
      case 'I':
        runI2cScan();
        break;
      case 't':
      case 'T':
        streamTrackpad = !streamTrackpad;
        hasTrackpadFrame = false;
        Serial.printf("\n[TRACKPAD] Live 32-byte dump: %s\n", streamTrackpad ? "ON" : "OFF");
        break;
      case 'r':
      case 'R':
        streamAnalog = !streamAnalog;
        Serial.printf("\n[ANALOG] Continuous readout: %s\n", streamAnalog ? "ON" : "OFF");
        break;
      case 'h':
      case 'H':
        printHelp();
        break;
      default:
        break;
    }
  }
}

// -------------------- Arduino Entry Points --------------------
void setup() {
  Serial.begin(115200);
  delay(800);
  Serial.println("\n=== DAKTYL PERFBOARD BRING-UP TEST ===");

  pinMode(PIN_RGB1_R, OUTPUT);
  pinMode(PIN_RGB1_G, OUTPUT);
  pinMode(PIN_RGB1_B, OUTPUT);
  pinMode(PIN_RGB2_R, OUTPUT);
  pinMode(PIN_RGB2_G, OUTPUT);
  pinMode(PIN_RGB2_B, OUTPUT);
  pinMode(PIN_PIEZO,  OUTPUT);
  setRgb(PIN_RGB1_R, PIN_RGB1_G, PIN_RGB1_B, false, false, false);
  setRgb(PIN_RGB2_R, PIN_RGB2_G, PIN_RGB2_B, false, false, false);

  pinMode(PIN_ENC1_A,  INPUT_PULLUP);
  pinMode(PIN_ENC1_B,  INPUT_PULLUP);
  pinMode(PIN_ENC1_SW, INPUT_PULLUP);
  pinMode(PIN_ENC2_A,  INPUT_PULLUP);
  pinMode(PIN_ENC2_B,  INPUT_PULLUP);
  pinMode(PIN_ENC2_SW, INPUT_PULLUP);
  pinMode(PIN_JOY_SW,  INPUT); // External 10k pull-down R7

  analogSetAttenuation(ADC_11db);

  enc1.lastAB = (uint8_t)((digitalRead(PIN_ENC1_A) << 1) | digitalRead(PIN_ENC1_B));
  enc2.lastAB = (uint8_t)((digitalRead(PIN_ENC2_A) << 1) | digitalRead(PIN_ENC2_B));
  for (auto& b : buttons) {
    bool p = (digitalRead(b.pin) == (b.activeHigh ? HIGH : LOW));
    b.stablePressed  = p;
    b.lastRawPressed = p;
  }

  checkDigitalRestStates();
  runOutputSelfTest();
  runI2cScan();

  lastJoyXPrinted = readAvgMilliVolts(PIN_JOY_X, 16);
  lastJoyYPrinted = readAvgMilliVolts(PIN_JOY_Y, 16);
  uint32_t ladMv  = readAvgMilliVolts(PIN_LADDER_ADC, 16);
  stableLadder    = classifyLadder(ladMv);
  candidateLadder = stableLadder;

  Serial.println("\n[ANALOG BASELINES]");
  Serial.printf("  JOY_X  (GPIO 34): %4lu mV (raw=%d)\n", (unsigned long)lastJoyXPrinted, analogRead(PIN_JOY_X));
  Serial.printf("  JOY_Y  (GPIO 35): %4lu mV (raw=%d)\n", (unsigned long)lastJoyYPrinted, analogRead(PIN_JOY_Y));
  Serial.printf("  LADDER (GPIO 39): %4lu mV (raw=%d) -> %s\n",
                (unsigned long)ladMv, analogRead(PIN_LADDER_ADC), ladderName(stableLadder));

  printHelp();
}

void loop() {
  uint32_t nowMs = millis();
  handleSerialCommands();
  pollEncoder(enc1, nowMs);
  pollEncoder(enc2, nowMs);
  for (auto& b : buttons) {
    pollButton(b, nowMs);
  }
  pollLadder(nowMs);
  pollJoystick(nowMs);
  pollTrackpadRaw(nowMs);

  if (streamAnalog && (nowMs - lastStreamMs) >= 300) {
    lastStreamMs = nowMs;
    Serial.printf("[LIVE] JOY_X=%4lu mV  JOY_Y=%4lu mV  LADDER=%4lu mV (%s)\n",
                  (unsigned long)readAvgMilliVolts(PIN_JOY_X, 8),
                  (unsigned long)readAvgMilliVolts(PIN_JOY_Y, 8),
                  (unsigned long)readAvgMilliVolts(PIN_LADDER_ADC, 8),
                  ladderName(stableLadder));
  }
}