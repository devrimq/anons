#include "sensor.h"
#include "config.h"
#include "audio.h"
#include "logger.h"

UltrasonicController sensorCtrl;

void UltrasonicController::begin() {
  pinMode(US_TRIG_PIN, OUTPUT);
  pinMode(US_ECHO_PIN, INPUT);
  digitalWrite(US_TRIG_PIN, LOW);
  resetState();
  sysLog.log('I', "HC-SR04P baslatildi (TRIG:GPIO%d, ECHO:GPIO%d)", US_TRIG_PIN, US_ECHO_PIN);
}

void UltrasonicController::resetState() {
  winCount_ = 0;
  winIdx_ = 0;
  timeoutStreak_ = 0;
  confirmStreak_ = 0;
  currentRepeats_ = 0;
  clearStartMs_ = 0;
  lastTimerMs_ = millis();
  state_ = (configMgr.cfg.mode == MODE_DISABLED) ? ST_DISABLED : ST_IDLE;
}

const char *UltrasonicController::stateName() const {
  switch (state_) {
    case ST_IDLE:                return "HAZIR";
    case ST_CONFIRMING:          return "DOGRULANIYOR";
    case ST_PLAYING:             return "CALINIYOR";
    case ST_OCCUPIED_WAIT_CLEAR: return "DOLU (AYRILMA BEKLENIYOR)";
    case ST_COOLDOWN:            return "BEKLEME SURESINDE";
    case ST_TIMER_WAIT:          return "ZAMANLAYICI";
    case ST_DISABLED:            return "PASIF (BAKIM)";
    default:                     return "BILINMIYOR";
  }
}

uint32_t UltrasonicController::cooldownRemainingSec() const {
  if (state_ == ST_COOLDOWN) {
    uint32_t elapsed = (millis() - audioPlayer.lastPlayEndMs()) / 1000;
    if (elapsed < configMgr.cfg.cooldownSec) {
      return configMgr.cfg.cooldownSec - elapsed;
    }
  } else if (state_ == ST_TIMER_WAIT) {
    uint32_t elapsed = (millis() - lastTimerMs_) / 1000;
    if (elapsed < configMgr.cfg.timerIntervalSec) {
      return configMgr.cfg.timerIntervalSec - elapsed;
    }
  }
  return 0;
}

float UltrasonicController::readRawCm() {
  digitalWrite(US_TRIG_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(US_TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(US_TRIG_PIN, LOW);

  unsigned long duration = pulseIn(US_ECHO_PIN, HIGH, 25000);
  if (duration == 0) {
    return -1.0f;
  }
  return (duration * 0.0343f) / 2.0f;
}

float UltrasonicController::computeMedian() {
  if (winCount_ == 0) return -1.0f;
  float tmp[MEDIAN_WIN];
  for (int i = 0; i < winCount_; i++) tmp[i] = window_[i];

  // Kucuk dizi icin insertion sort
  for (int i = 1; i < winCount_; i++) {
    float key = tmp[i];
    int j = i - 1;
    while (j >= 0 && tmp[j] > key) {
      tmp[j + 1] = tmp[j];
      j--;
    }
    tmp[j + 1] = key;
  }
  return tmp[winCount_ / 2];
}

void UltrasonicController::update() {
  const SystemConfig &c = configMgr.cfg;
  uint32_t now = millis();

  if (now - lastMeasureMs_ < c.measureIntervalMs) {
    return;
  }
  lastMeasureMs_ = now;

  // Pasif / Bakim modu
  if (c.mode == MODE_DISABLED) {
    state_ = ST_DISABLED;
    confirmStreak_ = 0;
    return;
  }

  // Ses caliniyorsa durumu guncelle
  if (audioPlayer.isPlaying()) {
    state_ = ST_PLAYING;
    return;
  }

  // Zamanlayici modu (sensorsuz)
  if (c.mode == MODE_TIMER) {
    state_ = ST_TIMER_WAIT;
    if (now - lastTimerMs_ >= (uint32_t)c.timerIntervalSec * 1000UL) {
      lastTimerMs_ = now;
      sysLog.log('I', "Zamanlayici tetiklendi (%lu sn)", (unsigned long)c.timerIntervalSec);
      audioPlayer.requestPlay(c.activeFile, false);
      state_ = ST_PLAYING;
    }
    return;
  }

  // HC-SR04P olcumu + Medyan filtre
  lastRawCm_ = readRawCm();
  if (lastRawCm_ < 0.0f) {
    timeoutStreak_++;
    if (timeoutStreak_ >= 3) {
      filteredCm_ = -1.0f;
      winCount_ = 0;
      winIdx_ = 0;
    }
  } else {
    timeoutStreak_ = 0;
    window_[winIdx_] = lastRawCm_;
    winIdx_ = (winIdx_ + 1) % MEDIAN_WIN;
    if (winCount_ < MEDIAN_WIN) winCount_++;
    filteredCm_ = computeMedian();
  }

  bool inZone = (filteredCm_ >= (float)c.minDistCm && filteredCm_ <= (float)c.maxDistCm);
  bool clearlyOut = (filteredCm_ < 0.0f || filteredCm_ > (float)(c.maxDistCm + c.hysteresisCm));

  // MODE_EDGE: Nesne girince 1 kez cal, ayrilana kadar tekrar calmasin
  if (c.mode == MODE_EDGE) {
    if (state_ == ST_PLAYING) {
      // Calma yeni bitti -> artik nesnenin ayrilmasini bekle
      state_ = ST_OCCUPIED_WAIT_CLEAR;
      clearStartMs_ = 0;
      confirmStreak_ = 0;
    }

    if (state_ == ST_OCCUPIED_WAIT_CLEAR) {
      if (clearlyOut) {
        if (clearStartMs_ == 0) clearStartMs_ = now;
        if (now - clearStartMs_ >= (uint32_t)c.clearHoldSec * 1000UL) {
          state_ = ST_IDLE;
          clearStartMs_ = 0;
          sysLog.log('I', "Alan bosaldi, yeni algilamaya hazir.");
        }
      } else {
        clearStartMs_ = 0;
      }
      return;
    }

    // ST_IDLE veya ST_CONFIRMING
    if (inZone) {
      confirmStreak_++;
      if (confirmStreak_ >= c.confirmCount) {
        confirmStreak_ = 0;
        sysLog.log('I', "Algilandi (%.1f cm) -> Tek seferlik anons.", filteredCm_);
        if (audioPlayer.requestPlay(c.activeFile, false)) {
          state_ = ST_PLAYING;
          lastTriggerMs_ = now;
        }
      } else {
        state_ = ST_CONFIRMING;
      }
    } else {
      confirmStreak_ = 0;
      state_ = ST_IDLE;
    }
    return;
  }

  // MODE_REPEAT: Nesne durdugu surece cooldown arayla (ve maxRepeats limiti dahilinde) cal
  if (c.mode == MODE_REPEAT) {
    if (state_ == ST_PLAYING) {
      state_ = ST_COOLDOWN;
      confirmStreak_ = 0;
    }

    if (clearlyOut) {
      if (clearStartMs_ == 0) clearStartMs_ = now;
      if (now - clearStartMs_ >= (uint32_t)c.clearHoldSec * 1000UL) {
        if (currentRepeats_ > 0) {
          sysLog.log('I', "Alan bosaldi, tekrar sayaci sifirlandi.");
        }
        currentRepeats_ = 0;
        confirmStreak_ = 0;
        state_ = ST_IDLE;
      }
      return;
    } else {
      clearStartMs_ = 0;
    }

    // Maksimum tekrar limitine ulasildiysa alan bosalana kadar bekle
    if (c.maxRepeats > 0 && currentRepeats_ >= c.maxRepeats) {
      state_ = ST_OCCUPIED_WAIT_CLEAR;
      return;
    }

    if (state_ == ST_COOLDOWN) {
      if (now - audioPlayer.lastPlayEndMs() >= (uint32_t)c.cooldownSec * 1000UL) {
        state_ = ST_IDLE;
      } else {
        return;
      }
    }

    if (inZone) {
      confirmStreak_++;
      if (confirmStreak_ >= c.confirmCount) {
        confirmStreak_ = 0;
        currentRepeats_++;
        sysLog.log('I', "Algilandi (%.1f cm) -> Anons #%u", filteredCm_, currentRepeats_);
        if (audioPlayer.requestPlay(c.activeFile, false)) {
          state_ = ST_PLAYING;
          lastTriggerMs_ = now;
        }
      } else {
        state_ = ST_CONFIRMING;
      }
    } else {
      confirmStreak_ = 0;
      state_ = ST_IDLE;
    }
  }
}
