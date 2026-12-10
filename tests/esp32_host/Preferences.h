#pragma once
#include "Arduino.h"
#include <map>
struct Preferences {
    std::map<std::string, double> num; std::map<std::string, std::string> str;
    bool begin(const char *, bool) { return true; }
    template <class T> T get(const char *k, T d) { auto i = num.find(k); return i == num.end() ? d : (T)i->second; }
    void putUInt(const char *k, uint32_t v) { num[k] = v; } uint32_t getUInt(const char *k, uint32_t d) { return get(k, d); }
    void putInt(const char *k, int32_t v) { num[k] = v; } int32_t getInt(const char *k, int32_t d) { return get(k, d); }
    void putBool(const char *k, bool v) { num[k] = v; } bool getBool(const char *k, bool d) { return get(k, d); }
    void putFloat(const char *k, float v) { num[k] = v; } float getFloat(const char *k, float d) { return get(k, d); }
    void putUChar(const char *k, uint8_t v) { num[k] = v; } uint8_t getUChar(const char *k, uint8_t d) { return get(k, d); }
    void putUShort(const char *k, uint16_t v) { num[k] = v; } uint16_t getUShort(const char *k, uint16_t d) { return get(k, d); }
    void putString(const char *k, const String &v) { str[k] = v.str(); } String getString(const char *k, const String &d) { auto i = str.find(k); return i == str.end() ? d : String(i->second); }
};
