#pragma once
// How much the panel warms its own temperature sensor (docs/adr/0057). No ESPHome code, so tests/ can run it.

#include <cmath>
#include <cstdint>

namespace nspanel_custom {

struct SelfHeating {
  static constexpr uint32_t SAVE_INTERVAL_S = 600;  // how often the YAML saves the time the panel was last on
  static constexpr int COLD_SAMPLES = 6;            // the sensor's moving average is full after 6 readings
  static constexpr int64_t COLD_BEFORE_S = 180;     // a later "cold" reading is no longer cold
  static constexpr float MAX_C = 10.0f;

  uint32_t warmup_s{3600};
  uint32_t min_off_s{3600};
  float start_warmth{1.0f};  // 0 = as cold as the room, 1 = fully warmed up
  uint32_t last_on{0};       // 0 = unknown
  bool power_on{false};
  bool time_known{false};
  bool cold_start{false};
  int samples{0};
  float cold{NAN};

  void begin(bool after_power_loss, uint32_t last_on_epoch, float last_warmth) {
    power_on = after_power_loss;
    last_on = last_on_epoch;
    if (last_warmth >= 0.0f && last_warmth <= 1.0f) start_warmth = last_warmth;
  }

  // Warming up and cooling down both end 95% done after warmup_s.
  float remaining(float seconds) const { return std::exp(-3.0f * seconds / warmup_s); }
  float warmth(int64_t uptime_s) const { return 1.0f - (1.0f - start_warmth) * remaining(uptime_s); }

  // First time sync: only now it is known how long the power was off. Returns the seconds it was off at least.
  uint32_t on_time(uint32_t now_epoch, int64_t uptime_s) {
    if (time_known) return 0;
    time_known = true;
    const int64_t off = int64_t(now_epoch) - uptime_s - last_on - SAVE_INTERVAL_S;
    if (!power_on || last_on == 0 || off <= 0) return 0;
    start_warmth *= remaining(off);
    cold_start = off >= min_off_s && uptime_s < warmup_s;
    return off;
  }

  // Every uncorrected reading. Returns the self-heating once, a warm-up after a cold start; NAN otherwise.
  float measure(float raw, int64_t uptime_s) {
    if (std::isnan(raw)) return NAN;
    if (samples < COLD_SAMPLES && ++samples == COLD_SAMPLES && uptime_s < COLD_BEFORE_S) cold = raw;
    if (!cold_start || uptime_s < warmup_s) return NAN;
    cold_start = false;
    return raw - cold;  // NAN without a cold reading
  }

  // A room that warmed up or cooled down in the same hour spoils one measurement, so a later one counts for half.
  static bool valid(float measured) { return measured >= 0.0f && measured <= MAX_C; }
  static float combine(float previous, float measured) {
    const float value = previous > 0.0f ? (previous + measured) / 2.0f : measured;
    return std::round(value * 10.0f) / 10.0f;
  }
};

inline SelfHeating self_heating;

}  // namespace nspanel_custom
