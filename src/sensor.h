#pragma once
#include <Arduino.h>

// HC-SR04P Pinleri
#define US_TRIG_PIN 1
#define US_ECHO_PIN 2

enum SensorState : uint8_t {
  ST_IDLE = 0,
  ST_CONFIRMING,
  ST_PLAYING,
  ST_OCCUPIED_WAIT_CLEAR,
  ST_COOLDOWN,
  ST_TIMER_WAIT,
  ST_DISABLED
};

class UltrasonicController {
public:
  void begin();
  void update();
  void resetState();

  float rawDistanceCm() const { return lastRawCm_; }
  float filteredDistanceCm() const { return filteredCm_; }
  SensorState state() const { return state_; }
  const char *stateName() const;
  uint8_t repeatCount() const { return currentRepeats_; }
  uint32_t cooldownRemainingSec() const;

private:
  float readRawCm();
  float computeMedian();

  static const int MEDIAN_WIN = 5;
  float window_[MEDIAN_WIN] = {0};
  int winCount_ = 0;
  int winIdx_ = 0;

  float lastRawCm_ = -1.0f;
  float filteredCm_ = -1.0f;
  int timeoutStreak_ = 0;

  SensorState state_ = ST_IDLE;
  uint8_t confirmStreak_ = 0;
  uint8_t currentRepeats_ = 0;

  uint32_t lastMeasureMs_ = 0;
  uint32_t clearStartMs_ = 0;
  uint32_t lastTriggerMs_ = 0;
  uint32_t lastTimerMs_ = 0;
};

extern UltrasonicController sensorCtrl;
