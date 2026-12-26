#include <Arduino.h>
#include <ESP_I2S.h>
#include <LittleFS.h>
#include "MP3DecoderHelix.h"

using namespace libhelix;

// --- MAX98357A I2S Bağlantı Pinleri ---
#define I2S_BCLK 6
#define I2S_LRC  7
#define I2S_DIN  4

// --- HC-SR04P Bağlantı Pinleri ---
#define US_TRIG_PIN 1
#define US_ECHO_PIN 2

// --- Ayarlar ---
const char *AUDIO_FILE = "/anons.mp3";
const float VOLUME = 0.5f;                  // 0.0 - 1.0 arası ses seviyesi
const float TRIGGER_DIST_CM = 80.0f;        // Algılama eşiği (cm)
const float MIN_VALID_DIST_CM = 2.0f;       // Sensör parazit alt sınırı (cm)
const int CONFIRM_COUNT = 2;                // Yanlış tetiklemeyi önlemek için art arda algılama sayısı
const unsigned long COOLDOWN_MS = 5000;     // Anons bittikten sonraki bekleme süresi (ms)
const unsigned long MEASURE_INTERVAL_MS = 150;

I2SClass i2s;
bool i2sInitialized = false;
int currentSampleRate = 0;
int currentChannels = 0;

int detectStreak = 0;
unsigned long lastPlayEndMs = 0;
bool hasPlayedOnce = false;

void sendSilence(int samples = 2048) {
  if (!i2sInitialized) return;
  int16_t zeros[256] = {0};
  int remaining = samples;
  while (remaining > 0) {
    int count = min(256, remaining);
    i2s.write((uint8_t *)zeros, count * sizeof(int16_t));
    remaining -= count;
  }
}

void mp3DataCallback(MP3FrameInfo &info, int16_t *pcm_buffer, size_t len, void *ref) {
  if (!i2sInitialized || info.samprate != currentSampleRate || info.nChans != currentChannels) {
    if (i2sInitialized) {
      i2s.end();
    }
    i2s.setPins(I2S_BCLK, I2S_LRC, I2S_DIN);
    i2s_slot_mode_t slotMode = (info.nChans == 2) ? I2S_SLOT_MODE_STEREO : I2S_SLOT_MODE_MONO;
    if (!i2s.begin(I2S_MODE_STD, info.samprate, I2S_DATA_BIT_WIDTH_16BIT, slotMode)) {
      Serial.println("HATA: I2S baslatilamadi!");
      return;
    }
    currentSampleRate = info.samprate;
    currentChannels = info.nChans;
    i2sInitialized = true;
    Serial.printf("I2S ayarlandi -> %d Hz, %d kanal\n", currentSampleRate, currentChannels);
  }

  for (size_t i = 0; i < len; i++) {
    pcm_buffer[i] = (int16_t)(pcm_buffer[i] * VOLUME);
  }

  i2s.write((uint8_t *)pcm_buffer, len * sizeof(int16_t));
}

MP3DecoderHelix mp3(mp3DataCallback);

void playMP3(const char *path) {
  File file = LittleFS.open(path, "r");
  if (!file) {
    Serial.printf("HATA: %s acilamadi! LittleFS yuklendi mi?\n", path);
    return;
  }

  Serial.printf("Anons caliniyor: %s (%u bayt)\n", path, (unsigned int)file.size());
  mp3.begin();

  uint8_t buf[1024];
  while (file.available()) {
    size_t bytesRead = file.read(buf, sizeof(buf));
    if (bytesRead > 0) {
      mp3.write(buf, bytesRead);
    }
  }

  mp3.end();
  file.close();
  sendSilence(2048);

  lastPlayEndMs = millis();
  hasPlayedOnce = true;
  detectStreak = 0;
  Serial.println("Anons tamamlandi.");
}

float readDistanceCm() {
  digitalWrite(US_TRIG_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(US_TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(US_TRIG_PIN, LOW);

  // 25 ms timeout (~4.2 metreye kadar)
  unsigned long duration = pulseIn(US_ECHO_PIN, HIGH, 25000);
  if (duration == 0) {
    return -1.0f;
  }

  return (duration * 0.0343f) / 2.0f;
}

void setup() {
  Serial.begin(115200);
  delay(1500);

  pinMode(US_TRIG_PIN, OUTPUT);
  pinMode(US_ECHO_PIN, INPUT);
  digitalWrite(US_TRIG_PIN, LOW);

  Serial.println("\nESP32-C6 HC-SR04P + MP3 Anons Sistemi Baslatiliyor...");
  Serial.printf("TRIG: GPIO %d | ECHO: GPIO %d | Esik: %.0f cm | Bekleme: %lu ms\n",
                US_TRIG_PIN, US_ECHO_PIN, TRIGGER_DIST_CM, COOLDOWN_MS);

  if (!LittleFS.begin(true)) {
    Serial.println("HATA: LittleFS baslatilamadi!");
    while (1) delay(100);
  }

  if (!LittleFS.exists(AUDIO_FILE)) {
    Serial.printf("UYARI: %s bulunamadi! 'uploadfs' ile dosya sistemini yukleyin.\n", AUDIO_FILE);
  } else {
    Serial.println("Hazir. Mesafe izleniyor...");
  }
}

void loop() {
  float dist = readDistanceCm();

  if (dist < 0) {
    detectStreak = 0;
    Serial.println("Olcum: Menzil disi");
  } else if (dist >= MIN_VALID_DIST_CM && dist <= TRIGGER_DIST_CM) {
    detectStreak++;
    bool inCooldown = hasPlayedOnce && (millis() - lastPlayEndMs < COOLDOWN_MS);

    if (inCooldown) {
      Serial.printf("Mesafe: %.1f cm [Bekleme suresinde]\n", dist);
    } else if (detectStreak >= CONFIRM_COUNT) {
      Serial.printf("Mesafe: %.1f cm --> [ALGILANDI! Anons basliyor]\n", dist);
      playMP3(AUDIO_FILE);
    } else {
      Serial.printf("Mesafe: %.1f cm [Dogrulaniyor %d/%d]\n", dist, detectStreak, CONFIRM_COUNT);
    }
  } else {
    detectStreak = 0;
    Serial.printf("Mesafe: %.1f cm\n", dist);
  }

  delay(MEASURE_INTERVAL_MS);
}
