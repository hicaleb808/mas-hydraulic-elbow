// pressure_test -- prints both transducers, the assist dial and the e-stop input.
// Expect at atmospheric pressure: about 0.5 V / 102 counts / 0 psi on A0 and A2.
// Dial: about 0 fully counter-clockwise, about 1023 fully clockwise.
// E-stop: "released" normally, "PRESSED" when pushed in.
#include <Arduino.h>

const uint8_t P_FLEX = A0, DIAL_PIN = A1, P_EXTEND = A2, ESTOP_PIN = 2;

float toVolts(int counts) { return counts * 5.0 / 1023.0; }
float toPsi(int counts)   { return (toVolts(counts) - 0.5) * 25.0; }   // 0.5-4.5 V = 0-100 psi

void printSensor(const __FlashStringHelper *name, int counts) {
  Serial.print(name);
  Serial.print(counts);
  Serial.print(F(" cts "));
  Serial.print(toVolts(counts), 2);
  Serial.print(F(" V "));
  Serial.print(toPsi(counts), 1);
  Serial.print(F(" psi"));
  if (counts < 61) Serial.print(F(" (LOW: unplugged?)"));
  Serial.print(F("   "));
}

void setup() {
  Serial.begin(115200);
  pinMode(ESTOP_PIN, INPUT_PULLUP);
  Serial.println(F("pressure_test: flex A0, extend A2, dial A1, e-stop D2"));
}

void loop() {
  printSensor(F("FLEX "), analogRead(P_FLEX));
  printSensor(F("EXTEND "), analogRead(P_EXTEND));
  Serial.print(F("DIAL "));
  Serial.print(analogRead(DIAL_PIN));
  Serial.print(F("   E-STOP "));
  Serial.println(digitalRead(ESTOP_PIN) == HIGH ? F("PRESSED") : F("released"));
  delay(200);
}
