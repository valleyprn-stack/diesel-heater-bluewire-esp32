#pragma once
#include "Arduino.h"
struct IPAddress { IPAddress() {} IPAddress(int, int, int, int) {} String toString() const { return "192.168.1.229"; } };
enum { WIFI_STA = 1, WIFI_AP = 2, WIFI_AP_STA = 3 };
enum { WL_CONNECTED = 3 };
struct WiFiClass {
    void mode(int) {} int getMode() { return WIFI_STA; } int status() { return WL_CONNECTED; } void setSleep(bool) {} void setHostname(const char *) {}
    void begin(const char *, const char *) {} IPAddress localIP() { return IPAddress(); } IPAddress softAPIP() { return IPAddress(); } void softAP(const char *, const char *) {}
    int8_t RSSI() { return -60; } void reconnect() {}
};
extern WiFiClass WiFi;
struct WiFiClient : Print {
    bool connect(IPAddress, int, int) { return false; } int available() { return 0; }
    String readStringUntil(char) { return String(); } void stop() {}
};
