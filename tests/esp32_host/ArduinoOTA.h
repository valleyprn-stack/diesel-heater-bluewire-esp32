#pragma once
#include "Arduino.h"
struct ArduinoOTAClass { void setHostname(const char *); void onStart(std::function<void()>); void onProgress(std::function<void(unsigned int, unsigned int)>); void begin(); void handle(); };
extern ArduinoOTAClass ArduinoOTA;
