#include "WebDashboard.h"

static const char* JSON = "application/json";

void WebDashboard::setInfo(const char* name, const char* simulated, uint32_t periodMs) {
  name_ = name;
  simulated_ = simulated ? simulated : "";
  periodMs_ = periodMs;
}

void WebDashboard::begin(const char* indexHtml, LatestFn latest, const ReadingHistory* history) {
  html_ = indexHtml;
  latest_ = latest;
  history_ = history;

  server_.on("/", HTTP_GET, [this] {
    server_.sendHeader("Cache-Control", "no-cache");
    server_.send(200, "text/html; charset=utf-8", html_);
  });
  server_.on("/api/info", HTTP_GET, [this] { handleInfo(); });
  server_.on("/api/latest", HTTP_GET, [this] { handleLatest(); });
  server_.on("/api/history", HTTP_GET, [this] { handleHistory(); });
  server_.on("/api/fsr/tare", HTTP_POST, [this] { handleTare(); });
  server_.onNotFound([this] { server_.send(404, "text/plain", "Not found"); });

  server_.begin();
}

void WebDashboard::handleInfo() {
  char buf[224];
  snprintf(buf, sizeof buf,
           "{\"name\":\"%s\",\"simulated\":\"%s\",\"periodMs\":%lu,\"historyLen\":%u,\"transport\":\"wifi\"}",
           name_, simulated_, (unsigned long)periodMs_,
           history_ ? (unsigned)history_->capacity() : 0u);
  server_.send(200, JSON, buf);
}

void WebDashboard::handleLatest() {
  char buf[READING_JSON_SIZE];
  server_.sendHeader("Cache-Control", "no-store");
  if (toJson(latest_(), buf, sizeof buf)) server_.send(200, JSON, buf);
  else server_.send(500, JSON, "{\"error\":\"Snapshot exceeds JSON buffer.\"}");
}

// Streams the history in chunks so it never needs one big allocation.
void WebDashboard::handleHistory() {
  server_.sendHeader("Cache-Control", "no-store");
  server_.setContentLength(CONTENT_LENGTH_UNKNOWN);
  server_.send(200, JSON, "");

  static char chunk[1536];
  size_t used = 0;
  chunk[used++] = '[';
  const double after = server_.hasArg("after") ? server_.arg("after").toDouble() : -1;
  bool first = true;
  const size_t n = history_ ? history_->size() : 0;
  for (size_t i = 0; i < n; ++i) {
    if (history_->at(i).timestampMs / 1000.0 <= after) continue;
    char item[READING_JSON_SIZE];
    size_t len = toJson(history_->at(i), item, sizeof item);
    if (!len) continue;
    if (used + len + 2 > sizeof chunk) {  // flush before it overflows
      server_.sendContent(chunk, used);
      used = 0;
    }
    if (!first) chunk[used++] = ',';
    first = false;
    memcpy(chunk + used, item, len);
    used += len;
  }
  chunk[used++] = ']';
  server_.sendContent(chunk, used);
  server_.sendContent("");  // end of chunked response
}

void WebDashboard::handleTare() {
  if (tare_ && !tare_()) {
    server_.send(409, JSON, "{\"ok\":false,\"error\":\"Release the sensor before taring.\"}");
    return;
  }
  server_.send(200, JSON, "{\"ok\":true}");
}
