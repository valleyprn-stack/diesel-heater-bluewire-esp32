#pragma once
#include "Arduino.h"
#include <map>
#define CONTENT_LENGTH_UNKNOWN ((size_t)-1)
struct WebServer {
    std::map<std::string, std::function<void()>> routes; std::map<std::string, std::string> args;
    int code = 0; std::string body, type;
    WebServer(int) {}
    void on(const char *p, std::function<void()> f) { routes[p] = f; }
    void send(int c, const char *t, const String &b) { code = c; type = t; body += b.str(); }
    void send(int c, const char *t, const char *b) { code = c; type = t; body += b; }
    void send_P(int c, const char *t, PGM_P, size_t) { code = c; type = t; body += "<binary>"; }
    void sendHeader(const char *, const char *) {}
    String arg(const char *k) { auto i = args.find(k); return i == args.end() ? String() : String(i->second); }
    bool hasArg(const char *k) { return args.count(k) > 0; }
    void setContentLength(size_t) {} void sendContent(const String &b) { body += b.str(); } void sendContent(const char *b) { body += b; }
    void handleClient() {} void begin() {}
    std::string call(const std::string &path, std::map<std::string, std::string> a = {}) { args = a; body.clear(); code = 0; auto r = routes.find(path); if (r == routes.end()) return "404"; r->second(); return body; }
};
