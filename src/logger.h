#pragma once
#include <Arduino.h>
#include <stdarg.h>

#define LOG_RING_SIZE 30
#define LOG_LINE_LEN  96

struct LogEntry {
  uint32_t uptimeSec;
  char level; // 'I', 'W', 'E'
  char msg[LOG_LINE_LEN];
};

class EventLogger {
public:
  void log(char level, const char *fmt, ...) {
    char buf[LOG_LINE_LEN];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);

    uint32_t sec = millis() / 1000;

    portENTER_CRITICAL(&mux_);
    entries_[head_].uptimeSec = sec;
    entries_[head_].level = level;
    strncpy(entries_[head_].msg, buf, LOG_LINE_LEN - 1);
    entries_[head_].msg[LOG_LINE_LEN - 1] = '\0';
    head_ = (head_ + 1) % LOG_RING_SIZE;
    if (count_ < LOG_RING_SIZE) count_++;
    portEXIT_CRITICAL(&mux_);

    Serial.printf("[%6lu][%c] %s\n", (unsigned long)sec, level, buf);
  }

  void appendJsonArray(String &out) {
    out += '[';
    portENTER_CRITICAL(&mux_);
    int start = (head_ - count_ + LOG_RING_SIZE) % LOG_RING_SIZE;
    for (int i = 0; i < count_; i++) {
      int idx = (start + i) % LOG_RING_SIZE;
      if (i > 0) out += ',';
      out += "{\"t\":";
      out += entries_[idx].uptimeSec;
      out += ",\"l\":\"";
      out += entries_[idx].level;
      out += "\",\"m\":\"";
      for (const char *p = entries_[idx].msg; *p; p++) {
        if (*p == '"' || *p == '\\') out += '\\';
        else if (*p == '\n' || *p == '\r') continue;
        out += *p;
      }
      out += "\"}";
    }
    portEXIT_CRITICAL(&mux_);
    out += ']';
  }

  void clear() {
    portENTER_CRITICAL(&mux_);
    head_ = 0;
    count_ = 0;
    portEXIT_CRITICAL(&mux_);
  }

private:
  LogEntry entries_[LOG_RING_SIZE];
  int head_ = 0;
  int count_ = 0;
  portMUX_TYPE mux_ = portMUX_INITIALIZER_UNLOCKED;
};

extern EventLogger sysLog;
