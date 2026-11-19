#include "SensorData.h"
#include <stdio.h>

namespace {

// Appends a float (or null) with fixed decimals; tracks remaining space.
struct JsonWriter {
  char* p;
  size_t left;
  size_t written = 0;

  void raw(const char* s) { print("%s", s); }
  void num(float v, int decimals) {
    if (isnan(v) || isinf(v)) raw("null");
    else print("%.*f", decimals, v);
  }
  template <typename... A>
  void print(const char* fmt, A... args) {
    int n = snprintf(p, left, fmt, args...);
    if (n < 0) return;
    size_t used = (size_t)n < left ? (size_t)n : (left ? left - 1 : 0);
    p += used;
    left -= used;
    written += used;
  }
};

}  // namespace

size_t toJson(const SensorReadings& r, char* out, size_t outSize) {
  if (outSize == 0) return 0;
  out[0] = '\0';
  JsonWriter w{out, outSize};
  w.print("{\"t\":%.2f", r.timestampMs / 1000.0f);
  w.raw(",\"temp\":[");  w.num(r.temperatureC[0], 2); w.raw(","); w.num(r.temperatureC[1], 2);
  w.raw("],\"fsr\":{\"pct\":"); w.num(r.fsrPercent, 1);
  w.raw(",\"mv\":");     w.num(r.fsrMillivolts, 0);
  if (r.fsrRaw >= 0) w.print(",\"raw\":%d", r.fsrRaw); else w.raw(",\"raw\":null");
  if (r.fsrLevel) w.print(",\"level\":\"%s\"", r.fsrLevel); else w.raw(",\"level\":null");
  w.raw("},\"cond\":[");
  for (int i = 0; i < 2; ++i) {
    if (i) w.raw(",");
    w.raw("{\"mv\":"); w.num(r.conductanceMillivolts[i], 0);
    w.raw(",\"us\":"); w.num(r.conductanceMicrosiemens[i], 1);
    w.raw("}");
  }
  w.raw("]}");
  return w.written;
}

ReadingHistory::ReadingHistory(size_t capacity)
    : buf_(new SensorReadings[capacity ? capacity : 1]), capacity_(capacity ? capacity : 1) {}

ReadingHistory::~ReadingHistory() { delete[] buf_; }

void ReadingHistory::push(const SensorReadings& r) {
  buf_[head_] = r;
  head_ = (head_ + 1) % capacity_;
  if (count_ < capacity_) ++count_;
}

const SensorReadings& ReadingHistory::at(size_t i) const {
  const size_t oldest = (head_ + capacity_ - count_) % capacity_;
  return buf_[(oldest + i) % capacity_];
}
