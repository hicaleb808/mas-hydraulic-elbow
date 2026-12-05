// MAS hydraulic McKibben elbow -- Phase 1 control (hardware Rev F)
//
// The therapist's dial sets a target pressure for the flex muscle. The Mega holds
// the muscle near that target: when the patient straightens their arm the pressure
// rises and the exhaust valve lets water out; when they bend, the pump adds water.
// The extend muscle stays vented in Phase 1. The shoulder is a PA-01 linear actuator
// (MD13S driver) moved with two hold-to-move buttons; its built-in pot reads position.
// Every 100 ms a CSV line is logged (including elbow angle) for Phase 2.
//
// Build environments (platformio.ini): phase1_test = Serial-key test mode with the
// 60 psi software cutoff; phase1_run = dial-set automatic assist.
//
// Status LED (Mega's onboard LED, D13):
//   slow blink  = ARMING   (turn the dial fully to zero to start)
//   solid       = RUNNING
//   fast blink  = STOPPED  (e-stop pressed)
//   2 flashes   = FAULT    (sensor/over-pressure/valve driver; toggle power off to reset)
// Red panel LED (D8): off = RUNNING, slow blink = ARMING, fast blink = STOPPED, solid = FAULT
// Green panel LED is hardwired to switched 12 V (1k resistor), no code

#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_MCP23X17.h>

#ifndef TEST_MODE
#define TEST_MODE 0
#endif

// ---- pins (Rev F)
const uint8_t ESTOP_PIN  = 2;            // e-stop NC2: HIGH = pressed or wire broken
const uint8_t ACT_DIR    = 4;            // MD13S DIR (yellow)
const uint8_t ACT_PWM    = 5;            // MD13S PWM (white)
const uint8_t BTN_UP     = 6;            // UP button to GND (pressed = LOW)
const uint8_t BTN_DOWN   = 7;            // DOWN button to GND (pressed = LOW)
const uint8_t ACT_POS    = A3;           // actuator pot wiper (yellow); red=5V, black=GND
const uint8_t PUMP_PIN   = 9;            // MOSFET module TRIG
const uint8_t STATUS_LED = LED_BUILTIN;  // D13
const uint8_t FAULT_LED  = 8;            // red panel LED: D8 -> 220 ohm -> LED long leg; short leg -> GND
const uint8_t P_FLEX = A0, DIAL_PIN = A1, P_EXTEND = A2;

// valve driver (MCP23017) outputs -- confirm against Adafruit's 6318 guide
const uint8_t V_FLEX_IN = 0, V_FLEX_EX = 1, V_EXT_IN = 2, V_EXT_EX = 3;
const uint8_t MCP_ADDR = 0x20, AS5600_ADDR = 0x36;

// ---- settings
const float MAX_PSI        = 30.0;  // dial fully clockwise = this flex pressure (never above 60)
const float MIN_ASSIST_PSI = 2.0;   // dial target below this = assist off, flex muscle vented
const float BAND           = 2.0;   // psi deadband around the target
const unsigned long PULSE_MS = 200; // longest a valve is ever held open in run mode
#if TEST_MODE
const float OVER_PSI = 80.0;        // Stage 5 sets the relief valve at 70 psi
#else
const float OVER_PSI = 65.0;        // above the pump cutoff = something is wrong
#endif
const int DIAL_ZERO  = 30;          // dial counts that count as "at zero" (~3%)
const int SENSOR_MIN = 61;          // below 0.3 V = transducer unplugged or shorted
const int SENSOR_MAX = 961;         // above 4.7 V = transducer fault
const uint8_t ACT_SPEED = 255;      // 0-255; lower it to slow the actuator
const bool ACT_UP_DIR  = HIGH;      // flip to LOW if UP moves the actuator the wrong way
const unsigned long LOG_MS = 100;
const int MAX_FILL_PULSES = 50;     // fill pulses in a row without reaching target = fault
const uint8_t SENSOR_BAD_LOOPS = 5;  // ~100 ms out of range before a sensor fault (ignores pump-switch spikes)
const float PUMP_STOP_PSI  = 60.0;  // software pump cutoff: pump off above this (any mode)
const float PUMP_START_PSI = 50.0;  // test mode: pump back on below this if you still want it on
const uint8_t OVER_LOOPS = 3;        // ~60 ms above OVER_PSI before an over-pressure fault (ignores pump pulses)

enum State : uint8_t { ARMING, RUNNING, STOPPED, FAULT };
const char *const STATE_NAME[] = {"ARMING", "RUNNING", "STOPPED", "FAULT"};

Adafruit_MCP23X17 mcp;
State state = ARMING;
bool pumpOn = false;
bool pumpWanted = false;                 // test mode: 'p' toggles this; the code switches the pump
bool cutoffOff = false;                  // test mode: 'r' disables the 60 psi software cutoff (relief valve test)
bool vState[4] = {false, false, false, false};
int actDir = 0;                          // -1 down, 0 stopped, +1 up
bool dialTiming = false;
int fillStreak = 0;
uint8_t badSensorCount = 0, overCount = 0;   // consecutive bad readings
unsigned long dialZeroSince = 0;

// ---------------------------------------------------------------- helpers
bool estopPressed() { return digitalRead(ESTOP_PIN) == HIGH; }
bool sensorOk(int counts) { return counts >= SENSOR_MIN && counts <= SENSOR_MAX; }

float zeroF = 102.3, zeroE = 102.3;      // counts at 0 psi (0.5 V nominal); auto-zeroed at startup

float countsToPsi(int counts, float zero) {   // 0.5-4.5 V span = 0-100 psi, zero from auto-zero
  float p = (counts - zero) * 100.0 / 818.4;  // 4.0 V span = 818.4 counts
  return p < 0 ? 0 : p;
}

float autoZero(uint8_t pin) {            // average 32 readings; only trust 0.3-0.7 V (a vented sensor)
  long sum = 0;
  for (uint8_t i = 0; i < 32; i++) { sum += analogRead(pin); delay(2); }
  float c = sum / 32.0;
  return (c >= 61 && c <= 143) ? c : 102.3;  // muscle still pressurized -> keep the 0.5 V default
}

float readAngleDeg() {                   // AS5600 raw angle; -1 if not answering
  Wire.beginTransmission(AS5600_ADDR);
  Wire.write(0x0C);
  if (Wire.endTransmission(false) != 0) return -1;
  if (Wire.requestFrom(AS5600_ADDR, (uint8_t)2) != 2) return -1;
  int hi = Wire.read(), lo = Wire.read();
  return (((hi & 0x0F) << 8) | lo) * 360.0 / 4096.0;
}

void setValve(uint8_t v, bool on) { vState[v] = on; mcp.digitalWrite(v, on ? HIGH : LOW); }
void setActuator(int dir) {               // interlock: never moves while the pump runs
  if (dir != 0 && pumpOn) dir = 0;
  actDir = dir;
  digitalWrite(ACT_DIR, dir > 0 ? ACT_UP_DIR : !ACT_UP_DIR);
  analogWrite(ACT_PWM, dir != 0 ? ACT_SPEED : 0);
}
void setPump(bool on) {                  // interlock: pump waits while the actuator moves
  if (on && actDir != 0) on = false;
  pumpOn = on; digitalWrite(PUMP_PIN, on ? HIGH : LOW);
}
void allOff() { pumpWanted = false; cutoffOff = false; setActuator(0); setPump(false); for (uint8_t i = 0; i < 4; i++) setValve(i, false); }

void handleButtons() {                   // hold to move, release to stop; both = stop
  bool up = digitalRead(BTN_UP) == LOW, down = digitalRead(BTN_DOWN) == LOW;
  int want = (state == RUNNING && up != down) ? (up ? 1 : -1) : 0;
  if (want != actDir) setActuator(want);
}

void enterSafe(State s, const __FlashStringHelper *why) {
  allOff();
  state = s;
  dialTiming = false;
  fillStreak = 0;
  Serial.print(F("# "));
  Serial.print(STATE_NAME[s]);
  Serial.print(F(": "));
  Serial.println(why);
}

// Open one valve for PULSE_MS (pump on too if filling). Aborts on e-stop.
void pulse(uint8_t valve, bool withPump) {
  if (withPump) setPump(true);
  setValve(valve, true);
  unsigned long t0 = millis();
  while (millis() - t0 < PULSE_MS) {
    if (estopPressed()) break;
  }
  setValve(valve, false);
  setPump(false);
}

void updateLed() {
  unsigned long t = millis();
  bool on;
  switch (state) {
    case RUNNING: on = true; break;
    case ARMING:  on = (t / 500) % 2; break;
    case STOPPED: on = (t / 100) % 2; break;
    default: {    unsigned long ph = t % 1000; on = ph < 100 || (ph >= 200 && ph < 300); }
  }
  digitalWrite(STATUS_LED, on ? HIGH : LOW);

  // Red panel LED: off = running normally, slow blink = turn dial to zero,
  // fast blink = e-stop pressed, solid = FAULT (cycle power to reset)
  bool red;
  switch (state) {
    case RUNNING: red = false; break;
    case ARMING:  red = (t / 500) % 2; break;
    case STOPPED: red = (t / 100) % 2; break;
    default:      red = true;
  }
  digitalWrite(FAULT_LED, red ? HIGH : LOW);
}

// Arms only after the dial has sat at zero for 0.5 s, so nothing moves on its own
// at power-up or when the e-stop is released.
void tryArm(int dialRaw) {
  static unsigned long lastHint = 0;
  if (millis() - lastHint >= 2000) {    // reminder every 2 s while waiting
    lastHint = millis();
    Serial.print(F("# ARMING: dial reads "));
    Serial.print(dialRaw);
    Serial.println(F(" -- turn it to 30 or less to start"));
  }
  if (dialRaw > DIAL_ZERO) { dialTiming = false; return; }
  if (!dialTiming) { dialTiming = true; dialZeroSince = millis(); return; }
  if (millis() - dialZeroSince < 500) return;
  state = RUNNING;
  Serial.println(F("# RUNNING"));
}

void controlElbow(float pF, float pE, float target) {
  if (target > 0 && pF < target - BAND) {                     // patient bending: add water
    if (++fillStreak > MAX_FILL_PULSES) {                     // leak, kinked line or stuck sensor
      enterSafe(FAULT, F("flex muscle not reaching target pressure"));
      return;
    }
    pulse(V_FLEX_IN, true);
  } else {
    fillStreak = 0;
    if (target == 0)               { if (pF > BAND) pulse(V_FLEX_EX, false); }
    else if (pF > target + BAND)   pulse(V_FLEX_EX, false);   // patient straightening: let water out
  }
  if (pE > BAND)                   pulse(V_EXT_EX, false);    // extend muscle vented in Phase 1
}

void handleSerial() {                    // test mode keys
  while (Serial.available()) {
    char c = Serial.read();
    if (state != RUNNING) continue;
    if (c >= '0' && c <= '3') setValve(c - '0', !vState[c - '0']);
    else if (c == 'p') { pumpWanted = !pumpWanted; if (!pumpWanted) setPump(false); }
    else if (c == 'x') allOff();
    else if (c == 'r') {
      cutoffOff = !cutoffOff;
      Serial.println(cutoffOff ? F("# RELIEF TEST: software cutoff OFF (80 psi fault still active)")
                               : F("# software cutoff back ON (60 psi)"));
    }
  }
}

void logLine(float target, int dialRaw, float pF, float pE) {
  static unsigned long last = 0;
  if (millis() - last < LOG_MS) return;
  last = millis();
  Serial.print(millis());          Serial.print(',');
  Serial.print(STATE_NAME[state]); Serial.print(',');
  Serial.print(target, 1);         Serial.print(',');
  Serial.print(dialRaw);           Serial.print(',');
  Serial.print(pF, 1);             Serial.print(',');
  Serial.print(pE, 1);             Serial.print(',');
  Serial.print(readAngleDeg(), 1); Serial.print(',');
  Serial.print(analogRead(ACT_POS)); Serial.print(',');
  Serial.print(pumpOn ? 1 : 0);    Serial.print(',');
  for (uint8_t i = 0; i < 4; i++) Serial.print(vState[i] ? 1 : 0);
  Serial.print(',');
  Serial.println(actDir);
}

// ---------------------------------------------------------------- setup / loop
void setup() {
  pinMode(PUMP_PIN, OUTPUT);
  digitalWrite(PUMP_PIN, LOW);
  pinMode(ESTOP_PIN, INPUT_PULLUP);
  pinMode(STATUS_LED, OUTPUT);
  pinMode(FAULT_LED, OUTPUT);
  pinMode(ACT_DIR, OUTPUT);
  pinMode(ACT_PWM, OUTPUT);
  analogWrite(ACT_PWM, 0);
  pinMode(BTN_UP, INPUT_PULLUP);
  pinMode(BTN_DOWN, INPUT_PULLUP);
  Serial.begin(115200);
  Wire.begin();
  Wire.setWireTimeout(3000, true);       // an I2C glitch can't freeze the loop

  Serial.println(TEST_MODE ? F("# MAS elbow Phase 1 -- TEST mode") : F("# MAS elbow Phase 1 -- RUN mode"));
  zeroF = autoZero(P_FLEX);
  zeroE = autoZero(P_EXTEND);
  Serial.print(F("# auto-zero (V): flex ")); Serial.print(zeroF * 5.0 / 1023.0, 3);
  Serial.print(F("  extend ")); Serial.println(zeroE * 5.0 / 1023.0, 3);
  if (!mcp.begin_I2C(MCP_ADDR)) {
    setPump(false);
    state = FAULT;
    Serial.println(F("# FAULT: valve driver not found at 0x20"));
    return;
  }
  for (uint8_t i = 0; i < 4; i++) mcp.pinMode(i, OUTPUT);
  allOff();
  Serial.println(F("# ARMING: turn the dial fully to zero to start"));
  Serial.println(F("ms,state,target_psi,dial,flex_psi,extend_psi,elbow_deg,act_pos,pump,valves,act"));
}

void loop() {
  int cF = analogRead(P_FLEX), cE = analogRead(P_EXTEND), dialRaw = analogRead(DIAL_PIN);
  float pF = countsToPsi(cF, zeroF), pE = countsToPsi(cE, zeroE);
  float target = dialRaw / 1023.0 * MAX_PSI;
  if (target < MIN_ASSIST_PSI) target = 0;

  // ---- safety checks (FAULT latches until power is cycled)
  if (state != FAULT) {
    if (estopPressed()) {
      if (state != STOPPED) enterSafe(STOPPED, F("e-stop pressed"));
    } else if ((badSensorCount = (!sensorOk(cF) || !sensorOk(cE)) ? badSensorCount + 1 : 0) >= SENSOR_BAD_LOOPS) {
      Serial.print(F("# counts flex/extend: ")); Serial.print(cF); Serial.print('/'); Serial.println(cE);
      enterSafe(FAULT, F("pressure sensor reading out of range"));
    } else if ((overCount = (pF > OVER_PSI || pE > OVER_PSI) ? overCount + 1 : 0) >= OVER_LOOPS) {
      enterSafe(FAULT, F("over pressure"));
    } else if (state == STOPPED) {
      state = ARMING;
      Serial.println(F("# ARMING: e-stop released, turn the dial fully to zero"));
    }
  }

  if (state == ARMING) tryArm(dialRaw);
  handleButtons();

#if TEST_MODE
  handleSerial();
  if (state == RUNNING && pumpWanted && !vState[V_FLEX_IN] && !vState[V_EXT_IN] && !cutoffOff) {
    if (pumpOn) setPump(false);                  // no inlet open: don't dead-head the pump
  } else if (state == RUNNING && pumpWanted) {   // software cutoff with a 10 psi band
    float pMax = max(pF, pE);
    if (cutoffOff) { if (!pumpOn) setPump(true); }
    else if (pumpOn && pMax > PUMP_STOP_PSI) setPump(false);
    else if (!pumpOn && pMax < PUMP_START_PSI) setPump(true);
  }
#else
  if (state == RUNNING && actDir == 0) controlElbow(pF, pE, target);   // elbow waits while the shoulder moves
#endif

  if (!cutoffOff && pumpOn && (pF > PUMP_STOP_PSI || pE > PUMP_STOP_PSI)) setPump(false);   // never pump above the cutoff
  updateLed();
  logLine(TEST_MODE ? 0 : target, dialRaw, pF, pE);
  delay(20);
}
