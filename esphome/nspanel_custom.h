#pragma once
// State and drawing for the NSPanel custom firmware. See docs/api.md.

#include <cmath>
#include <cstdio>
#include <string>

#include "esphome/components/nextion/nextion.h"
#include "esphome/core/time.h"
#include "nspanel_custom_ids.h"

namespace nspanel_custom {

using esphome::nextion::Nextion;

static const char *const API_VERSION = "1";
static const char *const FIRMWARE_VERSION = "0.1.0";
static const uint8_t MAX_GRID_PAGES = 4;
static const uint16_t COLOR_UNAVAILABLE = 0x4208;  // dark grey
static const uint16_t COLOR_LABEL = 0x9D99;        // #9fb3c8
static const uint8_t PAGE_EVENT_NOTIFY = 9;

struct Slot {
  std::string icon;
  std::string label;
  int8_t state{0};
  uint16_t color_on{0xFD20};   // amber
  uint16_t color_off{0xFFFF};  // white
  bool empty() const { return icon.empty() && label.empty(); }
};

struct Settings {
  std::string time_format{"%H:%M"};
  std::string date_format{"%A %e %B"};
  std::string language{"nl"};
  bool relay1_local{true};
  bool relay2_local{true};
  int home_after_s{0};
};

struct State {
  Slot home[HOME_SLOTS];
  Slot grid[MAX_GRID_PAGES][GRID_SLOTS];
  std::string grid_title[MAX_GRID_PAGES];
  uint8_t grid_count{0};
  uint8_t grid_shown{1};  // 1-based grid page
  uint8_t display_page{PAGE_HOME};
  uint8_t page_before_notify{PAGE_HOME};
  bool notify_shown{false};
  std::string notify_id;
  std::string temp_out, temp_in, status, weather_icon;
  float own_temp{NAN};
  Settings settings;
  bool config_done{false};
};

inline State &state() {
  static State s;
  return s;
}

// ---- helpers ----

inline Slot *slot_at(int page, int slot) {
  auto &s = state();
  if (page == 0 && slot >= 1 && slot <= HOME_SLOTS) return &s.home[slot - 1];
  if (page >= 1 && page <= MAX_GRID_PAGES && slot >= 1 && slot <= GRID_SLOTS) return &s.grid[page - 1][slot - 1];
  return nullptr;
}

inline bool slot_visible(int page, int slot) {
  auto &s = state();
  if (page == 0) return s.display_page == PAGE_HOME;
  return s.display_page == PAGE_GRID && s.grid_shown == page;
}

inline void draw_slot(Nextion *d, const char *prefix, int n, const Slot &slot) {
  char icon[8], label[8];
  snprintf(icon, sizeof(icon), "%s%di", prefix, n);
  snprintf(label, sizeof(label), "%s%dl", prefix, n);
  if (slot.empty()) {
    d->hide_component(icon);
    d->hide_component(label);
    return;
  }
  d->show_component(icon);
  d->show_component(label);
  d->set_component_text(icon, slot.icon.c_str());
  d->set_component_text(label, slot.label.c_str());
  uint16_t color = slot.state < 0 ? COLOR_UNAVAILABLE : (slot.state > 0 ? slot.color_on : slot.color_off);
  d->set_component_font_color(icon, color);
  d->set_component_pressed_font_color(icon, color);
  d->set_component_font_color(label, slot.state < 0 ? COLOR_UNAVAILABLE : COLOR_LABEL);
}

// Day and month names for %A %a %B %b, since the ESP has only the C locale.
inline std::string localize(const std::string &format, const esphome::ESPTime &now, const std::string &lang) {
  static const char *const DAYS_NL[] = {"zondag", "maandag", "dinsdag", "woensdag", "donderdag", "vrijdag", "zaterdag"};
  static const char *const DAYS_EN[] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};
  static const char *const MONTHS_NL[] = {"januari", "februari", "maart", "april", "mei", "juni", "juli",
                                          "augustus", "september", "oktober", "november", "december"};
  static const char *const MONTHS_EN[] = {"January", "February", "March", "April", "May", "June", "July",
                                          "August", "September", "October", "November", "December"};
  const bool nl = lang == "nl";
  const char *day = (nl ? DAYS_NL : DAYS_EN)[(now.day_of_week + 6) % 7];
  const char *month = (nl ? MONTHS_NL : MONTHS_EN)[(now.month + 11) % 12];
  std::string out;
  for (size_t i = 0; i < format.size(); i++) {
    if (format[i] == '%' && i + 1 < format.size()) {
      char c = format[i + 1];
      if (c == 'A') { out += day; i++; continue; }
      if (c == 'a') { out += std::string(day, 2); i++; continue; }
      if (c == 'B') { out += month; i++; continue; }
      if (c == 'b') { out += std::string(month, 3); i++; continue; }
    }
    out += format[i];
  }
  return now.strftime(out);
}

// ---- pages ----

inline void draw_clock(Nextion *d, const esphome::ESPTime &now) {
  auto &s = state();
  if (s.display_page != PAGE_HOME || !now.is_valid()) return;
  d->set_component_text("t_time", now.strftime(s.settings.time_format).c_str());
  d->set_component_text("t_date", localize(s.settings.date_format, now, s.settings.language).c_str());
}

inline void draw_temp_in(Nextion *d) {
  auto &s = state();
  if (s.display_page != PAGE_HOME) return;
  if (!s.temp_in.empty()) {
    d->set_component_text("t_temp_in", s.temp_in.c_str());
  } else if (!std::isnan(s.own_temp)) {
    char buf[16];
    snprintf(buf, sizeof(buf), "%.1f°C", s.own_temp);
    d->set_component_text("t_temp_in", buf);
  }
}

inline void draw_home(Nextion *d, const esphome::ESPTime &now) {
  auto &s = state();
  draw_clock(d, now);
  d->set_component_text("t_temp_out", s.temp_out.c_str());
  d->set_component_text("t_status", s.status.c_str());
  d->set_component_text("i_weather", s.weather_icon.c_str());
  draw_temp_in(d);
  for (int n = 1; n <= HOME_SLOTS; n++) draw_slot(d, "hs", n, s.home[n - 1]);
  if (s.grid_count > 0) d->show_component("b_more"); else d->hide_component("b_more");
}

inline void draw_grid(Nextion *d) {
  auto &s = state();
  if (s.grid_shown < 1 || s.grid_shown > s.grid_count) s.grid_shown = 1;
  const int p = s.grid_shown;
  d->set_component_text("t_title", s.grid_title[p - 1].c_str());
  char idx[8];
  snprintf(idx, sizeof(idx), "%d/%d", p, s.grid_count);
  d->set_component_text("t_index", idx);
  for (int n = 1; n <= GRID_SLOTS; n++) draw_slot(d, "gs", n, s.grid[p - 1][n - 1]);
  if (s.grid_count > 1) {
    d->show_component("b_prev");
    d->show_component("b_next");
  } else {
    d->hide_component("b_prev");
    d->hide_component("b_next");
  }
}

// Page number as reported in the `page` event: 0 home, 1-4 grid page, 9 notification.
inline int event_page() {
  auto &s = state();
  if (s.display_page == PAGE_GRID) return s.grid_shown;
  if (s.display_page == PAGE_NOTIFY) return PAGE_EVENT_NOTIFY;
  return 0;
}

}  // namespace nspanel_custom
