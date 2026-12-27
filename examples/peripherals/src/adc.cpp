// ADC: a "knob" on GPIO4 sets the brightness of a lamp on GPIO5.
// Every 10 ms the average of ~200 samples becomes the PWM duty cycle, so the test can read the ADC result on a pin.
#include <Arduino.h>

static const int KNOB = 4, LAMP = 5;

void setup() {
  Serial.begin(115200);
  analogReadResolution(12);
  analogSetPinAttenuation(KNOB, ADC_11db);  // full range, about 0 - 3.1 V
  ledcAttach(LAMP, 5000, 10);
  Serial.println("adc ready");
}

void loop() {
  static uint32_t next_print;
  uint32_t sum = 0, n = 0, lo = 4095, hi = 0, t0 = micros();
  while (micros() - t0 < 10000) {
    uint32_t v = analogRead(KNOB);
    sum += v;
    n++;
    lo = min(lo, v);
    hi = max(hi, v);
  }
  float level = float(sum) / n / 4095;
  if (level < 0.02) level = 0;  // at 0 V the ADC still reads a few counts: without this the lamp never goes fully off
  ledcWrite(LAMP, lroundf(level * 1024));
  if (millis() > next_print) {
    next_print = millis() + 250;
    Serial.printf("adc average %.1f %% min %lu max %lu (%lu samples)\r\n", level * 100, lo, hi, n);
  }
}
