#pragma once
#include "Arduino.h"
struct File : Print {
    operator bool() const { return false; }
    size_t size() { return 0; } size_t read(uint8_t *, size_t) { return 0; } size_t write(const uint8_t *, size_t) { return 0; }
    bool seek(size_t) { return true; } void close() {} int available() { return 0; }
    String readStringUntil(char) { return String(); } String readString() { return String(); }
};
struct LittleFSClass { bool begin(bool) { return true; } File open(const char *, const char *) { return File(); } };
extern LittleFSClass LittleFS;
