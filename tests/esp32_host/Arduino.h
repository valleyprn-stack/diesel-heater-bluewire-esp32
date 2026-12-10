// Compile-check stand-in for the ESP32 Arduino core (types + signatures only, enough to catch mistakes on a PC).
#pragma once
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <ctime>
#include <string>
#include <algorithm>
#include <vector>
#include <functional>
using std::max; using std::min;
#define PROGMEM
#define PGM_P const char *
#define RTC_NOINIT_ATTR
#define F(x) x
unsigned long millis(); void delay(unsigned long);
class String {
    std::string s;
public:
    String() {}
    String(const char *c) : s(c ? c : "") {}
    String(const std::string &x) : s(x) {}
    String(char c) : s(1, c) {}
    String(int v) : s(std::to_string(v)) {}
    String(unsigned int v) : s(std::to_string(v)) {}
    String(long v) : s(std::to_string(v)) {}
    String(unsigned long v) : s(std::to_string(v)) {}
    String(unsigned char v) : s(std::to_string(v)) {}
    String(float v, unsigned d = 2) { char b[40]; snprintf(b, sizeof b, "%.*f", d, v); s = b; }
    String(double v, unsigned d = 2) { char b[40]; snprintf(b, sizeof b, "%.*f", d, v); s = b; }
    unsigned length() const { return (unsigned)s.size(); }
    const char *c_str() const { return s.c_str(); }
    void reserve(unsigned n) { s.reserve(n); }
    bool startsWith(const char *p) const { return s.rfind(p, 0) == 0; }
    bool startsWith(const String &p) const { return s.rfind(p.s, 0) == 0; }
    bool endsWith(const char *p) const { size_t n = strlen(p); return s.size() >= n && s.compare(s.size() - n, n, p) == 0; }
    int indexOf(char c, unsigned from = 0) const { auto r = s.find(c, from); return r == std::string::npos ? -1 : (int)r; }
    int indexOf(const char *c, unsigned from = 0) const { auto r = s.find(c, from); return r == std::string::npos ? -1 : (int)r; }
    String substring(unsigned a) const { return a >= s.size() ? String() : String(s.substr(a)); }
    String substring(unsigned a, unsigned b) const { if (a >= s.size() || b <= a) return String(); return String(s.substr(a, b - a)); }
    long toInt() const { return atol(s.c_str()); }
    float toFloat() const { return (float)atof(s.c_str()); }
    void toLowerCase() { for (auto &c : s) c = (char)tolower(c); }
    void toUpperCase() { for (auto &c : s) c = (char)toupper(c); }
    char operator[](unsigned i) const { return i < s.size() ? s[i] : 0; }
    bool operator==(const String &o) const { return s == o.s; }
    bool operator==(const char *o) const { return s == o; }
    bool operator!=(const String &o) const { return s != o.s; }
    bool operator!=(const char *o) const { return s != o; }
    String &operator+=(const String &o) { s += o.s; return *this; }
    String &operator+=(const char *o) { s += o; return *this; }
    String &operator+=(char c) { s += c; return *this; }
    String &operator+=(int v) { s += std::to_string(v); return *this; }
    String &operator+=(unsigned int v) { s += std::to_string(v); return *this; }
    String &operator+=(long v) { s += std::to_string(v); return *this; }
    String &operator+=(unsigned long v) { s += std::to_string(v); return *this; }
    String &operator+=(unsigned char v) { s += std::to_string(v); return *this; }
    String &operator+=(short v) { s += std::to_string(v); return *this; }
    String &operator+=(unsigned short v) { s += std::to_string(v); return *this; }
    String &operator+=(float) = delete;   // Arduino would print 2 decimals; use String(x, n)
    friend String operator+(const String &a, const String &b) { return String(a.s + b.s); }
    friend String operator+(const String &a, const char *b) { return String(a.s + b); }
    friend String operator+(const char *a, const String &b) { return String(std::string(a) + b.s); }
    friend String operator+(const String &a, char b) { return String(a.s + b); }
    const std::string &str() const { return s; }
};
struct Print {
    std::string out;                           // everything printed (host harness reads it)
    virtual ~Print() {}
    void print(const String &s) { out += s.str(); } void print(const char *s) { out += s; } void print(char c) { out += c; }
    void print(int v, int = 10) { out += std::to_string(v); } void print(unsigned long v, int = 10) { out += std::to_string(v); }
    void print(long v, int = 10) { out += std::to_string(v); } void print(unsigned int v, int = 10) { out += std::to_string(v); }
    void println(const String &s) { print(s); out += "\n"; } void println(const char *s) { print(s); out += "\n"; } void println() { out += "\n"; }
    void println(int v) { print(v); out += "\n"; }
    template <class T> void println(const T &) { out += "<obj>\n"; }
    template <class... T> void printf(const char *, T...) {}
};
#define SERIAL_8N1 0
typedef enum { UART_NO_ERROR, UART_BREAK_ERROR, UART_BUFFER_FULL_ERROR, UART_FIFO_OVF_ERROR, UART_FRAME_ERROR, UART_PARITY_ERROR } hardwareSerial_error_t;
struct HardwareSerial : Print {
    std::string in;
    void begin(long, int = 0, int = -1, int = -1) {}
    void end() {}
    void updateBaudRate(unsigned long) {}
    size_t setRxBufferSize(size_t n) { return n; }
    std::function<void(hardwareSerial_error_t)> onErr;
    void onReceiveError(std::function<void(hardwareSerial_error_t)> f) { onErr = f; }
    int available() { return (int)in.size(); }
    int read() { if (in.empty()) return -1; int c = (unsigned char)in[0]; in.erase(0, 1); return c; }
};
extern HardwareSerial Serial, Serial2;
typedef int gpio_num_t;                       // v1.3.6 host stubs (IO14 drive strength, loop stack)
enum { GPIO_DRIVE_CAP_0, GPIO_DRIVE_CAP_1, GPIO_DRIVE_CAP_2, GPIO_DRIVE_CAP_3 };
inline int gpio_set_drive_capability(gpio_num_t, int) { return 0; }
inline uint32_t uxTaskGetStackHighWaterMark(void *) { return 12000; }
#define SET_LOOP_TASK_STACK_SIZE(sz) size_t getArduinoLoopTaskStackSize() { return sz; }
void rgbLedWrite(uint8_t, uint8_t, uint8_t, uint8_t);
void enableLoopWDT();
struct EspClass { uint32_t getFreeHeap(); void restart(); };
extern EspClass ESP;
void configTzTime(const char *, const char *, const char * = nullptr);
