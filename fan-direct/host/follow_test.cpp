#include <cassert>
#include <cstdint>
#include <initializer_list>

#include "../Follow.h"

static void starts_from_first_active_report() {
  for (const char *state : {"PREPARE", "RUNNING", "PAUSE"}) {
    Follow f;
    assert(!f.active && !f.post && !f.paused && f.progress == -1);
    assert(f.speed == 60 && f.manual == -1 && f.duty() == 0);
    f.report(state, 14, 0);
    assert(f.active && !f.post && f.progress == 14 && f.duty() == 60);
  }
}

static void pauses_and_resumes_without_losing_progress() {
  Follow f;
  f.report("RUNNING", 38, 0);
  f.report("PAUSE", -1, 1000);
  assert(f.active && f.paused && !f.post && f.progress == 38 && f.duty() == 60);
  f.report("RUNNING", 100, 2000);
  assert(f.active && !f.paused && f.progress == 100);
}

static void holds_on_unknown_and_does_not_time_out() {
  Follow f;
  f.report("PAUSE", 29, 1000);
  f.report("UNKNOWN", 100, 2000);
  f.report(nullptr, 99, 3000);
  f.tick(3600000);
  assert(f.active && f.paused && !f.post && f.progress == 29 && f.duty() == 60);
}

static void terminal_reports_purge_only_after_observed_job() {
  for (const char *state : {"FINISH", "CANCEL", "CANCELED", "CANCELLED", "FAILED", "IDLE"}) {
    Follow f;
    f.report(state, 100, 500);
    assert(!f.active && !f.post && !f.paused && f.progress == -1 && f.duty() == 0);
    f.report("PAUSE", 27, 2000);
    f.report(state, 27, 3000);
    assert(!f.active && f.post && !f.paused && f.progress == -1 && f.duty() == 60);
    f.report("IDLE", -1, 200000);
    f.report("UNKNOWN", 100, 400000);
    f.tick(602999);
    assert(f.post && f.duty() == 60);
    f.tick(603000);
    assert(!f.post && f.duty() == 0);
    f.report(state, 100, 604000);
    assert(!f.post && f.duty() == 0);
  }
}

static void purge_countdown_handles_millis_rollover() {
  Follow f;
  const uint32_t end = UINT32_MAX - 400;
  assert(f.remaining(end - 1) == 0);
  f.report("RUNNING", 99, end - 1);
  assert(f.remaining(end - 1) == 0);
  f.report("FINISH", 100, end);
  assert(f.remaining(end) == 600);
  assert(f.remaining(end + uint32_t{999}) == 600);
  assert(f.remaining(end + uint32_t{1000}) == 599);
  f.tick(end + uint32_t{599999});
  assert(f.post && f.remaining(end + uint32_t{599999}) == 1);
  assert(f.remaining(end + uint32_t{600000}) == 0);
  f.tick(end + uint32_t{600000});
  assert(!f.post && f.remaining(end + uint32_t{600001}) == 0);
}

static void manual_override_lasts_until_next_job() {
  Follow f;
  f.manual = 30;
  assert(f.duty() == 30);
  f.report("RUNNING", 2, 0);
  assert(f.manual == -1 && f.duty() == 60);
  f.manual = 0;
  f.report("PAUSE", 26, 1000);
  f.report("RUNNING", 27, 2000);
  assert(f.manual == 0 && f.duty() == 0);
  f.report("FINISH", 100, 3000);
  assert(f.post && f.manual == 0 && f.duty() == 0);
  f.report("PREPARE", -1, 4000);
  assert(f.active && !f.post && f.progress == -1 && f.manual == -1 && f.duty() == 60);
}

static void configured_knob_adjusts_auto_speed() {
  Follow f;
  f.turn(1, true);
  assert(f.speed == 65 && f.manual == -1 && f.duty() == 0);
  f.report("RUNNING", 10, 0);
  f.turn(-1, true);
  assert(f.speed == 60 && f.manual == -1 && f.duty() == 60);
  f.speed = 99;
  f.turn(1, true);
  assert(f.speed == 100 && f.duty() == 100);
  f.manual = 15;
  f.turn(-1, true);
  assert(f.speed == 95 && f.manual == 15 && f.duty() == 15);
}

static void offline_knob_adjusts_manual_duty() {
  Follow f;
  f.turn(0, false);
  assert(f.manual == -1);
  f.turn(1, false);
  assert(f.manual == 5 && f.duty() == 5 && f.speed == 60);
  f.turn(-1, false);
  f.turn(-1, false);
  assert(f.manual == 0 && f.duty() == 0);
  f.manual = 98;
  f.turn(1, false);
  assert(f.manual == 100 && f.duty() == 100);
}

static void button_toggles_duty_via_manual_override() {
  Follow f;
  f.speed = 45;
  f.toggle();
  assert(f.manual == 45 && f.duty() == 45);
  f.toggle();
  assert(f.manual == 0 && f.duty() == 0);
  f.report("RUNNING", 10, 0);
  f.toggle();
  assert(f.active && f.manual == 0 && f.duty() == 0);
  f.toggle();
  assert(f.active && f.manual == 45 && f.duty() == 45);
}

int main() {
  starts_from_first_active_report();
  pauses_and_resumes_without_losing_progress();
  holds_on_unknown_and_does_not_time_out();
  terminal_reports_purge_only_after_observed_job();
  purge_countdown_handles_millis_rollover();
  manual_override_lasts_until_next_job();
  configured_knob_adjusts_auto_speed();
  offline_knob_adjusts_manual_duty();
  button_toggles_duty_via_manual_override();
}
