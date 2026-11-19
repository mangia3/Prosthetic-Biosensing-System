// Joins a Wi-Fi network, or falls back to hosting its own access point.
// Also advertises http://<hostname>.local via mDNS.
#pragma once
#include <Arduino.h>
#include <IPAddress.h>

namespace wifisetup {

struct Config {
  const char* ssid = nullptr;       // nullptr or "" -> go straight to AP mode
  const char* password = nullptr;
  const char* apSsid = "ESP32C6-Sensors";
  const char* apPassword = "sensors123";
  const char* hostname = "sensors";
  uint32_t timeoutMs = 15000;
};

struct Status {
  bool accessPoint;  // true if running as AP (no router)
  IPAddress ip;
};

Status begin(const Config& cfg);

}  // namespace wifisetup
