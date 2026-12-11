#pragma once
#include <stdint.h>

class Quadrature {
 public:
  explicit Quadrature(uint8_t edges, bool invert = false)
      : edges_(edges), invert_(invert) {}

  void begin(uint8_t ab) {
    previous_ = ab & 3U;
    progress_ = 0;
  }

  int8_t update(uint8_t ab) {
    // State is (A << 1) | B. Positive order: 11 -> 10 -> 00 -> 01 -> 11.
    static constexpr int8_t transitions[] = {0, 1, -1, 0, -1, 0, 0, 1,
                                              1, 0, 0, -1, 0, -1, 1, 0};
    ab &= 3U;
    const uint8_t old = previous_;
    if (ab == old) return 0;
    previous_ = ab;
    if ((ab ^ old) == 3U) {  // Both bits changed: direction is unknowable.
      progress_ = 0;
      return 0;
    }
    progress_ += transitions[(old << 2) | ab];
    if (progress_ != edges_ && progress_ != -edges_) return 0;
    const int8_t direction = ((progress_ > 0) != invert_) ? 1 : -1;
    progress_ = 0;
    return direction;
  }

 private:
  const int8_t edges_;
  const bool invert_;
  uint8_t previous_ = 0;
  int8_t progress_ = 0;
};

class DebouncedPress {
 public:
  explicit DebouncedPress(uint32_t debounceMs) : debounceMs_(debounceMs) {}

  void begin(bool pressed, uint32_t now) {
    candidate_ = stable_ = pressed;
    changedAt_ = now;
  }

  bool update(bool pressed, uint32_t now) {
    if (pressed != candidate_) {
      candidate_ = pressed;
      changedAt_ = now;
    }
    if (candidate_ == stable_ || uint32_t(now - changedAt_) < debounceMs_) return false;
    stable_ = candidate_;
    return stable_;
  }

 private:
  const uint32_t debounceMs_;
  uint32_t changedAt_ = 0;
  bool candidate_ = false;
  bool stable_ = false;
};
