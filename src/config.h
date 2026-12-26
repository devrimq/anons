#pragma once
#include <Arduino.h>

enum WorkMode : uint8_t {
  MODE_EDGE     = 0, // Nesne gelince 1 kez cal, ayrilmadan tekrar calmasin
  MODE_REPEAT   = 1, // Nesne durdugu surece cooldown arayla cal
  MODE_TIMER    = 2, // Sensorsuz, belirli periyotlarla anons
  MODE_DISABLED = 3  // Pasif / Bakim modu
};

struct SystemConfig {
  uint8_t  mode;               // WorkMode
  uint16_t minDistCm;          // 2 - 350 cm
  uint16_t maxDistCm;          // 10 - 400 cm
  uint16_t hysteresisCm;       // 0 - 100 cm (cikis esigi = maxDist + hysteresis)
  uint8_t  confirmCount;       // 1 - 20 ardisik dogrulama
  uint16_t clearHoldSec;       // 0 - 60 sn (Edge modunda bos kalma dogrulama)
  uint16_t cooldownSec;        // 1 - 3600 sn (tekrarlar arasi bekleme)
  uint8_t  maxRepeats;         // 0 - 100 (0 = sinirsiz, Repeat modunda)
  uint32_t timerIntervalSec;   // 5 - 86400 sn (Timer modunda)
  uint16_t measureIntervalMs;  // 50 - 1000 ms
  uint8_t  volume;             // 0 - 100 %
  char     activeFile[64];     // Orn: "/anons.mp3"
  char     apSsid[32];         // Wi-Fi AP adi
  char     apPass[32];         // Wi-Fi AP sifresi (en az 8 karakter)
  char     adminPass[24];      // Web panel yonetici sifresi (bossa sifresiz)
};

class ConfigManager {
public:
  SystemConfig cfg;
  uint32_t totalTriggers = 0;

  void setDefaults();
  void clampAndValidate();
  bool load();
  bool save();
  void factoryReset();

  void incrementTriggers();
  void resetTriggers();

  String toJson() const;
};

extern ConfigManager configMgr;
