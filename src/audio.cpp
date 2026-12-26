#include "audio.h"
#include "config.h"
#include "logger.h"
#include <ESP_I2S.h>
#include <LittleFS.h>
#include "MP3DecoderHelix.h"

using namespace libhelix;

AudioPlayer audioPlayer;

struct AudioCmd {
  char path[64];
  bool isManualTest;
};

static I2SClass g_i2s;
static AudioPlayer *g_activePlayer = nullptr;
static bool g_i2sReady = false;
static int g_sr = 0;
static int g_ch = 0;

static void mp3DataCallback(MP3FrameInfo &info, int16_t *pcm_buffer, size_t len, void *ref) {
  if (!g_i2sReady || info.samprate != g_sr || info.nChans != g_ch) {
    if (g_i2sReady) {
      g_i2s.end();
    }
    g_i2s.setPins(I2S_BCLK, I2S_LRC, I2S_DIN);
    i2s_slot_mode_t slotMode = (info.nChans == 2) ? I2S_SLOT_MODE_STEREO : I2S_SLOT_MODE_MONO;
    if (!g_i2s.begin(I2S_MODE_STD, info.samprate, I2S_DATA_BIT_WIDTH_16BIT, slotMode)) {
      sysLog.log('E', "I2S baslatilamadi!");
      return;
    }
    g_sr = info.samprate;
    g_ch = info.nChans;
    g_i2sReady = true;
    sysLog.log('I', "I2S hazir: %d Hz, %d kanal", g_sr, g_ch);
  }

  float vol = (float)configMgr.cfg.volume / 100.0f;
  if (vol < 0.0f) vol = 0.0f;
  if (vol > 1.0f) vol = 1.0f;

  for (size_t i = 0; i < len; i++) {
    pcm_buffer[i] = (int16_t)(pcm_buffer[i] * vol);
  }

  g_i2s.write((uint8_t *)pcm_buffer, len * sizeof(int16_t));
}

static MP3DecoderHelix g_mp3(mp3DataCallback);

bool AudioPlayer::begin() {
  g_activePlayer = this;
  cmdQueue_ = xQueueCreate(2, sizeof(AudioCmd));
  if (!cmdQueue_) {
    sysLog.log('E', "Audio kuyrugu olusturulamadi!");
    return false;
  }

  BaseType_t ok = xTaskCreate(
    audioTaskEntry,
    "AudioTask",
    8192,
    this,
    2,
    &taskHandle_
  );

  if (ok != pdPASS) {
    sysLog.log('E', "Audio FreeRTOS gorevi baslatilamadi!");
    return false;
  }

  sysLog.log('I', "Ses alt sistemi baslatildi (FreeRTOS AudioTask).");
  return true;
}

bool AudioPlayer::requestPlay(const char *path, bool isManualTest) {
  if (!cmdQueue_ || !path || path[0] == '\0') return false;
  if (playing_) return false;

  AudioCmd cmd;
  memset(&cmd, 0, sizeof(cmd));
  strncpy(cmd.path, path, sizeof(cmd.path) - 1);
  cmd.isManualTest = isManualTest;

  return xQueueSend(cmdQueue_, &cmd, 0) == pdTRUE;
}

void AudioPlayer::stop() {
  if (playing_) {
    stopRequested_ = true;
  }
}

bool AudioPlayer::stopAndWait(uint32_t timeoutMs) {
  stop();
  uint32_t start = millis();
  while (playing_ && (millis() - start < timeoutMs)) {
    vTaskDelay(pdMS_TO_TICKS(10));
  }
  return !playing_;
}

void AudioPlayer::sendSilence(int samples) {
  if (!g_i2sReady) return;
  int16_t zeros[256] = {0};
  int remaining = samples;
  while (remaining > 0) {
    int count = min(256, remaining);
    g_i2s.write((uint8_t *)zeros, count * sizeof(int16_t));
    remaining -= count;
  }
}

void AudioPlayer::audioTaskEntry(void *param) {
  AudioPlayer *self = static_cast<AudioPlayer *>(param);
  self->taskLoop();
}

void AudioPlayer::taskLoop() {
  AudioCmd cmd;
  for (;;) {
    if (xQueueReceive(cmdQueue_, &cmd, portMAX_DELAY) == pdTRUE) {
      stopRequested_ = false;
      playing_ = true;
      strncpy(currentFile_, cmd.path, sizeof(currentFile_) - 1);
      currentFile_[sizeof(currentFile_) - 1] = '\0';

      if (!cmd.isManualTest) {
        configMgr.incrementTriggers();
      }

      playFileInternal(cmd.path);

      currentSampleRate_ = g_sr;
      currentChannels_ = g_ch;
      lastPlayEndMs_ = millis();
      playing_ = false;
    }
  }
}

void AudioPlayer::playFileInternal(const char *path) {
  File file = LittleFS.open(path, "r");
  if (!file) {
    sysLog.log('E', "Ses dosyasi acilamadi: %s", path);
    return;
  }

  sysLog.log('I', "Caliniyor: %s (%u B, Ses:%u%%)",
             path, (unsigned int)file.size(), configMgr.cfg.volume);

  g_mp3.begin();

  uint8_t buf[1024];
  while (file.available() && !stopRequested_) {
    size_t bytesRead = file.read(buf, sizeof(buf));
    if (bytesRead > 0) {
      g_mp3.write(buf, bytesRead);
    }
    // Diger gorevlere (Web/Watchdog) nefes aldir
    taskYIELD();
  }

  g_mp3.end();
  file.close();
  sendSilence(2048);

  if (stopRequested_) {
    sysLog.log('W', "Calma kullanici tarafindan durduruldu.");
  } else {
    sysLog.log('I', "Anons tamamlandi: %s", path);
  }
}
