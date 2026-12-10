#pragma once
#include <cstdint>
#include <sstream>
#include <string>

constexpr int LOW = 0, HIGH = 1, OUTPUT = 1, INPUT_PULLUP = 2;
extern uint64_t simulatedUs;
extern int pinLevels[64];
extern uint32_t risingEdges;
extern uint64_t latestRiseUs;
extern bool pulseWidthValid;
extern int enableOutputMode;

inline void pinMode(uint8_t pin, int mode) {
  if (mode == INPUT_PULLUP) pinLevels[pin] = HIGH;
  if (pin == 8) enableOutputMode = mode;
}
inline void digitalWrite(uint8_t pin, int level) {
  if (pin == 4 && level == HIGH && pinLevels[pin] == LOW) {
    ++risingEdges;
    latestRiseUs = simulatedUs;
  }
  if (pin == 4 && level == LOW && pinLevels[pin] == HIGH)
    pulseWidthValid &= (simulatedUs - latestRiseUs >= 5);
  pinLevels[pin] = level;
}
inline uint32_t millis() { return static_cast<uint32_t>(simulatedUs / 1000); }
inline void delay(uint32_t ms) { simulatedUs += static_cast<uint64_t>(ms) * 1000; }
inline void delayMicroseconds(uint32_t us) { simulatedUs += us; }

struct MockSerial {
  bool stopPending = false;
  uint64_t stopAtUs = 0;
  std::string input;
  std::string output;
  void begin(int) {}
  int available() {
    return stopPending && simulatedUs >= stopAtUs ? 1 : static_cast<int>(input.size());
  }
  int read() {
    if (stopPending && simulatedUs >= stopAtUs) { stopPending = false; return 's'; }
    const char c = input.front();
    input.erase(0, 1);
    return c;
  }
  template<class T> void print(const T& value) {
    std::ostringstream stream;
    stream << value;
    output += stream.str();
  }
  template<class T> void println(const T& value) { print(value); output += '\n'; }
};
extern MockSerial Serial;
