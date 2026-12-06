#include "../EncoderLogic.h"

#include <cassert>
#include <cstdio>
#include <initializer_list>

int sweep(Quadrature &q, std::initializer_list<unsigned> samples) {
  int count = 0;
  for (auto ab : samples) count += q.update(ab);
  return count;
}

int main() {
  Quadrature full(4);
  full.begin(3);
  assert(sweep(full, {2, 0, 1}) == 0);
  assert(full.update(3) == 1);
  assert(sweep(full, {1, 0, 2}) == 0);
  assert(full.update(3) == -1);
  std::puts("PASS: both directions, one event per full cycle");

  assert(sweep(full, {3, 2, 3, 2, 0, 2, 0, 1, 1, 3}) == 1);
  assert(sweep(full, {2, 0, 2, 3}) == 0);
  assert(sweep(full, {2, 1, 3, 1}) == 0);
  full.begin(2);
  assert(sweep(full, {2, 0, 1, 3}) == 0);
  assert(full.update(2) == 1);
  std::puts("PASS: bounce, partial reversal, invalid jump, startup phase");

  Quadrature half(2);
  half.begin(3);
  assert(half.update(2) == 0 && half.update(0) == 1);
  assert(half.update(1) == 0 && half.update(3) == 1);
  assert(sweep(half, {1, 0, 2, 3}) == -2);
  Quadrature inverted(4, true);
  inverted.begin(3);
  assert(sweep(inverted, {2, 0, 1, 3}) == -1);
  assert(sweep(inverted, {1, 0, 2, 3}) == 1);
  std::puts("PASS: half-step and direction reversal settings");

  DebouncedPress sw(25);
  sw.begin(false, 0);
  assert(!sw.update(true, 1) && !sw.update(false, 3));
  assert(!sw.update(true, 8) && !sw.update(true, 32));
  assert(sw.update(true, 33) && !sw.update(true, 999));
  assert(!sw.update(false, 1000) && !sw.update(true, 1004));
  assert(!sw.update(false, 1010) && !sw.update(false, 1035));
  assert(!sw.update(true, 1040) && sw.update(true, 1065));
  std::puts("PASS: switch debounce, hold, release, and second press");

  sw.begin(true, 0);
  assert(!sw.update(true, 500));
  assert(!sw.update(false, 501) && !sw.update(false, 526));
  sw.begin(false, UINT32_MAX - 20U);
  assert(!sw.update(true, UINT32_MAX - 10U));
  assert(!sw.update(true, 13) && sw.update(true, 14));
  std::puts("PASS: held at boot suppressed, millis wraparound");
}
