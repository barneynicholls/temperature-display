// The few places where the ESP8266 and ESP32 Arduino cores differ.
#pragma once
#include <Arduino.h>
#include <LittleFS.h>

#if defined(ESP8266)
#include <ESP8266WebServer.h>
#include <ESP8266WiFi.h>
#include <ESP8266mDNS.h>
using HttpServer = ESP8266WebServer;
#else
#include <ESPmDNS.h>
#include <WebServer.h>
#include <WiFi.h>
using HttpServer = WebServer;
#endif

namespace platform {

// Seconds since power-on. Unlike millis(), this does not wrap after 49 days.
uint32_t uptime();
uint32_t randomNumber();
uint32_t chipId();
bool mountFlash();
void startNtp(const char* tz);
void setHostName(const char* host);
bool secureNetwork(int scanIndex);

}  // namespace platform
