#pragma once
#include <Arduino.h>

// Set to 1 for Wokwi / virtual simulation; set to 0 when physical VL53L0X + IR are wired
#define USE_MOCK_SENSORS 1

struct GateSensorReading {
  int queue_length_cm;
  int people_passed_last_min;
  const char* turnstile_status;
  const char* screening_status;
};

#if USE_MOCK_SENSORS
inline void hal_init() {
  randomSeed(analogRead(0));
}

inline GateSensorReading hal_read() {
  // Simulates realistic bursty queue fluctuations (near-field 20-200 cm)
  static int sim_cm = 80;
  sim_cm = constrain(sim_cm + random(-15, 22), 15, 200);
  int sim_rate = random(32, 48); // people/min within nominal 40-50 band
  return { sim_cm, sim_rate, "operational", "operational" };
}
#else
#include <Wire.h>
#include "Adafruit_VL53L0X.h"

#define IR_SENSOR_PIN 23
static Adafruit_VL53L0X lox = Adafruit_VL53L0X();
static volatile unsigned long passage_timestamps[120];
static volatile int passage_idx = 0;

void IRAM_ATTR on_turnstile_beam_break() {
  passage_timestamps[passage_idx % 120] = millis();
  passage_idx++;
}

inline void hal_init() {
  Wire.begin(21, 22);
  lox.begin();
  pinMode(IR_SENSOR_PIN, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(IR_SENSOR_PIN), on_turnstile_beam_break, FALLING);
}

inline GateSensorReading hal_read() {
  VL53L0X_RangingMeasurementData_t measure;
  lox.rangingTest(&measure, false);
  int cm = (measure.RangeStatus != 4) ? (measure.RangeMilliMeter / 10) : 200;

  unsigned long now = millis();
  int count_last_min = 0;
  for (int i = 0; i < 120; i++) {
    if (passage_timestamps[i] > 0 && (now - passage_timestamps[i]) <= 60000UL) {
      count_last_min++;
    }
  }
  return { cm, count_last_min, "operational", "operational" };
}
#endif