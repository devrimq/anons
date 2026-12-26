#pragma once
#include <Arduino.h>

class IndustrialWebServer {
public:
  void begin();
  void handle();
};

extern IndustrialWebServer webPanel;
