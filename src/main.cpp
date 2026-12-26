#include <Arduino.h>
#include <LittleFS.h>
#include <esp_task_wdt.h>

#include "logger.h"
#include "config.h"
#include "audio.h"
#include "sensor.h"
#include "web_server.h"

EventLogger sysLog;

static void initWatchdog() {
  esp_task_wdt_config_t wdtCfg = {};
  wdtCfg.timeout_ms = 15000;
  wdtCfg.idle_core_mask = 0;
  wdtCfg.trigger_panic = true;

  esp_err_t err = esp_task_wdt_reconfigure(&wdtCfg);
  if (err == ESP_ERR_INVALID_STATE) {
    esp_task_wdt_init(&wdtCfg);
  }
  esp_task_wdt_add(NULL);
  sysLog.log('I', "Donanim Watchdog aktif (15 sn).");
}

void setup() {
  Serial.begin(115200);
  delay(800);

  sysLog.log('I', "=== AnonsC6 Endustriyel Sistem Baslatiliyor ===");

  if (!LittleFS.begin(true)) {
    sysLog.log('E', "LittleFS baslatilamadi!");
  } else {
    sysLog.log('I', "LittleFS hazir: %u / %u KB",
               (unsigned int)(LittleFS.usedBytes() / 1024),
               (unsigned int)(LittleFS.totalBytes() / 1024));
  }

  configMgr.load();
  audioPlayer.begin();
  sensorCtrl.begin();
  webPanel.begin();
  initWatchdog();

  sysLog.log('I', "Sistem hazir. Bos RAM: %u KB", (unsigned int)(ESP.getFreeHeap() / 1024));
}

void loop() {
  esp_task_wdt_reset();
  webPanel.handle();
  sensorCtrl.update();
  vTaskDelay(pdMS_TO_TICKS(5));
}
