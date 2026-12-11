#pragma once

#include <cstdint>
#include <cstring>

#include "FanDuty.h"

class Follow {
 public:
  bool active = false, post = false, paused = false;
  // manual == -1 follows the job/purge; otherwise it overrides duty, even at 0.
  int progress = -1, speed = 60, manual = -1;

  // now is a millis()-style clock. Only a terminal report after an observed
  // job starts a purge; unknown or missing reports never stop an active job.
  void report(const char *state, int percent, uint32_t now) {
    if (!state) return;
    const bool isPaused = same(state, "PAUSE");
    if (isPaused || same(state, "RUNNING") || same(state, "PREPARE")) {
      // Only entry into a job clears the override, not pause/resume or updates.
      if (!active) manual = -1;
      active = true;
      post = false;
      paused = isPaused;
      if (percent >= 0 && percent <= 100) progress = percent;
    } else if (active && (same(state, "FINISH") || same(state, "IDLE") ||
                          same(state, "FAILED") || same(state, "CANCEL") ||
                          same(state, "CANCELED") || same(state, "CANCELLED"))) {
      active = paused = false;
      progress = -1;
      post = true;
      purgeStarted = now;
    }
  }

  // Call periodically to expire a purge even when no reports arrive.
  void tick(uint32_t now) {
    if (post && elapsed(now) >= purgeMs) post = false;
  }

  // Round up so the countdown is nonzero for the entire purge.
  uint32_t remaining(uint32_t now) const {
    const uint32_t ms = elapsed(now);
    return post && ms < purgeMs ? (purgeMs - ms + 999) / 1000 : 0;
  }

  int duty() const {
    if (manual != -1) return fanBound(manual);
    return (active || post) ? fanBound(speed) : 0;
  }

  // Pressing forces OFF if running, or the configured speed if stopped.
  // The press does not change the job or purge state.
  void toggle() { manual = duty() > 0 ? 0 : fanBound(speed); }

  // One detent changes 5 percentage points. Configured mode edits auto
  // speed; offline mode steps the actual duty and latches it as manual.
  void turn(int direction, bool configured) {
    if (!direction) return;
    const int step = direction > 0 ? 1 : -1;
    if (configured) speed = fanStep(fanBound(speed), step);
    else manual = fanStep(duty(), step);
  }

 private:
  static constexpr uint32_t purgeMs = 600000;
  uint32_t purgeStarted = 0;

  // Unsigned elapsed time works through a 32-bit millis() wrap.
  uint32_t elapsed(uint32_t now) const { return now - purgeStarted; }

  static bool same(const char *state, const char *expected) {
    return std::strcmp(state, expected) == 0;
  }
};
