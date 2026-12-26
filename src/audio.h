#pragma once
#include <Arduino.h>

// MAX98357A I2S Pinleri
#define I2S_BCLK 6
#define I2S_LRC  7
#define I2S_DIN  4

class AudioPlayer {
public:
  bool begin();
  bool requestPlay(const char *path, bool isManualTest = false);
  void stop();
  bool stopAndWait(uint32_t timeoutMs = 1500);

  bool isPlaying() const { return playing_; }
  const char *currentFile() const { return currentFile_; }
  uint32_t lastPlayEndMs() const { return lastPlayEndMs_; }
  int sampleRate() const { return currentSampleRate_; }
  int channels() const { return currentChannels_; }

private:
  static void audioTaskEntry(void *param);
  void taskLoop();
  void playFileInternal(const char *path);
  void sendSilence(int samples = 2048);

  volatile bool playing_ = false;
  volatile bool stopRequested_ = false;
  volatile uint32_t lastPlayEndMs_ = 0;

  bool i2sInitialized_ = false;
  int currentSampleRate_ = 0;
  int currentChannels_ = 0;
  char currentFile_[64] = {0};

  QueueHandle_t cmdQueue_ = nullptr;
  TaskHandle_t taskHandle_ = nullptr;
};

extern AudioPlayer audioPlayer;
