#pragma once
// State and drawing for the NSPanel custom firmware. See docs/api.md.

#include <algorithm>
#include <cmath>
#include <deque>
#include <map>
#include <cstdio>
#include <string>
#include <vector>

#include "esphome/components/nextion/nextion.h"
#include "esphome/components/uart/uart_component.h"
#include <esp_heap_caps.h>
#include <esp_chip_info.h>
#include <esp_http_client.h>
#include <esp_system.h>
#include <esp_timer.h>
#include "esphome/core/hal.h"
#include "esphome/core/helpers.h"
#include "esphome/core/defines.h"
#include "esphome/core/version.h"
#include "esphome/core/log.h"
#include "esphome/core/preferences.h"
#include "esphome/core/time.h"
#include "esphome/components/watchdog/watchdog.h"
#include "nspanel_custom_ids.h"
#include "self_heating.h"

namespace nspanel_custom {

using esphome::nextion::Nextion;

static const char *const API_VERSION = "1";
static const char *const FIRMWARE_VERSION = ESPHOME_PROJECT_VERSION;  // esphome > project > version
static const uint8_t MAX_GRID_PAGES = 4;
static const uint16_t COLOR_UNAVAILABLE = 0x4208;  // dark grey
static const uint16_t COLOR_ALARM = 0xF800;        // red
static const uint8_t PAGE_EVENT_NOTIFY = 9;
static const uint8_t PAGE_EVENT_BOOT = 8;
static const uint8_t PAGE_EVENT_ENTITIES = 10;  // + entity page 1-4: 11-14
static const uint8_t PAGE_EVENT_WEATHER = 20;
static const uint8_t PAGE_EVENT_CLOCK = 21;
static const uint8_t PAGE_EVENT_DETAILS = 30;
static const uint8_t PAGE_EVENT_QRCODE = 31;
static const uint8_t PAGE_EVENT_UTILITIES = 32;
static const uint8_t PAGE_EVENT_GRAPH = 33;
static const uint8_t PAGE_EVENT_TIMER = 34;
static const uint8_t PAGE_EVENT_ALARM = 35;
static const uint8_t PAGE_EVENT_COUNTDOWN = 36;
static const uint8_t PAGE_EVENT_THERMOSTAT = 37;
static const uint8_t PAGE_EVENT_DIAG = 38;
static const uint8_t TAP_PAGE_VALUES = 40;  // `tap` event page for a tap on a home value (slot 1-4)

// TFT upload at `baud`; returns only when it failed. Prepares two things Nextion::upload_tft gets wrong:
// - It changes the UART rate right after writing the upload command, which drops the bytes still in the send buffer,
//   so the display never sees a whole command. Here both sides are at `baud` before it starts.
// - It takes the first answer for the ready byte (0x05), also a late "OK" (0x01) to an older command. bkcmd=0
//   stops those answers.
// `display_restarted`: the display is back at the rate of its own start-up code, the UART's rate at the first try.
static void upload_tft(Nextion *display, esphome::uart::UARTComponent *uart, uint32_t baud,
                       bool display_restarted = false) {
  static uint32_t start_baud = 0;
  if (!display_restarted) {
    start_baud = uart->get_baud_rate();
  } else if (uart->get_baud_rate() != start_baud) {
    uart->set_baud_rate(start_baud);
    uart->load_settings(false);
  }
  for (const std::string &command : {std::string("sleep=0"), std::string("bkcmd=0"), "baud=" + std::to_string(baud)}) {
    const std::string line = command + "\xFF\xFF\xFF";
    uart->write_array(reinterpret_cast<const uint8_t *>(line.data()), line.size());
  }
  uart->flush();  // all bytes out before the rate changes
  if (uart->get_baud_rate() != baud) {
    uart->set_baud_rate(baud);
    uart->load_settings(false);
  }
  esphome::delay(1000);  // the display works through older commands first; upload_tft drops their answers
  display->upload_tft(baud);
}

// ---- automatic TFT update (firmware ADR 0039) ----
// Automatic uploads started for one firmware version, kept in flash: an upload ends in a restart, so only flash
// can stop a panel from uploading, failing and restarting forever.
struct TftTries {
  uint32_t version;  // hash of the firmware version they were for
  uint32_t count;
};

constexpr uint32_t tft_tries_for(const TftTries &t, uint32_t version) { return t.version == version ? t.count : 0; }
static_assert(tft_tries_for({7, 2}, 7) == 2, "tries of this firmware version count");
static_assert(tft_tries_for({7, 2}, 8) == 0, "another firmware version starts again");

inline esphome::ESPPreferenceObject &tft_tries_pref() {
  static auto pref = esphome::global_preferences->make_preference<TftTries>(esphome::fnv1_hash("tft_tries"), true);
  return pref;
}

inline uint32_t tft_tries() {
  TftTries t{0, 0};
  if (!tft_tries_pref().load(&t)) return 0;
  return tft_tries_for(t, esphome::fnv1_hash(FIRMWARE_VERSION));
}

// Written to flash at once: a power cut during the upload must not lose it. False when that failed.
inline bool save_tft_tries(uint32_t count) {
  const TftTries t{esphome::fnv1_hash(FIRMWARE_VERSION), count};
  return tft_tries_pref().save(&t) && esphome::global_preferences->sync();
}

// Is the TFT file there? Asked before an automatic upload, so no internet or a missing file never blanks the display.
inline bool tft_available(const char *url) {
  esphome::watchdog::WatchdogManager wdm(60000);  // name lookup, redirect and TLS can outlast the normal 5 s
  esp_http_client_config_t config = {};
  config.url = url;
  config.method = HTTP_METHOD_HEAD;
  config.timeout_ms = 10000;
  esp_http_client_handle_t client = esp_http_client_init(&config);
  if (client == nullptr) return false;
  const esp_err_t err = esp_http_client_perform(client);
  const int status = esp_http_client_get_status_code(client);
  esp_http_client_cleanup(client);
  if (err == ESP_OK && status == 200) return true;
  ESP_LOGW("nspanel", "TFT file not available (%s, HTTP %d): %s", esp_err_to_name(err), status, url);
  return false;
}

struct Slot {
  std::string icon;
  std::string label;
  int8_t state{0};
  uint16_t color_on{0xFD20};   // amber
  uint16_t color_off{0xFFFF};  // white
  bool empty() const { return icon.empty() && label.empty(); }
};

struct HomeValue {
  std::string icon, value;
  uint16_t color{0xFFFF};
};

struct EntityRow {
  std::string icon, name, value;
  uint16_t color{0xFFFF};
  bool empty() const { return icon.empty() && name.empty() && value.empty(); }
};

struct WeatherDay {
  std::string day, icon, high, low, extra;
};

struct DetailButton {
  std::string icon, label;
  bool active{false};  // shown in the accent colour
};

struct Details {
  std::string title, icon, state, info, key;  // key: what the integration shows, comes back in the tap event
  uint16_t color{0xFFFF};
  DetailButton buttons[DETAIL_BUTTONS];
  uint8_t back_page{PAGE_HOME};
};

struct Chip {
  std::string icon;
  uint16_t color{0xFFFF};
};

// Colours of the current theme, RGB565, indexed by ThemeRole. Default: dark blue with an amber accent.
struct Theme {
  uint16_t color[7]{DEFAULT_THEME[0], DEFAULT_THEME[1], DEFAULT_THEME[2], DEFAULT_THEME[3],
                    DEFAULT_THEME[4], DEFAULT_THEME[5], DEFAULT_THEME[6]};
  std::string name{"default-dark"};
};

struct Settings {
  std::string time_format{"%H:%M"};
  std::string date_format{"%A %e %B"};
  std::string language{"nl"};
  bool relay1_local{true};
  bool relay2_local{true};
  int home_after_s{0};
  std::string decimal_separator{"."};
  int temp_decimals{1};
  std::string temp_unit{"°C"};
  bool unit_space{false};  // "21.5 °C" instead of "21.5°C"
  // Brightness (1-100) by day, and at night between night_from and night_to (minutes after midnight; equal = no
  // night). Applied by the panel itself every minute, also without Home Assistant.
  int brightness{100};
  int night_brightness{20};
  int night_from{0};
  int night_to{0};
};

struct BootLine {
  char level;  // 'I', 'W' or 'E', as in the ESPHome log
  std::string text;
};

struct UtilityGroup {
  std::string icon, label, value1, value2;
  uint16_t color{0xFFFF};
  int8_t flow{0};  // -1 flowing out, 0 none, 1 flowing in
  bool empty() const { return icon.empty() && label.empty() && value1.empty() && value2.empty(); }
};

struct Graph {
  std::string title, icon, now, high, low, mean;
  uint16_t color{0xFFFF};
  std::vector<uint8_t> points;  // 0-255, oldest first, at most GRAPH_POINTS
  uint8_t back_page{PAGE_HOME};
};

struct AlarmMode {
  std::string label, key;  // key comes back in the `alarm` event
};

struct Alarm {
  std::string title, state;
  uint16_t color{0xFFFF};
  AlarmMode modes[ALARM_MODES];
  bool code_required{true};
  std::string code;  // digits typed, sent with a mode and then forgotten
  bool defined() const { return !title.empty(); }
};

struct Countdown {
  std::string title, message;
  uint16_t left{0};       // seconds; 0 = no countdown
  bool hidden{false};     // "Use panel": the countdown runs on in the status line on home
  uint8_t back_page{PAGE_HOME};
};

struct Thermostat {
  uint8_t relay{0};  // 0 = no thermostat on the panel, 1 or 2 = the relay it switches
  float current{NAN}, target{NAN};
  bool heat{false};     // mode heat (else off)
  bool heating{false};  // the relay is on now
};

struct KitchenTimer {
  bool on{false};  // in the page ring
  uint32_t set_s{0}, left_s{0};
  bool running{false}, done{false};
};

// A message on the notification page. Messages wait in a queue: the highest priority first, then the oldest.
struct Message {
  std::string id, title, text, level, action;  // action: label of the second button ("" = none)
  int priority{0};
  int timeout_s{0};  // 0 = until OK
  bool beep{false};
  uint32_t seq{0};   // arrival order
};
static const uint8_t MAX_MESSAGES = 8;

struct State {
  Slot home[HOME_SLOTS];
  Slot grid[MAX_GRID_PAGES][GRID_SLOTS];
  std::string grid_title[MAX_GRID_PAGES];
  uint8_t grid_count{0};
  uint8_t grid_shown{1};  // 1-based grid page
  uint8_t display_page{PAGE_HOME};
  uint8_t page_before_notify{PAGE_HOME};
  bool notify_shown{false};
  std::vector<Message> messages;  // sorted: front = the one shown
  uint32_t message_seq{0};
  uint32_t shown_seq{0};  // seq of the message whose timeout and sound have started
  std::string temp_out, temp_in, status, weather_icon, room;
  HomeValue values[HOME_VALUES];
  Chip chips[CHIPS];
  // Bars of the hardware buttons: -1 hidden, 0 off, 1 on. They follow the relays until the integration sets them.
  int8_t bar[2]{0, 0};
  bool bar_from_ha[2]{false, false};
  // Entity pages 1-4 (one display page, filled per entity page)
  EntityRow ent[MAX_GRID_PAGES][ENTITY_ROWS];
  std::string ent_title[MAX_GRID_PAGES];
  uint8_t ent_count{0};
  uint8_t ent_shown{1};
  // Weather page and screensaver clock
  WeatherDay weather[WEATHER_DAYS];
  uint32_t idle_s{0};  // seconds without a touch before the clock page; 0 = never
  Details details;
  std::string qr_title, qr_value, qr_text;  // QR code page; in the page ring while qr_value is set
  // Utilities page; in the page ring while utilities_on
  bool utilities_on{false};
  std::string utilities_title;
  UtilityGroup utility[UTILITY_GROUPS];
  Graph graph;
  KitchenTimer timer;
  Alarm alarm;
  Countdown countdown;
  Thermostat thermostat;
  std::string diag[DIAG_ROWS][2];  // key and value of each row
  uint16_t cleaning_left{0};  // seconds of cleaning mode left: touch is off
  bool child_lock{false};     // touch is off until unlocked from Home Assistant
  float own_temp{NAN};
  Settings settings;
  Theme theme;
  bool config_done{false};
  bool offline{false};
  bool wifi_setup_shown{false};
  // Boot screen
  std::string device_name;
  std::string boot_cards[BOOT_CARDS];  // values of the info cards, in the order of the generated layout
  std::deque<BootLine> boot_log;
  bool boot_log_dirty{false};  // new log lines not drawn yet
  uint8_t boot_step{0};
  bool boot_done{false};  // no Home Assistant connection
};

inline State &state() {
  static State s;
  return s;
}

// Something on the screen that an automatic TFT update must not interrupt
inline bool screen_in_use() {
  const auto &s = state();
  return s.notify_shown || s.countdown.left > 0 || s.timer.running || s.timer.done || s.cleaning_left > 0;
}

// ---- send only what changed ----
// Every command to the display costs UART time and CPU on the ESP32. The display keeps what it shows until its
// page changes, so we remember what we sent per component and skip repeats. The cache is cleared on every page
// change and display restart (clear_cache), because the display then redraws from its own defaults.
struct SentCache {
  std::map<std::string, std::string> text;
  std::map<std::string, uint32_t> value;  // colours and visibility, key "name.attr"
};

inline SentCache &sent() {
  static SentCache c;
  return c;
}

inline bool changed_value(const std::string &key, uint32_t v);

// Forget what was sent, and remember what the page shows right after it loads (its compiled defaults).
inline void clear_cache(int page = -1) {
  sent().text.clear();
  sent().value.clear();
  if (page < 0) return;
  for (const auto &c : THEMED_COMPONENTS) {
    if (c.page != page) continue;
    const std::string n(c.name);
    sent().text[n] = c.default_txt;
    sent().value[n + ".bco"] = c.default_bco;
    sent().value[n + ".pco"] = c.default_pco;
    sent().value[n + ".bco2"] = c.default_bco2;
    sent().value[n + ".pco2"] = c.default_pco2;
    sent().value[n + ".vis"] = 1;
  }
  char key[24];
  snprintf(key, sizeof(key), "page%d.bco", page);
  sent().value[key] = DEFAULT_THEME[THEME_BG];
}

inline bool changed_value(const std::string &key, uint32_t v) {
  auto &m = sent().value;
  auto it = m.find(key);
  if (it != m.end() && it->second == v) return false;
  m[key] = v;
  return true;
}

// Before a command: wait while more than 12 are on their way. At 921600 baud commands arrive faster than the display
// carries them out, and its serial buffer (1024 bytes) loses everything when it overflows. Every finished command
// sends 4 bytes back, which stay in the UART buffer until the next loop. At most 5 ms, in case answers were lost.
inline void pace(Nextion *d) {
  for (uint8_t i = 0; i < 5 && d->queue_size() > d->available() / 4 + 12; i++) esphome::delay(1);
}

inline void text(Nextion *d, const char *name, const std::string &value) {
  auto &m = sent().text;
  auto it = m.find(name);
  if (it != m.end() && it->second == value) return;
  m[name] = value;
  pace(d);
  d->set_component_text(name, value.c_str());
}

inline void font_color(Nextion *d, const char *name, uint16_t c) {
  if (!changed_value(std::string(name) + ".pco", c)) return;
  pace(d);
  d->set_component_font_color(name, c);
}

inline void pressed_font_color(Nextion *d, const char *name, uint16_t c) {
  if (!changed_value(std::string(name) + ".pco2", c)) return;
  pace(d);
  d->set_component_pressed_font_color(name, c);
}

inline void bg_color(Nextion *d, const char *name, uint16_t c) {
  if (!changed_value(std::string(name) + ".bco", c)) return;
  pace(d);
  d->set_component_background_color(name, c);
}

inline void pressed_bg_color(Nextion *d, const char *name, uint16_t c) {
  if (!changed_value(std::string(name) + ".bco2", c)) return;
  pace(d);
  d->set_component_pressed_background_color(name, c);
}

inline void visible(Nextion *d, const char *name, bool show) {
  if (!changed_value(std::string(name) + ".vis", show ? 1 : 0)) return;
  pace(d);
  if (show) d->show_component(name); else d->hide_component(name);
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
    visible(d, icon, false);
    visible(d, label, false);
    return;
  }
  visible(d, icon, true);
  visible(d, label, true);
  text(d, icon, slot.icon);
  text(d, label, slot.label);
  uint16_t color = slot.state < 0 ? COLOR_UNAVAILABLE : (slot.state > 0 ? slot.color_on : slot.color_off);
  font_color(d, icon, color);
  pressed_font_color(d, icon, color);
  font_color(d, label, slot.state < 0 ? COLOR_UNAVAILABLE : state().theme.color[THEME_MUTED]);
}

// Paint the page's background and every component on it in the theme's colours.
inline void apply_theme(Nextion *d, uint8_t page) {
  const auto &t = state().theme;
  char key[24];
  snprintf(key, sizeof(key), "page%d.bco", page);
  if (page < sizeof(PAGE_NAMES) / sizeof(PAGE_NAMES[0]) && changed_value(key, t.color[THEME_BG])) {
    char cmd[40];
    snprintf(cmd, sizeof(cmd), "%s.bco=%u", PAGE_NAMES[page], t.color[THEME_BG]);
    d->send_command(cmd);
  }
  for (const auto &c : THEMED_COMPONENTS) {
    if (c.page != page) continue;
    bg_color(d, c.name, t.color[c.bg]);
    if (c.fg != THEME_NONE) font_color(d, c.name, t.color[c.fg]);
    if (c.pressed) {
      pressed_bg_color(d, c.name, t.color[THEME_TILE_PRESSED]);
      if (c.fg != THEME_NONE) pressed_font_color(d, c.name, t.color[c.fg]);
    }
  }
}

// A number with the configured decimal separator, e.g. 21,5
inline std::string format_number(float value, int decimals) {
  char buf[24];
  snprintf(buf, sizeof(buf), "%.*f", std::max(0, std::min(decimals, 3)), value);
  std::string out(buf);
  const auto &sep = state().settings.decimal_separator;
  auto pos = out.find('.');
  if (pos != std::string::npos && sep != ".") out.replace(pos, 1, sep);
  return out;
}

// Day and month names for %A %a %B %b, since the ESP has only the C locale.
inline std::string localize(const std::string &format, esphome::ESPTime now, const std::string &lang) {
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

inline void draw_clock(Nextion *d, esphome::ESPTime now) {
  auto &s = state();
  if (!now.is_valid()) return;
  if (s.display_page == PAGE_HOME) {
    text(d, "t_time", now.strftime(s.settings.time_format));
    text(d, "t_date", localize(s.settings.date_format, now, s.settings.language));
  } else if (s.display_page == PAGE_CLOCK) {
    text(d, "t_ktime", now.strftime(s.settings.time_format));
    text(d, "t_kdate", localize(s.settings.date_format, now, s.settings.language));
    if (s.cleaning_left > 0) {
      char buf[40];
      snprintf(buf, sizeof(buf), s.settings.language == "nl" ? "Schoonmaken: %u s" : "Cleaning: %u s", s.cleaning_left);
      text(d, "t_ktemp", buf);
    } else {
      text(d, "t_ktemp", s.temp_out);
    }
  }
}

// Whether the night brightness applies at this time.
inline bool is_night(const Settings &st, esphome::ESPTime now) {
  if (!now.is_valid() || st.night_from == st.night_to) return false;
  const int minute = now.hour * 60 + now.minute;
  if (st.night_from < st.night_to) return minute >= st.night_from && minute < st.night_to;
  return minute >= st.night_from || minute < st.night_to;  // over midnight
}

// Day or night brightness; sent only when it changes.
inline void apply_brightness(Nextion *d, esphome::ESPTime now) {
  const auto &st = state().settings;
  const int level = std::max(1, std::min(is_night(st, now) ? st.night_brightness : st.brightness, 100));
  static int sent_level = -1;  // the backlight is not part of a page, so not in the page cache
  if (level == sent_level || d == nullptr) return;
  sent_level = level;
  d->set_backlight_brightness(level / 100.0f);
}

// Touch is ignored in cleaning mode and while the child lock is on.
inline bool touch_blocked() {
  const auto &s = state();
  return s.cleaning_left > 0 || s.child_lock;
}

inline void draw_temp_in(Nextion *d) {
  auto &s = state();
  if (s.display_page != PAGE_HOME) return;
  if (!s.temp_in.empty()) {
    text(d, "t_temp_in", s.temp_in);
  } else if (!std::isnan(s.own_temp)) {
    const auto &st = s.settings;
    std::string txt = format_number(s.own_temp, st.temp_decimals) + (st.unit_space ? " " : "") + st.temp_unit;
    text(d, "t_temp_in", txt);
  }
}

// The page ring: grid pages, entity pages, utilities, timer, thermostat, alarm, then the QR code page, each while
// it is in use.
struct RingEntry {
  uint8_t page;
  uint8_t index;  // grid or entity page, 1-based
};

inline uint8_t ring_entries(RingEntry *out) {
  auto &s = state();
  uint8_t n = 0;
  for (uint8_t i = 1; i <= s.grid_count; i++) out[n++] = {PAGE_GRID, i};
  for (uint8_t i = 1; i <= s.ent_count; i++) out[n++] = {PAGE_ENTITIES, i};
  if (s.utilities_on) out[n++] = {PAGE_UTILITIES, 0};
  if (s.timer.on) out[n++] = {PAGE_TIMER, 0};
  if (s.thermostat.relay > 0) out[n++] = {PAGE_THERMOSTAT, 0};
  if (s.alarm.defined()) out[n++] = {PAGE_ALARM, 0};
  if (!s.qr_value.empty()) out[n++] = {PAGE_QRCODE, 0};
  return n;
}
static const uint8_t RING_MAX = 2 * MAX_GRID_PAGES + 5;

// The grid button on home: shown while the page ring has a page.
inline void draw_more(Nextion *d) {
  auto &s = state();
  if (s.display_page != PAGE_HOME) return;
  RingEntry ring[RING_MAX];
  visible(d, "b_more", ring_entries(ring) > 0);
}

inline void draw_value(Nextion *d, int n) {
  if (state().display_page != PAGE_HOME || n < 1 || n > HOME_VALUES) return;
  const auto &v = state().values[n - 1];
  char icon[6], value[6];
  snprintf(icon, sizeof(icon), "v%di", n);
  snprintf(value, sizeof(value), "v%dt", n);
  const bool used = !v.icon.empty() || !v.value.empty();
  visible(d, icon, used);
  visible(d, value, used);
  if (!used) return;
  text(d, icon, v.icon);
  font_color(d, icon, v.color);
  text(d, value, v.value);
}

inline void draw_chip(Nextion *d, int n) {
  if (state().display_page != PAGE_HOME || n < 1 || n > CHIPS) return;
  const auto &c = state().chips[n - 1];
  char name[4];
  snprintf(name, sizeof(name), "c%d", n);
  visible(d, name, !c.icon.empty());
  if (c.icon.empty()) return;
  text(d, name, c.icon);
  font_color(d, name, c.color);
}

inline void draw_bars(Nextion *d) {
  auto &s = state();
  if (s.display_page != PAGE_HOME) return;
  const char *names[2] = {"t_hwl", "t_hwr"};
  for (int i = 0; i < 2; i++) {
    visible(d, names[i], s.bar[i] >= 0);
    if (s.bar[i] >= 0) bg_color(d, names[i], s.bar[i] > 0 ? s.theme.color[THEME_ACCENT] : s.theme.color[THEME_NAV]);
  }
}

inline std::string mmss(uint32_t seconds) {
  char buf[12];
  if (seconds >= 3600) snprintf(buf, sizeof(buf), "%u:%02u:%02u", (unsigned) (seconds / 3600),
                                (unsigned) (seconds / 60 % 60), (unsigned) (seconds % 60));
  else snprintf(buf, sizeof(buf), "%02u:%02u", (unsigned) (seconds / 60), (unsigned) (seconds % 60));
  return buf;
}

// The status line on home: HA offline first, then a hidden countdown, then a running kitchen timer, then the
// integration's own text.
inline std::string status_text() {
  auto &s = state();
  const bool nl = s.settings.language == "nl";
  if (s.offline) return "Home Assistant offline";
  if (s.countdown.left > 0 && s.countdown.hidden) return s.countdown.title + ": " + std::to_string(s.countdown.left) + " s";
  if (s.timer.running) return (nl ? "Kookwekker " : "Timer ") + mmss(s.timer.left_s);
  if (s.timer.done) return nl ? "Kookwekker: tijd is om" : "Timer: time is up";
  return s.status;
}

inline void draw_status(Nextion *d) {
  if (state().display_page == PAGE_HOME) text(d, "t_status", status_text());
}

inline void draw_home(Nextion *d, esphome::ESPTime now) {
  auto &s = state();
  apply_theme(d, PAGE_HOME);
  draw_clock(d, now);
  text(d, "t_temp_out", s.temp_out);
  text(d, "t_status", status_text());
  text(d, "i_weather", s.weather_icon);
  draw_temp_in(d);
  text(d, "t_room", s.room);
  for (int n = 1; n <= HOME_SLOTS; n++) draw_slot(d, "hs", n, s.home[n - 1]);
  for (int n = 1; n <= HOME_VALUES; n++) draw_value(d, n);
  for (int n = 1; n <= CHIPS; n++) draw_chip(d, n);
  draw_bars(d);
  draw_more(d);
}

inline void draw_grid(Nextion *d) {
  auto &s = state();
  if (s.grid_shown < 1 || s.grid_shown > s.grid_count) s.grid_shown = 1;
  const int p = s.grid_shown;
  apply_theme(d, PAGE_GRID);
  text(d, "t_title", s.grid_title[p - 1]);
  char idx[8];
  snprintf(idx, sizeof(idx), "%d/%d", p, s.grid_count);
  text(d, "t_index", idx);
  for (int n = 1; n <= GRID_SLOTS; n++) draw_slot(d, "gs", n, s.grid[p - 1][n - 1]);
  if (s.grid_count > 1) {
    visible(d, "b_prev", true);
    visible(d, "b_next", true);
  } else {
    visible(d, "b_prev", false);
    visible(d, "b_next", false);
  }
}

// ---- entity pages ----
inline void draw_entity_row(Nextion *d, int n) {
  auto &s = state();
  if (s.display_page != PAGE_ENTITIES || n < 1 || n > ENTITY_ROWS) return;
  const auto &r = s.ent[s.ent_shown - 1][n - 1];
  char icon[6], name[6], value[6];
  snprintf(icon, sizeof(icon), "e%di", n);
  snprintf(name, sizeof(name), "e%dn", n);
  snprintf(value, sizeof(value), "e%dv", n);
  const bool used = !r.empty();
  visible(d, icon, used);
  visible(d, name, used);
  visible(d, value, used);
  if (!used) return;
  text(d, icon, r.icon);
  font_color(d, icon, r.color);
  text(d, name, r.name);
  text(d, value, r.value);
}

inline void draw_entities(Nextion *d) {
  auto &s = state();
  if (s.ent_shown < 1 || s.ent_shown > s.ent_count) s.ent_shown = 1;
  apply_theme(d, PAGE_ENTITIES);
  text(d, "t_etitle", s.ent_title[s.ent_shown - 1]);
  char idx[8];
  snprintf(idx, sizeof(idx), "%d/%d", s.ent_shown, s.ent_count);
  text(d, "t_eindex", idx);
  for (int n = 1; n <= ENTITY_ROWS; n++) draw_entity_row(d, n);
  visible(d, "b_eprev", s.ent_count > 1);
  visible(d, "b_enext", s.ent_count > 1);
}

// ---- weather page ----
inline void draw_weather_day(Nextion *d, int n) {
  auto &s = state();
  if (s.display_page != PAGE_WEATHER || n < 1 || n > WEATHER_DAYS) return;
  const auto &w = s.weather[n - 1];
  char name[6];
  const char *parts[5] = {"d", "i", "h", "l", "p"};
  const std::string *values[5] = {&w.day, &w.icon, &w.high, &w.low, &w.extra};
  for (int i = 0; i < 5; i++) {
    snprintf(name, sizeof(name), "w%d%s", n, parts[i]);
    text(d, name, *values[i]);
  }
}

inline void draw_weather(Nextion *d) {
  apply_theme(d, PAGE_WEATHER);
  for (int n = 1; n <= WEATHER_DAYS; n++) draw_weather_day(d, n);
}

inline void draw_clock_page(Nextion *d, esphome::ESPTime now) {
  apply_theme(d, PAGE_CLOCK);
  draw_clock(d, now);
}

// ---- details page ----
inline void draw_detail_button(Nextion *d, int n) {
  auto &s = state();
  if (s.display_page != PAGE_DETAILS || n < 1 || n > DETAIL_BUTTONS) return;
  const auto &b = s.details.buttons[n - 1];
  char icon[6], label[6];
  snprintf(icon, sizeof(icon), "d%di", n);
  snprintf(label, sizeof(label), "d%dl", n);
  const bool used = !b.icon.empty() || !b.label.empty();
  visible(d, icon, used);
  visible(d, label, used);
  if (!used) return;
  text(d, icon, b.icon);
  text(d, label, b.label);
  const uint16_t c = b.active ? s.theme.color[THEME_ACCENT] : s.theme.color[THEME_TEXT];
  font_color(d, icon, c);
  pressed_font_color(d, icon, c);
}

inline void draw_details(Nextion *d) {
  auto &s = state();
  if (s.display_page != PAGE_DETAILS) return;
  apply_theme(d, PAGE_DETAILS);
  text(d, "t_dtitle", s.details.title);
  text(d, "i_dicon", s.details.icon);
  font_color(d, "i_dicon", s.details.color);
  text(d, "t_dstate", s.details.state);
  text(d, "t_dinfo", s.details.info);
  for (int n = 1; n <= DETAIL_BUTTONS; n++) draw_detail_button(d, n);
}

// ---- QR code page ----
inline void draw_qrcode(Nextion *d) {
  auto &s = state();
  if (s.display_page != PAGE_QRCODE) return;
  apply_theme(d, PAGE_QRCODE);
  text(d, "t_qtitle", s.qr_title);
  text(d, "q_code", s.qr_value);
  text(d, "t_qtext", s.qr_text);
}

// ---- notifications ----
inline void sort_messages() {
  auto &m = state().messages;
  std::stable_sort(m.begin(), m.end(), [](const Message &a, const Message &b) {
    return a.priority != b.priority ? a.priority > b.priority : a.seq < b.seq;
  });
}

// Adds a message (one with the same non-empty id is replaced). Returns true when it is now the one to show.
inline bool add_message(Message msg) {
  auto &s = state();
  auto &m = s.messages;
  if (!msg.id.empty())
    m.erase(std::remove_if(m.begin(), m.end(), [&](const Message &x) { return x.id == msg.id; }), m.end());
  msg.seq = ++s.message_seq;
  m.push_back(msg);
  sort_messages();
  while (m.size() > MAX_MESSAGES) m.pop_back();  // the lowest priority, newest goes first
  return !m.empty() && m.front().seq == msg.seq;
}

inline void draw_notify(Nextion *d) {
  auto &s = state();
  if (s.display_page != PAGE_NOTIFY || s.messages.empty()) return;
  const auto &msg = s.messages.front();
  std::string title = msg.title;
  if (s.messages.size() > 1) title += " (1/" + std::to_string(s.messages.size()) + ")";
  text(d, "t_ntitle", title);
  text(d, "t_ntext", msg.text);
  const uint16_t color = msg.level == "alarm"                              ? COLOR_ALARM
                         : msg.level == "warning" || msg.level == "doorbell" ? s.theme.color[THEME_ACCENT]
                                                                           : s.theme.color[THEME_TEXT];
  font_color(d, "t_ntitle", color);
  visible(d, "b_naction", !msg.action.empty());
  text(d, "b_naction", msg.action);
}

// ---- utilities page ----
inline void draw_utility(Nextion *d, int n) {
  auto &s = state();
  if (s.display_page != PAGE_UTILITIES || n < 1 || n > UTILITY_GROUPS) return;
  const auto &u = s.utility[n - 1];
  static const char SUFFIX[] = {'i', 'f', 'l', 'a', 'b'};
  char name[6];
  for (char c : SUFFIX) {
    snprintf(name, sizeof(name), "u%d%c", n, c);
    visible(d, name, !u.empty());
  }
  if (u.empty()) return;
  snprintf(name, sizeof(name), "u%di", n);
  text(d, name, u.icon);
  font_color(d, name, u.color);
  snprintf(name, sizeof(name), "u%df", n);
  text(d, name, u.flow > 0 ? ICON_FLOW_IN : u.flow < 0 ? ICON_FLOW_OUT : "");
  font_color(d, name, u.flow != 0 ? s.theme.color[THEME_ACCENT] : s.theme.color[THEME_MUTED]);
  snprintf(name, sizeof(name), "u%dl", n);
  text(d, name, u.label);
  snprintf(name, sizeof(name), "u%da", n);
  text(d, name, u.value1);
  snprintf(name, sizeof(name), "u%db", n);
  text(d, name, u.value2);
}

inline void draw_utilities(Nextion *d) {
  auto &s = state();
  if (s.display_page != PAGE_UTILITIES) return;
  apply_theme(d, PAGE_UTILITIES);
  text(d, "t_utitle", s.utilities_title);
  for (int n = 1; n <= UTILITY_GROUPS; n++) draw_utility(d, n);
}

// ---- graph page ----
// The texts; cheap, sent again on every change of the value.
inline void draw_graph_texts(Nextion *d) {
  auto &s = state();
  if (s.display_page != PAGE_GRAPH) return;
  const auto &g = s.graph;
  text(d, "t_gtitle", g.title);
  text(d, "i_gicon", g.icon);
  font_color(d, "i_gicon", g.color);
  text(d, "t_gnow", g.now);
  text(d, "t_gmax", g.high);
  text(d, "t_gmin", g.low);
  text(d, "t_gavg", g.mean);
}

// The line: cleared and drawn again point by point (288 short commands), only when the page opens or the
// integration sends new points.
inline void draw_graph_line(Nextion *d) {
  auto &s = state();
  if (s.display_page != PAGE_GRAPH) return;
  char cmd[32];
  snprintf(cmd, sizeof(cmd), "g_wave.pco0=%u", s.theme.color[THEME_ACCENT]);
  d->send_command(cmd);
  snprintf(cmd, sizeof(cmd), "g_wave.gdc=%u", s.theme.color[THEME_NAV]);
  d->send_command(cmd);
  snprintf(cmd, sizeof(cmd), "cle %u,0", GRAPH_WAVE);
  d->send_command(cmd);
  for (uint8_t p : s.graph.points) {
    pace(d);
    d->add_waveform_data(GRAPH_WAVE, 0, (uint8_t) (p * (GRAPH_H - 1) / 255));
  }
}

inline void draw_graph(Nextion *d) {
  auto &s = state();
  if (s.display_page != PAGE_GRAPH) return;
  apply_theme(d, PAGE_GRAPH);
  // Fixed labels in the display language (the compiled page has the English ones)
  const bool nl = s.settings.language == "nl";
  text(d, "t_gmaxl", nl ? "Hoogste" : "Highest");
  text(d, "t_gminl", nl ? "Laagste" : "Lowest");
  text(d, "t_gavgl", nl ? "Gemiddeld" : "Mean");
  text(d, "t_gfrom", nl ? "-24 u" : "-24 h");
  text(d, "t_gto", nl ? "nu" : "now");
  draw_graph_texts(d);
  draw_graph_line(d);
}

// "12,0,255,..." -> points; anything that is not a number 0-255 counts as 0.
inline std::vector<uint8_t> parse_points(const std::string &csv) {
  std::vector<uint8_t> out;
  out.reserve(GRAPH_POINTS);
  const char *p = csv.c_str();
  while (*p != '\0' && out.size() < GRAPH_POINTS) {
    char *end = nullptr;
    long v = strtol(p, &end, 10);
    out.push_back((uint8_t) std::max(0L, std::min(255L, end == p ? 0L : v)));
    p = end;
    while (*p != '\0' && *p != ',') p++;
    if (*p == ',') p++;
  }
  return out;
}

// ---- the page ring (see ring_entries) ----


// Moves dir (+1/-1) through the ring. Returns true when the page was redrawn in place (no page change on the
// display, so the caller reports the new page itself).
inline bool ring_go(Nextion *d, int dir) {
  auto &s = state();
  RingEntry ring[RING_MAX];
  const int total = ring_entries(ring);
  if (total == 0) return false;
  int pos = dir > 0 ? -1 : total;  // from elsewhere: the first or the last
  for (int i = 0; i < total; i++) {
    const auto &e = ring[i];
    if (e.page != s.display_page) continue;
    if ((e.page == PAGE_GRID && e.index != s.grid_shown) || (e.page == PAGE_ENTITIES && e.index != s.ent_shown))
      continue;
    pos = i;
  }
  pos = ((pos + dir) % total + total) % total;
  const auto &e = ring[pos];
  if (e.page == PAGE_GRID) s.grid_shown = e.index;
  if (e.page == PAGE_ENTITIES) s.ent_shown = e.index;
  if (e.page == s.display_page) {
    if (e.page == PAGE_GRID) draw_grid(d);
    else if (e.page == PAGE_ENTITIES) draw_entities(d);
    return true;
  }
  d->goto_page(PAGE_NAMES[e.page]);
  return false;
}

// ---- kitchen timer ----

inline void draw_timer(Nextion *d) {
  auto &s = state();
  if (s.display_page != PAGE_TIMER) return;
  const auto &t = s.timer;
  const bool nl = s.settings.language == "nl";
  apply_theme(d, PAGE_TIMER);
  text(d, "t_ttitle", nl ? "Kookwekker" : "Timer");
  text(d, "t_tleft", mmss(t.left_s));
  font_color(d, "t_tleft", t.done ? s.theme.color[THEME_ACCENT] : s.theme.color[THEME_TEXT]);
  text(d, "t_tstate", t.done      ? (nl ? "Tijd is om" : "Time is up")
                      : t.running ? (nl ? "Loopt" : "Running")
                      : t.left_s  ? (nl ? "Gepauzeerd" : "Paused")
                                  : "");
  text(d, "b_tstart", t.running ? ICON_PAUSE : ICON_PLAY);
}

// ---- alarm ----
inline void draw_alarm(Nextion *d) {
  auto &s = state();
  if (s.display_page != PAGE_ALARM) return;
  const auto &a = s.alarm;
  apply_theme(d, PAGE_ALARM);
  text(d, "t_atitle", a.title);
  text(d, "t_astate", a.state);
  font_color(d, "t_astate", a.color);
  text(d, "t_apin", std::string(a.code.size(), '*'));
  char name[8];
  for (uint8_t n = 1; n <= ALARM_MODES; n++) {
    snprintf(name, sizeof(name), "b_am%u", n);
    visible(d, name, !a.modes[n - 1].key.empty());
    text(d, name, a.modes[n - 1].label);
  }
  // Without a code the keypad is not needed
  static const char *const KEYS[] = {"b_k1", "b_k2", "b_k3", "b_k4", "b_k5", "b_k6",
                                     "b_k7", "b_k8", "b_k9", "b_kdel", "b_k0", "b_kok"};
  for (const char *k : KEYS) visible(d, k, a.code_required);
  visible(d, "t_apin", a.code_required);
}

// ---- countdown (exit delay) ----
inline void draw_countdown(Nextion *d) {
  auto &s = state();
  const auto &c = s.countdown;
  if (s.display_page == PAGE_COUNTDOWN) {
    const bool nl = s.settings.language == "nl";
    apply_theme(d, PAGE_COUNTDOWN);
    text(d, "t_ctitle", c.title);
    text(d, "t_cnum", std::to_string(c.left));
    font_color(d, "t_cnum", s.theme.color[THEME_ACCENT]);
    text(d, "t_csub", c.message);
    text(d, "b_cuse", nl ? "Paneel gebruiken" : "Use panel");
    text(d, "b_calarm", nl ? "Uitschakelen" : "Disarm");
    visible(d, "b_calarm", s.alarm.defined());
  }
}

// ---- thermostat ----
inline void draw_thermostat(Nextion *d) {
  auto &s = state();
  if (s.display_page != PAGE_THERMOSTAT) return;
  const auto &t = s.thermostat;
  const auto &st = s.settings;
  const bool nl = st.language == "nl";
  apply_theme(d, PAGE_THERMOSTAT);
  text(d, "t_htitle", "Thermostat");
  text(d, "t_hcurl", nl ? "Kamer" : "Room");
  text(d, "t_hcur", std::isnan(t.current) ? "-" : format_number(t.current, 1) + "°");
  text(d, "t_hset", std::isnan(t.target) ? "-" : format_number(t.target, 1) + "°");
  font_color(d, "t_hset", s.theme.color[THEME_ACCENT]);
  text(d, "t_hstate", !t.heat     ? (nl ? "Uit" : "Off")
                      : t.heating ? (nl ? "Verwarmt" : "Heating")
                                  : (nl ? "Op temperatuur" : "Idle"));
  text(d, "b_hm1", nl ? "Verwarmen" : "Heat");
  text(d, "b_hm2", nl ? "Uit" : "Off");
  font_color(d, "b_hm1", t.heat ? s.theme.color[THEME_ACCENT] : s.theme.color[THEME_TEXT]);
  font_color(d, "b_hm2", t.heat ? s.theme.color[THEME_TEXT] : s.theme.color[THEME_ACCENT]);
}

// ---- diagnostics ----
inline void draw_diag(Nextion *d) {
  auto &s = state();
  if (s.display_page != PAGE_DIAG) return;
  apply_theme(d, PAGE_DIAG);
  char name[8];
  for (uint8_t n = 1; n <= DIAG_ROWS; n++) {
    snprintf(name, sizeof(name), "t_xk%u", n);
    text(d, name, s.diag[n - 1][0]);
    snprintf(name, sizeof(name), "t_xv%u", n);
    text(d, name, s.diag[n - 1][1]);
  }
}

// ---- boot screen (mockup 11 "Classic") ----
// Start-up steps; the bar and the percentage show the highest step reached.
enum BootStep : uint8_t {
  BOOT_STEP_DISPLAY = 1, BOOT_STEP_WIFI, BOOT_STEP_API, BOOT_STEP_TIME, BOOT_STEP_CONFIG, BOOT_STEP_READY
};

static const uint16_t COLOR_WARNING = 0xF520;  // amber
static const uint16_t COLOR_ERROR = 0xF8A2;    // red

inline void draw_boot_log(Nextion *d);

inline void draw_boot(Nextion *d) {
  auto &s = state();
  if (d == nullptr || s.display_page != PAGE_BOOT) return;
  const auto &t = s.theme;
  apply_theme(d, PAGE_BOOT);
  char buf[64];
  snprintf(buf, sizeof(buf), "%s  -  step %u of %u", s.device_name.c_str(), s.boot_step, BOOT_STEPS);
  text(d, "t_bsub", buf);
  snprintf(buf, sizeof(buf), "%u%%", s.boot_step * 100 / BOOT_STEPS);
  text(d, "t_bpct", buf);
  font_color(d, "t_bpct", t.color[THEME_ACCENT]);
  text(d, "t_btitle", s.boot_step >= BOOT_STEP_READY ? "Ready" : "Starting up");
  for (uint8_t n = 1; n <= BOOT_STEPS; n++) {
    snprintf(buf, sizeof(buf), "t_bstep%u", n);
    bg_color(d, buf, n <= s.boot_step ? t.color[THEME_ACCENT] : t.color[THEME_NAV]);
  }
  for (uint8_t n = 1; n <= BOOT_CARDS; n++) {
    snprintf(buf, sizeof(buf), "t_bv%u", n);
    text(d, buf, s.boot_cards[n - 1].empty() ? "-" : s.boot_cards[n - 1]);
  }
  draw_boot_log(d);
}

// The log rows of the boot screen. The newest line at the bottom, as a terminal; older lines muted, the newest in
// the text colour, warnings and errors in their own colour.
inline void draw_boot_log(Nextion *d) {
  auto &s = state();
  if (d == nullptr || s.display_page != PAGE_BOOT) return;
  s.boot_log_dirty = false;
  const auto &t = s.theme;
  char buf[16];
  size_t first_row = BOOT_LOG_LINES - std::min<size_t>(BOOT_LOG_LINES, s.boot_log.size());
  for (uint8_t row = 0; row < BOOT_LOG_LINES; row++) {
    snprintf(buf, sizeof(buf), "t_bl%u", row + 1);
    if (row < first_row) {
      text(d, buf, "");
      continue;
    }
    const auto &line = s.boot_log[row - first_row];
    bool newest = row + 1 == BOOT_LOG_LINES;
    text(d, buf, line.text);
    uint16_t color = line.level == 'E'   ? COLOR_ERROR
                     : line.level == 'W' ? COLOR_WARNING
                     : newest            ? t.color[THEME_TEXT]
                                         : t.color[THEME_MUTED];
    font_color(d, buf, color);
  }
}

inline void boot_step(Nextion *d, uint8_t step) {
  auto &s = state();
  if (step <= s.boot_step) return;
  s.boot_step = step;
  draw_boot(d);
}

// Add a line to the start-up log: shown on the boot screen, also written to the ESPHome log.
// Lines from before the display is up are kept and shown once it is.
inline void boot_log(Nextion *d, const std::string &msg, char level = 'I') {
  auto &s = state();
  char stamp[16];
  uint32_t ms = esphome::millis();
  snprintf(stamp, sizeof(stamp), "%02u.%02u %c ", (unsigned) (ms / 1000), (unsigned) (ms % 1000 / 10), level);
  s.boot_log.push_back({level, stamp + msg});
  while (s.boot_log.size() > BOOT_LOG_LINES) s.boot_log.pop_front();
  if (level == 'E') ESP_LOGE("nspanel.boot", "%s", msg.c_str());
  else if (level == 'W') ESP_LOGW("nspanel.boot", "%s", msg.c_str());
  else ESP_LOGI("nspanel.boot", "%s", msg.c_str());
  // Drawn by the boot log interval: lines that come together go to the display in one pass
  s.boot_log_dirty = true;
}

// Page number as reported in the `page` event: 0 home, 1-4 grid page, 9 notification.
inline int event_page() {
  auto &s = state();
  if (s.display_page == PAGE_GRID) return s.grid_shown;
  if (s.display_page == PAGE_NOTIFY) return PAGE_EVENT_NOTIFY;
  if (s.display_page == PAGE_BOOT) return PAGE_EVENT_BOOT;
  if (s.display_page == PAGE_ENTITIES) return PAGE_EVENT_ENTITIES + s.ent_shown;
  if (s.display_page == PAGE_WEATHER) return PAGE_EVENT_WEATHER;
  if (s.display_page == PAGE_CLOCK) return PAGE_EVENT_CLOCK;
  if (s.display_page == PAGE_DETAILS) return PAGE_EVENT_DETAILS;
  if (s.display_page == PAGE_QRCODE) return PAGE_EVENT_QRCODE;
  if (s.display_page == PAGE_UTILITIES) return PAGE_EVENT_UTILITIES;
  if (s.display_page == PAGE_GRAPH) return PAGE_EVENT_GRAPH;
  if (s.display_page == PAGE_TIMER) return PAGE_EVENT_TIMER;
  if (s.display_page == PAGE_ALARM) return PAGE_EVENT_ALARM;
  if (s.display_page == PAGE_COUNTDOWN) return PAGE_EVENT_COUNTDOWN;
  if (s.display_page == PAGE_THERMOSTAT) return PAGE_EVENT_THERMOSTAT;
  if (s.display_page == PAGE_DIAG) return PAGE_EVENT_DIAG;
  return 0;
}

}  // namespace nspanel_custom
