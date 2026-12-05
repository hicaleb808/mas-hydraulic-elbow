// encoder_test -- scans the I2C bus, then prints the AS5600 elbow angle and magnet status.
// Expect: 0x20 (valve driver) and 0x36 (AS5600). Spin the magnet: angle changes smoothly 0-360.
#include <Arduino.h>
#include <Wire.h>

const uint8_t AS5600_ADDR = 0x36;

int readReg16(uint8_t reg) {           // 12-bit value from two registers; -1 if no answer
  Wire.beginTransmission(AS5600_ADDR);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return -1;
  if (Wire.requestFrom(AS5600_ADDR, (uint8_t)2) != 2) return -1;
  int hi = Wire.read(), lo = Wire.read();
  return ((hi & 0x0F) << 8) | lo;
}

int readStatus() {                     // STATUS register 0x0B; -1 if no answer
  Wire.beginTransmission(AS5600_ADDR);
  Wire.write(0x0B);
  if (Wire.endTransmission(false) != 0) return -1;
  if (Wire.requestFrom(AS5600_ADDR, (uint8_t)1) != 1) return -1;
  return Wire.read();
}

void setup() {
  Serial.begin(115200);
  Wire.begin();
  Wire.setWireTimeout(3000, true);
  Serial.println(F("I2C scan:"));
  int found = 0;
  for (uint8_t a = 1; a < 127; a++) {
    Wire.beginTransmission(a);
    if (Wire.endTransmission() == 0) {
      Serial.print(F("  found 0x"));
      if (a < 16) Serial.print('0');
      Serial.print(a, HEX);
      if (a == 0x20) Serial.print(F("  (valve driver)"));
      if (a == 0x36) Serial.print(F("  (AS5600 encoder)"));
      Serial.println();
      found++;
    }
  }
  if (found == 0) Serial.println(F("  nothing found -- check SDA=20, SCL=21, 5V, GND"));
  Serial.println(F("angle_deg,magnet"));
}

void loop() {
  int raw = readReg16(0x0C);
  int st = readStatus();
  if (raw < 0 || st < 0) {
    Serial.println(F("AS5600 not answering at 0x36"));
  } else {
    Serial.print(raw * 360.0 / 4096.0, 1);
    Serial.print(',');
    if (!(st & 0x20))     Serial.println(F("NO MAGNET"));
    else if (st & 0x10)   Serial.println(F("too weak (move magnet closer)"));
    else if (st & 0x08)   Serial.println(F("too strong (move magnet away)"));
    else                  Serial.println(F("ok"));
  }
  delay(100);
}
