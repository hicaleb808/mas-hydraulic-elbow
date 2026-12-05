// valve_test -- click each valve and pulse the pump from the Serial Monitor.
// Keys: 0-3 toggle a valve (0 flex in, 1 flex exhaust, 2 extend in, 3 extend exhaust)
//       p  run the pump for 2 s (dry-safe: it always shuts off by itself)
//       x  everything off
// The e-stop (D2) turns everything off while pressed.
#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_MCP23X17.h>

const uint8_t PUMP_PIN = 9, ESTOP_PIN = 2;
const unsigned long PUMP_MS = 2000;
const char *const NAMES[4] = {"flex inlet", "flex exhaust", "extend inlet", "extend exhaust"};

Adafruit_MCP23X17 mcp;
bool vState[4] = {false, false, false, false};
bool pumpOn = false;
unsigned long pumpStart = 0;

void setValve(uint8_t v, bool on) {
  vState[v] = on;
  mcp.digitalWrite(v, on ? HIGH : LOW);
  Serial.print(F("valve "));
  Serial.print(v);
  Serial.print(F(" ("));
  Serial.print(NAMES[v]);
  Serial.println(on ? F(") ON") : F(") off"));
}

void setPump(bool on) {
  pumpOn = on;
  digitalWrite(PUMP_PIN, on ? HIGH : LOW);
  if (on) pumpStart = millis();
  Serial.println(on ? F("pump ON (2 s)") : F("pump off"));
}

void allOff() {
  if (pumpOn) setPump(false);
  for (uint8_t i = 0; i < 4; i++) if (vState[i]) setValve(i, false);
}

void setup() {
  pinMode(PUMP_PIN, OUTPUT);
  digitalWrite(PUMP_PIN, LOW);
  pinMode(ESTOP_PIN, INPUT_PULLUP);
  Serial.begin(115200);
  Wire.begin();
  Wire.setWireTimeout(3000, true);
  if (!mcp.begin_I2C(0x20)) {
    Serial.println(F("Valve driver not found at 0x20 -- check SDA=20, SCL=21, 5V, GND"));
    while (true) {}
  }
  for (uint8_t i = 0; i < 4; i++) { mcp.pinMode(i, OUTPUT); mcp.digitalWrite(i, LOW); }
  Serial.println(F("valve_test ready. Keys: 0-3 valve, p pump 2 s, x all off"));
}

void loop() {
  if (digitalRead(ESTOP_PIN) == HIGH) {       // e-stop pressed or wire broken
    static unsigned long lastMsg = 0;
    allOff();
    while (Serial.available()) Serial.read();
    if (millis() - lastMsg > 1000) { Serial.println(F("E-STOP pressed: all off")); lastMsg = millis(); }
    return;
  }
  if (pumpOn && millis() - pumpStart >= PUMP_MS) setPump(false);
  while (Serial.available()) {
    char c = Serial.read();
    if (c >= '0' && c <= '3') setValve(c - '0', !vState[c - '0']);
    else if (c == 'p' && !pumpOn) setPump(true);
    else if (c == 'x') allOff();
  }
}
