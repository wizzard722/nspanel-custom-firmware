#pragma once
// State and drawing for the NSPanel custom firmware. See docs/api.md.

#include <algorithm>
#include <atomic>
#include <cmath>
#include <deque>
#include <map>
#include <memory>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "esphome/components/api/api_server.h"
#include "esphome/components/nextion/nextion.h"
#include "esphome/components/uart/uart_component.h"
#include <esp_heap_caps.h>
#include <esp_chip_info.h>
#include <esp_http_client.h>
#include <esp_system.h>
#include <esp_timer.h>
#include <esp_wifi.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <nvs.h>
#include "esphome/core/hal.h"
#include "esphome/core/helpers.h"
#include "esphome/core/defines.h"
#include "esphome/core/version.h"
#include "esphome/core/log.h"
#include "esphome/core/preferences.h"
#include "esphome/core/time.h"
#include "esphome/components/time/posix_tz.h"
#ifdef USE_BLUETOOTH_PROXY
#include "esphome/components/bluetooth_proxy/bluetooth_proxy.h"
#include "esphome/components/esp32_ble_tracker/esp32_ble_tracker.h"
#endif
#include "nspanel_custom_ids.h"
#include "self_heating.h"

// Shows in the log of ESPHome while it compiles, so you see which version you are about to install
#pragma message("NSPanel custom firmware " ESPHOME_PROJECT_VERSION)

namespace nspanel_custom {

using esphome::nextion::Nextion;

static const char *const API_VERSION = "1";
static const char *const FIRMWARE_VERSION = ESPHOME_PROJECT_VERSION;  // esphome > project > version
static const uint8_t MAX_GRID_PAGES = 4;
static const uint16_t COLOR_ALARM = 0xF800;        // red
static const uint8_t PAGE_EVENT_BUTTONS = 7;  // the 7 buttons of page 0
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
static const uint8_t PAGE_EVENT_MEDIA = 39;
static const uint8_t PAGE_EVENT_STOPWATCH = 41;  // 40 is a tap on a value of home
static const uint8_t PAGE_EVENT_WAKEUPS = 42;  // + 1: one alarm clock, + 2: its light, music or curtains
static const uint8_t PAGE_EVENT_SETTINGS = 45;
static const uint8_t PAGE_EVENT_COVER = 46;
static const uint8_t TAP_PAGE_VALUES = 40;  // `tap` event page for a tap on a home value (slot 1-4)

// Does Home Assistant receive our events? It subscribes to them, together with the states, a moment after it connects.
// shortcut: ESPHome has no public function for the events and gives the states of all clients together, so with a log
// viewer connected this is true a moment too early. ask_config then repeats the request that got lost.
inline bool ha_listens() {
  const auto *api = esphome::api::global_api_server;
  if (!api->is_connected(true)) return false;
  for (const auto &client : api->active_clients())
    if (strncmp(client->get_name(), "Home Assistant", 14) == 0) return true;
  return false;
}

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

// One HTTP request; returns the status, or 0 without an answer. The first bytes of the answer go to `body`.
inline int http_ask(const std::string &url, esp_http_client_method_t method, std::string *body = nullptr) {
  esp_http_client_config_t config = {};
  config.url = url.c_str();
  config.method = method;
  config.timeout_ms = 10000;
  config.user_data = body;
  config.event_handler = [](esp_http_client_event_t *event) -> esp_err_t {
    auto *out = static_cast<std::string *>(event->user_data);
    if (out != nullptr && event->event_id == HTTP_EVENT_ON_DATA && out->size() < 32 &&
        esp_http_client_get_status_code(event->client) == 200)
      out->append(static_cast<const char *>(event->data), std::min(event->data_len, 32));
    return ESP_OK;
  };
  esp_http_client_handle_t client = esp_http_client_init(&config);
  if (client == nullptr) return 0;
  const esp_err_t err = esp_http_client_perform(client);
  const int status = err == ESP_OK ? esp_http_client_get_status_code(client) : 0;
  esp_http_client_cleanup(client);
  return status;
}

// Is the TFT file there, and of this firmware? Asked before an automatic upload, so no internet or a missing file never
// blanks the display. A branch moves on, so its TFT can be newer than this firmware: `<url>.version` tells. A server
// without that file (an own `tft_url`) is trusted.
inline bool tft_usable(const std::string &url) {
  std::string version;
  if (http_ask(url + ".version", HTTP_METHOD_GET, &version) == 200) {
    version.erase(version.find_last_not_of(" \r\n") + 1);
    if (version != FIRMWARE_VERSION) {
      ESP_LOGW("nspanel", "TFT file is version %s, this firmware %s: not uploaded. Install the firmware again if it is older",
               version.c_str(), FIRMWARE_VERSION);
      return false;
    }
  }
  const int status = http_ask(url, HTTP_METHOD_HEAD);
  if (status == 200) return true;
  ESP_LOGW("nspanel", "TFT file not available (HTTP %d): %s", status, url.c_str());
  return false;
}

// Asked in a task of its own: the name lookup and TLS take most of a second, and up to 10 s without an answer.
enum class TftFile : uint8_t { NOT_USABLE, ASKING, USABLE };
inline std::atomic<TftFile> &tft_file() {
  static std::atomic<TftFile> answer{TftFile::NOT_USABLE};
  return answer;
}

inline void ask_tft_file(const char *url) {  // `url` must stay: a literal
  if (tft_file().exchange(TftFile::ASKING) == TftFile::ASKING) return;  // the script was started again meanwhile
  const auto task = [](void *arg) {
    tft_file() = tft_usable(static_cast<const char *>(arg)) ? TftFile::USABLE : TftFile::NOT_USABLE;
    vTaskDelete(nullptr);
  };
  if (xTaskCreate(task, "tft_file", 8192, const_cast<char *>(url), 1, nullptr) != pdPASS)
    tft_file() = TftFile::NOT_USABLE;
}

// ---- settings that Home Assistant sends and that are entities too (firmware ADR 0043) ----
// The integration sends its whole profile at every connection. Only a value that differs from the last one it sent is
// a change; else it would undo what was set on the entity. Kept in flash, as the entities are.
enum HaSetting : uint8_t { HA_BRIGHTNESS, HA_SLEEP_S, HA_HOME_AFTER_S, HA_TEMP_OFFSET, HA_SETTINGS };
struct HaValues {
  float value[HA_SETTINGS];
};

inline bool ha_changed(HaSetting setting, float value) {
  static auto pref = esphome::global_preferences->make_preference<HaValues>(esphome::fnv1_hash("ha_settings"), true);
  static HaValues last;
  static bool loaded = false;
  if (!loaded) {
    loaded = true;
    if (!pref.load(&last)) std::fill(std::begin(last.value), std::end(last.value), NAN);
  }
  if (last.value[setting] == value) return false;
  last.value[setting] = value;
  pref.save(&last);
  return true;
}

// The same for the screensaver's time, in a place of its own: a larger HaValues would forget what it held.
inline bool ha_saver_changed(float seconds) {
  static auto pref = esphome::global_preferences->make_preference<float>(esphome::fnv1_hash("ha_saver_s"), true);
  static float last = NAN;
  static bool loaded = false;
  if (!loaded) {
    loaded = true;
    if (!pref.load(&last)) last = NAN;
  }
  if (last == seconds) return false;
  last = seconds;
  pref.save(&last);
  return true;
}

template<typename Number> void set_from_ha(Number *number, HaSetting setting, float value) {
  if (!ha_changed(setting, value)) return;
  auto call = number->make_call();
  call.set_value(value);
  call.perform();
}

// ---- curtains, screens and awnings (firmware ADR 0052) ----
enum CoverStyle : uint8_t { COVER_SCREEN, COVER_CURTAIN, COVER_AWNING };  // from the top, from the sides, and one that is out when open

inline CoverStyle cover_style(const std::string &name) {
  return name == "curtain" ? COVER_CURTAIN : name == "awning" ? COVER_AWNING : COVER_SCREEN;
}

// How much is covered at a position, and the position at which that much is: 0-100.
constexpr int covered(int position, CoverStyle style) { return style == COVER_AWNING ? position : 100 - position; }

struct Cover {
  static constexpr uint32_t KEEP_MS = 2500;  // the position chosen is shown this long after the finger has left
  std::string key, title, state;
  int position{-1};    // 0-100, 100 = open; -1 = not known
  int chosen{-1};      // by the finger on the window; -1 = none
  CoverStyle style{COVER_SCREEN};
  uint8_t active{0};   // the button that is lit while it moves: 1 open, 3 close; 0 = none
  uint8_t buttons{7};  // what it can do: 1 open + 2 stop + 4 close
  bool slide{false};   // it can be moved to a position
  bool held{false}, stale{false};  // the finger is on the window; the position is not on the display yet
  uint32_t ms{0};      // of the last movement of the finger
  int shown() const { return chosen >= 0 ? chosen : position; }
};

struct Slot {
  std::string icon;
  std::string label;
  std::string info;       // second line, e.g. "On · 80%"
  bool centered{false};   // icon and name in the middle (scenes)
  int8_t state{0};
  uint8_t relay{0};       // 1 or 2: this tile switches that relay of the panel, also without Home Assistant
  uint16_t color_on{0xFD20};   // amber
  uint16_t color_off{0xFFFF};  // white
  int8_t dim{-1};         // brightness of the light, 0 = off; -1: a finger moving up or down does not dim this
  int8_t cover{-1};       // position of a curtain or screen, 100 = open; -1: not one, or not known
  CoverStyle style{COVER_SCREEN};
  bool slide{false};      // a finger moving up or down moves that curtain or screen
  bool empty() const { return icon.empty() && label.empty(); }
  bool slides() const { return cover >= 0 ? slide : dim >= 0; }
  int level() const { return cover >= 0 ? cover : dim; }
};

// The light a finger dims by moving up or down on its tile (firmware ADR 0050), or the curtain or screen it moves (0052).
struct Dimming {
  static constexpr uint32_t KEEP_MS = 2500;  // shown this long after the last step, until Home Assistant has reported it
  static constexpr uint32_t REST_MS = 600;   // a curtain or screen moves once the finger has rested this long
  const Slot *slot{nullptr};                 // none
  uint8_t page{0}, n{0};
  int value{0}, sent{0};
  uint32_t ms{0};
  bool stale{false};  // not on the display yet (dim_draw)
};

struct HomeValue {
  std::string icon, value, label;
  int32_t color{-1};  // of the value; -1: the text colour
};

struct EntityRow {
  std::string icon, name, value;
  uint16_t color{0xFFFF};
  bool empty() const { return icon.empty() && name.empty() && value.empty(); }
};

struct WeatherDay {
  std::string day, icon, high, low, extra;
};

struct WeatherNow {
  std::string icon, state, source, temp, range;
  bool empty() const { return icon.empty() && state.empty() && source.empty() && temp.empty() && range.empty(); }
};

struct DetailButton {
  std::string icon, label;
  bool active{false};  // shown in the accent colour
};

struct Details {
  std::string title, icon, state, info, key;  // key: what the integration shows, comes back in the tap event
  uint16_t color{0xFFFF};
  DetailButton buttons[DETAIL_BUTTONS];
  std::string slider_label;
  int8_t slider{-1};  // 0-100, such as the speed of a fan; -1 = no slider
  bool dim{false};    // the hardware buttons change the slider (firmware ADR 0060)
  int idle_s{0};      // then: back to home after this many seconds without use; 0 = as set in the settings
  uint8_t back_page{PAGE_HOME};
};

// The hardware buttons, and the slider they change (firmware ADR 0060).
struct Buttons {
  static constexpr uint32_t REPEAT_AFTER_MS = 500;  // held this long the slider goes on
  static constexpr uint32_t KEEP_MS = 2500;  // the value chosen is shown this long after the last step
  static constexpr int PRESS_STEP = 10, HOLD_STEP = 5;
  static constexpr int8_t NOTHING = -2;
  bool down[2]{false, false};   // left, right
  bool waits[2]{false, false};  // for the time after which this press is a long one
  bool dims[2]{false, false};   // the last press changed the slider: its release does nothing
  uint32_t down_ms[2]{0, 0};
  bool chosen{false};           // the slider shows what the buttons chose
  int8_t sent{0};               // the last value Home Assistant heard
  int8_t from_ha{NOTHING};      // what it sent meanwhile
  uint32_t step_ms{0};
};

struct Chip {
  std::string icon;
  uint16_t color{0xFFFF};
};

// Colours of the current theme, RGB565, indexed by ThemeRole. Default: the dark theme of the mockups.
struct Theme {
  uint16_t color[7]{DEFAULT_THEME[0], DEFAULT_THEME[1], DEFAULT_THEME[2], DEFAULT_THEME[3],
                    DEFAULT_THEME[4], DEFAULT_THEME[5], DEFAULT_THEME[6]};
  std::string name{"graphite"};
};

// What the screensaver shows (firmware ADR 0055); from SAVER_PICTURE on one background picture each.
enum Saver : uint8_t { SAVER_CLOCK, SAVER_WEATHER, SAVER_PICTURES, SAVER_PICTURE };

static const int WAKE_LAST = -1;  // the page from before the sleep

struct Settings {
  std::string time_format{"%H:%M"};
  std::string date_format{"%A %e %B"};
  std::string language{"nl"};
  bool relay1_local{true};
  bool relay2_local{true};
  bool relay_fallback[2]{false, false};  // a button that needs Home Assistant switches its relay while that is away (ADR 0058)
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
  bool night_now{false};  // dimmed whatever the time, e.g. while the alarm is armed
  // Without a touch: dimmed after dim_s, off after sleep_s; with sleep_brightness the clock instead of off (0 = never)
  uint32_t dim_s{0}, sleep_s{0};
  int dim_brightness{25};
  int sleep_brightness{0};
  int wake_page{WAKE_LAST};  // page after sleep, or WAKE_LAST
  uint32_t saver_s{0};       // the screensaver after so many seconds without a touch; 0 = never
  uint8_t saver{SAVER_WEATHER};
  int saver_picture_min{10};  // SAVER_PICTURES: the next picture after so many minutes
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
  std::string key;  // the entity, for the sensor "Detailed entity"
  uint16_t color{0xFFFF};
  std::vector<uint8_t> points;  // 0-255, oldest first, at most GRAPH_POINTS
  uint8_t back_page{PAGE_HOME};
};

struct AlarmMode {
  std::string label, key;  // key comes back in the `alarm` event
};

static const uint8_t ALARM_CODE_MAX = 10;

struct Alarm {
  std::string title, state;
  std::string icon, info, active, ok, error;  // of the action `alarm_info`
  uint16_t color{0xFFFF};
  AlarmMode modes[ALARM_MODES];
  bool code_required{true};
  std::string code;  // digits typed, sent with a mode and then forgotten
  bool defined() const { return !title.empty(); }
  std::string chosen;  // the key of the mode the code is typed for
  bool sent{false};    // that mode was sent with a code: when the state changes, the keypad closes
  void forget() { code.clear(), error.clear(), sent = false; }
  void tap(uint8_t component);  // a key of the keypad
};

struct Countdown {
  std::string title, message;
  uint16_t left{0};       // seconds; 0 = no countdown
  bool hidden{false};     // "Use panel": the countdown runs on in the status line on home
  uint8_t back_page{PAGE_HOME};
};

struct Thermostat {
  uint8_t relay{0};  // 0 = no thermostat on the panel, 1 or 2 = the relay it switches
};

static const uint8_t CLIMATE_MODES = 4;
struct Climate {
  std::string title, key;  // key: comes back in the `detail` event; empty = not in use
  float target{NAN}, low{5}, high{30}, step{0.5f};
  std::string current;     // text, e.g. "19.8°"
  std::string modes[CLIMATE_MODES];
  uint8_t active{0};       // the mode that is on, 1-4; 0 = none
  std::string rows[CLIMATE_ROWS][2];
};
// The climates of the climate page: the thermostat on the panel, the one Home Assistant puts in the page ring, and
// one opened from a tile. The same for the last two of the media page.
enum Source : uint8_t { SOURCE_PANEL, SOURCE_RING, SOURCE_OPENED, SOURCES };

struct Media {
  std::string title, key, source, track, artist;
  bool playing{false};
  uint32_t position{0}, duration{0};  // seconds; the panel counts on by itself while it plays
  int8_t volume{-1};                  // 0-100; -1 = the player has no volume
};

struct KitchenTimer {
  bool on{false};  // in the page ring
  uint32_t set_s{0}, left_s{0};  // the time it was started with, and what is left of it
  bool running{false}, paused{false}, done{false};

  // Sets the time, also while it runs: 0 to 23:59:59.
  void add(int seconds) {
    left_s = std::max(0, std::min((int) left_s + seconds, 86399));
    if (left_s == 0) running = false;
  }
  // Turns the hours (unit 3600), minutes (60) or seconds (1). At rest each is a wheel of its own: after 59 comes 0.
  void turn(int unit, int steps) {
    if (running) return add(unit * steps);
    paused = false;  // another time was chosen: the next start is a new one
    const int size = unit == 3600 ? 24 : 60, now = left_s / unit % size;
    left_s += (((now + steps) % size + size) % size - now) * unit;
  }
  // Start, pause or go on.
  void toggle() {
    if (!running && !paused) set_s = left_s;
    paused = running;
    running = !running;
  }
  // Stops, with the time it was started with ready to start again (firmware ADR 0064).
  void stop() {
    if (running || paused || done) left_s = set_s;
    running = paused = done = false;
  }
  // The reset key: back to the time it was started with; at rest to zero.
  void reset() {
    if (running || paused || done) stop();
    else left_s = 0;
  }
};
struct Stopwatch {
  bool on{false};  // in the page ring
  bool running{false};
  uint32_t before_ms{0}, started_ms{0};  // measured before the last start, and when that was

  uint32_t elapsed_ms() const { return before_ms + (running ? esphome::millis() - started_ms : 0); }
  void toggle() {
    before_ms = elapsed_ms();
    started_ms = esphome::millis();
    running = !running;
  }
};

// An alarm clock of the room (firmware ADR 0045). Home Assistant keeps them and lets them go off.
struct Wakeup {
  std::string id, name, info;  // no id: a new one
  uint16_t minute{7 * 60};     // after midnight
  uint8_t days{0x1F};          // bit 0 = Monday
  bool once{false}, enabled{true};

  // Turns the hours or the minutes, each a wheel of its own as on the timer page.
  void turn_hour(int steps) { minute = ((minute / 60 + steps) % 24 + 24) % 24 * 60 + minute % 60; }
  void turn_minute(int steps) { minute = minute / 60 * 60 + ((minute % 60 + steps) % 60 + 60) % 60; }
  // Without any day it rings once: "never" is what switching it off is for.
  void toggle_day(uint8_t day) {
    days = once ? 1 << day : days ^ (1 << day);
    once = days == 0;
  }
  void toggle_once() {
    if (!once || days != 0) once = !once;
  }
  std::string time() const {
    char buf[8];
    snprintf(buf, sizeof(buf), "%02u:%02u", minute / 60u, minute % 60u);
    return buf;
  }
  bool set_time(const std::string &value) {
    unsigned h, m;
    if (sscanf(value.c_str(), "%u:%u", &h, &m) != 2 || h > 23 || m > 59) return false;
    minute = h * 60 + m;
    return true;
  }
  std::string day_list() const {  // "01234", as in the actions and events
    std::string out;
    for (int n = 0; n < 7; n++)
      if (days >> n & 1) out += (char) ('0' + n);
    return out;
  }
  void set_days(const std::string &value) {
    days = 0;
    for (char c : value)
      if (c >= '0' && c <= '6') days |= 1 << (c - '0');
  }
};
struct WakeupOption {
  std::string label, value;
  bool active{false};
};
struct Wakeups {
  bool on{false};     // in the page ring
  uint8_t has{0};     // what can be set besides the time: 1 light, 2 music, 4 curtains
  uint8_t part{0};    // the 3 shown
  std::vector<Wakeup> list;
  Wakeup edit;        // the one being changed; nothing is kept until Save
  std::string option_title;
  WakeupOption options[WAKEUP_OPTIONS];
  uint8_t parts() const { return std::max<size_t>(1, (list.size() + WAKEUP_ROWS - 1) / WAKEUP_ROWS); }
};
static const uint8_t MAX_WAKEUPS = 9;

// A message on the notification page. Messages wait in a queue: the highest priority first, then the oldest.
struct Message {
  std::string id, title, text, level, action;  // action: label of the second button ("" = none)
  std::string time;  // when it came, as the clock shows it
  int priority{0};
  int timeout_s{0};  // 0 = until OK
  bool beep{false};
  uint32_t seq{0};   // arrival order
};
static const uint8_t MAX_MESSAGES = 8;
static const char *const EASY_MESSAGE = "notification_show";  // id of the one message of notification_show

struct State {
  Slot home[HOME_SLOTS];
  Slot grid[MAX_GRID_PAGES][GRID_SLOTS];
  std::string grid_title[MAX_GRID_PAGES];
  uint8_t grid_count{0};
  uint8_t grid_shown{1};  // 1-based grid page; 0 = the buttons of page 0
  uint8_t grid_part{0};   // slots 1-6, or 7 and 8 on a page of their own
  uint8_t display_page{PAGE_HOME};
  uint8_t last_page{PAGE_HOME};  // before the clock
  uint32_t touched_ms{0};        // the last touch, or wake()
  bool woken{false};             // by wake(), while the clock stood there as sleep
  uint8_t page_before_notify{PAGE_HOME};
  bool notify_shown{false};
  std::vector<Message> messages;  // sorted: front = the one shown
  uint32_t message_seq{0};
  uint32_t shown_seq{0};  // seq of the message whose timeout and sound have started
  uint32_t shown_ms{0};   // and when
  std::string temp_out, temp_in, status, weather_icon, room;
  HomeValue values[HOME_VALUES];
  bool placed{false};  // Home Assistant chose what each tile shows (ADR 0059); else they are filled in order
  int8_t places[HOME_TILES]{};
  Chip chips[CHIPS];
  Dimming dimming;
  Buttons buttons;
  bool bluetooth{false};  // the Bluetooth proxy works: its icon stands before the chips
  // Bars of the hardware buttons: -1 hidden, 0 off, 1 on. They follow the relays until the integration sets them.
  int8_t bar[2]{0, 0};
  bool bar_from_ha[2]{false, false};
  bool relay[2]{false, false};
  // Entity pages 1-4 (one display page, filled per entity page)
  EntityRow ent[MAX_GRID_PAGES][ENTITY_ROWS];
  std::string ent_title[MAX_GRID_PAGES];
  uint8_t ent_count{0};
  uint8_t ent_shown{1};
  // Weather page
  WeatherDay weather[WEATHER_DAYS];
  WeatherNow weather_now;
  Details details;
  std::string qr_title, qr_value, qr_text;  // QR code page; in the page ring while qr_value is set, unless home has a button for it
  bool qr_button{false};                    // a button for it on home, also only while qr_value is set
  std::string qr_icon, qr_label;            // no icon: the icon of a QR code
  int32_t qr_color{-1};                     // of the icon; -1 = the theme's text colour
  bool alarm_button{false};                 // a button for the alarm page on home, only while there is an alarm
  std::string alarm_icon, alarm_label;      // no icon: the one of the alarm page
  int32_t alarm_color{-1};                  // of the icon; -1 = the colour of the alarm's state
  // Utilities page; in the page ring while utilities_on
  bool utilities_on{false};
  std::string utilities_title;
  UtilityGroup utility[UTILITY_GROUPS];
  Graph graph;
  KitchenTimer timer;
  Stopwatch stopwatch;
  Wakeups wakeups;
  Alarm alarm;
  Countdown countdown;
  Thermostat thermostat;
  Climate climate[SOURCES];
  uint8_t climate_shown{SOURCE_RING};
  Media media[SOURCES];
  uint8_t media_shown{SOURCE_RING};
  Cover cover;  // of the cover page, always opened from a tile
  bool pulled{false};  // pulled_page was opened with a finger moving down or up, over pulled_from
  uint8_t pulled_page{PAGE_HOME}, pulled_from{PAGE_HOME};
  uint8_t opened_from{PAGE_HOME};  // page to go back to from an opened climate or media page
  int8_t pending_page{-1};         // opens when the display is awake
  bool slept{false};               // the display was asleep at the last awake_tick
  bool missed_draw{false};         // the display opened a page while ESPHome still took it for asleep
  std::string diag[DIAG_ROWS][2];  // key and value of each row
  uint16_t cleaning_left{0};  // seconds of cleaning mode left: touch is off
  bool child_lock{false};     // touch is off until unlocked from Home Assistant
  float own_temp{NAN};
  Settings settings;
  Theme theme;
  bool tft_current{false};  // the TFT is of this firmware's version
  bool config_done{false};
  // Without Home Assistant (firmware ADR 0047)
  bool offline{true};             // no Home Assistant, or it has not sent the values again yet
  bool refreshing{false};         // Home Assistant is back, its configuration not yet
  std::string offline_since;      // "14:05"; empty when unknown, e.g. since the start
  bool hint{false};               // the title says that Home Assistant is away, after a tap that needs it
  uint32_t hint_ms{0};
  bool config_kept{false};        // the configuration was read from flash at the start
  bool wifi_seen{false};          // connected since the start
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
  static State &s = *new State;  // 12 KB: from the heap it goes to PSRAM, a static one takes internal RAM
  return s;
}

// ---- without Home Assistant (firmware ADR 0047) ----
// The configuration kept in flash, for a start without Home Assistant. Only what makes sense then: no values, no pages
// that show nothing else, and nothing secret (the QR code may hold a Wi-Fi password).
struct Kept {
  std::string data;
  bool loading{false}, bad{false};
  size_t pos{0};

  void raw(void *value, size_t size) {
    if (!loading) data.append(static_cast<const char *>(value), size);
    else if (bad || pos + size > data.size()) bad = true;
    else memcpy(value, data.data() + pos, size), pos += size;
  }
  template<typename T> void operator()(T &value) { raw(&value, sizeof(value)); }
  void operator()(std::string &value) {
    uint16_t size = value.size();
    (*this)(size);
    if (!loading) data.append(value, 0, size);
    else if (bad || pos + size > data.size()) bad = true;
    else value = data.substr(pos, size), pos += size;
  }
};

// Reads or writes every kept field, in this order. The firmware version comes first: another version keeps other fields.
inline bool keep(Kept &k, State &s) {
  const uint32_t version = esphome::fnv1_hash(FIRMWARE_VERSION);
  uint32_t kept_version = version;
  k(kept_version);
  if (kept_version != version) return false;
  auto &st = s.settings;
  k(st.time_format), k(st.date_format), k(st.language), k(st.relay1_local), k(st.relay2_local);
  k(st.relay_fallback), k(s.placed), k(s.places);
  k(st.decimal_separator), k(st.temp_decimals), k(st.temp_unit), k(st.unit_space);
  k(st.night_brightness), k(st.night_from), k(st.night_to);
  k(s.theme.color), k(s.theme.name), k(s.room);
  k(s.timer.on), k(s.stopwatch.on), k(s.grid_count);
  for (auto &title : s.grid_title) k(title);
  const auto slot = [&k](Slot &x) {
    k(x.icon), k(x.label), k(x.centered), k(x.relay), k(x.color_on), k(x.color_off);
  };
  for (auto &x : s.home) slot(x);
  for (auto &page : s.grid)
    for (auto &x : page) slot(x);
  return !k.bad && (!k.loading || k.pos == k.data.size()) && s.grid_count <= MAX_GRID_PAGES;
}

static const char *const KEPT_NAMESPACE = "nspanel";

inline std::string read_kept(const char *key) {
  nvs_handle_t nvs;
  if (nvs_open(KEPT_NAMESPACE, NVS_READONLY, &nvs) != ESP_OK) return "";
  size_t size = 0;
  std::string data;
  if (nvs_get_blob(nvs, key, nullptr, &size) == ESP_OK) {
    data.resize(size);
    if (nvs_get_blob(nvs, key, &data[0], &size) != ESP_OK) data.clear();
  }
  nvs_close(nvs);
  return data;
}

// Written only when it changed: this comes after every config_done, and flash wears.
inline void write_kept(const char *key, const std::string &data) {
  if (read_kept(key) == data) return;
  nvs_handle_t nvs;
  esp_err_t err = nvs_open(KEPT_NAMESPACE, NVS_READWRITE, &nvs);
  if (err == ESP_OK) {
    err = nvs_set_blob(nvs, key, data.data(), data.size());
    if (err == ESP_OK) err = nvs_commit(nvs);
    nvs_close(nvs);
  }
  if (err == ESP_OK) ESP_LOGI("nspanel", "Kept the %s for a start without Home Assistant", key);
  else ESP_LOGW("nspanel", "Could not keep the %s: %s", key, esp_err_to_name(err));
}

inline void keep_config() {
  Kept k;
  keep(k, state());
  write_kept("config", k.data);
}

// First into a copy: data that does not fit must not leave half a configuration.
inline bool load_kept(const std::string &data) {
  auto copy = std::make_unique<State>();
  for (State *to : {copy.get(), &state()}) {
    Kept k;
    k.data = data;
    k.loading = true;
    if (!keep(k, *to)) return false;
  }
  return true;
}

// The time zone comes from Home Assistant too. Without it the clock has the one of the computer that built the firmware.
inline void keep_timezone() {
  const auto &tz = esphome::time::get_global_tz();
  write_kept("timezone", std::string(reinterpret_cast<const char *>(&tz), sizeof(tz)));
}

// At the start, before anything is drawn.
inline void load_kept_config() {
  auto &s = state();
  s.config_kept = s.refreshing = load_kept(read_kept("config"));
  const std::string data = read_kept("timezone");
  esphome::time::ParsedTimezone tz;
  if (data.size() != sizeof(tz)) return;
  memcpy(&tz, data.data(), sizeof(tz));
  esphome::time::set_global_tz(tz);
}

// The time as the clock on home shows it; nothing before the clock is set.
inline std::string time_text(esphome::ESPTime now) {
  return now.is_valid() ? now.strftime(state().settings.time_format) : "";
}

// Every 250 ms. True: the page must be drawn again.
inline bool offline_tick(esphome::ESPTime now) {
  auto &s = state();
  const bool offline = !ha_listens() || s.refreshing;
  const bool hint_over = s.hint && esphome::millis() - s.hint_ms >= 3000;
  if (hint_over) s.hint = false;
  if (offline == s.offline) return hint_over;
  s.offline = offline;
  s.hint = false;
  s.offline_since = offline && now.is_valid() ? now.strftime("%H:%M") : "";
  return true;
}

// Home Assistant connected. What it knew before may have changed meanwhile, so the panel asks for everything again.
inline void ha_connected() {
  auto &s = state();
  if (s.config_done) s.refreshing = true;  // never set without NSPanel Control: then nothing would come
  s.config_done = false;
}

// A tap that needs Home Assistant while it is away: the title says so for 3 s.
inline void show_hint() {
  state().hint = true;
  state().hint_ms = esphome::millis();
}

inline std::string title_or_hint(const std::string &title) {
  const auto &s = state();
  if (!s.hint) return title;
  return "HA offline" + (s.offline_since.empty() ? "" : " · " + s.offline_since);
}

// Another try for a radio that hangs, without a restart of the panel. Not while someone uses the setup hotspot.
inline bool hotspot_in_use() {
  wifi_sta_list_t stations;
  return esp_wifi_ap_get_sta_list(&stations) == ESP_OK && stations.num > 0;
}

// Something on the screen that an automatic TFT update must not interrupt
inline bool screen_in_use() {
  const auto &s = state();
  return s.notify_shown || s.countdown.left > 0 || s.timer.running || s.timer.done || s.stopwatch.running || s.cleaning_left > 0;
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

// The background the display gives a page as it opens (`bgc` in program.nx). Setting it before the page opens, and not
// after, matters: a page whose colour changes is painted again, over what was drawn on it.
inline uint16_t &display_bg() {
  static uint16_t bg = DEFAULT_THEME[THEME_BG];
  return bg;
}

// The background picture of the display (`wall` in program.nx), -1 for none: as told, and as the theme's name asks for.
inline int &display_wall() {
  static int wall = -1;
  return wall;
}

inline int theme_wall() {
  if (!state().tft_current) return -1;  // an older TFT may lack the picture, and the texts would then be lost
  for (size_t i = 0; i < sizeof(BACKGROUNDS) / sizeof(BACKGROUNDS[0]); i++)
    if (state().theme.name == BACKGROUNDS[i]) return i;
  return -1;
}

// The theme has another background than the display: the page must open again.
inline bool background_changed() {
  return display_bg() != state().theme.color[THEME_BG] || display_wall() != theme_wall();
}

inline const WallText *page_text(uint8_t page, const char *name) {
  for (const auto &t : WALL_TEXTS)
    if (t.page == page && strcmp(t.name, name) == 0) return &t;
  return nullptr;
}

// The text of the open page that stands on a background picture; nullptr when that page shows none.
inline const WallText *wall_text(const char *name) {
  if (display_wall() < 0 || !has_wallpaper(state().display_page)) return nullptr;
  return page_text(state().display_page, name);
}

// ---- the commands that wait for the display ----
// Drawing only adds commands here; pump() sends them from an interval, as many as the display has room for. So
// drawing never blocks the main loop. The display keeps commands it has not carried out in a buffer of 1024 bytes and
// loses all of them when that overflows. It answers every finished command, so what is unanswered may still be there.
struct Outbox {
  static constexpr size_t LIMIT = 768;         // bytes; the rest is for commands that ESPHome sends itself
  static constexpr size_t OTHER_COMMAND = 32;  // size taken for one of those
  static constexpr uint32_t QUIET_MS = 500;    // no answer this long: the missing answers are lost
  std::deque<std::string> waiting;
  std::deque<size_t> sizes;  // of the last commands sent, newest first
  size_t open{0}, lost{0};   // sent without an answer; the part of it that never comes
  uint32_t answered_ms{0};
  bool page_opening{false};  // nothing is drawn until the new page reports (page_opened)
  uint8_t page{0};           // the one that opens
  uint32_t page_ms{0};
};

inline Outbox &outbox() {
  static Outbox o;
  return o;
}

inline void send(Nextion *d, const std::string &command) {
  if (d->is_setup() && !d->is_sleeping() && !outbox().page_opening) outbox().waiting.push_back(command);
}

// Every 10 ms.
inline void pump(Nextion *d) {
  auto &o = outbox();
  const uint32_t now = esphome::millis();
  if (o.page_opening && now - o.page_ms > 2000) {  // the page never reported: draw what is there
    o.page_opening = false;
    state().missed_draw = true;
  }
  if (d->is_sleeping()) {
    if (!o.waiting.empty()) state().missed_draw = true;
    o.waiting.clear();
    return;
  }
  // ESPHome counts an answer in its next loop; until then its 4 bytes are in the UART buffer
  const size_t queued = d->queue_size(), answers = d->available() / 4;
  size_t open = queued > answers ? queued - answers : 0;
  if (open < o.open || open == 0) o.answered_ms = now;
  if (now - o.answered_ms > Outbox::QUIET_MS) {
    o.lost = open;
    o.answered_ms = now;
  }
  o.lost = std::min(o.lost, open);  // ESPHome drops lost commands after 8 s
  size_t bytes = 0;
  for (size_t i = 0; i < open - o.lost; i++) bytes += i < o.sizes.size() ? o.sizes[i] : Outbox::OTHER_COMMAND;
  while (!o.waiting.empty()) {
    const size_t size = o.waiting.front().size() + 3;
    if (bytes > 0 && bytes + size > Outbox::LIMIT) break;
    d->send_command(o.waiting.front().c_str());
    o.waiting.pop_front();
    o.sizes.push_front(size);
    if (o.sizes.size() > 100) o.sizes.pop_back();
    bytes += size;
    open++;
  }
  o.open = open;
}

// Forget what was sent, and remember what the page shows right after it loads (its compiled defaults).
inline void clear_cache(int page = -1) {
  outbox().waiting.clear();
  outbox().page_opening = false;
  sent().text.clear();
  sent().value.clear();
  if (page < 0) return;
  for (const auto &c : THEMED_COMPONENTS) {
    if (c.page != page) continue;
    const std::string n(c.name);
    sent().text[n] = c.default_txt;
    sent().value[n + ".bco"] = c.bg == THEME_BG ? display_bg() : c.default_bco;
    sent().value[n + ".pco"] = c.default_pco;
    sent().value[n + ".bco2"] = c.default_bco2;
    sent().value[n + ".pco2"] = c.default_pco2;
    sent().value[n + ".vis"] = 1;
    if (display_wall() >= 0 && has_wallpaper(page)) {  // hidden: nothing stands there yet
      sent().text.erase(n);
      sent().value[n + ".bco"] = display_bg();
    }
  }
  char key[24];
  snprintf(key, sizeof(key), "page%d.bco", page);
  sent().value[key] = display_bg();
}

inline bool changed_value(const std::string &key, uint32_t v) {
  auto &m = sent().value;
  auto it = m.find(key);
  if (it != m.end() && it->second == v) return false;
  m[key] = v;
  return true;
}

// A drawing command.
template<typename... Args> inline void draw(Nextion *d, const char *format, Args... args) {
  char command[256];
  snprintf(command, sizeof(command), format, args...);
  send(d, command);
}

// A text as the display reads it between quotes: a quote in it would end the command.
inline std::string escaped(const std::string &value) {
  std::string out;
  for (char c : value) {
    if (c == '\n') out += "\\r";  // the display's line break
    else if (c == '"' || c == '\\') (out += '\\') += c;
    else if (c != '\r') out += c;
  }
  return out;
}

// At most `max` bytes on the display (txt_maxl of the component), without cutting a character in two.
inline std::string shortened(const std::string &value, size_t max) {
  size_t size = 0, end = 0;  // end: where the text is cut to leave room for the ellipsis of 3 bytes
  for (size_t i = 0; i < value.size(); i++) {
    if ((value[i] & 0xC0) != 0x80 && size + 3 <= max) end = i;
    size += value[i] == '\n' ? 2 : 1;  // the display keeps a line break as two bytes
    if (size > max) return value.substr(0, end) + "…";
  }
  return value;
}

// Draws a text of a page with a background picture: on that picture, or on the colour of its tile.
inline void draw_wall_text(Nextion *d, const WallText &t) {
  const auto on_wall = [](const WallText &x) { return sent().value[std::string(x.name) + ".bco"] == display_bg(); };
  const std::string name(t.name);
  const bool wall = on_wall(t);
  char command[96];
  snprintf(command, sizeof(command), "xstr %u,%u,%u,%u,%u,%u,%u,%u,1,%d,\"", t.x, t.y, t.w, t.h, t.font,
           (unsigned) sent().value[name + ".pco"], wall ? (unsigned) display_wall() : (unsigned) sent().value[name + ".bco"],
           t.xcen, wall ? 0 : 1);
  send(d, command + escaped(sent().text[name]) + "\"");
  if (!wall) return;
  // It also painted the picture over the edge of what stands in front of it
  for (const WallText *o = &t + 1; o < std::end(WALL_TEXTS) && o->page == t.page; o++) {
    if (o->x >= t.x + t.w || t.x >= o->x + o->w || o->y >= t.y + t.h || t.y >= o->y + o->h || !on_wall(*o)) continue;
    const auto it = sent().text.find(o->name);
    if (it != sent().text.end() && !it->second.empty()) return draw_wall_text(d, *o);
  }
}

// Its colour changed; without a text there is nothing to draw.
inline bool recolor_wall_text(Nextion *d, const char *name) {
  const WallText *t = wall_text(name);
  if (t == nullptr) return false;
  const auto it = sent().text.find(name);
  if (it != sent().text.end() && !it->second.empty()) draw_wall_text(d, *t);
  return true;
}

inline void text(Nextion *d, const char *name, const std::string &value) {
  auto &m = sent().text;
  auto it = m.find(name);
  if (it != m.end() && it->second == value) return;
  const bool nothing = it == m.end() && value.empty();
  m[name] = value;
  if (const WallText *t = wall_text(name)) {
    if (!nothing) draw_wall_text(d, *t);
    return;
  }
  send(d, std::string(name) + ".txt=\"" + escaped(value) + "\"");
}

inline void font_color(Nextion *d, const char *name, uint16_t c) {
  if (!changed_value(std::string(name) + ".pco", c) || recolor_wall_text(d, name)) return;
  draw(d, "%s.pco=%u", name, c);
}

inline void pressed_font_color(Nextion *d, const char *name, uint16_t c) {
  if (!changed_value(std::string(name) + ".pco2", c)) return;
  draw(d, "%s.pco2=%u", name, c);
}

inline void bg_color(Nextion *d, const char *name, uint16_t c) {
  if (!changed_value(std::string(name) + ".bco", c) || recolor_wall_text(d, name)) return;
  draw(d, "%s.bco=%u", name, c);
}

inline void pressed_bg_color(Nextion *d, const char *name, uint16_t c) {
  if (!changed_value(std::string(name) + ".bco2", c)) return;
  draw(d, "%s.bco2=%u", name, c);
}

inline void visible(Nextion *d, const char *name, bool show) {
  if (!changed_value(std::string(name) + ".vis", show ? 1 : 0)) return;
  draw(d, "vis %s,%d", name, show ? 1 : 0);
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
  return s.display_page == PAGE_GRID && s.grid_shown == page && s.grid_part == (slot - 1) / TILES;
}

inline bool is_dutch() { return state().settings.language == "nl"; }

// ---- waking ----
// ESPHome drops every command, also "page", until the display has answered that it is awake. So a page that must
// open on a sleeping display waits for that (awake_tick).
inline bool resting();

inline void wake(Nextion *d) {
  if (d->is_sleeping()) d->sleep(false);
  if (resting()) state().woken = true;
  state().touched_ms = esphome::millis();
}

inline void go_page(Nextion *d, uint8_t page) {
  if (d->is_sleeping()) {
    state().pending_page = page;
    return;
  }
  // What was still to be drawn, and what comes until the new page reports, belongs to the old page
  outbox().waiting.clear();
  outbox().page_opening = true;
  outbox().page = page;
  outbox().page_ms = esphome::millis();
  const uint16_t bg = state().theme.color[THEME_BG];
  if (display_bg() != bg && d->send_command_printf("bgc=%u", bg)) display_bg() = bg;
  const int wall = theme_wall();
  if (display_wall() != wall && d->send_command_printf("wall=%d", wall < 0 ? 255 : wall)) display_wall() = wall;
  d->goto_page(PAGE_NAMES[page]);
}

// The display is back at what program.nx sets.
inline void display_restarted() {
  display_bg() = DEFAULT_THEME[THEME_BG];
  display_wall() = -1;
}

// The display reports a page. False: an older one, reported while the next was already on its way; it is gone by now.
// The boot page always counts: the display restarted.
inline bool page_opened(uint8_t page) {
  if (outbox().page_opening && page != outbox().page && page != PAGE_BOOT) return false;
  if (page == PAGE_BOOT) display_restarted();
  if (outbox().page_opening)
    ESP_LOGD("nspanel", "Page %s drawn in %u ms%s%s", PAGE_NAMES[page], (unsigned) (esphome::millis() - outbox().page_ms),
             display_wall() >= 0 && has_wallpaper(page) ? ", background " : "",
             display_wall() >= 0 && has_wallpaper(page) ? BACKGROUNDS[display_wall()] : "");
  clear_cache(page);  // the display redrew the page from its defaults
  state().display_page = page;
  if (page != PAGE_CLOCK && page != PAGE_NOTIFY && page != PAGE_COUNTDOWN && page != PAGE_BOOT) state().last_page = page;
  return true;
}

// ---- shapes ----
// The Discovery display has no rounded components, so tiles, dots, the arc and the bars are drawn with commands
// (firmware ADR 0041). Like texts, a shape is only sent when its look changed (`key`).

constexpr uint16_t mix(uint16_t a, uint16_t b, uint8_t percent_b) {
  const auto part = [&](int shift, int mask) {
    const int x = (a >> shift) & mask, y = (b >> shift) & mask;
    return (x * (100 - percent_b) + y * percent_b + 50) / 100;
  };
  return (uint16_t) (part(11, 31) << 11 | part(5, 63) << 5 | part(0, 31));
}
static_assert(mix(0x0000, 0xFFFF, 100) == 0xFFFF && mix(0x1234, 0xFFFF, 0) == 0x1234, "ends are the colours");
static_assert(mix(0x0000, 0xFFFF, 50) == 0x8410, "half way is grey");

inline uint16_t theme_color(ThemeRole role) { return state().theme.color[role]; }
// A value of Home Assistant, muted while it may be old; and what cannot be used without it, grey as an unavailable tile.
inline uint16_t value_color(uint16_t c) { return state().offline ? theme_color(THEME_MUTED) : c; }
inline uint16_t control_color(uint16_t c, uint16_t bg) { return state().offline ? mix(theme_color(THEME_MUTED), bg, 40) : c; }
inline uint16_t secondary_color() { return mix(theme_color(THEME_TEXT), theme_color(THEME_MUTED), 65); }

constexpr int luma(uint16_t c) { return (c >> 11) * 6 + ((c >> 5) & 63) * 6 + (c & 31) * 2; }  // 0-626

// The text colour on a colour: background or text, whichever differs most from it.
inline uint16_t text_color_on(uint16_t c) {
  return std::abs(luma(theme_color(THEME_BG)) - luma(c)) >= std::abs(luma(theme_color(THEME_TEXT)) - luma(c))
             ? theme_color(THEME_BG) : theme_color(THEME_TEXT);
}
inline uint16_t on_accent_color() { return text_color_on(theme_color(THEME_ACCENT)); }

inline void fill_rounded(Nextion *d, int x, int y, int w, int h, int r, uint16_t c) {
  draw(d, "fill %d,%d,%d,%d,%u", x + r, y, w - 2 * r, h, c);
  draw(d, "fill %d,%d,%d,%d,%u", x, y + r, w, h - 2 * r, c);
  for (int right = 0; right < 2; right++)
    for (int bottom = 0; bottom < 2; bottom++)
      draw(d, "cirs %d,%d,%d,%u", right ? x + w - 1 - r : x + r, bottom ? y + h - 1 - r : y + r, r, c);
}

// A tile. True when it was drawn: what stood on it is gone, so the caller forgets those texts.
inline bool draw_box(Nextion *d, const char *key, int x, int y, int w, int h, int r, uint16_t fill, uint16_t border) {
  if (!changed_value(std::string(key) + ".box", (uint32_t) border << 16 | fill)) return false;
  fill_rounded(d, x, y, w, h, r, border);
  if (border != fill) fill_rounded(d, x + 1, y + 1, w - 2, h - 2, r - 1, fill);
  return true;
}

// Back to the page's background.
inline void wipe(Nextion *d, int x, int y, int w, int h) {
  if (display_wall() >= 0 && has_wallpaper(state().display_page)) draw(d, "picq %d,%d,%d,%d,%d", x, y, w, h, display_wall());
  else draw(d, "fill %d,%d,%d,%d,%u", x, y, w, h, theme_color(THEME_BG));
}

// Takes a tile away; nothing to do when the page just opened.
inline void hide_box(Nextion *d, const char *key, int x, int y, int w, int h) {
  const uint16_t bg = theme_color(THEME_BG);
  auto &m = sent().value;
  const std::string k = std::string(key) + ".box";
  const bool clean = m.find(k) == m.end() && bg == display_bg();
  if (changed_value(k, (uint32_t) bg << 16 | bg) && !clean) wipe(d, x, y, w, h);
}

inline void text_on(Nextion *d, const char *name, const std::string &value, uint16_t color, uint16_t bg, bool redrawn) {
  if (redrawn) sent().text.erase(name);
  bg_color(d, name, bg);
  font_color(d, name, color);
  text(d, name, value);
}

// A ring with an icon in it.
inline void draw_ring(Nextion *d, const char *name, int x, int y, int r, const std::string &icon, uint16_t color) {
  const uint16_t bg = theme_color(THEME_BG);
  const bool redrawn = changed_value("ring.box", color);
  if (redrawn) {
    draw(d, "cirs %d,%d,%d,%u", x, y, r, color);
    draw(d, "cirs %d,%d,%d,%u", x, y, r - 3, bg);
  }
  text_on(d, name, icon, color, bg, redrawn);
}

// A bar of which `part` pixels are filled.
inline void draw_bar(Nextion *d, const char *key, int x, int y, int w, int part, uint16_t color) {
  static const int R = 3;
  part = std::max(0, std::min(part, w));
  if (!changed_value(std::string(key) + ".box", (uint32_t) color << 16 | part)) return;
  const uint16_t track = theme_color(THEME_NAV);
  draw(d, "fill %d,%d,%d,%d,%u", x + part, y, w - part, 2 * R + 1, track);
  draw(d, "cirs %d,%d,%d,%u", x + w, y + R, R, part == w ? color : track);
  draw(d, "cirs %d,%d,%d,%u", x, y + R, R, part > 0 ? color : track);
  if (part == 0) return;
  draw(d, "fill %d,%d,%d,%d,%u", x, y, part, 2 * R + 1, color);
  draw(d, "cirs %d,%d,%d,%u", x + part, y + R, R, color);
}

// ---- the brightness of a light as a bar in its tile (firmware ADR 0051) ----
static const int TILE_R = 9;                   // corners of a tile
static const uint16_t BAR_ON_DARK = 0x7B27;    // 127, 102, 60
static const uint16_t BAR_ON_LIGHT = 0xFE8C;   // 251, 209, 101

// A curtain or screen that is down, on a tile and on the cover page: hangs from the top edge.
inline uint16_t fabric_color() { return mix(theme_color(THEME_TILE), theme_color(THEME_TEXT), 25); }

inline uint16_t dim_bar_color() { return luma(theme_color(THEME_TILE)) > 313 ? BAR_ON_LIGHT : BAR_ON_DARK; }

// Pixels of a tile's height, from its bottom edge; 1% still shows.
constexpr int dim_bar_height(int percent) { return percent <= 0 ? 0 : std::max(4, (TILE_H * percent + 50) / 100); }

// The same for curtains: pixels of a tile's width, from both sides.
constexpr int curtain_width(int percent) { return percent <= 0 ? 0 : std::max(4, (TILE_W * percent + 100) / 200); }

// Fills the rows `from` up to `to` (not included) of a tile inside its border and rounded corners.
inline void fill_tile_rows(Nextion *d, const Point &at, int from, int to, uint16_t c) {
  static const uint8_t INSET[TILE_R - 1] = {6, 4, 3, 2, 1, 1, 0, 0};  // of the outermost row inwards, as cirs draws it
  const int first = at.y + 1, last = at.y + TILE_H - 2;
  const auto inset = [&](int y) {
    const int n = std::min(y - first, last - y);
    return n < TILE_R - 1 ? INSET[n] : 0;
  };
  from = std::max(from, first);
  to = std::min(to, last + 1);
  while (from < to) {
    int end = from + 1;
    while (end < to && inset(end) == inset(from)) end++;
    draw(d, "fill %d,%d,%d,%d,%u", at.x + 1 + inset(from), from, TILE_W - 2 - 2 * inset(from), end - from, c);
    from = end;
  }
}

// The same for the columns `from` up to `to`, counted from the left and from the right edge: curtains.
inline void fill_tile_sides(Nextion *d, const Point &at, int from, int to, uint16_t c) {
  static const uint8_t INSET[TILE_R - 1] = {6, 4, 3, 2, 1, 1, 0, 0};
  const auto inset = [&](int n) { return n < TILE_R ? INSET[n - 1] : 0; };
  from = std::max(from, 1);
  while (from < to) {
    int end = from + 1;
    while (end < to && inset(end) == inset(from)) end++;
    const int y = at.y + 1 + inset(from), h = TILE_H - 2 - 2 * inset(from);
    draw(d, "fill %d,%d,%d,%d,%u", at.x + from, y, end - from, h, c);
    draw(d, "fill %d,%d,%d,%d,%u", at.x + TILE_W - end, y, end - from, h, c);
    from = end;
  }
}

// A text on a tile with curtains of `side` pixels at both sides.
inline void curtain_text(Nextion *d, const char *name, const std::string &value, uint16_t color, uint16_t bg, uint16_t fabric,
                         const Point &at, int side) {
  const WallText *t = page_text(PAGE_GRID, name);
  if (t == nullptr) return;
  const int left = std::max(0, std::min((int) t->w, at.x + side - t->x));
  const int right = std::max(0, std::min((int) t->w, t->x + t->w - (at.x + TILE_W - side)));
  const bool all = left + right >= t->w, both = left + right > 0 && !all;
  char command[96];
  snprintf(command, sizeof(command), "xstr %u,%u,%u,%u,%u,%u,%u,%u,1,%d,\"", t->x, t->y, t->w, t->h, t->font, color,
           all ? fabric : bg, t->xcen, both ? 3 : 1);
  const std::string text = command + escaped(value) + "\"";
  const std::string look = text + std::to_string(left) + "," + std::to_string(right);
  auto &m = sent().text;
  const auto it = m.find(name);
  if (it != m.end() && it->second == look) return;
  const bool nothing = it == m.end() && value.empty();
  m[name] = look;
  if (nothing) return;
  if (both || value.empty()) {  // the old text has to go first
    const int l = std::min(left, (int) t->w), r = all ? 0 : right;
    if (l > 0) draw(d, "fill %u,%u,%d,%u,%u", t->x, t->y, all ? (int) t->w : l, t->h, fabric);
    if (!all) draw(d, "fill %d,%u,%d,%u,%u", t->x + l, t->y, t->w - l - r, t->h, bg);
    if (r > 0) draw(d, "fill %d,%u,%d,%u,%u", t->x + t->w - r, t->y, r, t->h, fabric);
  }
  if (!value.empty()) send(d, text);
}

// A text on a tile, of which the rows from `top` on have the colour `bar` and those above it `bg`. Drawn, never given to its component: that has
// one background, and the display would paint it later, over the bar.
inline void tile_text(Nextion *d, const char *name, const std::string &value, uint16_t color, uint16_t bg, uint16_t bar,
                      int top) {
  const WallText *t = page_text(PAGE_GRID, name);
  if (t == nullptr) return;
  const int above = std::max(0, std::min(top - t->y, (int) t->h));  // rows of the text above the bar
  const bool both = above > 0 && above < t->h;
  const uint16_t back = above > 0 ? bg : bar;
  char command[96];
  snprintf(command, sizeof(command), "xstr %u,%u,%u,%u,%u,%u,%u,%u,1,%d,\"", t->x, t->y, t->w, t->h, t->font, color, back,
           t->xcen, both ? 3 : 1);  // 3: no background
  const std::string text = command + escaped(value) + "\"";
  const std::string look = text + std::to_string(above);
  auto &m = sent().text;
  const auto it = m.find(name);
  if (it != m.end() && it->second == look) return;
  const bool nothing = it == m.end() && value.empty();
  m[name] = look;
  if (nothing) return;
  // Without a background the old text has to go first
  if (above > 0 && (both || value.empty())) draw(d, "fill %u,%u,%u,%d,%u", t->x, t->y, t->w, above, bg);
  if (above < t->h && (both || value.empty()))
    draw(d, "fill %u,%d,%u,%d,%u", t->x, t->y + above, t->w, t->h - above, bar);
  if (!value.empty()) send(d, text);
}

// One tile of the grid page (mockups 2 and 4).
inline void draw_tile(Nextion *d, int n, const Slot &slot) {
  const Point &at = TILE_AT[n - 1];
  char name[8];
  snprintf(name, sizeof(name), "g%d", n);
  if (slot.empty()) {
    hide_box(d, name, at.x, at.y, TILE_W, TILE_H);
    if (changed_value("dt" + std::to_string(n), 0)) draw(d, "dt%d=0", n);
    return;
  }
  // Without Home Assistant only a tile of a relay of the panel works; it then shows that relay
  const bool offline = state().offline;
  const auto &dimming = state().dimming;
  const bool cover = slot.cover >= 0;
  const bool dims = dimming.slot == &slot && (dimming.value > 0 || cover) && !offline;
  const int8_t now = dims ? dimming.value > 0 : !offline ? slot.state : slot.relay > 0 ? state().relay[slot.relay - 1] : -1;
  const bool on = now > 0;
  const uint16_t bg = theme_color(on ? THEME_TILE_PRESSED : THEME_TILE);
  const uint16_t border = theme_color(on ? THEME_ACCENT : THEME_NAV);
  if (changed_value(std::string(name) + ".centered", slot.centered)) sent().value.erase(std::string(name) + ".box");
  const uint16_t bar = cover ? fabric_color() : dim_bar_color();
  uint32_t &shown = sent().value[std::string(name) + ".bar"];  // colour and height
  const bool sides = cover && slot.style == COVER_CURTAIN;
  const uint32_t kind = (uint32_t) bar << 16 | sides << 8;
  if ((shown & ~0xFFu) != kind) sent().value.erase(std::string(name) + ".box");
  const bool redrawn = draw_box(d, name, at.x, at.y, TILE_W, TILE_H, TILE_R, bg, border);
  // The bar: only the rows that change
  const int level = dims ? dimming.value : slot.level();
  const int height = offline || now < 0 ? 0 : sides ? curtain_width(covered(level, slot.style)) : cover ? dim_bar_height(covered(level, slot.style)) : on ? dim_bar_height(level) : 0;
  const int old = redrawn ? 0 : (int) (shown & 0xFF);
  // Curtains close from both sides, a screen hangs from the top, a light fills from the bottom: `top` is where the colours meet
  const uint16_t above = cover ? bar : bg, below = cover ? bg : bar;
  const auto edge = [&](int h) { return cover ? at.y + h : at.y + TILE_H - h; };
  const int top = edge(height), old_top = edge(old);
  if (sides) fill_tile_sides(d, at, std::min(old, height), std::max(old, height), height > old ? bar : bg);
  else if (top > old_top) fill_tile_rows(d, at, old_top, top, above);
  else fill_tile_rows(d, at, top, old_top, below);
  shown = kind | height;
  const uint16_t dimmed = mix(theme_color(THEME_MUTED), bg, 40);  // unavailable
  const uint16_t label = now < 0 ? dimmed : theme_color(THEME_TEXT);
  const uint16_t info = offline && now < 0 ? dimmed
                        : cover && height > 0 ? mix(theme_color(THEME_TEXT), theme_color(THEME_MUTED), 35)
                        : on ? mix(theme_color(THEME_ACCENT), theme_color(THEME_TEXT), height > 0 ? 85 : 50)
                             : theme_color(THEME_MUTED);
  const std::string own = dims ? std::to_string(dimming.value) + "%" : offline && slot.relay > 0 && !slot.info.empty() ? is_dutch() ? on ? "Aan" : "Uit" : on ? "On" : "Off"
                                                                         : slot.info;
  const auto put = [&](char part, const std::string &value, uint16_t color) {
    snprintf(name, sizeof(name), "g%d%c", n, part);
    if (redrawn) sent().text.erase(name);
    if (sides) curtain_text(d, name, value, color, bg, bar, at, height);
    else tile_text(d, name, value, color, above, below, top);
  };
  snprintf(name, sizeof(name), "g%d%c", n, slot.centered ? 'j' : 'i');
  const WallText *place = page_text(PAGE_GRID, name);
  // The accent is hard to see on the bar of a light, and the colour of "off" on a curtain
  const bool reached = height > 0 && place != nullptr && (cover ? !on : top < place->y + place->h);
  put(slot.centered ? 'j' : 'i', slot.icon, now < 0 ? dimmed : reached ? label : on ? slot.color_on : slot.color_off);
  put(slot.centered ? 'm' : 'n', slot.label, label);
  put(slot.centered ? 'k' : 's', own, info);
  // Tells the display what to do with a finger moving up or down on this tile
  snprintf(name, sizeof(name), "dt%d", n);
  const int zone = !slot.slides() ? 0 : DIM_ZONE + 2 * (n - 1);
  if (changed_value(name, zone)) draw(d, "%s=%d", name, zone);
}

// Pages with nothing but data of Home Assistant.
inline bool only_values(uint8_t page) {
  return page == PAGE_ENTITIES || page == PAGE_WEATHER || page == PAGE_UTILITIES || page == PAGE_GRAPH || page == PAGE_MEDIA;
}

// A button that needs Home Assistant.
inline void ha_button(Nextion *d, const char *name, uint16_t color, uint16_t bg) {
  font_color(d, name, control_color(color, bg));
  pressed_font_color(d, name, control_color(color, bg));
}

// Paint the page's background and every component on it in the theme's colours.
inline void apply_theme(Nextion *d, uint8_t page) {
  const auto &t = state().theme;
  char key[24];
  snprintf(key, sizeof(key), "page%d.bco", page);
  if (page < sizeof(PAGE_NAMES) / sizeof(PAGE_NAMES[0]) && changed_value(key, t.color[THEME_BG])) {
    draw(d, "%s.bco=%u", PAGE_NAMES[page], t.color[THEME_BG]);
    // The display paints the page again: the shapes are gone, and texts may be under them
    sent().text.clear();
    auto &m = sent().value;
    for (auto it = m.begin(); it != m.end();) {
      const auto &k = it->first;
      it = k.size() > 4 && k.compare(k.size() - 4, 4, ".box") == 0 ? m.erase(it) : std::next(it);
    }
  }
  for (const auto &c : THEMED_COMPONENTS) {
    if (c.page != page) continue;
    if (c.bg != THEME_NONE) bg_color(d, c.name, t.color[c.bg]);
    uint16_t fg = c.fg == THEME_NONE ? 0 : t.color[c.fg];
    if (c.fg == THEME_TEXT && only_values(page) && !c.pressed && strcmp(c.name, "i_close") != 0) fg = value_color(fg);
    if (c.fg != THEME_NONE) font_color(d, c.name, fg);
    if (c.pressed) {
      pressed_bg_color(d, c.name, t.color[THEME_TILE_PRESSED]);
      if (c.fg != THEME_NONE) pressed_font_color(d, c.name, fg);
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

// Up and down between 0 and `range`, one step each `step`.
constexpr int to_and_fro(int step, int range) {
  if (range <= 0) return 0;
  step %= 2 * range;
  return step > range ? 2 * range - step : step;
}
static_assert(to_and_fro(3, 10) == 3 && to_and_fro(13, 10) == 7 && to_and_fro(20, 10) == 0 && to_and_fro(5, 0) == 0);

// The background picture of the screensaver, -1 for none.
inline int saver_wall(int minute) {
  static const int COUNT = sizeof(BACKGROUNDS) / sizeof(BACKGROUNDS[0]);
  const auto &st = state().settings;
  if (st.saver < SAVER_PICTURES || !state().tft_current) return -1;  // an older TFT may lack the picture
  if (st.saver >= SAVER_PICTURE) return std::min(st.saver - SAVER_PICTURE, COUNT - 1);
  return minute / std::max(1, st.saver_picture_min) % COUNT;
}

inline std::string status_text();

// The screensaver: a large clock that stands somewhere else every minute, so that nothing burns in. Drawn as a whole
// when something changes; the seconds of the cleaning mode apart.
inline void draw_saver(Nextion *d, esphome::ESPTime now) {
  static const int W = 400, LEFT = 4, TIME_H = 110, DATE_H = 28;
  static const int INTER16 = 0, INTER22 = 3, INTER26 = 4, INTER44 = 5, INTER60 = 6, INTER110 = 7, ICONS48 = 10;
  auto &s = state();
  const bool cleaning = s.cleaning_left > 0, valid = now.is_valid();
  const int minute = valid ? now.hour * 60 + now.minute : 0;
  const int wall = cleaning ? -1 : saver_wall(minute);
  const bool weather = !cleaning && wall < 0 && s.settings.saver != SAVER_CLOCK;
  const std::string time = valid ? now.strftime(s.settings.time_format) : "00:00";
  std::string date = valid ? localize(s.settings.date_format, now, s.settings.language) : "";
  if (wall >= 0 && s.temp_out.find_first_not_of(' ') != std::string::npos) date += " · " + s.temp_out;
  const std::string status = weather ? status_text() : "";

  // The pictures are quiet in their upper half only
  const int height = TIME_H + DATE_H + (weather ? 84 : cleaning ? 40 : 0);
  const int top = wall >= 0 ? 4 : 10, bottom = wall >= 0 ? 164 : 310;
  const int x = LEFT + (cleaning ? 20 : to_and_fro(minute * 7, 446 - LEFT - W));
  const int y = top + (cleaning ? 60 : to_and_fro(minute * 11, bottom - top - height));

  const uint16_t bg = theme_color(THEME_BG);
  const uint16_t fg = wall >= 0 ? BACKGROUND_COLORS[wall][0] : theme_color(THEME_TEXT);
  const uint16_t muted = wall >= 0 ? BACKGROUND_COLORS[wall][1] : secondary_color();
  const auto write = [&](int tx, int ty, int w, int h, int font, uint16_t color, int xcen, const std::string &value) {
    if (value.empty()) return;
    draw(d, "xstr %d,%d,%d,%d,%d,%u,%u,%d,1,%d,\"%s\"", tx, ty, w, h, font, color, wall >= 0 ? (unsigned) wall : bg, xcen,
         wall >= 0 ? 0 : 1, escaped(shortened(value, 60)).c_str());
  };
  char look[64];
  snprintf(look, sizeof(look), "%d,%d,%d,%d,%d,%u,%u,%u", x, y, wall, weather, cleaning, bg, fg, muted);
  const std::string drawn = std::string(look) + time + date + (weather ? s.temp_out + s.weather_icon + status : "");
  auto &sent_text = sent().text;
  if (sent_text["saver"] != drawn) {
    sent_text["saver"] = drawn;
    sent_text["saver.left"].clear();
    if (wall >= 0) draw(d, "pic 0,0,%d", wall);
    else draw(d, "fill 0,0,480,320,%u", bg);
    write(x, y, W, TIME_H, time.size() > 5 ? INTER60 : INTER110, fg, 1, time);
    write(x, y + TIME_H, W, DATE_H, INTER22, muted, 1, date);
    if (weather) {
      const auto part = [](char c) { return (c & 0xC0) == 0x80; };  // of a character of more bytes
      const int digits = s.temp_out.size() - std::count_if(s.temp_out.begin(), s.temp_out.end(), part);
      const int left = x + std::max(0, (W - 60 - 21 * digits) / 2);  // about 21 pixels each: icon and text in the middle
      write(left, y + 146, 48, 48, ICONS48, value_color(theme_color(THEME_ACCENT)), 1, s.weather_icon);
      write(left + 60, y + 148, x + W - left - 60, 44, INTER44, value_color(fg), 0, s.temp_out);
      write(x, y + 200, W, 20, INTER16, muted, 1, status);
    }
  }
  if (!cleaning) return;
  char left[40];
  snprintf(left, sizeof(left), is_dutch() ? "Schoonmaken: %u s" : "Cleaning: %u s", s.cleaning_left);
  if (sent_text["saver.left"] == left) return;
  sent_text["saver.left"] = left;
  write(x, y + 146, W, 32, INTER26, muted, 1, left);
}

inline void draw_clock(Nextion *d, esphome::ESPTime now) {
  auto &s = state();
  if (s.display_page == PAGE_CLOCK) return draw_saver(d, now);
  if (s.display_page != PAGE_HOME || !now.is_valid()) return;
  text(d, "t_time", now.strftime(s.settings.time_format));
  text(d, "t_date", localize(s.settings.date_format, now, s.settings.language));
}

// Whether the night brightness applies at this time.
inline bool is_night(const Settings &st, esphome::ESPTime now) {
  if (!now.is_valid() || st.night_from == st.night_to) return false;
  const int minute = now.hour * 60 + now.minute;
  if (st.night_from < st.night_to) return minute >= st.night_from && minute < st.night_to;
  return minute >= st.night_from || minute < st.night_to;  // over midnight
}

// ---- dimming and sleep (firmware ADR 0043) ----
inline bool untouched_for(uint32_t seconds) {
  const auto &s = state();
  return seconds > 0 && s.boot_done && !screen_in_use() && (esphome::millis() - s.touched_ms) / 1000 >= seconds;
}

// Sleep with the backlight on: the clock page. With sleep_brightness 0 the display itself goes off (display_sleep_s).
inline bool asleep() {
  const auto &st = state().settings;
  return st.sleep_brightness > 0 && untouched_for(st.sleep_s);
}

// The clock page belongs on the screen: as screensaver, or asleep with the backlight on.
inline bool resting() { return asleep() || untouched_for(state().settings.saver_s); }

inline uint16_t display_sleep_s() {
  const auto &st = state().settings;
  return st.sleep_brightness > 0 ? 0 : std::min<uint32_t>(st.sleep_s, 65535);
}

// Day or night brightness, lower when nobody touches the screen.
inline int brightness_now(esphome::ESPTime now) {
  const auto &st = state().settings;
  if (asleep()) return st.sleep_brightness;
  const int level = std::max(1, std::min(is_night(st, now) ? st.night_brightness : st.brightness, 100));
  if (untouched_for(st.dim_s)) return std::min(level, st.dim_brightness);
  // Never black here: a touch must show something. A message, e.g. of a smoke alarm, is not dimmed.
  return st.night_now && !state().notify_shown ? std::min(level, std::max(1, st.dim_brightness)) : level;
}

inline int &sent_brightness() {
  static int level = -1;  // the backlight is not part of a page, so not in the page cache
  return level;
}

// Sent only when it changes.
inline void apply_brightness(Nextion *d, esphome::ESPTime now) {
  const int level = brightness_now(now);
  if (level == sent_brightness() || !d->is_setup() || d->is_sleeping()) return;
  sent_brightness() = level;
  d->set_backlight_brightness(level / 100.0f);
}

// ---- the display as a light (firmware ADR 0065) ----
// What the backlight does, 0-100; 0 = off. A display that started is at full brightness.
inline int light_level(Nextion *d) { return d->is_sleeping() ? 0 : sent_brightness() < 0 ? 100 : sent_brightness(); }

// The brightness Home Assistant knows. Turning on without a brightness repeats it, so that is not a new one.
inline int &told_brightness() {
  static int level = 100;
  return level;
}

// The light is set, 0-1: off puts the display to sleep, on is a touch. Returns a new day brightness (1-100), else 0.
inline int light_set(Nextion *d, float value) {
  if (!state().boot_done || !d->is_setup()) return 0;  // also the state the light itself starts with
  if (value <= 0) {
    if (!d->is_sleeping()) d->sleep(true);
    return 0;
  }
  wake(d);
  const int level = std::max(1, std::min((int) std::lround(value * 100), 100));
  return level == told_brightness() ? 0 : level;
}

// Touch is ignored in cleaning mode and while the child lock is on.
inline bool touch_blocked() {
  const auto &s = state();
  return s.cleaning_left > 0 || s.child_lock;
}

// The indoor temperature: from the integration, else of the panel's own sensor.
inline std::string temp_in_text() {
  const auto &s = state();
  const bool own = s.temp_in.empty() || (s.offline && s.temp_in != " ");  // a space: hidden
  if (!own || std::isnan(s.own_temp)) return s.temp_in;
  const auto &st = s.settings;
  return format_number(s.own_temp, st.temp_decimals) + (st.unit_space ? " " : "") + st.temp_unit;
}

// Without a first day the weather page would be empty.
inline bool has_weather() { return !state().weather[0].day.empty(); }

// The page ring: home, its buttons, the grid pages, entity pages, utilities, timer, stopwatch, alarm clocks, media, alarm, then
// the QR code page, each while it is in use. Swiping and the dots in the top bar go through it. Not the weather: that
// opens from its icon on home (firmware ADR 0062).
struct RingEntry {
  uint8_t page;
  uint8_t index;  // grid page (0 = the buttons of page 0), entity page, or Source
  uint8_t part;   // of a grid page: slots 1-6 or the rest
};
static const uint8_t RING_MAX = 1 + 2 * (MAX_GRID_PAGES + 1) + MAX_GRID_PAGES + 6 + MAX_WAKEUPS / WAKEUP_ROWS;

inline bool slots_used(int page, int first, int last) {
  for (int n = first; n <= last; n++) {
    const auto *slot = slot_at(page, n);
    if (slot != nullptr && !slot->empty()) return true;
  }
  return false;
}

inline uint8_t ring_entries(RingEntry *out) {
  auto &s = state();
  uint8_t n = 0;
  out[n++] = {PAGE_HOME, 0, 0};
  for (uint8_t p = 0; p <= s.grid_count; p++) {
    if (p > 0 || slots_used(p, 1, TILES)) out[n++] = {PAGE_GRID, p, 0};
    if (slots_used(p, TILES + 1, 2 * TILES)) out[n++] = {PAGE_GRID, p, 1};
  }
  for (uint8_t i = 1; i <= s.ent_count; i++) out[n++] = {PAGE_ENTITIES, i, 0};
  if (s.utilities_on) out[n++] = {PAGE_UTILITIES, 0, 0};
  if (s.timer.on) out[n++] = {PAGE_TIMER, 0, 0};
  if (s.stopwatch.on) out[n++] = {PAGE_STOPWATCH, 0, 0};
  if (s.wakeups.on)
    for (uint8_t part = 0; part < s.wakeups.parts(); part++) out[n++] = {PAGE_WAKEUPS, part, 0};
  if (!s.media[SOURCE_RING].key.empty()) out[n++] = {PAGE_MEDIA, SOURCE_RING, 0};
  if (s.alarm.defined() && !s.alarm_button) out[n++] = {PAGE_ALARM, 0, 0};
  if (!s.qr_value.empty() && !s.qr_button) out[n++] = {PAGE_QRCODE, 0, 0};
  return n;
}

inline bool ring_shown(const RingEntry &e) {
  const auto &s = state();
  if (e.page != s.display_page) return false;
  switch (e.page) {
    case PAGE_GRID: return e.index == s.grid_shown && e.part == s.grid_part;
    case PAGE_ENTITIES: return e.index == s.ent_shown;
    case PAGE_WAKEUPS: return e.index == s.wakeups.part;
    case PAGE_MEDIA: return e.index == s.media_shown;
    default: return true;
  }
}

// Makes the entry the one its page shows.
inline void ring_select(const RingEntry &e) {
  auto &s = state();
  s.pulled = false;
  if (e.page == PAGE_GRID) { s.grid_shown = e.index; s.grid_part = e.part; }
  if (e.page == PAGE_ENTITIES) s.ent_shown = e.index;
  if (e.page == PAGE_WAKEUPS) s.wakeups.part = e.index;
  if (e.page == PAGE_MEDIA) s.media_shown = e.index;
}

// Lets the climate page show the thermostat: Home Assistant's, else the panel's own. False: there is none.
inline bool select_thermostat() {
  auto &s = state();
  const bool ha = !s.climate[SOURCE_RING].key.empty();
  if (!ha && s.thermostat.relay == 0) return false;
  s.climate_shown = ha ? SOURCE_RING : SOURCE_PANEL;
  return true;
}

// The thermostat and the settings are not in the ring: they lie over another page, and closing them goes back to it.
inline void pull(uint8_t page, uint8_t from) {
  auto &s = state();
  s.pulled = true;
  s.pulled_page = page;
  s.pulled_from = from;
}

// The page to open after sleep: the chosen one, home when that is not in use.
inline uint8_t wake_page() {
  const auto &s = state();
  const int page = s.settings.wake_page;
  if (page == WAKE_LAST) return s.last_page;
  if (page == PAGE_THERMOSTAT && select_thermostat()) {
    pull(page, PAGE_HOME);
    return page;
  }
  if (page == PAGE_WEATHER && has_weather()) return page;
  RingEntry ring[RING_MAX];
  const int total = ring_entries(ring);
  for (int i = 0; i < total; i++) {
    if (ring[i].page != page) continue;
    ring_select(ring[i]);
    return page;
  }
  return PAGE_HOME;
}

// Every 250 ms: to the clock when nobody touches the panel, away from it when wake() ends that.
inline void sleep_tick(Nextion *d) {
  auto &s = state();
  if (!s.boot_done) s.touched_ms = esphome::millis();
  if (outbox().page_opening || s.pending_page >= 0) return;
  if (s.woken) {
    s.woken = false;
    if (s.display_page == PAGE_CLOCK && s.cleaning_left == 0) go_page(d, wake_page());
  } else if (resting() && s.display_page != PAGE_CLOCK) {
    go_page(d, PAGE_CLOCK);
  }
}

inline uint8_t chips_used() {
  const auto &chips = state().chips;
  return state().bluetooth + std::count_if(std::begin(chips), std::end(chips), [](const Chip &c) { return !c.icon.empty(); });
}

inline bool has_top_bar(uint8_t page) {
  return page == PAGE_HOME || page == PAGE_GRID || page == PAGE_THERMOSTAT || page == PAGE_MEDIA ||
         page == PAGE_ENTITIES || page == PAGE_WEATHER || page == PAGE_UTILITIES || page == PAGE_QRCODE ||
         page == PAGE_TIMER || page == PAGE_STOPWATCH || page == PAGE_ALARM ||
         page == PAGE_WAKEUPS || page == PAGE_SETTINGS || page == PAGE_COVER || page == PAGE_ALARM_CODE;
}

// The page dots in the top bar, one for each page in the ring. Many pages: "3/12". An opened page has none.
inline void draw_dots(Nextion *d) {
  static const int CENTER = 225, STEP = 12, Y = 15, MAX_DOTS = 9, WIDTH = 104;
  auto &s = state();
  if (!has_top_bar(s.display_page)) return;
  RingEntry ring[RING_MAX];
  int total = ring_entries(ring);
  int shown = -1;
  for (int i = 0; i < total; i++)
    if (ring_shown(ring[i])) shown = i;
  const int width = total > MAX_DOTS ? 48 : (total - 1) * STEP + 8;
  // No room beside the chips on home, nothing to choose, or not in the ring
  const bool fits = s.display_page != PAGE_HOME || CENTER + width / 2 <= 416 - 32 * chips_used();
  if (!fits || total < 2 || shown < 0) total = 0;
  if (!changed_value("dots.box", total << 8 | (shown & 0xFF))) return;
  const uint16_t bg = theme_color(THEME_BG), off = mix(bg, theme_color(THEME_MUTED), 40);
  const int left = CENTER - WIDTH / 2;
  const int room = s.display_page == PAGE_HOME ? 416 - 32 * chips_used() - left : WIDTH + 2;
  if (room > 0) wipe(d, left, 4, std::min(WIDTH + 2, room), 22);
  if (total > MAX_DOTS) {
    const bool wall = display_wall() >= 0 && has_wallpaper(s.display_page);
    draw(d, "xstr %d,%d,%d,%d,0,%u,%u,1,1,%d,\"%d/%d\"", CENTER - 24, 6, 48, 18, theme_color(THEME_MUTED),
         wall ? (unsigned) display_wall() : (unsigned) bg, wall ? 0 : 1, shown + 1, total);
    return;
  }
  for (int i = 0; i < total; i++)
    draw(d, "cirs %d,%d,3,%u", CENTER - (total - 1) * STEP / 2 + i * STEP, Y, i == shown ? theme_color(THEME_ACCENT) : off);
}

inline void draw_wifi(Nextion *d) {
  auto &s = state();
  if (!has_top_bar(s.display_page)) return;
  font_color(d, "i_wifi", theme_color(s.offline ? THEME_ACCENT : THEME_MUTED));
  text(d, "i_wifi", s.offline ? ICON_WIFI_OFF : ICON_WIFI);
}

inline void draw_top(Nextion *d, const std::string &page_title) {
  const std::string title = title_or_hint(page_title);
  const auto &m = sent().text;
  const auto it = m.find("t_top");
  if (it == m.end() || it->second != title) sent().value.erase("dots.box");  // a long title reaches under them
  font_color(d, "t_top", theme_color(state().hint ? THEME_ACCENT : THEME_MUTED));
  text(d, "t_top", title);
  draw_wifi(d);
  draw_dots(d);
}

// What the tiles on home show (mockup 1): -1 = nothing, 0 = the indoor temperature, 1-5 = a value. In the chosen places,
// else the ones in use one after the other.
inline void home_tiles(int8_t *out) {
  const auto &s = state();
  const std::string temp_in = temp_in_text();
  const auto used = [&](int8_t item) {
    if (item == 0) return !temp_in.empty() && temp_in != " ";  // a space: hidden in Home Assistant
    return item > 0 && item <= HOME_VALUES && !s.values[item - 1].value.empty();
  };
  std::fill_n(out, HOME_TILES, -1);
  int n = 0;
  if (s.placed) {
    for (; n < HOME_TILES; n++)
      if (used(s.places[n])) out[n] = s.places[n];
    return;
  }
  for (int8_t item = 0; item <= HOME_VALUES && n < HOME_TILES; item++)
    if (used(item)) out[n++] = item;
}

inline void draw_home_tiles(Nextion *d) {
  auto &s = state();
  if (s.display_page != PAGE_HOME) return;
  int8_t what[HOME_TILES];
  home_tiles(what);
  const uint16_t bg = theme_color(THEME_TILE);
  char name[8];
  for (int n = 1; n <= HOME_TILES; n++) {
    const Point &at = HOME_TILE_AT[n - 1];
    snprintf(name, sizeof(name), "v%d", n);
    if (what[n - 1] < 0) {
      hide_box(d, name, at.x, at.y, HOME_TILE_W, HOME_TILE_H);
      continue;
    }
    const bool redrawn = draw_box(d, name, at.x, at.y, HOME_TILE_W, HOME_TILE_H, 8, bg, bg);
    const auto *v = what[n - 1] > 0 ? &s.values[what[n - 1] - 1] : nullptr;
    snprintf(name, sizeof(name), "v%dl", n);
    text_on(d, name, v != nullptr ? v->label : is_dutch() ? "Binnen" : "Indoor", theme_color(THEME_MUTED), bg, redrawn);
    snprintf(name, sizeof(name), "v%dt", n);
    text_on(d, name, v != nullptr ? v->value : temp_in_text(),
            v != nullptr && v->color >= 0 ? value_color(v->color)
            : v != nullptr || std::isnan(s.own_temp) ? value_color(theme_color(THEME_TEXT)) : theme_color(THEME_TEXT), bg, redrawn);
  }
}

// The width in pixels of the character at `at`; `next`: where the one after it begins. `widths`: of the font's characters
// from U+0020; `widest`: for all others.
template<size_t N>
int char_width(const std::string &value, size_t at, size_t &next, const uint8_t (&widths)[N], int widest) {
  const uint8_t a = value[at];
  next = at + 1;
  while (next < value.size() && (value[next] & 0xC0) == 0x80) next++;
  const int code = a < 0x80 ? a : next == at + 2 ? (a & 0x1F) << 6 | (value[at + 1] & 0x3F) : 0xFFFF;
  const int n = code - 0x20;
  return n < 0 ? 0 : n < (int) N ? (int) widths[n] : widest;
}

// The start of a text that fits in `width` pixels, with an ellipsis when it is cut.
template<size_t N>
std::string fit_text(const std::string &value, int width, const uint8_t (&widths)[N], int widest, int ellipsis) {
  int used = 0;
  size_t end = 0;  // where it is cut to leave room for the ellipsis
  for (size_t at = 0, next; at < value.size(); at = next) {
    if (used + ellipsis <= width) end = at;
    used += char_width(value, at, next, widths, widest);
    if (used > width) {
      while (end > 0 && value[end - 1] == ' ') end--;
      return value.substr(0, end) + "…";
    }
  }
  return value;
}
inline std::string fit_inter20(const std::string &value, int width) {
  return fit_text(value, width, INTER20_WIDTH, 29, ELLIPSIS_W);
}

inline bool qr_button_shown() { return state().qr_button && !state().qr_value.empty(); }

inline bool alarm_button_shown() { return state().alarm_button && state().alarm.defined(); }

// The page a touched half of the sixth place opens, or PAGE_HOME for none.
inline uint8_t home_button_page(uint8_t component) {
  if (component != HOME_BUTTON_LEFT && component != HOME_BUTTON_RIGHT) return PAGE_HOME;
  const bool qr = qr_button_shown(), alarm = alarm_button_shown();
  if (qr && alarm) return component == HOME_BUTTON_LEFT ? PAGE_ALARM : PAGE_QRCODE;
  return alarm ? PAGE_ALARM : qr ? PAGE_QRCODE : PAGE_HOME;
}

// The buttons that open the alarm and the QR code page (firmware ADR 0049 and 0056): one with its name, or both as an
// icon in half the place. They work without Home Assistant, so only the alarm's state gets grey.
inline void draw_home_buttons(Nextion *d) {
  static const int HALF = 63;
  auto &s = state();
  if (s.display_page != PAGE_HOME) return;
  const bool qr = qr_button_shown(), alarm = alarm_button_shown();
  const uint16_t bg = theme_color(THEME_TILE), border = theme_color(THEME_NAV);
  const std::string qr_icon = s.qr_icon.empty() ? ICON_QRCODE : s.qr_icon;
  const std::string alarm_icon = !s.alarm_icon.empty() ? s.alarm_icon : !s.alarm.icon.empty() ? s.alarm.icon : ICON_SHIELD;
  const uint16_t qr_color = s.qr_color >= 0 ? s.qr_color : theme_color(THEME_TEXT);
  const uint16_t alarm_color = value_color(s.alarm_color >= 0 ? s.alarm_color : s.alarm.color);
  auto &m = sent().value;
  if (qr && alarm) {
    if (m.erase("qr.box") > 0) wipe(d, QR_AT.x, QR_AT.y, HOME_TILE_W, HOME_TILE_H);
    const auto half = [&](const char *key, int x, const std::string &icon, uint16_t color) {
      const bool redrawn = draw_box(d, key, x, QR_AT.y, HALF, HOME_TILE_H, 8, bg, border);
      const std::string look = icon + std::to_string(color);
      auto &old = sent().text[std::string(key) + ".look"];
      if (!redrawn && old == look) return;
      old = look;
      // Font 9: Icons32
      draw(d, "xstr %d,%d,34,34,9,%u,%u,1,1,1,\"%s\"", x + 14, QR_AT.y + 13, color, bg, icon.c_str());
    };
    half("half1", QR_AT.x, alarm_icon, alarm_color);
    half("half2", QR_AT.x + HOME_TILE_W - HALF, qr_icon, qr_color);
    return;
  }
  if (m.erase("half1.box") + m.erase("half2.box") > 0) wipe(d, QR_AT.x, QR_AT.y, HOME_TILE_W, HOME_TILE_H);
  if (!qr && !alarm) {
    hide_box(d, "qr", QR_AT.x, QR_AT.y, HOME_TILE_W, HOME_TILE_H);
    return;
  }
  const bool redrawn = draw_box(d, "qr", QR_AT.x, QR_AT.y, HOME_TILE_W, HOME_TILE_H, 8, bg, border);
  text_on(d, "qr_icon", alarm ? alarm_icon : qr_icon, alarm ? alarm_color : qr_color, bg, redrawn);
  text_on(d, "qr_label", fit_inter20(alarm ? s.alarm_label : s.qr_label, QR_LABEL_W), theme_color(THEME_TEXT), bg, redrawn);
}

// The status icons, from the right without gaps.
inline void draw_chips(Nextion *d) {
  if (state().display_page != PAGE_HOME) return;
  // Painted over, not emptied: the display paints a changed text later, and then over the dots
  const auto hide = [d](const char *name, int place) {
    auto &old = sent().text[name];
    if (old.empty()) return;
    wipe(d, 384 - (place - 1) * 32, 0, 32, 32);
    old.clear();
  };
  char name[16];
  int n = 1;
  hide(state().bluetooth ? "c1" : "i_bt", 1);  // they share the first place
  if (state().bluetooth) {
    font_color(d, "i_bt", theme_color(THEME_MUTED));  // as the Wi-Fi beside it
    text(d, "i_bt", ICON_BLUETOOTH);
    n = 2;
  }
  for (const auto &c : state().chips) {
    if (c.icon.empty()) continue;
    snprintf(name, sizeof(name), "c%d", n++);
    font_color(d, name, value_color(c.color));
    text(d, name, c.icon);
  }
  for (; n <= CHIP_PLACES; n++) {
    snprintf(name, sizeof(name), "c%d", n);
    hide(name, n);
  }
  if (changed_value("chips", chips_used())) sent().value.erase("dots.box");  // they may have stood over the dots
  draw_dots(d);
}

// Every 250 ms: shows the icon while Home Assistant uses the Bluetooth proxy and it scans. Scanning pauses between two
// rounds and while the proxy connects to a device, so the icon stays for 30 s after the last scan.
inline void bluetooth_tick(Nextion *d) {
#ifdef USE_BLUETOOTH_PROXY
  static uint32_t scan_ms = 0;
  static bool scanned = false;
  const auto *tracker = esphome::esp32_ble_tracker::global_esp32_ble_tracker;
  auto *proxy = esphome::bluetooth_proxy::global_bluetooth_proxy;
  if (tracker == nullptr || proxy == nullptr) return;
  if (tracker->get_scanner_state() == esphome::esp32_ble_tracker::ScannerState::RUNNING) {
    scan_ms = esphome::millis();
    scanned = true;
  } else if (esphome::millis() - scan_ms >= 30000) {
    scanned = false;
  }
  const bool active = scanned && proxy->get_api_connection() != nullptr;
  if (active == state().bluetooth) return;
  state().bluetooth = active;
  draw_chips(d);
#endif
}

// Whether a short press on the left (0) or right (1) hardware button switches its relay now.
inline bool button_switches(int i) {
  const auto &st = state().settings;
  return (i == 0 ? st.relay1_local : st.relay2_local) || (state().offline && st.relay_fallback[i]);
}

// The hardware buttons that are on: a line at the bottom, above the button.
inline void draw_bars(Nextion *d) {
  auto &s = state();
  if (s.display_page != PAGE_HOME) return;
  bool on[2];
  // Without Home Assistant: the relay when the button switches it, unless the bar is hidden; else nothing is known
  for (int i = 0; i < 2; i++) on[i] = s.offline ? s.bar[i] >= 0 && button_switches(i) && s.relay[i] : s.bar[i] > 0;
  for (int i = 0; i < 2; i++) {
    const char *name = i == 0 ? "t_hwl" : "t_hwr";
    const uint16_t color = theme_color(on[i] ? THEME_ACCENT : THEME_BG);
    const WallText *t = wall_text(name);
    if (t == nullptr) bg_color(d, name, color);
    else if (!changed_value(std::string(name) + ".bco", color)) continue;
    else if (on[i]) draw(d, "fill %u,%u,%u,%u,%u", t->x, t->y, t->w, t->h, color);
    else wipe(d, t->x, t->y, t->w, t->h);
  }
}

inline std::string mmss(uint32_t seconds) {
  char buf[24];
  if (seconds >= 3600) snprintf(buf, sizeof(buf), "%u:%02u:%02u", (unsigned) (seconds / 3600),
                                (unsigned) (seconds / 60 % 60), (unsigned) (seconds % 60));
  else snprintf(buf, sizeof(buf), "%02u:%02u", (unsigned) (seconds / 60), (unsigned) (seconds % 60));
  return buf;
}

// The status line on home: a hidden countdown, a running kitchen timer or stopwatch, then that Home Assistant is away
// (the Wi-Fi icon says that too), then the integration's own text.
inline std::string status_text() {
  auto &s = state();
  const bool nl = s.settings.language == "nl";
  if (s.countdown.left > 0 && s.countdown.hidden) return s.countdown.title + ": " + std::to_string(s.countdown.left) + " s";
  if (s.timer.running) return (nl ? "Kookwekker " : "Timer ") + mmss(s.timer.left_s);
  if (s.timer.done) return nl ? "Kookwekker: tijd is om" : "Timer: time is up";
  if (s.stopwatch.running) return "Stopwatch " + mmss(s.stopwatch.elapsed_ms() / 1000);
  if (s.offline && ha_listens()) return nl ? "Wacht op NSPanel Control" : "Waiting for NSPanel Control";
  if (s.offline)
    return "Home Assistant offline" + (s.offline_since.empty() ? "" : (nl ? " sinds " : " since ") + s.offline_since);
  return s.status;
}

inline void draw_status(Nextion *d) {
  if (state().display_page == PAGE_HOME) text(d, "t_status", status_text());
}

inline void draw_home(Nextion *d, esphome::ESPTime now) {
  auto &s = state();
  apply_theme(d, PAGE_HOME);
  if (!now.is_valid()) text(d, "t_time", "00:00");  // as compiled into the display
  draw_clock(d, now);
  // Colours first: on a background picture every change draws the text
  font_color(d, "i_weather", value_color(theme_color(THEME_ACCENT)));
  font_color(d, "t_temp_out", value_color(theme_color(THEME_TEXT)));
  font_color(d, "t_date", secondary_color());
  font_color(d, "t_status", secondary_color());
  text(d, "t_temp_out", s.temp_out);
  text(d, "t_status", status_text());
  text(d, "i_weather", s.weather_icon);
  draw_home_tiles(d);
  draw_home_buttons(d);
  draw_top(d, s.room);
  draw_chips(d);
  draw_bars(d);
}

// "Lights · 3 on"
inline void draw_grid_title(Nextion *d) {
  auto &s = state();
  if (s.display_page != PAGE_GRID) return;
  const int p = s.grid_shown;
  std::string title = p > 0 ? s.grid_title[p - 1] : is_dutch() ? "Knoppen" : "Buttons";
  int on = 0;
  for (int n = 1; n <= GRID_SLOTS; n++) {
    const auto *slot = slot_at(p, n);
    if (slot != nullptr && slot->state > 0 && !slot->centered && !slot->empty()) on++;
  }
  if (on > 0 && !s.offline) title += " · " + std::to_string(on) + (is_dutch() ? " aan" : " on");
  draw_top(d, title);
}

inline void draw_grid(Nextion *d) {
  auto &s = state();
  if (s.grid_shown > s.grid_count) s.grid_shown = 1;
  apply_theme(d, PAGE_GRID);
  text(d, "i_close", ICON_CLOSE);  // hidden with a background picture
  static const Slot EMPTY;
  for (int n = 1; n <= TILES; n++) {
    const auto *slot = slot_at(s.grid_shown, s.grid_part * TILES + n);
    draw_tile(d, n, slot != nullptr ? *slot : EMPTY);
  }
  draw_grid_title(d);
}

// A slot changed: its tile, the number that is on in the title, and the ring (a page of buttons may come or go).
inline void draw_slot(Nextion *d, int page, int n) {
  if (slot_visible(page, n)) draw_tile(d, (n - 1) % TILES + 1, *slot_at(page, n));
  if (state().display_page == PAGE_GRID && state().grid_shown == page) draw_grid_title(d);
  else draw_dots(d);
}

// The finger moved a step up or down on a tile. A light from 1%: sliding never turns it off, and sliding down leaves one
// that is off. A curtain or screen follows the finger: down covers more.
inline void dim_step(Nextion *d, int tile, bool up) {
  static const int STEP = 2;
  auto &s = state();
  auto &m = s.dimming;
  const int n = s.grid_part * TILES + tile;
  const auto *slot = slot_at(s.grid_shown, n);
  if (slot == nullptr || slot->empty() || !slot->slides()) return;
  if (m.slot != slot) {
    const auto old = m;
    m = {slot, s.grid_shown, (uint8_t) n, slot->level(), slot->level(), 0};
    if (old.slot != nullptr) draw_slot(d, old.page, old.n);
  }
  m.ms = esphome::millis();
  if (slot->cover >= 0) m.value = std::max(0, std::min(100, m.value + (up == (slot->style != COVER_AWNING) ? STEP : -STEP)));
  else if (up) m.value = std::min(100, m.value + STEP);
  else if (m.value > 0) m.value = std::max(1, m.value - STEP);
  m.stale = true;
}

// Every 10 ms: shows the chosen brightness once the display has taken what was drawn before. A fast finger so skips
// steps, and the bar does not lag behind it.
inline void dim_draw(Nextion *d) {
  auto &m = state().dimming;
  if (!m.stale || !outbox().waiting.empty()) return;
  m.stale = false;
  if (m.slot != nullptr) draw_slot(d, m.page, m.n);
}

// Every 250 ms. True: Home Assistant has to hear the new brightness or position. A position only once the finger rests:
// a motor would start again for every step.
inline bool dim_tick(Nextion *d) {
  auto &m = state().dimming;
  if (m.slot == nullptr) return false;
  if (m.value != m.sent) {
    if (m.slot->cover >= 0 && esphome::millis() - m.ms < Dimming::REST_MS) return false;
    m.sent = m.value;
    return true;
  }
  if (esphome::millis() - m.ms < Dimming::KEEP_MS) return false;
  m.slot = nullptr;
  draw_slot(d, m.page, m.n);
  return false;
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
  font_color(d, icon, value_color(r.color));
  text(d, name, r.name);
  text(d, value, r.value);
}

inline void draw_entities(Nextion *d) {
  auto &s = state();
  if (s.ent_shown < 1 || s.ent_shown > s.ent_count) s.ent_shown = 1;
  apply_theme(d, PAGE_ENTITIES);
  draw_top(d, s.ent_title[s.ent_shown - 1]);
  for (int n = 1; n <= ENTITY_ROWS; n++) draw_entity_row(d, n);
}

// ---- weather page (firmware ADR 0061) ----
// An icon in its colours: a glyph for each colour, on top of each other. Any other icon has one colour.
// Drawn, never given to its component: that has one colour.
inline void draw_weather_icon(Nextion *d, const WeatherPlace &at, const std::string &icon) {
  static const int ICONS48 = 10;
  const uint16_t bg = theme_color(THEME_BG);
  std::vector<std::string> commands;
  const auto layer = [&](int font, uint16_t color, const char *glyph) {
    char command[96];
    snprintf(command, sizeof(command), "xstr %u,%u,%u,%u,%d,%u,%u,1,1,3,\"%s\"", at.x, at.y, at.w, at.h, font,  // 3: no background
             value_color(color), bg, glyph);
    commands.push_back(command);
  };
  for (const auto &l : WEATHER_LAYERS)
    if (icon == l.icon) layer(at.font, WEATHER_COLORS[l.color][luma(bg) > 313], l.glyph);
  if (commands.empty() && !icon.empty()) layer(ICONS48, theme_color(THEME_ACCENT), escaped(shortened(icon, 4)).c_str());
  std::string look;
  for (const auto &c : commands) look += c;
  auto &m = sent().text;
  const auto it = m.find(at.name);
  if (it != m.end() && it->second == look) return;
  if (it != m.end() && !it->second.empty()) wipe(d, at.x, at.y, at.w, at.h);
  m[at.name] = look;
  for (const auto &c : commands) send(d, c);
}

// Without `weather_now` (an older integration): what home and the first day have.
inline void draw_weather_now(Nextion *d) {
  auto &s = state();
  if (s.display_page != PAGE_WEATHER) return;
  WeatherNow now = s.weather_now;
  if (now.empty()) {
    const auto &today = s.weather[0];
    now.icon = s.weather_icon;
    now.temp = s.temp_out;
    now.range = today.high.empty() || today.low.empty() ? today.high + today.low : today.high + " / " + today.low;
  }
  draw_weather_icon(d, WEATHER_PLACES[0], now.icon);
  text(d, "t_state", now.state);
  text(d, "t_source", now.source);
  text(d, "t_now", now.temp);
  text(d, "t_range", now.range);
}

inline void draw_weather_day(Nextion *d, int n) {
  auto &s = state();
  if (s.display_page != PAGE_WEATHER || n < 1 || n > WEATHER_DAYS) return;
  const auto &w = s.weather[n - 1];
  draw_weather_icon(d, WEATHER_PLACES[n], w.icon);
  char name[6];
  const char *parts[4] = {"d", "h", "l", "p"};
  const std::string *values[4] = {&w.day, &w.high, &w.low, &w.extra};
  for (int i = 0; i < 4; i++) {
    snprintf(name, sizeof(name), "w%d%s", n, parts[i]);
    text(d, name, *values[i]);
  }
  if (n == 1) draw_weather_now(d);
}

inline void draw_weather(Nextion *d) {
  apply_theme(d, PAGE_WEATHER);
  draw_top(d, is_dutch() ? "Weer" : "Weather");
  const uint16_t line = theme_color(THEME_NAV);
  if (changed_value("line.box", line)) draw(d, "fill 12,145,426,1,%u", line);
  for (int n = 1; n <= WEATHER_DAYS; n++) draw_weather_day(d, n);
}

inline void draw_clock_page(Nextion *d, esphome::ESPTime now) {
  apply_theme(d, PAGE_CLOCK);
  draw_saver(d, now);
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
  ha_button(d, icon, s.theme.color[b.active ? THEME_ACCENT : THEME_TEXT], s.theme.color[THEME_TILE]);
  font_color(d, label, control_color(s.theme.color[THEME_MUTED], s.theme.color[THEME_TILE]));
}

inline void draw_detail_slider(Nextion *d) {
  auto &s = state();
  if (s.display_page != PAGE_DETAILS) return;
  const int value = s.details.slider;
  const bool used = value >= 0;
  visible(d, "m_dslide", used);
  text(d, "t_dsl", used ? s.details.slider_label : "");
  font_color(d, "t_dsv", value_color(s.theme.color[THEME_TEXT]));
  text(d, "t_dsv", used ? std::to_string(value) + "%" : "");
  if (used) draw_bar(d, "slider", 124, 249, 240, value * 12 / 5, control_color(theme_color(THEME_ACCENT), theme_color(THEME_BG)));
  else hide_box(d, "slider", 121, 249, 247, 7);
  text(d, "t_dminus", used && s.details.dim ? ICON_MINUS : "");
  text(d, "t_dplus", used && s.details.dim ? ICON_PLUS : "");
}

inline void draw_details(Nextion *d) {
  auto &s = state();
  if (s.display_page != PAGE_DETAILS) return;
  apply_theme(d, PAGE_DETAILS);
  text(d, "t_dtitle", title_or_hint(s.details.title));
  text(d, "i_dicon", s.details.icon);
  font_color(d, "i_dicon", value_color(s.details.color));
  font_color(d, "t_dstate", value_color(s.theme.color[THEME_TEXT]));
  text(d, "t_dstate", s.details.state);
  text(d, "t_dinfo", s.details.info);
  for (int n = 1; n <= DETAIL_BUTTONS; n++) draw_detail_button(d, n);
  draw_detail_slider(d);
}

// ---- dimming with the hardware buttons (firmware ADR 0060) ----
inline bool buttons_dim(Nextion *d) {
  const auto &s = state();
  return s.display_page == PAGE_DETAILS && !outbox().page_opening && s.details.dim && s.details.slider >= 0 && !s.offline &&
         !d->is_sleeping() && !touch_blocked();
}

// To the next multiple of `step`, from 1 to 100: lowering never turns a light off, raising turns on one that is off.
inline void slider_step(Nextion *d, bool up, int step) {
  auto &s = state();
  const int old = s.details.slider;
  if (old == 0 && !up) return;
  const int value = up ? std::min(100, (old / step + 1) * step) : std::max(1, (old - 1) / step * step);
  if (value == old) return;  // at the end; a stuck button does not count as use
  auto &b = s.buttons;
  if (!b.chosen) b.sent = old, b.from_ha = Buttons::NOTHING;
  b.chosen = true;
  s.details.slider = value;
  b.step_ms = s.touched_ms = esphome::millis();
  draw_detail_slider(d);
}

// True: this press changes the slider.
inline bool button_down(Nextion *d, bool right) {
  auto &s = state();
  auto &b = s.buttons;
  b.down[right] = true;
  b.down_ms[right] = esphome::millis();
  b.dims[right] = buttons_dim(d);
  b.waits[right] = !b.dims[right];
  if (!b.dims[right]) return false;
  s.touched_ms = esphome::millis();
  slider_step(d, right, Buttons::PRESS_STEP);
  return true;
}

inline void button_up(bool right) { state().buttons.down[right] = state().buttons.waits[right] = false; }

// Once per press, while the button is still held: Home Assistant may open the light. Not over something that asks for
// attention, nor where the buttons set the time (ADR 0044).
inline bool button_held(Nextion *d, bool right, uint32_t long_press_ms) {
  auto &s = state();
  auto &b = s.buttons;
  if (!b.waits[right] || esphome::millis() - b.down_ms[right] <= long_press_ms) return false;
  b.waits[right] = false;
  if (s.offline || touch_blocked() || s.notify_shown || s.timer.done || s.display_page == PAGE_COUNTDOWN) return false;
  return d->is_sleeping() || (s.display_page != PAGE_TIMER && s.display_page != PAGE_STOPWATCH &&
                              s.display_page != PAGE_WAKEUP && s.display_page != PAGE_WAKEUP_OPT);
}

// A value of Home Assistant. An older one does not make the slider jump back while the buttons are used.
inline void set_slider(Nextion *d, int value) {
  auto &s = state();
  value = std::max(-1, std::min(value, 100));
  if (s.buttons.chosen && value >= 0) {
    s.buttons.from_ha = value;
  } else {
    s.buttons.chosen = false;
    s.details.slider = value;
  }
  draw_detail_slider(d);
}

// Every 250 ms. True: Home Assistant has to hear the new value.
inline bool buttons_tick(Nextion *d) {
  auto &s = state();
  auto &b = s.buttons;
  const uint32_t now = esphome::millis();
  if (buttons_dim(d)) {
    for (const bool right : {false, true})
      if (b.down[right] && b.dims[right] && now - b.down_ms[right] >= Buttons::REPEAT_AFTER_MS) slider_step(d, right, Buttons::HOLD_STEP);
  }
  const bool idle = s.details.idle_s > 0 && esphome::millis() - s.touched_ms >= (uint32_t) s.details.idle_s * 1000;
  if (s.display_page == PAGE_DETAILS && !outbox().page_opening && s.details.dim && (s.offline || idle)) {
    s.details.dim = false;
    go_page(d, PAGE_HOME);
  }
  if (!b.chosen) return false;
  if (s.offline) {
    b.chosen = false;
    return false;
  }
  if (b.sent != s.details.slider) {
    b.sent = s.details.slider;
    return true;
  }
  if (now - b.step_ms < Buttons::KEEP_MS) return false;
  b.chosen = false;
  if (b.from_ha != Buttons::NOTHING) s.details.slider = b.from_ha;
  draw_detail_slider(d);
  return false;
}

// `details_dim`: the hardware buttons change the slider of the open details page.
inline void start_dim(Nextion *d, int idle_s) {
  auto &s = state();
  s.details.dim = true;
  s.details.idle_s = std::max(0, std::min(idle_s, 3600));
  wake(d);
  // The screensaver came between details_show and this
  if ((outbox().page_opening ? outbox().page : s.display_page) == PAGE_CLOCK) go_page(d, PAGE_DETAILS);
  draw_detail_slider(d);
}

// ---- QR code page ----
inline void draw_qrcode(Nextion *d) {
  auto &s = state();
  if (s.display_page != PAGE_QRCODE) return;
  apply_theme(d, PAGE_QRCODE);
  draw_top(d, s.qr_title);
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

// The page to go back to when the last message is closed.
inline uint8_t page_after_notify() {
  auto &s = state();
  const uint8_t page = s.page_before_notify;
  return page == PAGE_NOTIFY || (page == PAGE_BOOT && s.boot_done) ? PAGE_HOME : page;
}

// Line breaks between words, in Inter19: the display itself breaks a line in the middle of a word.
inline std::string wrap_inter19(std::string value, int width) {
  int used = 0, word = 0;  // pixels of the line, and of what comes after its last space
  size_t space = std::string::npos;
  for (size_t at = 0, next; at < value.size(); at = next) {
    const int w = char_width(value, at, next, INTER19_WIDTH, 28);
    if (value[at] == '\n') {
      used = word = 0;
      space = std::string::npos;
      continue;
    }
    used += w;
    word += w;
    if (value[at] == ' ') {
      space = at;
      word = 0;
    } else if (used > width) {
      if (space != std::string::npos) value[space] = '\n';
      used = space != std::string::npos ? word : w;  // a word wider than a line: the display breaks it
      word = used;
      space = std::string::npos;
    }
  }
  return value;
}

inline bool notify_has_action() {
  const auto &m = state().messages;
  return !m.empty() && !m.front().action.empty();
}

// The look of a level (firmware ADR 0063).
struct MessageLook {
  const char *icon, *label;
  uint16_t color;
};
inline MessageLook message_look(const std::string &level) {
  const bool nl = is_dutch(), light = luma(theme_color(THEME_BG)) > 313;
  if (level == "alarm") return {ICON_SIREN, "Alarm", (uint16_t) (light ? 0xB123 : 0xFACA)};
  if (level == "warning") return {ICON_WARNING, nl ? "Waarschuwing" : "Warning", theme_color(THEME_ACCENT)};
  if (level == "doorbell") return {ICON_DOORBELL, nl ? "Deurbel" : "Doorbell", theme_color(THEME_ACCENT)};
  return {ICON_MESSAGE, nl ? "Melding" : "Message", (uint16_t) (light ? 0x2B17 : 0x8DBE)};
}

// Seconds as "45 s", "2:05 min" or, from an hour, "75 min".
inline std::string time_left_text(uint32_t s) {
  if (s < 60) return std::to_string(s) + " s";
  if (s >= 3600) return std::to_string(s / 60) + " min";
  char out[12];
  snprintf(out, sizeof(out), "%u:%02u min", (unsigned) (s / 60), (unsigned) (s % 60));
  return out;
}

// How long the message still stays: at the top right behind the time it came, and as a bar over the buttons; every second.
inline void draw_notify_left(Nextion *d) {
  static const int X = 15, Y = 234, W = 418;
  const auto &s = state();
  if (s.display_page != PAGE_NOTIFY || s.messages.empty()) return;
  const auto &msg = s.messages.front();
  if (msg.timeout_s <= 0) {
    text(d, "t_ntime", msg.time);
    return hide_box(d, "nleft", X - 3, Y, W + 7, 7);
  }
  const uint32_t total = msg.timeout_s * 1000u;
  const uint32_t gone = msg.seq == s.shown_seq ? std::min(total, esphome::millis() - s.shown_ms) : 0;
  text(d, "t_ntime", (msg.time.empty() ? "" : msg.time + " · ") + time_left_text((total - gone + 999) / 1000));
  draw_bar(d, "nleft", X, Y, W, (uint64_t) W * (total - gone) / total, message_look(msg.level).color);
}

// OK, and beside it the action of the message.
inline void draw_notify_buttons(Nextion *d, const Message &msg, uint16_t color) {
  static const int X = 12, Y = 250, W = 424, H = 58, GAP = 8;
  const bool action = !msg.action.empty();
  const uint16_t tile = theme_color(THEME_TILE), text = theme_color(THEME_TEXT);
  const uint16_t ok_bg = msg.level == "alarm" && !action ? color : tile;
  const uint16_t action_bg = state().offline ? tile : color;
  const std::string look = msg.action + "|" + std::to_string(ok_bg) + "|" + std::to_string(action_bg) + "|" + std::to_string(text);
  if (sent().text["nbuttons.look"] != look) sent().value.erase("nbuttons.box");
  sent().text["nbuttons.look"] = look;
  if (!changed_value("nbuttons.box", 1)) return;
  const int w = action ? (W - GAP) / 2 : W;
  if (action) wipe(d, X + w - 12, Y, GAP + 24, H);  // the wide button of the message before shows between them
  const auto button = [&](int x, uint16_t bg, uint16_t fg, const std::string &label) {
    fill_rounded(d, x, Y, w, H, 11, bg);
    send(d, "xstr " + std::to_string(x + 6) + "," + std::to_string(Y + 16) + "," + std::to_string(w - 12) + ",26,2," +  // 2: Inter20
                std::to_string(fg) + "," + std::to_string(bg) + ",1,1,1,\"" + escaped(fit_inter20(label, w - 12)) + "\"");
  };
  button(X, ok_bg, ok_bg == tile ? text : text_color_on(ok_bg), "OK");
  if (action) button(X + w + GAP, action_bg, control_color(text_color_on(action_bg), action_bg), msg.action);
}

inline void draw_notify(Nextion *d) {
  auto &s = state();
  if (s.display_page != PAGE_NOTIFY || s.messages.empty()) return;
  const auto &msg = s.messages.front();
  const auto look = message_look(msg.level);
  text(d, "t_nkind", title_or_hint(look.label));
  font_color(d, "t_nkind", theme_color(s.hint ? THEME_ACCENT : THEME_MUTED));
  text(d, "t_ncount", s.messages.size() > 1 ? "1/" + std::to_string(s.messages.size()) : "");
  draw_ring(d, "i_nlevel", 54, 90, 42, look.icon, look.color);
  text(d, "t_ntitle", fit_text(msg.title, NOTIFY_W, INTER26_WIDTH, 38, ELLIPSIS26_W));
  bg_color(d, "t_ntext", theme_color(THEME_BG));
  font_color(d, "t_ntext", secondary_color());
  text(d, "t_ntext", shortened(wrap_inter19(msg.text, NOTIFY_W), 255));  // its txt_maxl
  draw_notify_left(d);
  draw_notify_buttons(d, msg, look.color);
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
  font_color(d, name, value_color(u.color));
  snprintf(name, sizeof(name), "u%df", n);
  text(d, name, u.flow > 0 ? ICON_FLOW_IN : u.flow < 0 ? ICON_FLOW_OUT : "");
  font_color(d, name, u.flow != 0 ? value_color(s.theme.color[THEME_ACCENT]) : s.theme.color[THEME_MUTED]);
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
  draw_top(d, s.utilities_title);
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
  font_color(d, "i_gicon", value_color(g.color));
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
  draw(d, "g_wave.pco0=%u", value_color(s.theme.color[THEME_ACCENT]));
  draw(d, "g_wave.gdc=%u", s.theme.color[THEME_NAV]);
  draw(d, "cle %u,0", GRAPH_WAVE);
  for (uint8_t p : s.graph.points) {
    draw(d, "add %u,0,%u", GRAPH_WAVE, p * (GRAPH_H - 1) / 255);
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


inline void draw_climate(Nextion *d);
inline void draw_media(Nextion *d);
inline void draw_wakeups(Nextion *d);

// Moves dir (+1/-1) through the ring. Returns true when the page was redrawn in place (no page change on the
// display, so the caller reports the new page itself).
inline bool ring_go(Nextion *d, int dir) {
  auto &s = state();
  RingEntry ring[RING_MAX];
  const int total = ring_entries(ring);
  int pos = dir > 0 ? -1 : total;  // from elsewhere: the first or the last
  for (int i = 0; i < total; i++)
    if (ring_shown(ring[i])) pos = i;
  const int next = ((pos + dir) % total + total) % total;
  ESP_LOGI("nspanel", "Swipe: page %d of %d%s", next + 1, total, total == 1 ? "; Home Assistant sent no other pages" : "");
  const auto &e = ring[next];
  ring_select(e);
  if (e.page == s.display_page) {
    if (e.page == PAGE_GRID) draw_grid(d);
    else if (e.page == PAGE_ENTITIES) draw_entities(d);
    else if (e.page == PAGE_WAKEUPS) draw_wakeups(d);
    return true;
  }
  go_page(d, e.page);
  return false;
}

// ---- settings ----

enum Setting : uint8_t { SET_BRIGHTNESS, SET_DIMMED, SET_ASLEEP, SET_SOUND, SET_DIM_S, SET_HOME_S, SET_SLEEP_S, SET_WAKE_PAGE };

// The next value of a setting: percentages in steps of 5, times over a list of usual ones.
inline int next_percent(int value, bool more, int low) {
  return std::max(low, std::min(100, more ? value / 5 * 5 + 5 : (value + 4) / 5 * 5 - 5));
}
inline int next_seconds(int value, bool more) {
  static const int USUAL[] = {0, 10, 15, 30, 60, 120, 300, 600, 900, 1800, 3600};  // 0 = never
  int result = more ? std::max(value, 3600) : 0;
  for (const int usual : USUAL) {
    if (more && usual > value) return usual;
    if (!more && usual < value) result = usual;
  }
  return result;
}

inline void draw_settings(Nextion *d, bool sound) {
  const auto &s = state();
  if (s.display_page != PAGE_SETTINGS) return;
  const auto &c = s.settings;
  const bool nl = is_dutch();
  apply_theme(d, PAGE_SETTINGS);
  draw_top(d, std::string(nl ? "Instellingen" : "Settings") + " · " + FIRMWARE_VERSION);
  const auto percent = [](int value) { return std::to_string(value) + "%"; };
  const auto time = [nl](int value) {
    return value == 0 ? std::string(nl ? "Nooit" : "Never") : value < 60 || value % 60 ? std::to_string(value) + " s"
                                                                              : std::to_string(value / 60) + " min";
  };
  std::string wake = nl ? "Laatste" : "Last page";
  switch (c.wake_page) {
    case PAGE_HOME: wake = "Home"; break;
    case PAGE_GRID: wake = nl ? "Knoppen" : "Buttons"; break;
    case PAGE_ENTITIES: wake = nl ? "Waarden" : "Entities"; break;
    case PAGE_WEATHER: wake = nl ? "Weer" : "Weather"; break;
    case PAGE_UTILITIES: wake = nl ? "Energie" : "Utilities"; break;
    case PAGE_THERMOSTAT: wake = nl ? "Klimaat" : "Climate"; break;
    case PAGE_MEDIA: wake = "Media"; break;
  }
  const std::string cells[SETTING_CELLS][2] = {
      {nl ? "Helderheid" : "Brightness", percent(c.brightness)},
      {nl ? "Helderheid gedimd" : "Brightness dimmed", percent(c.dim_brightness)},
      {nl ? "Helderheid in slaap" : "Brightness asleep",
       c.sleep_brightness == 0 ? (nl ? "Uit" : "Off") : percent(c.sleep_brightness)},
      {nl ? "Geluid bij melding" : "Notification sound", sound ? (nl ? "Aan" : "On") : (nl ? "Uit" : "Off")},
      {nl ? "Dimmen na" : "Dim after", time(c.dim_s)},
      {nl ? "Terug naar home na" : "Back to home after", time(c.home_after_s)},
      {nl ? "Slapen na" : "Sleep after", time(c.sleep_s)},
      {nl ? "Pagina na slaap" : "Page after sleep", wake}};
  for (int n = 0; n < SETTING_CELLS; n++) {
    text(d, ("t_nl" + std::to_string(n)).c_str(), cells[n][0]);
    text(d, ("t_nv" + std::to_string(n)).c_str(), cells[n][1]);
  }
}

// ---- kitchen timer ----

inline void draw_timer(Nextion *d) {
  auto &s = state();
  if (s.display_page != PAGE_TIMER) return;
  const auto &t = s.timer;
  const bool nl = s.settings.language == "nl";
  apply_theme(d, PAGE_TIMER);
  draw_top(d, t.done      ? (nl ? "Tijd is om" : "Time is up")
              : t.running ? (nl ? "Kookwekker loopt" : "Timer running")
                          : (nl ? "Kookwekker" : "Timer"));
  const auto two = [](uint32_t number) {
    char out[4];
    snprintf(out, sizeof(out), "%02u", (unsigned) (number % 100));
    return std::string(out);
  };
  const struct { const char *name; uint32_t value, size; } wheels[] = {
      {"t_th", t.left_s / 3600, 24}, {"t_tm", t.left_s / 60 % 60, 60}, {"t_ts", t.left_s % 60, 60}};
  const bool still = !t.running && !t.done;  // only then the finger turns them
  for (const auto &wheel : wheels) {
    const std::string name = wheel.name;
    text(d, (name + "0").c_str(), still ? two((wheel.value + wheel.size - 1) % wheel.size) : "");
    text(d, wheel.name, two(wheel.value));
    text(d, (name + "2").c_str(), still ? two((wheel.value + 1) % wheel.size) : "");
    font_color(d, wheel.name, t.done ? s.theme.color[THEME_ACCENT] : s.theme.color[THEME_TEXT]);
  }
  text(d, "b_tstart", t.running ? ICON_PAUSE : ICON_PLAY);
}

// ---- stopwatch ----

inline void draw_stopwatch_time(Nextion *d) {
  if (state().display_page != PAGE_STOPWATCH) return;
  const auto &w = state().stopwatch;
  const uint32_t ms = w.elapsed_ms();
  char hundredths[4];
  snprintf(hundredths, sizeof(hundredths), "%c%02u", state().settings.decimal_separator == "," ? ',' : '.', (unsigned) (ms / 10 % 100));
  text(d, "t_stime", mmss(ms / 1000));
  text(d, "t_shund", hundredths);
}

inline void draw_stopwatch(Nextion *d) {
  auto &s = state();
  if (s.display_page != PAGE_STOPWATCH) return;
  const auto &w = s.stopwatch;
  const bool nl = s.settings.language == "nl";
  apply_theme(d, PAGE_STOPWATCH);
  draw_top(d, "Stopwatch");
  draw_stopwatch_time(d);
  text(d, "t_sstate", w.running ? (nl ? "Loopt" : "Running") : w.before_ms > 0 ? (nl ? "Gestopt" : "Stopped") : "");
  text(d, "b_sstart", w.running ? ICON_PAUSE : ICON_PLAY);
}

// ---- alarm clocks (firmware ADR 0045) ----

// A button that can be on, in the colours of a tile.
inline void draw_choice(Nextion *d, const char *name, const std::string &label, bool on, bool needs_ha = false) {
  const uint16_t bg = theme_color(on ? THEME_TILE_PRESSED : THEME_TILE), c = theme_color(on ? THEME_ACCENT : THEME_TEXT);
  bg_color(d, name, bg);
  pressed_bg_color(d, name, theme_color(THEME_TILE_PRESSED));
  if (needs_ha) {
    ha_button(d, name, c, bg);
  } else {
    font_color(d, name, c);
    pressed_font_color(d, name, c);
  }
  text(d, name, label);
}

inline void draw_wakeups(Nextion *d) {
  auto &s = state();
  if (s.display_page != PAGE_WAKEUPS) return;
  auto &w = s.wakeups;
  const bool nl = is_dutch();
  w.part = std::min<int>(w.part, w.parts() - 1);
  apply_theme(d, PAGE_WAKEUPS);
  draw_top(d, nl ? "Wekkers" : "Alarm clocks");
  char name[8];
  for (int n = 1; n <= WAKEUP_ROWS; n++) {
    const size_t i = w.part * WAKEUP_ROWS + n - 1;
    const bool used = i < w.list.size();
    for (char part : {'b', 't', 'n', 'd'}) {
      snprintf(name, sizeof(name), "w%d%c", n, part);
      visible(d, name, used);
    }
    snprintf(name, sizeof(name), "b_w%d", n);
    visible(d, name, used);
    if (!used) continue;
    const auto &c = w.list[i];
    draw_choice(d, name, c.enabled ? (nl ? "Aan" : "On") : (nl ? "Uit" : "Off"), c.enabled && !s.offline, true);
    const uint16_t color = value_color(theme_color(c.enabled ? THEME_TEXT : THEME_MUTED));
    snprintf(name, sizeof(name), "w%dt", n);
    text_on(d, name, c.time(), color, theme_color(THEME_TILE), false);
    snprintf(name, sizeof(name), "w%dn", n);
    text_on(d, name, c.name, color, theme_color(THEME_TILE), false);
    snprintf(name, sizeof(name), "w%dd", n);
    text(d, name, c.info);
  }
  ha_button(d, "b_wnew", theme_color(THEME_TEXT), theme_color(THEME_TILE));
  text(d, "b_wnew", nl ? "Nieuwe wekker" : "New alarm clock");
  visible(d, "b_wnew", w.list.size() < MAX_WAKEUPS);
}

inline void draw_wakeup(Nextion *d) {
  auto &s = state();
  if (s.display_page != PAGE_WAKEUP) return;
  const auto &w = s.wakeups;
  const auto &c = w.edit;
  const bool nl = is_dutch();
  apply_theme(d, PAGE_WAKEUP);
  text(d, "t_wtitle", s.hint ? title_or_hint("") : !c.id.empty() ? c.name : nl ? "Nieuwe wekker" : "New alarm clock");
  font_color(d, "t_wtitle", theme_color(s.hint ? THEME_ACCENT : THEME_MUTED));
  for (int step = -1; step <= 1; step++) {
    Wakeup beside = c;
    beside.turn_hour(step);
    beside.turn_minute(step);
    const std::string suffix = step < 0 ? "0" : step > 0 ? "2" : "";
    text(d, ("t_wh" + suffix).c_str(), beside.time().substr(0, 2));
    text(d, ("t_wm" + suffix).c_str(), beside.time().substr(3));
  }
  draw_choice(d, "b_won", c.enabled ? (nl ? "Aan" : "On") : (nl ? "Uit" : "Off"), c.enabled);
  draw_choice(d, "b_wonce", nl ? "Eenmalig" : "Once", c.once);
  static const char *const DAYS[2][7] = {{"Mo", "Tu", "We", "Th", "Fr", "Sa", "Su"}, {"ma", "di", "wo", "do", "vr", "za", "zo"}};
  char name[8];
  for (int n = 0; n < 7; n++) {
    snprintf(name, sizeof(name), "b_wd%d", n);
    draw_choice(d, name, DAYS[nl][n], !c.once && c.days >> n & 1);
  }
  static const char *const PARTS[2][3] = {{"Light", "Music", "Curtains"}, {"Licht", "Muziek", "Gordijnen"}};
  for (int n = 0; n < 3; n++) {
    snprintf(name, sizeof(name), "b_wo%d", n);
    ha_button(d, name, theme_color(THEME_TEXT), theme_color(THEME_TILE));
    text(d, name, PARTS[nl][n]);
    visible(d, name, w.has >> n & 1);
  }
  text(d, "b_wcancel", nl ? "Annuleren" : "Cancel");
  const uint16_t save = theme_color(s.offline ? THEME_TILE : THEME_ACCENT);
  bg_color(d, "b_wsave", save);
  pressed_bg_color(d, "b_wsave", theme_color(THEME_TILE_PRESSED));
  font_color(d, "b_wsave", control_color(on_accent_color(), save));
  pressed_font_color(d, "b_wsave", control_color(theme_color(THEME_ACCENT), save));
  text(d, "b_wsave", nl ? "Opslaan" : "Save");
}

inline void draw_wakeup_options(Nextion *d) {
  auto &s = state();
  if (s.display_page != PAGE_WAKEUP_OPT) return;
  apply_theme(d, PAGE_WAKEUP_OPT);
  text(d, "t_otitle", title_or_hint(s.wakeups.option_title));
  char name[8];
  for (int n = 1; n <= WAKEUP_OPTIONS; n++) {
    const auto &o = s.wakeups.options[n - 1];
    snprintf(name, sizeof(name), "o%db", n);
    visible(d, name, !o.label.empty());
    snprintf(name, sizeof(name), "o%dl", n);
    visible(d, name, !o.label.empty());
    text(d, name, o.label);
    snprintf(name, sizeof(name), "o%dv", n);
    visible(d, name, !o.label.empty());
    text_on(d, name, o.value, control_color(theme_color(o.active ? THEME_ACCENT : THEME_TEXT), theme_color(THEME_TILE)),
            theme_color(THEME_TILE), false);
  }
}

inline std::string quoted(std::string v) {  // for a text inside a command
  std::replace(v.begin(), v.end(), '"', '\'');
  return v;
}

// ---- alarm (mockup 10, firmware ADR 0053) ----
// The modes in use, in the integration's order.
inline uint8_t alarm_modes(const AlarmMode **out) {
  uint8_t n = 0;
  for (const auto &m : state().alarm.modes)
    if (!m.key.empty()) out[n++] = &m;
  return n;
}

// The mode at a touched zone of the bar, or null.
inline const AlarmMode *alarm_mode_for(uint8_t component) {
  const AlarmMode *modes[ALARM_MODES];
  const int n = alarm_modes(modes);
  if (n == 0 || component < MODE_ZONE || component >= MODE_ZONE + MODE_ZONES) return nullptr;
  return modes[(component - MODE_ZONE) * n / MODE_ZONES];
}

inline const char *alarm_mode_icon(const std::string &key) {
  return key == "disarm" ? ICON_SHIELD_OFF : key == "arm_away" ? ICON_LOCK : key == "arm_home" ? ICON_HOME
         : key == "arm_night" ? ICON_NIGHT : key == "arm_vacation" ? ICON_AIRPLANE : ICON_SHIELD;
}

// The page to open for the alarm: the keypad at once when only one thing can be wanted, such as disarming a burglar alarm.
inline uint8_t alarm_page() {
  auto &a = state().alarm;
  if (!a.code_required || a.ok.empty()) return PAGE_ALARM;
  a.chosen = a.ok;
  return PAGE_ALARM_CODE;
}

inline void Alarm::tap(uint8_t component) {
  static const uint8_t DIGITS[] = {ALARM_KEY_0, ALARM_KEY_1, ALARM_KEY_2, ALARM_KEY_3, ALARM_KEY_4,
                                   ALARM_KEY_5, ALARM_KEY_6, ALARM_KEY_7, ALARM_KEY_8, ALARM_KEY_9};
  error.clear();
  if (component == ALARM_KEY_DEL && !code.empty()) code.pop_back();
  for (int digit = 0; digit < 10; digit++)
    if (component == DIGITS[digit] && code.size() < ALARM_CODE_MAX) code += (char) ('0' + digit);
}

inline void draw_alarm_info(Nextion *d, const char *name, const std::string &info) {
  const auto &a = state().alarm;
  text(d, name, a.error.empty() ? info : a.error);
  font_color(d, name, a.error.empty() ? secondary_color() : COLOR_ALARM);
}

// The bar with the modes: an icon over a label, the one that is on in the state's colour.
inline void draw_alarm_modes(Nextion *d) {
  static const int X = 12, Y = 184, W = 432, H = 116;
  const auto &a = state().alarm;
  const AlarmMode *modes[ALARM_MODES];
  const int count = alarm_modes(modes);
  const uint16_t tile = theme_color(THEME_TILE), normal = control_color(theme_color(THEME_TEXT), tile), on = value_color(a.color);
  if (count == 0) return hide_box(d, "modes", X, Y, W, H);
  std::string look = a.active + "|" + std::to_string(on) + "|" + std::to_string(normal);
  for (int n = 0; n < count; n++) look += "|" + modes[n]->key + "=" + modes[n]->label;
  if (sent().text["modes.look"] != look) sent().value.erase("modes.box");
  sent().text["modes.look"] = look;
  if (!draw_box(d, "modes", X, Y, W, H, 14, tile, tile)) return;
  const int w = (W - 8) / count;
  for (int n = 0; n < count; n++) {
    const bool active = modes[n]->key == a.active;
    const int x = X + 4 + n * w;
    const uint16_t bg = active ? on : tile, color = active ? text_color_on(bg) : normal;
    if (active) fill_rounded(d, x, Y + 4, w, H - 8, 11, bg);
    // Fonts 9, 1 and 0: Icons32, Inter19 and Inter16
    draw(d, "xstr %d,%d,34,34,9,%u,%u,1,1,1,\"%s\"", x + w / 2 - 17, Y + 22, color, bg, alarm_mode_icon(modes[n]->key));
    draw(d, "xstr %d,%d,%d,24,%d,%u,%u,1,1,1,\"%s\"", x + 2, Y + 68, w - 4, count > 3 ? 0 : 1, color, bg,
         quoted(modes[n]->label).c_str());
  }
}

// The digits typed as filled dots, after them the open places of a code of 4.
inline void draw_alarm_dots(Nextion *d) {
  static const int X = 19, Y = 181, R = 7, STEP = 24;
  const int typed = state().alarm.code.size(), places = std::max(4, typed);
  const uint16_t color = theme_color(THEME_TEXT);
  if (!changed_value("code.box", (uint32_t) color << 16 | typed)) return;
  if (places < ALARM_CODE_MAX) wipe(d, X - R + places * STEP, Y - R, (ALARM_CODE_MAX - places) * STEP, 2 * R + 1);
  for (int n = 0; n < places; n++) {
    const int x = X + n * STEP;
    draw(d, "cirs %d,%d,%d,%u", x, Y, R, n < typed ? color : theme_color(THEME_MUTED));
    if (n >= typed) draw(d, "cirs %d,%d,%d,%u", x, Y, R - 2, theme_color(THEME_BG));
  }
}

// The keypad for the chosen mode.
inline void draw_alarm_code(Nextion *d) {
  auto &s = state();
  const auto &a = s.alarm;
  apply_theme(d, PAGE_ALARM_CODE);
  draw_top(d, a.title);
  std::string label;
  for (const auto &m : a.modes)
    if (m.key == a.chosen) label = m.label;
  draw_ring(d, "i_cmode", 40, 64, 26, alarm_mode_icon(a.chosen), value_color(a.color));
  text(d, "t_cmode", label.empty() ? a.state : label);
  font_color(d, "t_cmode", value_color(theme_color(THEME_TEXT)));
  draw_alarm_info(d, "t_cinfo", is_dutch() ? "Voer de code in" : "Enter the code");
  draw_alarm_dots(d);
  const uint16_t tile = theme_color(THEME_TILE);
  bool redrawn = draw_box(d, "back", 12, 252, 228, 56, 25, tile, tile);
  text_on(d, "i_cback", ICON_PREV, theme_color(THEME_TEXT), tile, redrawn);
  static const char *const KEYS[] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "del", "0", "ok"};
  for (int n = 0; n < 12; n++) {
    const bool del = n == 9, ok = n == 11;
    const std::string name = std::string("t_k") + KEYS[n], box = std::string("key") + KEYS[n];
    const uint16_t bg = del ? theme_color(THEME_BG) : ok && !s.offline ? theme_color(THEME_ACCENT) : tile;
    redrawn = !del && draw_box(d, box.c_str(), 250 + n % 3 * 66, 52 + n / 3 * 64, 58, 56, 25, bg, bg);
    text_on(d, name.c_str(), del ? ICON_BACKSPACE : ok ? ICON_CHECK : KEYS[n],
            control_color(del ? theme_color(THEME_MUTED) : ok ? on_accent_color() : theme_color(THEME_TEXT), bg), bg, redrawn);
  }
}

inline void draw_alarm(Nextion *d) {
  auto &s = state();
  if (s.display_page == PAGE_ALARM_CODE) return draw_alarm_code(d);
  if (s.display_page != PAGE_ALARM) return;
  const auto &a = s.alarm;
  apply_theme(d, PAGE_ALARM);
  draw_top(d, a.title);
  draw_ring(d, "i_astate", 56, 104, 40, a.icon.empty() ? ICON_SHIELD : a.icon, value_color(a.color));
  text(d, "t_astate", a.state);
  font_color(d, "t_astate", value_color(theme_color(THEME_TEXT)));
  draw_alarm_info(d, "t_ainfo", a.info);
  draw_alarm_modes(d);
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

// ---- climate page (mockup 3) ----
// The arc of the target: 270 degrees of circles from bottom left to bottom right. Only the part that changed is drawn.
inline void draw_arc(Nextion *d, int part, uint16_t on) {  // part: 0-200, -1 = no target
  static const int X = 118, Y = 169, R = 90, WIDTH_R = 7, STEPS = 200, OVERLAP = 12;
  auto &m = sent().value;
  if (changed_value("arc.on", on)) m.erase("arc.box");  // another colour: all of it again
  const auto it = m.find("arc.box");
  const int before = it == m.end() ? STEPS + 1 : (int) it->second - 1;  // STEPS + 1: nothing there yet
  if (!changed_value("arc.box", part + 1)) return;
  const auto dot = [&](int i, uint16_t c) {
    const float a = (135.0f + 1.35f * i) * (float) M_PI / 180.0f;
    draw(d, "cirs %d,%d,%d,%u", (int) lroundf(X + R * cosf(a)), (int) lroundf(Y + R * sinf(a)), WIDTH_R, c);
  };
  const uint16_t off = theme_color(THEME_NAV);
  if (before > part)
    for (int i = std::min(before, STEPS); i > part; i--) dot(i, off);
  const int from = before > STEPS ? 0 : before > part ? part - OVERLAP : before;
  for (int i = std::max(0, from); i <= part; i++) dot(i, on);
}

inline void draw_climate(Nextion *d) {
  auto &s = state();
  if (s.display_page != PAGE_THERMOSTAT) return;
  const auto &c = s.climate[s.climate_shown];
  const bool nl = is_dutch(), has_target = !std::isnan(c.target) && c.high > c.low;
  const bool away = s.offline && s.climate_shown != SOURCE_PANEL;  // the thermostat on the panel works on its own
  apply_theme(d, PAGE_THERMOSTAT);
  draw_top(d, c.title);
  draw_arc(d, !has_target ? -1 : std::max(0, std::min(200, (int) lroundf((c.target - c.low) * 200 / (c.high - c.low)))),
           theme_color(away ? THEME_MUTED : THEME_ACCENT));
  text(d, "t_hlabel", nl ? "Ingesteld" : "Target");
  text(d, "t_hset", has_target ? format_number(c.target, c.step < 1 ? 1 : 0) + "°" : "-");
  text(d, "t_hnow", c.current.empty() ? "" : (nl ? "Nu " : "Now ") + c.current);
  font_color(d, "t_hnow", secondary_color());
  const uint16_t tile = theme_color(THEME_TILE), nav = theme_color(THEME_NAV), dimmed = mix(theme_color(THEME_MUTED), tile, 40);
  font_color(d, "t_hset", theme_color(away ? THEME_MUTED : THEME_TEXT));
  bool redrawn = draw_box(d, "minus", 236, 75, 99, 56, 9, tile, nav);
  text_on(d, "t_hminus", ICON_MINUS, away ? dimmed : theme_color(THEME_TEXT), tile, redrawn);
  redrawn = draw_box(d, "plus", 345, 75, 99, 56, 9, tile, nav);
  text_on(d, "t_hplus", ICON_PLUS, away ? dimmed : theme_color(THEME_TEXT), tile, redrawn);
  // The mode buttons
  static const int X = 236, Y = 143, W = 208, H = 48;
  int modes = 0;
  std::string look = std::to_string(c.active) + (away ? "-" : "");
  while (modes < CLIMATE_MODES && !c.modes[modes].empty()) look += "|" + c.modes[modes++];
  if (modes == 0) {
    hide_box(d, "modes", X, Y, W, H);
  } else {
    auto &m = sent().value;
    if (sent().text["modes.look"] != look) m.erase("modes.box");
    sent().text["modes.look"] = look;
    if (draw_box(d, "modes", X, Y, W, H, 9, tile, tile)) {
      const int w = (W - 8) / modes;
      for (int n = 0; n < modes; n++) {
        const bool active = c.active == n + 1;
        const int x = X + 4 + n * w;
        const uint16_t bg = !active ? tile : away ? nav : theme_color(THEME_ACCENT);
        if (active) fill_rounded(d, x, Y + 4, w, H - 8, 7, bg);
        // Fonts 2 and 1: Inter20 (bold) and Inter19
        draw(d, "xstr %d,%d,%d,%d,%d,%u,%u,1,1,1,\"%s\"", x + 3, Y + 12, w - 6, 24, active ? 2 : 1,
             away ? dimmed : active ? on_accent_color() : secondary_color(), bg, quoted(c.modes[n]).c_str());
      }
    }
  }
  char name[8];
  for (int n = 1; n <= CLIMATE_ROWS; n++) {
    snprintf(name, sizeof(name), "t_hr%dl", n);
    text(d, name, c.rows[n - 1][0]);
    font_color(d, name, secondary_color());
    snprintf(name, sizeof(name), "t_hr%dv", n);
    text(d, name, c.rows[n - 1][1]);
    // On the page of the panel's own thermostat only the outdoor temperature is of Home Assistant
    font_color(d, name, away || (s.offline && n == 2) ? theme_color(THEME_MUTED) : theme_color(THEME_TEXT));
  }
}

// Mode (1-4) for a touched zone, 0 if there is none.
inline uint8_t climate_mode_for(uint8_t component_id) {
  const auto &c = state().climate[state().climate_shown];
  int modes = 0;
  while (modes < CLIMATE_MODES && !c.modes[modes].empty()) modes++;
  if (modes == 0 || component_id < MODE_ZONE || component_id >= MODE_ZONE + MODE_ZONES) return 0;
  return (component_id - MODE_ZONE) * modes / MODE_ZONES + 1;
}

// Where Home Assistant's data goes: to the page opened from a tile, or to the one in the ring. Both can have the same
// entity: then to the one the user looks at, and share_source gives the other one the same.
inline bool opened_shown();

template<typename T> inline T *source_for(T *all, const std::string &key, bool show) {
  if (show) return &all[SOURCE_OPENED];
  const bool opened = !key.empty() && all[SOURCE_OPENED].key == key;
  return &all[opened && (opened_shown() || all[SOURCE_RING].key != key) ? SOURCE_OPENED : SOURCE_RING];
}

template<typename T> inline void share_source(T *all, const T *from) {
  T *other = from == &all[SOURCE_RING] ? &all[SOURCE_OPENED] : &all[SOURCE_RING];
  if (!from->key.empty() && other->key == from->key) *other = *from;
}

// ---- media page (mockup 5) ----
static const uint16_t COLOR_ART = 0x7D7C;  // light blue

inline std::string m_ss(uint32_t seconds) {
  char buf[12];
  snprintf(buf, sizeof(buf), "%u:%02u", (unsigned) (seconds / 60), (unsigned) (seconds % 60));
  return seconds >= 3600 ? mmss(seconds) : std::string(buf);
}

inline void draw_media_position(Nextion *d) {
  auto &s = state();
  if (s.display_page != PAGE_MEDIA) return;
  const auto &m = s.media[s.media_shown];
  static const int X = 20, Y = 183, W = 420;
  if (m.duration == 0) {
    hide_box(d, "progress", X - 3, Y, W + 7, 7);
    text(d, "t_mpos", "");
    text(d, "t_mlen", "");
    return;
  }
  draw_bar(d, "progress", X, Y, W, (int) ((uint64_t) std::min(m.position, m.duration) * W / m.duration),
           value_color(theme_color(THEME_ACCENT)));
  text(d, "t_mpos", m_ss(m.position));
  text(d, "t_mlen", m_ss(m.duration));
}

inline void draw_round_button(Nextion *d, const char *name, const char *icon, int x, int r, uint16_t bg, uint16_t border,
                              uint16_t color) {
  static const int Y = 275;
  const bool redrawn = changed_value(std::string(name) + ".box", (uint32_t) border << 16 | bg);
  if (redrawn) {
    draw(d, "cirs %d,%d,%d,%u", x, Y, r, border);
    if (border != bg) draw(d, "cirs %d,%d,%d,%u", x, Y, r - 1, bg);
  }
  text_on(d, name, icon, color, bg, redrawn);
}

inline void draw_media(Nextion *d) {
  auto &s = state();
  if (s.display_page != PAGE_MEDIA) return;
  const auto &m = s.media[s.media_shown];
  apply_theme(d, PAGE_MEDIA);
  draw_top(d, m.title);
  const uint16_t nav = theme_color(THEME_NAV), tile = theme_color(THEME_TILE), accent = theme_color(THEME_ACCENT);
  const bool redrawn = draw_box(d, "art", 18, 35, 112, 112, 8, nav, nav);
  text_on(d, "i_mart", ICON_MUSIC, value_color(COLOR_ART), nav, redrawn);
  text(d, "t_msource", m.source);
  text(d, "t_mtitle", m.track);
  text(d, "t_martist", m.artist);
  font_color(d, "t_martist", value_color(secondary_color()));
  draw_media_position(d);
  const uint16_t key = control_color(theme_color(THEME_TEXT), tile), play = s.offline ? tile : accent;
  draw_round_button(d, "i_mprev", ICON_SKIP_PREV, 42, 26, tile, nav, key);
  draw_round_button(d, "i_mplay", m.playing ? ICON_PAUSE : ICON_PLAY, 110, 30, play, s.offline ? nav : accent,
                    control_color(on_accent_color(), play));
  draw_round_button(d, "i_mnext", ICON_SKIP_NEXT, 178, 26, tile, nav, key);
  const bool volume = m.volume >= 0;
  text(d, "i_mvol", volume ? ICON_VOLUME : "");
  text(d, "t_mvol", volume ? std::to_string(m.volume) : "");
  if (volume) draw_bar(d, "volume", 247, 272, 160, m.volume * 8 / 5, control_color(secondary_color(), theme_color(THEME_BG)));
  else hide_box(d, "volume", 244, 272, 167, 7);
}

// ---- cover page: a window with its curtain or screen, and three buttons (firmware ADR 0052) ----
// Fabric and glass from `from` to `to` pixels: down from the top for a screen, inwards from both sides for a curtain.
inline void fill_window(Nextion *d, bool sides, int from, int to, uint16_t color) {
  if (from >= to) return;
  if (!sides) return draw(d, "fill %d,%d,%d,%d,%u", COVER_X, COVER_Y + from, COVER_W, to - from, color);
  draw(d, "fill %d,%d,%d,%d,%u", COVER_X + from, COVER_Y, to - from, COVER_H, color);
  draw(d, "fill %d,%d,%d,%d,%u", COVER_X + COVER_W - to, COVER_Y, to - from, COVER_H, color);
}

inline void draw_window(Nextion *d, const Cover &c) {
  static const int HEM = 4, FOLD = 10, BUNCH = 14, BAR = 4;  // BUNCH: an open curtain hangs beside the glass
  const bool sides = c.style == COVER_CURTAIN;
  const uint16_t frame = mix(theme_color(THEME_NAV), theme_color(THEME_TEXT), 15);
  const bool known = c.shown() >= 0;  // else an empty window in grey: neither open nor closed
  const uint16_t glass = known ? mix(value_color(COLOR_ART), theme_color(THEME_BG), 45) : theme_color(THEME_TILE);
  const uint16_t fabric = fabric_color(), fold = mix(fabric, theme_color(THEME_TEXT), 15);
  const uint16_t hem = mix(fabric, theme_color(THEME_TEXT), 50);
  auto &m = sent().value;
  if (changed_value("window.glass", (uint32_t) glass << 16 | c.style)) m.erase("window.box");
  if (draw_box(d, "window", COVER_X - 6, COVER_Y - 6, COVER_W + 12, COVER_H + 12, 6, frame, frame)) m.erase("window.part");
  const int size = sides ? COVER_W / 2 : COVER_H, least = sides ? BUNCH : HEM;
  const int part = known ? least + (size - least) * covered(c.shown(), c.style) / 100 : 0;
  const auto it = m.find("window.part");
  const int before = it == m.end() ? -1 : (int) it->second;
  if (!changed_value("window.part", part)) return;
  // The glass that came free, with the bars of the window in it
  const int to = before < 0 ? size : before;
  if (to > part) {
    fill_window(d, sides, part, to, glass);
    const int x = sides ? COVER_X + part : COVER_X, w = sides ? COVER_W - 2 * part : COVER_W;
    const int y = sides ? COVER_Y : COVER_Y + part, end = COVER_Y + (sides ? COVER_H : to);
    const int middle = COVER_Y + COVER_H / 2 - BAR / 2;
    if (w > 0) draw(d, "fill %d,%d,%d,%d,%u", COVER_X + COVER_W / 2 - BAR / 2, y, BAR, end - y, frame);
    const int top = std::max(middle, y), bottom = std::min(middle + BAR, end);
    if (w > 0 && top < bottom) draw(d, "fill %d,%d,%d,%d,%u", x, top, w, bottom - top, frame);
  }
  if (!known) return;
  // The fabric that came, over the old hem
  const int from = before < 0 ? 0 : before - HEM;
  if (part - HEM > from) {
    fill_window(d, sides, from, part - HEM, fabric);
    if (sides)
      for (int x = from / (2 * FOLD) * 2 * FOLD; x < part - HEM; x += 2 * FOLD)
        fill_window(d, sides, std::max(from, x), std::min(part - HEM, x + FOLD / 2), fold);
  }
  fill_window(d, sides, part - HEM, part, hem);
}

// What the upper (0), middle and lower button do: 1 open, 2 stop, 3 close.
inline uint8_t cover_button(int n) { return state().cover.style == COVER_AWNING ? 3 - n : n + 1; }
inline bool cover_can(int n) { return state().cover.buttons >> (cover_button(n) - 1) & 1; }

inline void draw_cover(Nextion *d) {
  auto &s = state();
  if (s.display_page != PAGE_COVER) return;
  const auto &c = s.cover;
  const bool nl = is_dutch(), sides = c.style == COVER_CURTAIN, awning = c.style == COVER_AWNING;
  apply_theme(d, PAGE_COVER);
  draw_top(d, c.title);
  // Tells the display how the finger moves it
  if (changed_value("cside", sides)) draw(d, "cside=%d", sides);
  draw_window(d, c);
  font_color(d, "t_cpos", value_color(theme_color(THEME_TEXT)));
  text(d, "t_cpos", c.shown() < 0 ? "" : std::to_string(c.shown()) + "%");
  text(d, "t_cstate", c.state);
  // The upper button always takes the fabric away: it opens a curtain or screen, and closes an awning
  const char *const labels[] = {awning ? nl ? "Oprollen" : "Retract" : "Open", "Stop",
                                awning ? nl ? "Uitrollen" : "Extend" : nl ? "Dicht" : "Close"};
  const char *const icons[] = {sides ? ICON_APART : ICON_UP, ICON_STOP, sides ? ICON_TOGETHER : ICON_DOWN};
  char name[8];
  for (int n = 0; n < 3; n++) {
    static const int X = 248, W = 196, H = 60;
    const int y = 104 + n * 66;
    snprintf(name, sizeof(name), "c%d", n);
    const bool used = cover_can(n), lit = used && c.active == cover_button(n) && !s.offline;
    const uint16_t bg = !used ? theme_color(THEME_BG) : theme_color(lit ? THEME_TILE_PRESSED : THEME_TILE);
    bool redrawn = false;
    if (used) redrawn = draw_box(d, name, X, y, W, H, 9, bg, theme_color(lit ? THEME_ACCENT : THEME_NAV));
    else hide_box(d, name, X, y, W, H);
    snprintf(name, sizeof(name), "i_c%d", n);
    text_on(d, name, used ? icons[n] : "", control_color(theme_color(lit ? THEME_ACCENT : THEME_TEXT), bg), bg, redrawn);
    snprintf(name, sizeof(name), "t_c%d", n);
    text_on(d, name, used ? labels[n] : "", control_color(theme_color(THEME_TEXT), bg), bg, redrawn);
  }
}

// The finger is on the window, in this zone.
inline void cover_slide(uint8_t zone) {
  auto &c = state().cover;
  if (!c.slide || state().offline) return;
  c.chosen = covered(zone * 100 / (COVER_ZONES - 1), c.style);
  c.held = c.stale = true;
  c.ms = esphome::millis();
}

// Every 10 ms: as dim_draw, once the display has taken what was drawn before.
inline void cover_draw(Nextion *d) {
  auto &c = state().cover;
  if (!c.stale || !outbox().waiting.empty()) return;
  c.stale = false;
  draw_cover(d);
}

// Every 250 ms: back to what Home Assistant says, some time after the finger has left.
inline void cover_tick() {
  auto &s = state();
  auto &c = s.cover;
  if (s.display_page != PAGE_COVER) c.held = false;
  if (c.chosen < 0 || c.held || esphome::millis() - c.ms < Cover::KEEP_MS) return;
  c.chosen = -1;
  c.stale = true;
}

// A climate, media or cover page opened from a tile (not the one in the ring) is shown.
inline bool opened_shown() {
  const auto &s = state();
  return (s.display_page == PAGE_THERMOSTAT && s.climate_shown == SOURCE_OPENED) ||
         (s.display_page == PAGE_MEDIA && s.media_shown == SOURCE_OPENED) || s.display_page == PAGE_COVER;
}

inline void open_source(Nextion *d, uint8_t page) {
  auto &s = state();
  const bool was_open = opened_shown();
  s.pulled = false;
  if (page != PAGE_COVER) (page == PAGE_MEDIA ? s.media_shown : s.climate_shown) = SOURCE_OPENED;
  if (s.display_page != page) {
    if (!was_open) s.opened_from = s.display_page;
    go_page(d, page);
  } else {
    if (!was_open) s.opened_from = PAGE_HOME;  // opened over the same page of the ring
    if (page == PAGE_COVER) draw_cover(d);
    else if (page == PAGE_MEDIA) draw_media(d);
    else draw_climate(d);
  }
}

// A finger moving down opens the thermostat over any page (Home Assistant's, else the panel's own), and one moving up
// the settings. The other way closes them (firmware ADR 0046).
inline bool pulled_shown() { return state().pulled && state().display_page == state().pulled_page; }

inline void swipe_vertical(Nextion *d, bool down) {
  auto &s = state();
  const bool thermostat = s.display_page == PAGE_THERMOSTAT, settings = s.display_page == PAGE_SETTINGS;
  if (down ? settings : thermostat && (pulled_shown() || opened_shown())) {
    go_page(d, pulled_shown() ? s.pulled_from : opened_shown() ? s.opened_from : PAGE_HOME);
    return;
  }
  if (down ? thermostat : settings) return;
  if (down && !select_thermostat()) {
    ESP_LOGI("nspanel", "Swipe down: Home Assistant sent no thermostat");
    return;
  }
  pull(down ? PAGE_THERMOSTAT : PAGE_SETTINGS, s.display_page);
  go_page(d, s.pulled_page);
}

// New data for the page in the ring: draw it, or leave it when it is gone.
inline void source_changed(Nextion *d, uint8_t page) {
  auto &s = state();
  const bool gone = page == PAGE_MEDIA ? s.media[s.media_shown].key.empty()
                                       : s.climate_shown == SOURCE_RING && s.climate[SOURCE_RING].key.empty();
  if (s.display_page == page && gone) go_page(d, PAGE_HOME);
  else if (page == PAGE_MEDIA) draw_media(d);
  else draw_climate(d);
  draw_dots(d);
}

// Every 250 ms: what had to wait until ESPHome knew that the display is awake. True: draw the page now.
inline bool awake_tick(Nextion *d) {
  auto &s = state();
  if (d->is_sleeping()) {
    s.slept = true;
    return false;
  }
  // A display that wakes paints its texts again, but not what was drawn on the page: open it again
  if (s.slept) {
    s.touched_ms = esphome::millis();
    if (s.pending_page < 0) s.pending_page = !s.boot_done || screen_in_use() ? s.display_page : wake_page();
  }
  s.slept = false;
  if (s.pending_page >= 0) {
    const uint8_t page = s.pending_page;
    s.pending_page = -1;
    s.missed_draw = false;
    go_page(d, page);
    return false;
  }
  if (!s.missed_draw) return false;
  s.missed_draw = false;
  clear_cache(s.display_page);
  return true;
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

// For the sensor "Current page": the display's page name, "sleep" while the display is off.
inline std::string page_name(Nextion *d) { return d->is_sleeping() ? "sleep" : PAGE_NAMES[state().display_page]; }

// For the sensor "Detailed entity": what the open details, graph, climate, media or cover page shows; "" on other pages.
inline std::string detailed_entity(Nextion *d) {
  const auto &s = state();
  if (d->is_sleeping()) return "";
  if (s.display_page == PAGE_DETAILS) return s.details.key;
  if (s.display_page == PAGE_GRAPH) return s.graph.key;
  if (s.display_page == PAGE_THERMOSTAT) return s.climate[s.climate_shown].key;
  if (s.display_page == PAGE_MEDIA) return s.media[s.media_shown].key;
  if (s.display_page == PAGE_COVER) return s.cover.key;
  return "";
}

// Whether a tap on this component only does something with Home Assistant.
inline bool needs_ha(uint8_t page, uint8_t component) {
  const auto &s = state();
  switch (page) {
    case PAGE_HOME: {
      const uint8_t tile = home_tile_for(component);
      int8_t what[HOME_TILES];
      home_tiles(what);
      return tile > 0 && what[tile - 1] > 0;
    }
    case PAGE_GRID: {
      const uint8_t tile = tile_for(component);
      const auto *slot = tile > 0 ? slot_at(s.grid_shown, s.grid_part * TILES + tile) : nullptr;
      return slot != nullptr && !slot->empty() && slot->relay == 0;
    }
    case PAGE_ENTITIES: {
      const uint8_t row = entity_row_for(component);
      return row > 0 && !s.ent[s.ent_shown - 1][row - 1].empty();
    }
    case PAGE_DETAILS: return component != DETAILS_BACK && detail_button_for(component) > 0;
    case PAGE_THERMOSTAT:
      return s.climate_shown != SOURCE_PANEL &&
             (component == CLIMATE_UP || component == CLIMATE_DOWN || climate_mode_for(component) > 0);
    case PAGE_MEDIA:
      return component == MEDIA_PREV || component == MEDIA_PLAY || component == MEDIA_NEXT ||
             (component >= VOLUME_ZONE && component < VOLUME_ZONE + VOLUME_ZONES);
    case PAGE_COVER:
      return (component >= COVER_TOP && component <= COVER_BOTTOM) ||
             (component >= COVER_ZONE && component < COVER_ZONE + COVER_ZONES);
    case PAGE_ALARM: return alarm_mode_for(component) != nullptr;
    case PAGE_ALARM_CODE: return component >= ALARM_KEY_1 && component <= ALARM_KEY_OK;
    case PAGE_NOTIFY: return component == NOTIFY_ACTION && notify_has_action();
    case PAGE_WAKEUPS: return component >= WAKEUP_ROW1 && component <= WAKEUP_NEW;
    case PAGE_WAKEUP: return (component >= WAKEUP_LIGHT && component <= WAKEUP_COVERS) || component == WAKEUP_SAVE;
    case PAGE_WAKEUP_OPT: return component >= WAKEUP_OPTION1 && component <= WAKEUP_OPTION6;
    default: return false;
  }
}

// Page number as reported in the `page` event: 0 home, 1-4 grid page, 9 notification.
inline int event_page() {
  auto &s = state();
  if (s.display_page == PAGE_GRID) return s.grid_shown > 0 ? s.grid_shown : PAGE_EVENT_BUTTONS;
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
  if (s.display_page == PAGE_ALARM || s.display_page == PAGE_ALARM_CODE) return PAGE_EVENT_ALARM;
  if (s.display_page == PAGE_COUNTDOWN) return PAGE_EVENT_COUNTDOWN;
  if (s.display_page == PAGE_THERMOSTAT) return PAGE_EVENT_THERMOSTAT;
  if (s.display_page == PAGE_DIAG) return PAGE_EVENT_DIAG;
  if (s.display_page == PAGE_MEDIA) return PAGE_EVENT_MEDIA;
  if (s.display_page == PAGE_STOPWATCH) return PAGE_EVENT_STOPWATCH;
  if (s.display_page >= PAGE_WAKEUPS && s.display_page <= PAGE_WAKEUP_OPT)
    return PAGE_EVENT_WAKEUPS + s.display_page - PAGE_WAKEUPS;
  if (s.display_page == PAGE_SETTINGS) return PAGE_EVENT_SETTINGS;
  if (s.display_page == PAGE_COVER) return PAGE_EVENT_COVER;
  return 0;
}

}  // namespace nspanel_custom
