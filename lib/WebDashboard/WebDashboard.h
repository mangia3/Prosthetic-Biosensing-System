// HTTP server for the dashboard page and its JSON API.
//
//   GET  /              dashboard page (HTML passed to begin())
//   GET  /api/info      {"name","simulated":"temperature, ...","periodMs","historyLen"}
//   GET  /api/latest    newest SensorReadings as JSON
//   GET  /api/history   array of every buffered reading, oldest first
//   POST /api/fsr/tare  calls the onTare() callback
//
// Add your own routes with server().on(...) before or after begin().
#pragma once
#include <Arduino.h>
#include <WebServer.h>
#include <functional>
#include <SensorData.h>

class WebDashboard {
 public:
  using LatestFn = std::function<const SensorReadings&()>;
  using ActionFn = std::function<void()>;

  explicit WebDashboard(uint16_t port = 80) : server_(port) {}

  // `simulated`: comma-separated list of simulated sensors ("" = all real).
  void setInfo(const char* name, const char* simulated, uint32_t periodMs);
  // Callback returns false to reject the tare (e.g. sensor is being pressed).
  void onTare(std::function<bool()> fn) { tare_ = fn; }

  void begin(const char* indexHtml, LatestFn latest, const ReadingHistory* history);
  void handleClient() { server_.handleClient(); }  // call every loop()

  WebServer& server() { return server_; }

 private:
  void handleInfo();
  void handleLatest();
  void handleHistory();
  void handleTare();

  WebServer server_;
  const char* html_ = nullptr;
  LatestFn latest_;
  const ReadingHistory* history_ = nullptr;
  std::function<bool()> tare_;
  const char* name_ = "ESP32-C6";
  const char* simulated_ = "";
  uint32_t periodMs_ = 1000;
};
