// One snapshot of every sensor, plus a fixed-size history buffer and JSON output.
//
// To add a sensor to the dashboard:
//   1. add a field to SensorReadings
//   2. write it out in toJson() (SensorData.cpp)
//   3. fill it in sampleSensors() (src/main.cpp)
//   4. display it in web/index.html (render())
#pragma once
#include <Arduino.h>
#include <math.h>

struct SensorReadings {
  uint32_t timestampMs = 0;                       // millis() when sampled
  float temperatureC[2] = {NAN, NAN};
  float fsrPercent = NAN;
  float fsrMillivolts = NAN;
  int fsrRaw = -1;                                // ADC counts, -1 = no reading
  const char* fsrLevel = nullptr;                 // "none"/"light"/"medium"/"hard"
  float conductanceMillivolts[2] = {NAN, NAN};
  float conductanceMicrosiemens[2] = {NAN, NAN};
};

// Writes the readings as one JSON object. NAN becomes null.
// Returns the number of characters written (excluding the terminator).
size_t toJson(const SensorReadings& r, char* out, size_t outSize);

// Ring buffer of the most recent N readings. Allocated once, never grows.
class ReadingHistory {
 public:
  explicit ReadingHistory(size_t capacity);
  ~ReadingHistory();
  ReadingHistory(const ReadingHistory&) = delete;
  ReadingHistory& operator=(const ReadingHistory&) = delete;

  void push(const SensorReadings& r);
  size_t size() const { return count_; }
  size_t capacity() const { return capacity_; }
  // i = 0 is the oldest sample, size()-1 the newest.
  const SensorReadings& at(size_t i) const;
  void clear() { head_ = count_ = 0; }

 private:
  SensorReadings* buf_;
  size_t capacity_;
  size_t head_ = 0;   // next write position
  size_t count_ = 0;
};
