// g++ -std=c++17 -Wall -Werror -o /tmp/test_self_heating tests/test_self_heating.cpp && /tmp/test_self_heating
#undef NDEBUG
#include "../esphome/self_heating.h"

#include <cassert>
#include <cstdio>

using nspanel_custom::SelfHeating;

static const uint32_t T0 = 1800000000;  // the panel was last known to be on

static bool near(float a, float b) { return std::fabs(a - b) < 0.02f; }

// Starts off_s after T0, syncs the time at sync_s, reads 20 °C cold and 22.5 °C at the end.
static float run(bool power_on, uint32_t last_on, uint32_t off_s, int64_t sync_s, SelfHeating &h) {
  h.begin(power_on, last_on, 1.0f);
  float result = NAN;
  for (int64_t up = 10; up <= 2 * 3600; up += 10) {
    if (up == sync_s) h.on_time(T0 + off_s + up, up);
    const float r = h.measure(up <= 60 ? 20.0f : 22.5f, up);
    if (!std::isnan(r)) {
      assert(std::isnan(result) && up >= h.warmup_s);  // once, at the end
      result = r;
    }
  }
  return result;
}

int main() {
  { SelfHeating h; assert(near(run(true, T0, 2 * 3600, 20, h), 2.5f)); }
  { SelfHeating h; assert(std::isnan(run(false, T0, 2 * 3600, 20, h))); }     // restart or OTA
  { SelfHeating h; assert(std::isnan(run(true, T0, 5, 20, h))); }             // short power cut, still warm
  { SelfHeating h; assert(std::isnan(run(true, T0, 3600 + 300, 20, h))); }    // maybe off for less than an hour
  { SelfHeating h; assert(std::isnan(run(true, 0, 2 * 3600, 20, h))); }       // unknown how long it was off
  { SelfHeating h; assert(std::isnan(run(true, T0, 2 * 3600, 5400, h))); }    // time known too late
  { SelfHeating h; assert(std::isnan(run(true, T0, 2 * 3600, -1, h))); }      // never got the time
  { SelfHeating h; assert(std::isnan(run(true, T0 + 9000, 60, 20, h))); }     // clock went back
  {  // no reading in the first minutes: no cold reading, no result
    SelfHeating h;
    h.begin(true, T0, 1.0f);
    h.on_time(T0 + 7200 + 20, 20);
    for (int64_t up = 10; up < 300; up += 10) assert(std::isnan(h.measure(NAN, up)));
    for (int64_t up = 300; up < 7200; up += 10) assert(std::isnan(h.measure(22.0f, up)));
  }
  {  // the correction grows with the warmth after a cold start, and is there at once after a restart
    SelfHeating cold, warm;
    cold.begin(true, T0, 1.0f);
    cold.on_time(T0 + 24 * 3600, 20);
    assert(near(cold.warmth(0), 0.0f) && near(cold.warmth(1200), 0.63f) && near(cold.warmth(3600), 0.95f));
    warm.begin(false, T0, 1.0f);
    warm.on_time(T0 + 60, 20);
    assert(near(warm.warmth(0), 1.0f) && near(warm.warmth(3600), 1.0f));
    SelfHeating half;  // restarted while warming up
    half.begin(false, T0, 0.5f);
    assert(near(half.warmth(0), 0.5f) && near(half.warmth(100 * 86400), 1.0f));
    SelfHeating bad;  // damaged flash value
    bad.begin(false, T0, NAN);
    assert(near(bad.warmth(0), 1.0f));
  }
  assert(near(SelfHeating::combine(0.0f, 2.46f), 2.5f) && near(SelfHeating::combine(2.0f, 3.0f), 2.5f));
  assert(!SelfHeating::valid(-0.1f) && !SelfHeating::valid(10.1f) && !SelfHeating::valid(NAN) && SelfHeating::valid(2));
  puts("ok");
}
