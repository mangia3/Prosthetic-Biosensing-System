#include "WifiSetup.h"
#include <ESPmDNS.h>
#include <WiFi.h>

namespace wifisetup {

static bool tryStation(const Config& c) {
  if (!c.ssid || !c.ssid[0]) return false;
  WiFi.mode(WIFI_STA);
  WiFi.setHostname(c.hostname);
  WiFi.begin(c.ssid, c.password);
  Serial.printf("[wifi] connecting to \"%s\"", c.ssid);
  const uint32_t start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < c.timeoutMs) {
    delay(250);
    Serial.print('.');
  }
  Serial.println();
  return WiFi.status() == WL_CONNECTED;
}

Status begin(const Config& c) {
  Status s{};
  if (tryStation(c)) {
    s.accessPoint = false;
    s.ip = WiFi.localIP();
    Serial.printf("[wifi] connected, IP %s\n", s.ip.toString().c_str());
  } else {
    WiFi.disconnect(true);
    WiFi.mode(WIFI_AP);
    WiFi.softAP(c.apSsid, c.apPassword);
    s.accessPoint = true;
    s.ip = WiFi.softAPIP();
    // Password deliberately not logged: serial output often ends up in bug reports.
    Serial.printf("[wifi] access point \"%s\" (password in secrets.h), IP %s\n", c.apSsid,
                  s.ip.toString().c_str());
  }

  if (MDNS.begin(c.hostname)) {
    MDNS.addService("http", "tcp", 80);
    Serial.printf("[wifi] also reachable at http://%s.local\n", c.hostname);
  }
  return s;
}

}  // namespace wifisetup
