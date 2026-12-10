#pragma once
#include "Arduino.h"
#define DHT22 22
extern float gRoomC;
struct DHT { DHT(uint8_t, uint8_t) {} void begin() {} float readTemperature(bool = false, bool = false) { return gRoomC; } float readHumidity() { return 40; } };
