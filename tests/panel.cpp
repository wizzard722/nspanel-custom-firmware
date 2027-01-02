// Draws the screens of the mockups with the firmware's own code. Every "# name" starts a picture of test_screens.py.
#include "nspanel_custom.h"

#include <array>
#include <cassert>
#include <deque>
#include <string>
#include <vector>

using namespace nspanel_custom;

static Nextion display;
static Nextion *const d = &display;
static esphome::ESPTime now{21, 48, 2, 12, {0, 48, 21, 7, 11, 126, 1, 340, 0}};  // Monday, December 7

static void test_sleep();
static void test_alarm();
static void test_offline();
static void test_weather();
static void test_detail_slider();
static void test_button_dim();
static void test_covers();
static void test_saver();
static void test_notify();

static void draw_page() {  // as on_page and `redraw` in nspanel_custom.yaml
  switch (state().display_page) {
    case PAGE_HOME: return draw_home(d, now);
    case PAGE_GRID: return draw_grid(d);
    case PAGE_THERMOSTAT: return draw_climate(d);
    case PAGE_MEDIA: return draw_media(d);
    case PAGE_COVER: return draw_cover(d);
    case PAGE_ENTITIES: return draw_entities(d);
    case PAGE_WEATHER: return draw_weather(d);
    case PAGE_UTILITIES: return draw_utilities(d);
    case PAGE_QRCODE: return draw_qrcode(d);
    case PAGE_TIMER: return draw_timer(d);
    case PAGE_STOPWATCH: return draw_stopwatch(d);
    case PAGE_ALARM:
    case PAGE_ALARM_CODE: return draw_alarm(d);
    case PAGE_DETAILS: return draw_details(d);
    case PAGE_GRAPH: return draw_graph(d);
    case PAGE_WAKEUPS: return draw_wakeups(d);
    case PAGE_WAKEUP: return draw_wakeup(d);
    case PAGE_WAKEUP_OPT: return draw_wakeup_options(d);
    case PAGE_SETTINGS: return draw_settings(d, true);
    case PAGE_CLOCK: return draw_clock_page(d, now);
    case PAGE_NOTIFY: return apply_theme(d, PAGE_NOTIFY), draw_notify(d);
  }
}

static void open(uint8_t page) {
  go_page(d, page);
  page_opened(page);
  draw_page();
}

static void picture(const char *name) {
  while (!outbox().waiting.empty()) pump(d);
  dim_draw(d);
  cover_draw(d);
  while (!outbox().waiting.empty()) pump(d);  // the last picture; this display is always done at once
  printf("# %s\n", name);
}

static uint16_t rgb(int r, int g, int b) { return (r >> 3) << 11 | (g >> 2) << 5 | b >> 3; }

static Slot slot(const char *icon, const char *label, const char *info, int8_t on, bool centered = false) {
  Slot s;
  s.icon = icon;
  s.label = label;
  s.info = info;
  s.state = on;
  s.centered = centered;
  s.color_on = theme_color(THEME_ACCENT);
  s.color_off = centered ? s.color_on : theme_color(THEME_MUTED);
  return s;
}

static void light_theme() {
  const uint16_t c[7] = {rgb(244, 241, 235), rgb(255, 255, 255), rgb(220, 214, 204), rgb(40, 38, 35),
                         rgb(120, 114, 105), rgb(200, 110, 20), rgb(250, 232, 205)};
  std::copy(c, c + 7, state().theme.color);
  open(state().display_page);  // as the action `theme`
}

static void named_theme(const char *name, const uint16_t (&c)[7]) {
  state().theme.name = name;
  std::copy(c, c + 7, state().theme.color);
  if (background_changed()) open(state().display_page);  // as the action `theme`
  else draw_page();
}

// The background pictures (ADR 0048): a change drawn over the picture must equal a page drawn anew.
static void test_backgrounds() {
  auto &s = state();
  const State old_state = s;
  const uint16_t colors[][7] = {  // the integration's themes, in the order of BACKGROUNDS
      {4294, 6440, 12813, 63423, 42362, 64903, 14728},
      {6408, 6375, 18924, 65469, 54809, 64940, 18824},
      {33, 4259, 12615, 63389, 44276, 64743, 14596},
      {63356, 65502, 52657, 10564, 23306, 41570, 63224},
      {2146, 4324, 10761, 61310, 38197, 62756, 12609}};
  for (auto &c : s.chips) c.icon.clear();
  s.grid_shown = 1;
  s.grid_part = 0;
  s.display_page = PAGE_HOME;
  s.tft_current = false;
  named_theme("polder", colors[1]);
  assert(display_wall() == -1);  // a TFT without the pictures
  state().qr_button = true;  // on a picture as well
  state().qr_label = "Wifi gasten";
  state().qr_value = "x";
  s.tft_current = true;
  assert(background_changed());
  for (int i = 0; i < 5; i++) {
    const std::string name(BACKGROUNDS[i]);
    picture((name + "_home").c_str());
    s.display_page = PAGE_HOME;
    named_theme(BACKGROUNDS[i], colors[i]);
    assert(display_wall() == i && !background_changed());
    for (auto &slot : s.grid[0]) slot.color_on = theme_color(THEME_ACCENT), slot.color_off = theme_color(THEME_MUTED);
    picture((name + "_lights").c_str());
    open(PAGE_GRID);
  }
  // Everything that can change on home
  picture("wall_home");
  s.bluetooth = true;
  s.chips[0].icon = s.chips[1].icon = ICON_WIFI;
  s.bar[0] = s.bar[1] = 1;
  open(PAGE_HOME);
  s.bluetooth = false;
  s.chips[1].icon.clear();
  s.bar[0] = 0;
  s.values[1].value.clear();
  s.values[0].value = "61%";
  s.temp_out = "";
  s.room = "A room with a very long name";
  s.status = "Rain";
  auto later = now;
  later.minute = 49;
  draw_home(d, later);
  s.weather_icon = ICON_PLAY;
  draw_home(d, now);
  picture("wall_home_fresh");
  open(PAGE_HOME);
  // ... and on the button pages: a state, a tile that goes, one that becomes centred
  picture("wall_lights");
  open(PAGE_GRID);
  s.grid[0][0].state = 0;
  s.grid[0][1] = Slot();
  s.grid[0][2].centered = true;
  draw_page();
  picture("wall_lights_fresh");
  open(PAGE_GRID);
  // Back to a plain background while the page is open
  picture("wall_none");
  named_theme("graphite", DEFAULT_THEME);
  assert(display_wall() == -1);
  picture("wall_none_fresh");
  open(PAGE_GRID);
  picture("wall_end");
  s = old_state;
  open(PAGE_HOME);
}

// A display that is slower than the UART: its buffer must never overflow, and lost answers must not stop the drawing.
static void test_pump() {
  static size_t received = 0;
  std::deque<size_t> buffer;
  size_t bytes = 0, most = 0, total = 0;
  d->on_command = [](Nextion *display) {
    received++;
    display->queued++;
  };
  std::vector<std::string> page;
  for (int i = 0; i < 200; i++) page.push_back(std::string(i % 5 == 0 ? 110 : 26, 'x'));  // long texts among shapes
  const auto run = [&](int ms, int command_ms, bool answering) {
    for (int i = 0; i < ms; i++) {
      esphome::now_ms++;
      if (command_ms && esphome::now_ms % command_ms == 0 && !buffer.empty()) {
        bytes -= buffer.front();
        buffer.pop_front();
        if (answering) d->answers++;
      }
      if (esphome::now_ms % 10) continue;
      d->queued -= d->answers;  // ESPHome's loop
      d->answers = 0;
      const size_t before = received;
      pump(d);
      for (size_t n = before; n < received; n++) {
        buffer.push_back(page[total % page.size()].size() + 3);
        bytes += buffer.back();
        total++;
      }
      most = std::max(most, bytes);
    }
  };
  for (int command_ms : {1, 8, 30}) {
    for (const auto &command : page) send(d, command);
    run(200 * command_ms + 1000, command_ms, true);
    assert(outbox().waiting.empty() && buffer.empty());
  }
  assert(most > 600 && most <= Outbox::LIMIT);
  // The display restarts: its buffer and the answers are gone. Drawing goes on after a moment
  for (const auto &command : page) send(d, command);
  run(20, 0, true);
  buffer.clear();
  bytes = 0;
  run(200 * 8 + 1500, 8, true);
  assert(outbox().waiting.empty() && most <= Outbox::LIMIT);
  d->queued = d->answers = 0;  // ESPHome drops them
  pump(d);
  assert(outbox().lost == 0);

  // A new page: nothing of the old page is sent any more
  send(d, "old");
  go_page(d, PAGE_GRID);
  send(d, "old too");
  assert(outbox().waiting.empty());
  assert(!page_opened(PAGE_HOME) && page_opened(PAGE_GRID));  // home was asked for just before the grid
  send(d, "new");
  assert(outbox().waiting.size() == 1);
  go_page(d, PAGE_GRID);
  esphome::now_ms += 2001;
  pump(d);
  assert(state().missed_draw && !outbox().page_opening);
  state().missed_draw = false;
  go_page(d, PAGE_GRID);
  assert(page_opened(PAGE_BOOT));  // the display restarted
  outbox() = {};
  d->on_command = nullptr;
  d->queued = d->answers = 0;
}

// Home Assistant gets events once it has subscribed; a log viewer never does.
static void test_ha_listens() {
  static esphome::api::APIConnection viewer{"ESPHome Logs 2026.12.2"}, ha{"Home Assistant 2026.12.3"};
  auto *api = esphome::api::global_api_server;
  api->clients = {&viewer};
  api->states = true;
  assert(!ha_listens());
  api->clients = {&ha};
  api->states = false;
  assert(!ha_listens());
  api->states = true;
  assert(ha_listens());
  api->clients.clear();
}

// Only a TFT of this firmware's version is uploaded automatically, and the panel does not wait for the server.
static void test_tft_file() {
  const char *url = "http://x/a.tft";
  const std::string version_url = std::string(url) + ".version";
  assert(!tft_usable(url));  // no network
  web = {{"http://x/other", ""}};
  assert(!tft_usable(url));  // no file
  web = {{url, "tft"}};
  assert(tft_usable(url));  // a server that does not tell the version
  web[version_url] = "0.13.9\n";
  assert(!tft_usable(url));
  web[version_url] = std::string(FIRMWARE_VERSION) + "\n";
  assert(tft_usable(url));

  ask_tft_file(url);
  assert(tft_file() == TftFile::ASKING);
  waiting_task(waiting_task_arg);
  assert(tft_file() == TftFile::USABLE);
  web.clear();
}

static Message message(const char *id, const char *title, const std::string &text, int priority = 0) {
  Message m;
  m.id = id;
  m.title = title;
  m.text = text;
  m.priority = priority;
  return m;
}

static void test_messages() {
  assert(escaped("a \"b\" \\ c\r\nd") == "a \\\"b\\\" \\\\ c\\rd");
  assert(shortened("abc", 3) == "abc");
  assert(shortened("aaaé", 4) == "a…" && shortened("aéaaa", 5) == "a…");  // no half characters
  assert(shortened("a\nb", 4) == "a\nb" && shortened("a\nbc", 4) == "a…");
  assert(wrap_inter19("one two", 326) == "one two" && wrap_inter19("one two\nthree", 45) == "one\ntwo\nthree");
  auto &m = state().messages;
  // The one message of notification_show is replaced; a message of notify is not, and goes by priority
  assert(add_message(message(EASY_MESSAGE, "Car", "Full")));
  assert(add_message(message(EASY_MESSAGE, "Smoke!", "Kitchen")));
  assert(m.size() == 1 && m.front().title == "Smoke!");
  assert(add_message(message("bell", "Doorbell", "Front door", 70)));
  assert(!add_message(message(EASY_MESSAGE, "Car", "Cheap hours")));
  assert(m.size() == 2 && m.front().id == "bell" && m.back().text == "Cheap hours");
  m.clear();

  // A message that arrived on the boot screen does not bring it back
  auto &s = state();
  s.page_before_notify = PAGE_BOOT;
  assert(page_after_notify() == PAGE_BOOT);
  s.boot_done = true;
  assert(page_after_notify() == PAGE_HOME);
  s.page_before_notify = PAGE_GRID;
  assert(page_after_notify() == PAGE_GRID);
  s.boot_done = false;
}

// The configuration kept in flash: what a panel shows that starts without Home Assistant.
static void test_kept() {
  auto &s = state();
  s.grid[0][1].relay = 2;
  s.settings.relay_fallback[1] = s.placed = true;
  s.places[3] = 5;
  esphome::time::global_tz.std_offset_seconds = -3600;
  keep_config();
  keep_timezone();
  keep_config();
  assert(flash_writes == 2);  // the same again is not written
  const State before = s;
  s = State{};
  esphome::time::global_tz.std_offset_seconds = 0;
  load_kept_config();
  assert(s.config_kept && s.refreshing && s.offline && esphome::time::global_tz.std_offset_seconds == -3600);
  assert(s.room == "Living room" && s.settings.language == "en" && s.grid_count == 2 && s.grid_title[1] == "Scenes");
  assert(s.grid[0][1].relay == 2 && s.grid[0][1].label == "Dining table" && s.grid[1][0].centered);
  assert(!s.settings.relay_fallback[0] && s.settings.relay_fallback[1] && s.placed && s.places[3] == 5);
  assert(s.grid[0][0].info.empty() && s.temp_out.empty() && s.values[0].value.empty());  // no old values
  // Cut off, too long, of another version or not there: nothing of it is used
  const std::string good = flash["config"];
  for (const std::string &bad : {good.substr(0, good.size() - 1), good + "x", "x" + good, std::string()}) {
    s = State{};
    flash["config"] = bad;
    load_kept_config();
    assert(!s.config_kept && s.room.empty() && s.grid_count == 0);
  }
  s = before;
  s.grid[0][1].relay = 0;
  s.settings.relay_fallback[1] = s.placed = false;
}

int main() {
  test_messages();
  test_ha_listens();
  test_tft_file();
  test_pump();
  auto &s = state();
  assert(!offline_tick(now) && s.offline);  // until Home Assistant is there
  s.offline = false;
  s.settings.language = "en";
  s.settings.date_format = "%A, %B %e";
  s.room = "Living room";
  s.weather_icon = "\ue58f";
  s.temp_out = "4°";
  s.status = "Cloudy · 1° / 6°";
  s.temp_in = "20.5°";
  s.values[0].label = "Humidity";
  s.values[0].value = "54%";
  s.values[1].label = "Front door";
  s.values[1].value = "Closed";
  s.values[1].color = rgb(111, 211, 154);
  s.grid_count = 2;
  s.grid_title[0] = "Lights";
  s.grid[0][0] = slot("\ue335", "Ceiling", "On · 80%", 1);
  s.grid[0][1] = slot("\ue335", "Dining table", "On · 45%", 1);
  s.grid[0][2] = slot("\ue335", "Kitchen", "Off", 0);
  s.grid[0][3] = slot("\ue6a0", "Hallway", "Off", 0);
  s.grid[0][4] = slot("\ue8dc", "Reading lamp", "On · 100%", 1);
  s.grid[0][5] = slot("\ue599", "Garden", "On at 17:02", 0);
  s.grid_title[1] = "Scenes";
  s.grid[1][0] = slot("\ue59b", "Good morning", "", 0, true);
  s.grid[1][1] = slot("\ue6a0", "Home", "Active", 1, true);
  s.grid[1][2] = slot("\ue501", "Movie", "", 0, true);
  s.grid[1][3] = slot("\uea6f", "Dinner", "", 0, true);
  s.grid[1][4] = slot("\ue593", "Good night", "", 0, true);
  s.grid[1][5] = slot("\ue424", "All off", "", 0, true);
  s.grid[1][5].color_off = rgb(232, 120, 105);
  auto &c = s.climate[SOURCE_RING];
  c.key = "climate.living_room";
  c.title = "Climate · Living room";
  c.target = 20.5f;
  c.low = 10;
  c.high = 27;
  c.current = "19.8°";
  c.modes[0] = "Heat";
  c.modes[1] = "Eco";
  c.modes[2] = "Off";
  c.active = 1;
  const char *const rows[][2] = {{"Boiler", "Heating"}, {"Next", "23:00 → 17°"}, {"Outdoor", "4°"}};
  for (int n = 0; n < 3; n++)
    for (int part = 0; part < 2; part++) c.rows[n][part] = rows[n][part];
  auto &m = s.media[SOURCE_RING];
  m.key = "media_player.living_room";
  m.title = "Media · Living room";
  m.source = "Playing in the living room";
  m.track = "[Track title]";
  m.artist = "[Artist] · [Album]";
  m.playing = true;
  m.position = 102;
  m.duration = 236;
  m.volume = 35;

  // The ring: home, lights, scenes, media; not the thermostat and the settings
  RingEntry ring[RING_MAX];
  assert(ring_entries(ring) == 4);
  s.thermostat.relay = 1;
  assert(ring_entries(ring) == 4);
  s.thermostat.relay = 0;

  picture("home");
  open(PAGE_HOME);
  picture("settings");
  swipe_vertical(d, false);
  assert(outbox().page == PAGE_SETTINGS && page_opened(PAGE_SETTINGS));
  draw_page();
  picture("settings_closed");
  swipe_vertical(d, false);
  assert(s.display_page == PAGE_SETTINGS && !outbox().page_opening);
  swipe_vertical(d, true);
  assert(outbox().page == PAGE_HOME && page_opened(PAGE_HOME));
  assert(next_percent(100, false, 5) == 95 && next_percent(1, true, 5) == 5 && next_percent(5, false, 5) == 5);
  assert(next_percent(23, false, 0) == 20 && next_percent(23, true, 0) == 25 && next_percent(100, true, 0) == 100);
  assert(next_seconds(0, true) == 10 && next_seconds(45, true) == 60 && next_seconds(45, false) == 30);
  assert(next_seconds(10, false) == 0 && next_seconds(0, false) == 0 && next_seconds(7200, true) == 7200);
  swipe_vertical(d, true);
  assert(outbox().page == PAGE_THERMOSTAT && page_opened(PAGE_THERMOSTAT) && s.climate_shown == SOURCE_RING);
  swipe_vertical(d, false);  // closes the thermostat first
  assert(outbox().page == PAGE_HOME && page_opened(PAGE_HOME));
  draw_page();
  picture("lights");
  assert(!ring_go(d, 1));
  s.grid_shown = 1;
  open(PAGE_GRID);
  picture("scenes");
  assert(ring_go(d, 1) && s.grid_shown == 2);  // drawn over the lights
  picture("climate");
  swipe_vertical(d, true);
  assert(outbox().page == PAGE_THERMOSTAT && s.climate_shown == SOURCE_RING && s.pulled_from == PAGE_GRID);
  open(PAGE_THERMOSTAT);
  assert(climate_mode_for(MODE_ZONE) == 1 && climate_mode_for(MODE_ZONE + 11) == 3);
  picture("climate_lower");  // only the difference is drawn; must equal a fresh page
  c.target = 17;
  c.active = 2;
  draw_page();
  picture("climate_lower_fresh");
  open(PAGE_THERMOSTAT);
  picture("climate_higher");
  c.target = 22.5f;
  draw_page();
  picture("climate_higher_fresh");
  open(PAGE_THERMOSTAT);
  picture("media");
  s.display_page = PAGE_GRID;
  assert(!ring_go(d, 1) && outbox().page == PAGE_MEDIA);
  open(PAGE_MEDIA);
  picture("media_later");
  m.position = 200;
  m.volume = 10;
  m.playing = false;
  draw_page();
  picture("media_later_fresh");
  open(PAGE_MEDIA);

  // The entity of the ring opened from a tile: new data goes to the page shown, and both keep the same
  auto *opened = source_for(s.climate, c.key, true);
  assert(opened == &s.climate[SOURCE_OPENED]);
  *opened = c;
  s.climate_shown = SOURCE_OPENED;
  s.display_page = PAGE_THERMOSTAT;
  assert(source_for(s.climate, c.key, false) == opened);
  opened->target = 19;
  share_source(s.climate, opened);
  assert(c.target == 19);
  s.climate_shown = SOURCE_RING;
  assert(source_for(s.climate, c.key, false) == &c);
  *opened = {};
  assert(source_for(s.climate, "", false) == &c);

  int8_t tiles[HOME_TILES];
  const auto shown = [&tiles] {
    home_tiles(tiles);
    std::string out;
    for (const int8_t item : tiles) out += item < 0 ? "-" : std::to_string(item);
    return out;
  };
  assert(shown() == "012--");
  s.temp_out = s.temp_in;
  s.temp_in = " ";
  assert(shown() == "12---");
  // Places chosen by Home Assistant: an empty value leaves its place empty
  s.placed = true;
  for (int n = 0; n < HOME_TILES; n++) s.places[n] = std::array{2, -1, 3, 0, 1}[n];
  assert(shown() == "2---1");
  s.temp_in = "20.5°";
  assert(shown() == "2--01");
  s.placed = false;
  // In order: never more than there are tiles
  for (int n = 2; n < HOME_VALUES; n++) s.values[n].value = "x";
  assert(shown() == "01234");
  s.temp_in = " ";
  assert(shown() == "12345");
  for (int n = 2; n < HOME_VALUES; n++) s.values[n].value = "";
  s.temp_in = s.temp_out;
  s.temp_out = "4°";

  // More than the mockups show: the 7 buttons of page 0, 8 slots on a page, all chips, 5 values, a hardware button
  s.home[6] = slot("\ue335", "Seventh", "", 0);
  s.home[0] = slot("\ue335", "First", "On", 1);
  s.grid[0][7] = slot("\ue335", "Eighth", "Off", 0);
  for (auto &chip : s.chips) chip.icon = "\ue33d";
  s.values[2] = {"", "1.2 kW", "Power"};
  s.values[3] = {"", "3 on", "Lights"};
  s.bar[0] = 1;
  test_kept();
  assert(ring_entries(ring) == 7 && ring[1].index == 0 && ring[2].part == 1);
  picture("home_full");
  open(PAGE_HOME);
  // The icon of the Bluetooth proxy comes and goes, also beside all chips
  picture("home_bluetooth");
  s.bluetooth = true;
  draw_chips(d);
  picture("home_bluetooth_fresh");
  open(PAGE_HOME);
  picture("home_bluetooth_gone");
  s.bluetooth = false;
  draw_chips(d);
  picture("home_bluetooth_gone_fresh");
  open(PAGE_HOME);
  // The button for the QR code page: only with a code, also beside every tile
  picture("home_qr");
  s.qr_button = true;
  s.qr_label = "Guest network";
  assert(!qr_button_shown());
  s.qr_value = "x";
  assert(fit_inter20("Wifi gasten", QR_LABEL_W) == "Wifi gasten" && fit_inter20("", QR_LABEL_W).empty());
  assert(fit_inter20("Gast netwerk", 60) == "Gast…");
  assert(fit_inter20("ëëëëëëëëëëëë", 80) == "ëëëëëë…");
  draw_page();
  picture("home_qr_fresh");
  open(PAGE_HOME);
  picture("home_qr_short");
  s.qr_label = "Wifi gasten";
  s.qr_color = s.theme.color[THEME_ACCENT];
  draw_page();
  picture("home_qr_short_fresh");
  open(PAGE_HOME);
  // The alarm beside it: both as an icon, alone with its name
  assert(home_button_page(HOME_BUTTON_LEFT) == PAGE_QRCODE && home_button_page(HOME_CLOCK) == PAGE_HOME);
  RingEntry entries[RING_MAX];
  const uint8_t ring_before = ring_entries(entries);
  s.alarm_button = true;
  assert(!alarm_button_shown());
  picture("home_alarm");
  s.alarm.title = "Alarm";
  s.alarm.color = 0x07E8;
  s.alarm_label = "Alarm";
  assert(ring_entries(entries) == ring_before);
  assert(home_button_page(HOME_BUTTON_LEFT) == PAGE_ALARM && home_button_page(HOME_BUTTON_RIGHT) == PAGE_QRCODE);
  draw_page();
  picture("home_alarm_fresh");
  open(PAGE_HOME);
  picture("home_alarm_armed");
  s.alarm.color = 0xF8A2;
  s.alarm.icon = "\uecc7";
  draw_page();
  picture("home_alarm_armed_fresh");
  open(PAGE_HOME);
  picture("home_alarm_alone");
  s.qr_button = false;
  assert(home_button_page(HOME_BUTTON_RIGHT) == PAGE_ALARM);
  draw_page();
  picture("home_alarm_alone_fresh");
  open(PAGE_HOME);
  picture("home_alarm_none");
  s.alarm_button = false;
  assert(home_button_page(HOME_BUTTON_LEFT) == PAGE_HOME);
  draw_page();
  picture("home_alarm_none_fresh");
  open(PAGE_HOME);
  s.alarm = {};
  s.qr_button = true;
  picture("home_qr_gone");
  s.qr_value = "";
  draw_page();
  picture("home_qr_gone_fresh");
  open(PAGE_HOME);
  picture("home_placed");
  s.placed = true;
  for (int n = 0; n < HOME_TILES; n++) s.places[n] = std::array{4, -1, 1, 0, 2}[n];
  draw_page();
  picture("home_placed_fresh");
  open(PAGE_HOME);
  s.placed = false;
  picture("home_less");
  s.qr_button = false;
  s.values[3].value = "";
  s.values[2].value = "";
  for (int n = 1; n < CHIPS; n++) s.chips[n].icon = "";
  s.bar[0] = 0;
  s.bluetooth = true;
  draw_page();
  picture("home_less_fresh");
  open(PAGE_HOME);
  s.bluetooth = false;
  picture("buttons_rest");
  s.grid_shown = 0;
  s.grid_part = 1;
  open(PAGE_GRID);

  // The brightness of a light as a bar in its tile (ADR 0051)
  static_assert(dim_bar_height(0) == 0 && dim_bar_height(1) == 4 && dim_bar_height(12) == 16 && dim_bar_height(50) == 66);
  static_assert(dim_bar_height(66) == 86 && dim_bar_height(67) == 88 && dim_bar_height(100) == TILE_H);
  {
    const State before = s;
    s.grid_shown = 1;
    s.grid_part = 0;
    const int levels[] = {1, 12, 30, 66, 67, 100};
    const auto light = [&](int i, int8_t on, int dim) {
      auto &x = s.grid[0][i] = slot("\ue335", "Lamp", "", on);
      x.dim = dim;
      x.info = !on ? "Off" : dim < 0 ? "On" : std::to_string(dim) + "%";
    };
    picture("bar");
    for (int i = 0; i < TILES; i++) light(i, 1, levels[i]);
    open(PAGE_GRID);
    // Every change over the old bar must equal a page drawn anew: higher and lower, over texts and corners
    const int from[] = {100, 2, 67, 5, 98, 28};
    picture("bar_moved");
    for (int i = 0; i < TILES; i++) light(i, 1, from[i]);
    open(PAGE_GRID);
    for (int step = 0; step < 100; step += 7)
      for (int i = 0; i < TILES; i++) light(i, 1, (from[i] + step) % 100 + 1), draw_slot(d, 1, i + 1);
    for (int i = 0; i < TILES; i++) light(i, 1, levels[i]), draw_slot(d, 1, i + 1);
    picture("bar_moved_fresh");
    open(PAGE_GRID);
    // Off, unavailable, not a light that dims, and off with an old number: no bar
    picture("bar_none");
    light(0, 0, 0);
    light(1, -1, 40);
    light(2, 1, -1);
    light(3, 0, 40);
    draw_page();
    assert((sent().value["g1.bar"] & 0xFFFF) == 0 && (sent().value["g2.bar"] & 0xFFFF) == 0);
    assert((sent().value["g3.bar"] & 0xFFFF) == 0 && (sent().value["g4.bar"] & 0xFFFF) == 0);
    assert((sent().value["g5.bar"] & 0xFFFF) == 88);
    picture("bar_none_fresh");
    open(PAGE_GRID);
    // Without Home Assistant the number may be old: hidden, and back after it
    picture("bar_offline");
    s.offline = true;
    draw_page();
    assert((sent().value["g5.bar"] & 0xFFFF) == 0 && s.grid[0][4].dim == 67);
    picture("bar_offline_fresh");
    open(PAGE_GRID);
    s.offline = false;
    picture("bar_light");
    for (int i = 0; i < TILES; i++) light(i, 1, levels[i]);
    light_theme();
    for (auto &x : s.grid[0]) x.color_on = theme_color(THEME_ACCENT);
    draw_page();
    assert(dim_bar_color() == BAR_ON_LIGHT);
    picture("bar_end");
    s = before;
    open(PAGE_GRID);
  }

  // Dimming by sliding on a tile
  s.grid_shown = 1;
  s.grid_part = 0;
  picture("dim");
  open(PAGE_GRID);
  dim_step(d, 1, true);
  assert(s.dimming.slot == nullptr);  // not a light that dims
  s.grid[0][0].dim = 80;
  s.grid[0][1].dim = 0;
  draw_page();
  dim_step(d, 1, false);
  assert(s.dimming.value == 78 && dim_tick(d) && !dim_tick(d));
  for (int i = 0; i < 60; i++) dim_step(d, 1, false);
  assert(s.dimming.value == 1 && dim_tick(d));  // never off
  while (!outbox().waiting.empty()) pump(d);
  dim_draw(d);  // 61 steps are drawn once
  assert(outbox().waiting.size() < 12 && !s.dimming.stale);
  picture("dim_fresh");
  open(PAGE_GRID);
  picture("dim_more");
  dim_step(d, 2, false);
  assert(s.dimming.value == 0 && !dim_tick(d));
  for (int i = 0; i < 17; i++) dim_step(d, 2, true);
  assert(s.dimming.value == 34 && s.dimming.page == 1 && s.dimming.n == 2 && dim_tick(d));
  picture("dim_done");
  esphome::now_ms += Dimming::KEEP_MS;
  assert(!dim_tick(d) && s.dimming.slot == nullptr);
  picture("dim_done_fresh");
  open(PAGE_GRID);
  picture("dim_end");
  s.grid[0][0].dim = s.grid[0][1].dim = -1;
  s.grid_shown = 0;
  s.grid_part = 1;
  open(PAGE_GRID);

  test_covers();

  // The other pages with the top bar; each is in the ring once it has something to show
  const uint8_t before = ring_entries(ring);
  s.ent_count = 1;
  s.ent_title[0] = "Ground floor";
  for (int n = 0; n < ENTITY_ROWS; n++) s.ent[0][n] = {"\ue335", "Living room humidity", "54.2 %", s.theme.color[THEME_ACCENT]};
  const char *const icons[] = {"\ue58f", "\ue594", "\ue596", "\ue598", "\ue597"};
  for (int n = 0; n < WEATHER_DAYS; n++) s.weather[n] = {"Thu 24", icons[n], "6°", "-10°", "0.4 mm"};
  s.utilities_on = true;
  s.utilities_title = "Energy";
  for (int n = 0; n < UTILITY_GROUPS; n++) s.utility[n] = {"\ue335", "Solar", "1.25 kW", "8.4 kWh", s.theme.color[THEME_TEXT], (int8_t) (n % 3 - 1)};
  s.qr_title = "Guest Wi-Fi";
  s.qr_value = "WIFI:T:WPA;S:Guest;P:a-long-password-for-guests;;";
  s.qr_text = "Scan to join";
  s.timer.on = s.stopwatch.on = true;
  s.timer.add(3600 + 600);
  s.timer.add(-60);
  assert(s.timer.left_s == 4140);
  KitchenTimer limits;
  limits.add(100000);
  assert(limits.left_s == 86399);
  limits.running = true;
  limits.add(-100000);
  assert(limits.left_s == 0 && !limits.running);
  limits.turn(60, -1);
  assert(limits.left_s == 59 * 60);  // a wheel of its own: the hours stay
  limits.turn(60, 10);
  assert(limits.left_s == 9 * 60);
  limits.turn(3600, -1);
  limits.turn(1, 5);
  assert(limits.left_s == 23 * 3600 + 9 * 60 + 5);
  KitchenTimer again;  // the time it was started with comes back (firmware ADR 0064)
  again.turn(60, 5);
  again.toggle();
  again.left_s = 0;  // as the tick of a second does at the end
  again.running = false;
  again.done = true;
  again.stop();
  assert(again.left_s == 300 && !again.done && !again.running);
  again.stop();
  assert(again.left_s == 300);
  again.toggle();
  again.left_s = 200;
  again.toggle();
  assert(again.paused && !again.running);
  again.toggle();
  assert(again.running && again.set_s == 300);  // going on after a pause is not a new time
  again.toggle();
  again.reset();
  assert(again.left_s == 300 && !again.running && !again.paused);
  again.reset();
  assert(again.left_s == 0);  // at rest the key clears
  again.turn(60, 5);
  again.toggle();
  again.toggle();
  again.turn(60, 2);  // another time, chosen in the pause
  again.toggle();
  again.reset();
  assert(again.left_s == 420);
  test_detail_slider();
  test_button_dim();
  test_offline();
  test_alarm();
  s.stopwatch.toggle();
  esphome::now_ms += 61000;
  assert(s.stopwatch.elapsed_ms() == 61000);
  s.stopwatch.toggle();
  esphome::now_ms += 5000;
  s.stopwatch.toggle();
  esphome::now_ms += 1450;
  s.stopwatch.toggle();
  assert(s.stopwatch.elapsed_ms() == 62450);  // the pause does not count
  s.alarm.title = "Alarm";
  s.alarm.state = "Disarmed";
  s.alarm.code_required = true;
  for (int n = 0; n < ALARM_MODES; n++) s.alarm.modes[n] = {"Arm away", "arm"};
  assert(ring_entries(ring) == before + 6);  // not the weather: only the icon on home opens it
  s.qr_button = true;
  assert(ring_entries(ring) == before + 5);  // the button on home opens it
  s.qr_button = false;
  s.ent_shown = 1;
  for (const uint8_t page : {PAGE_ENTITIES, PAGE_WEATHER, PAGE_UTILITIES, PAGE_QRCODE, PAGE_TIMER, PAGE_STOPWATCH, PAGE_ALARM}) {
    assert(has_top_bar(page));
    picture(PAGE_NAMES[page]);
    open(page);
  }
  test_weather();
  assert(sent().value["dots.box"] >> 8 == 0);  // no dots on the weather page
  picture("next_page");
  open(PAGE_ENTITIES);
  assert(!ring_go(d, 1) && outbox().page == PAGE_UTILITIES);
  s.ent_count = 0;
  s.weather[0].day = "";
  s.utilities_on = s.timer.on = s.stopwatch.on = false;
  s.qr_value = "";
  s.alarm = {};
  assert(ring_entries(ring) == before);

  // The alarm clocks: 3 on a page, one being changed, and its music
  auto &w = s.wakeups;
  Wakeup clock;
  clock.turn_hour(-8);
  assert(clock.time() == "23:00");
  clock.turn_minute(-1);
  assert(clock.time() == "23:59");  // a wheel of its own: the hours stay
  clock.turn_hour(1);
  clock.turn_minute(2);
  assert(clock.time() == "00:01" && clock.set_time("06:15") && !clock.set_time("24:00") && !clock.set_time("") && clock.time() == "06:15");
  clock.set_days("06x9");
  assert(clock.day_list() == "06");
  clock.toggle_day(0);
  assert(clock.day_list() == "6" && !clock.once);
  clock.toggle_day(6);
  assert(clock.once);  // no days left
  clock.toggle_once();
  assert(clock.once);
  clock.toggle_day(2);
  assert(clock.day_list() == "2" && !clock.once);
  clock.toggle_once();
  clock.toggle_day(5);  // from once: only the day that is tapped
  assert(clock.day_list() == "5" && !clock.once);

  w.on = true;
  assert(ring_entries(ring) == before + 1);  // also without a clock: to make one
  w.list.resize(4);
  w.list[0].id = "w1";
  w.list[0].name = "Work days";
  w.list[0].info = "Mo Tu We Th Fr";
  w.list[1] = {"w2", "Weekend", "Sa Su", 9 * 60 + 30, 0x60, false, false};
  w.list[2] = {"w3", "Early flight", "Once", 4 * 60 + 15, 0, true, true};
  w.list[3] = {"w4", "Fourth", "We", 12 * 60, 4, false, true};
  assert(ring_entries(ring) == before + 2);
  picture("wakeups");
  open(PAGE_WAKEUPS);
  picture("wakeups_rest");
  assert(ring_go(d, 1) && w.part == 1);
  picture("wakeups_rest_fresh");
  open(PAGE_WAKEUPS);
  picture("wakeups_back");
  w.list.pop_back();  // the last page is gone
  draw_page();
  assert(w.part == 0);
  picture("wakeups_back_fresh");
  open(PAGE_WAKEUPS);
  w.has = 7;
  w.edit = w.list[0];
  picture("wakeup");
  open(PAGE_WAKEUP);
  w.option_title = "Music";
  w.options[0] = {"Music", "On", true};
  w.options[1] = {"Player", "Bedroom speaker", false};
  w.options[2] = {"Plays", "Morning radio", false};
  w.options[3] = {"Volume", "10% - 35%", false};
  picture("wakeup_opt");
  open(PAGE_WAKEUP_OPT);
  s.settings.language = "nl";
  picture("wakeup_new");
  w.edit = {};
  w.has = 3;
  open(PAGE_WAKEUP);
  s.settings.language = "en";
  w = {};

  // A light theme, applied while the page is open
  picture("home_light");
  open(PAGE_HOME);
  light_theme();
  picture("lights_light");
  s.grid_shown = 1;
  s.grid_part = 0;
  open(PAGE_GRID);
  picture("climate_light");
  open(PAGE_THERMOSTAT);
  picture("media_light");
  open(PAGE_MEDIA);

  test_backgrounds();

  // Asleep: nothing is sent, and the page is drawn again when ESPHome knows that the display is awake
  picture("asleep");
  d->sleeping = true;
  open(PAGE_HOME);
  go_page(d, PAGE_GRID);
  assert(!awake_tick(d) && s.pending_page == PAGE_GRID);
  s.missed_draw = true;
  d->sleeping = false;
  assert(!awake_tick(d) && s.pending_page < 0 && !s.missed_draw);  // opens the page, which draws itself
  s.missed_draw = true;
  assert(awake_tick(d));
  picture("woken");  // the display painted its texts over the tiles: the page is opened again
  open(PAGE_GRID);
  d->sleeping = true;
  assert(!awake_tick(d));
  d->sleeping = false;
  assert(!awake_tick(d) && outbox().page_opening && outbox().page == PAGE_GRID);
  page_opened(PAGE_GRID);
  assert(!awake_tick(d) && !outbox().page_opening);
  test_sleep();
  test_saver();

  // A message of RoomControl with quotes, a line break and more text than fits
  picture("message");
  std::string more;
  while (more.size() < 300) more += " En nog een zin.";
  add_message(message(EASY_MESSAGE, "Apparaten", "\"Wasmachine\" is klaar.\nVergeet de droger niet." + more));
  open(PAGE_NOTIFY);
  test_notify();
  while (!outbox().waiting.empty()) pump(d);
}

// The page of a message (ADR 0063). A message drawn over the one before must equal its page drawn anew.
static void test_notify() {
  auto &s = state();
  const State before = s;
  s.offline = false;
  s.settings.language = "nl";
  s.messages.clear();
  s.theme.name = "graphite";
  std::copy(DEFAULT_THEME, DEFAULT_THEME + 7, s.theme.color);
  const auto show = [&](const char *name, Message m) {
    m.time = time_text(now);
    m.priority = 100 + s.message_seq;  // over the ones that wait
    add_message(m);
    s.shown_seq = s.messages.front().seq;
    s.shown_ms = esphome::millis();
    picture(name);
    draw_notify(d);
    picture((std::string(name) + "_fresh").c_str());
    open(PAGE_NOTIFY);
  };
  picture("notify_first");
  add_message(message("wash", "Wasmachine klaar", "De was is klaar."));
  assert(!notify_has_action() && !needs_ha(PAGE_NOTIFY, NOTIFY_ACTION));  // the right half is OK as well
  open(PAGE_NOTIFY);

  auto bell = message("bell", "Voordeur", "Er staat iemand bij de voordeur.");
  bell.level = "doorbell";
  bell.action = "Deur openen";
  bell.timeout_s = 30;
  show("notify_doorbell", bell);
  assert(notify_has_action() && needs_ha(PAGE_NOTIFY, NOTIFY_ACTION) && !needs_ha(PAGE_NOTIFY, NOTIFY_OK));
  assert(time_left_text(59) == "59 s" && time_left_text(125) == "2:05 min" && time_left_text(4500) == "75 min");
  assert(sent().text["t_ntime"] == "21:48 · 30 s");
  picture("notify_time_left");
  esphome::now_ms += 10500;
  draw_notify_left(d);
  assert(sent().text["t_ntime"] == "21:48 · 20 s");
  picture("notify_time_left_fresh");
  open(PAGE_NOTIFY);
  picture("notify_time_over");
  esphome::now_ms += 60000;
  draw_notify_left(d);
  picture("notify_time_over_fresh");
  open(PAGE_NOTIFY);

  std::string text = "De was is klaar. Vergeet de droger niet: het filter moet eerst schoongemaakt worden.";
  while (text.size() < 300) text += " De vorige was zit er nog in.";
  show("notify_long", message("long", "Wasmachine in de badkamer is klaar", text));
  auto smoke = message("smoke", "Rook gemeld", "Rookmelder in de keuken.\nGa naar buiten en bel 112.");
  smoke.level = "alarm";
  show("notify_alarm", smoke);
  smoke.action = "Een heel lange knop";
  show("notify_alarm_action", smoke);
  auto window = message("window", "Raam staat open", "Het raam in de slaapkamer staat al 30 minuten open.");
  window.level = "warning";
  show("notify_warning", window);
  picture("notify_next");  // the first is closed: the next one, with its button beside OK
  s.messages.erase(s.messages.begin());
  draw_notify(d);
  picture("notify_next_fresh");
  open(PAGE_NOTIFY);
  s.messages = {window};
  picture("notify_light");
  light_theme();
  picture("notify_restored");
  s = before;
  open(PAGE_NOTIFY);
}

// Curtains, screens and awnings (ADR 0052): in the tiles, by sliding on a tile, and on their own page.
static void test_covers() {
  auto &s = state();
  const State before = s;
  s.grid_shown = 1;
  s.grid_part = 0;
  s.grid_title[0] = "Curtains and screens";
  const auto cover = [&](int i, const char *icon, const char *name, const char *info, int position, CoverStyle style) {
    auto &x = s.grid[0][i] = slot(icon, name, info, position != 0);
    x.cover = position;
    x.style = style;
    x.slide = true;
  };
  const auto all = [&] {
    cover(0, "\uf845", "Curtains", "Open", 100, COVER_CURTAIN);
    cover(1, "\ufa6a", "Screen south", "Open · 45%", 45, COVER_SCREEN);
    cover(2, "\ufa6b", "Screen west", "Closed", 0, COVER_SCREEN);
    cover(3, "\ufb87", "Awning", "Open · 30%", 30, COVER_AWNING);
    cover(4, "\uf845", "Bedroom", "Open · 60%", 60, COVER_CURTAIN);
    s.grid[0][5] = slot("\ue335", "Lamp", "On · 45%", 1);
    s.grid[0][5].dim = 45;
  };
  all();
  picture("cover_tiles");
  open(PAGE_GRID);
  // Over what was there: a lamp becomes a screen and back, and every height
  picture("cover_tiles_moved");
  cover(5, "\ufa6a", "Screen", "", 70, COVER_SCREEN);
  for (int i = 0; i < 5; i++) s.grid[0][i] = slot("\ue335", "Lamp", "", 1), s.grid[0][i].dim = 60;
  draw_page();
  for (int p = 0; p <= 100; p += 9) {
    cover(1, "\ufa6a", "Screen south", "", p, COVER_SCREEN);
    cover(3, "\ufb87", "Awning", "", p, COVER_AWNING);
    cover(4, "\uf845", "Bedroom", "", 100 - p, COVER_CURTAIN);
    cover(0, "\uf845", "Curtains", "", p, p % 2 ? COVER_CURTAIN : COVER_SCREEN);
    draw_page();
  }
  all();
  draw_page();
  picture("cover_tiles_moved_fresh");
  open(PAGE_GRID);
  picture("cover_curtains");
  static_assert(curtain_width(100) == TILE_W / 2 && curtain_width(1) == 4 && curtain_width(0) == 0);
  static const int POSITIONS[] = {0, 1, 25, 50, 90, 99};
  for (int i = 0; i < TILES; i++) cover(i, "\uf845", "Curtains", "Open", POSITIONS[i], COVER_CURTAIN);
  draw_page();
  picture("cover_curtains_fresh");
  open(PAGE_GRID);
  picture("cover_tiles_offline");
  all();
  s.offline = true;
  draw_page();
  assert((sent().value["g2.bar"] & 0xFFFF) == 0);
  picture("cover_tiles_offline_fresh");
  open(PAGE_GRID);
  s.offline = false;
  picture("cover_tiles_slide");
  // Sliding: down covers more. One event, once the finger rests
  dim_step(d, 2, false);
  dim_step(d, 2, false);
  assert(s.dimming.value == 41 && !dim_tick(d));
  esphome::now_ms += Dimming::REST_MS;
  assert(dim_tick(d) && !dim_tick(d));
  for (int i = 0; i < 60; i++) dim_step(d, 2, false);
  assert(s.dimming.value == 0);  // unlike a light it can go to 0
  for (int i = 0; i < 60; i++) dim_step(d, 2, true);
  assert(s.dimming.value == 100);
  dim_step(d, 4, false);
  assert(s.dimming.value == 32);  // an awning comes out
  s.grid[0][0].slide = false;
  dim_step(d, 1, false);
  assert(s.dimming.n == 4);  // only open and close
  esphome::now_ms += Dimming::KEEP_MS;
  dim_tick(d), dim_tick(d);
  assert(s.dimming.slot == nullptr);

  auto &c = s.cover;
  c.key = "cover.south";
  c.title = "Screen south";
  c.state = "Closing";
  c.position = 45;
  c.active = 3;
  c.slide = true;
  picture("cover_screen");
  open_source(d, PAGE_COVER);
  page_opened(PAGE_COVER);
  draw_page();
  assert(opened_shown() && s.opened_from == PAGE_GRID && detailed_entity(d) == "cover.south" && event_page() == 46);
  assert(needs_ha(PAGE_COVER, COVER_TOP) && needs_ha(PAGE_COVER, COVER_ZONE) && !needs_ha(PAGE_COVER, TOP_CLOSE));
  for (int style = 0; style < 3; style++) {  // every position over every other one
    static const char *const NAMES[][2] = {{"cover_moved", "cover_moved_fresh"}, {"cover_curtain", "cover_curtain_fresh"},
                                           {"cover_awning", "cover_awning_fresh"}};
    picture(NAMES[style][0]);
    c.style = (CoverStyle) style;
    draw_page();
    for (int p : {100, 0, 5, 95, 50, 55, 45, 0, 100, 60, 25}) c.position = p, draw_page();
    picture(NAMES[style][1]);
    open(PAGE_COVER);
  }
  assert(cover_button(0) == 3 && cover_button(2) == 1);  // an awning: up is in, which is closed
  picture("cover_no_stop");
  c.style = COVER_SCREEN;
  c.buttons = 5;
  draw_page();
  picture("cover_no_stop_fresh");
  open(PAGE_COVER);
  // The finger on the window: shown at once, also when Home Assistant still says something else
  picture("cover_finger");
  cover_slide(14);
  assert(c.shown() == 30 && c.held);
  c.position = 90;
  esphome::now_ms += 5000;
  cover_tick();
  assert(c.shown() == 30);  // still held
  c.held = false;
  c.ms = esphome::now_ms;
  cover_tick();
  assert(c.shown() == 30);
  picture("cover_finger_fresh");
  open(PAGE_COVER);
  picture("cover_finger_end");
  esphome::now_ms += Cover::KEEP_MS;
  cover_tick();
  assert(c.shown() == 90 && c.stale);
  c.slide = false;
  cover_slide(3);
  assert(c.shown() == 90);
  picture("cover_unknown");
  c.position = -1;
  c.state = "Unknown";
  draw_page();
  picture("cover_unknown_fresh");
  open(PAGE_COVER);
  picture("cover_known");
  c.position = 25;
  c.style = COVER_CURTAIN;
  c.buttons = 7;
  draw_page();
  picture("cover_known_fresh");
  open(PAGE_COVER);
  picture("cover_light");
  light_theme();
  picture("cover_tiles_light");
  for (auto &x : s.grid[0]) x.color_on = theme_color(THEME_ACCENT), x.color_off = theme_color(THEME_MUTED);
  open(PAGE_GRID);
  picture("cover_end");
  s = before;
  open(PAGE_GRID);
}

// Dimmed and asleep without a touch, and awake again; and settings that Home Assistant sends again and again.
static void test_sleep() {
  auto &s = state();
  auto &st = s.settings;
  s.boot_done = true;
  st.dim_s = 30;
  st.sleep_s = 60;
  st.dim_brightness = 25;
  st.sleep_brightness = 5;
  s.touched_ms = esphome::now_ms;
  assert(brightness_now(now) == 100 && display_sleep_s() == 0);
  esphome::now_ms += 30000;
  assert(brightness_now(now) == 25 && !asleep());
  st.brightness = 10;
  assert(brightness_now(now) == 10);  // dimmed is never brighter
  st.brightness = 100;
  s.touched_ms = esphome::now_ms;
  st.night_now = true;
  assert(brightness_now(now) == 25);  // dimmed, also just after a touch
  s.notify_shown = true;
  assert(brightness_now(now) == 100);
  s.notify_shown = false;
  st.night_now = false;
  s.touched_ms = esphome::now_ms - 30000;
  s.timer.running = true;
  assert(brightness_now(now) == 100);
  s.timer.running = false;
  esphome::now_ms += 30000;
  assert(brightness_now(now) == 5);
  sleep_tick(d);
  assert(outbox().page == PAGE_CLOCK && page_opened(PAGE_CLOCK) && s.last_page == PAGE_GRID);
  sleep_tick(d);
  assert(!outbox().page_opening);  // stays on the clock
  wake(d);
  assert(brightness_now(now) == 100);
  sleep_tick(d);
  assert(outbox().page == PAGE_GRID && page_opened(PAGE_GRID));  // the last page
  st.wake_page = PAGE_HOME;
  assert(wake_page() == PAGE_HOME);
  st.wake_page = PAGE_ENTITIES;
  s.ent_count = 0;
  assert(wake_page() == PAGE_HOME);  // no such page
  st.wake_page = PAGE_WEATHER;
  assert(wake_page() == PAGE_HOME);  // no forecast
  s.weather[0].day = "Thu 24";
  assert(wake_page() == PAGE_WEATHER);
  s.weather[0].day = "";
  st.wake_page = PAGE_THERMOSTAT;
  const auto climate = s.climate[SOURCE_RING];
  s.climate[SOURCE_RING] = {};
  assert(wake_page() == PAGE_HOME);
  s.thermostat.relay = 1;
  assert(wake_page() == PAGE_THERMOSTAT && s.climate_shown == SOURCE_PANEL && s.pulled_from == PAGE_HOME);
  s.thermostat.relay = 0;
  s.climate[SOURCE_RING] = climate;
  assert(wake_page() == PAGE_THERMOSTAT && s.climate_shown == SOURCE_RING);
  st.sleep_brightness = 0;
  assert(display_sleep_s() == 60 && !asleep());

  assert(page_name(d) == "grid" && detailed_entity(d).empty());
  s.details.key = "light.desk";
  s.display_page = PAGE_DETAILS;
  assert(detailed_entity(d) == "light.desk");
  s.graph.key = "sensor.humidity";
  s.display_page = PAGE_GRAPH;
  assert(detailed_entity(d) == "sensor.humidity");
  d->sleeping = true;
  assert(page_name(d) == "sleep" && detailed_entity(d).empty());
  d->sleeping = false;

  // The display as a light: it tells the brightness now, and only another brightness is a new setting
  s.touched_ms = esphome::now_ms;
  apply_brightness(d, now);
  assert(light_level(d) == 100);
  esphome::now_ms += 30000;
  apply_brightness(d, now);
  assert(light_level(d) == 25);
  told_brightness() = 25;
  assert(light_set(d, 0.251f) == 0 && brightness_now(now) == 100);  // on again: as a touch
  assert(light_set(d, 0.6f) == 60 && light_set(d, 0.001f) == 1);
  assert(light_set(d, 0) == 0 && d->sleeping && light_level(d) == 0);
  s.boot_done = false;
  d->sleeping = false;
  assert(light_set(d, 0) == 0 && !d->sleeping);  // not while starting
  s.boot_done = true;

  assert(ha_changed(HA_BRIGHTNESS, 80) && !ha_changed(HA_BRIGHTNESS, 80) && ha_changed(HA_SLEEP_S, 80));
  assert(ha_changed(HA_BRIGHTNESS, 70));
}

// The details page of a fan (ADR 0054), and what is left when an entity without a slider takes its place.
static void test_detail_slider() {
  auto &s = state();
  const Details old = s.details;
  const uint8_t old_page = s.display_page;
  s.details = {};
  s.details.key = "fan.bathroom";
  s.details.title = "Badkamer ventilator";
  s.details.icon = "\ue20f";
  s.details.color = theme_color(THEME_ACCENT);
  s.details.state = "Aan";
  s.details.info = "Snelheid 65 %";
  const char *names[DETAIL_BUTTONS] = {"Aan/uit", "Lager", "Hoger", "Draaien", "Richting", "Stand"};
  const char *icons[DETAIL_BUTTONS] = {"\ue424", "\uf46f", "\uf46e", "\ufc90", "\ue4e0", "\uf541"};
  for (int n = 0; n < DETAIL_BUTTONS; n++) s.details.buttons[n] = {icons[n], names[n], n == 0 || n == 3};
  s.details.slider = 0;
  s.details.slider_label = "Snelheid";
  picture("details_fan");
  open(PAGE_DETAILS);
  s.details.slider = 100;
  draw_detail_slider(d);
  s.details.slider = 65;
  draw_detail_slider(d);
  picture("details_fan_fresh");
  open(PAGE_DETAILS);
  picture("details_plain");
  s.details.slider = -1;
  draw_detail_slider(d);
  picture("details_plain_fresh");
  open(PAGE_DETAILS);
  picture("details_done");
  s.details = old;
  open(old_page);
}

// The hardware buttons on the details page of a light (firmware ADR 0060).
static void test_button_dim() {
  auto &s = state();
  auto &b = s.buttons;
  const State old_state = s;
  s.boot_done = true;
  s.offline = s.notify_shown = s.child_lock = false;
  s.cleaning_left = 0;
  s.timer.done = false;
  s.settings.saver_s = 60;
  const auto wait = [](int ms) {  // the longest gap between two values is the tick; returns how many were sent
    int sent = 0;
    for (int t = 0; t < ms; t += 250) {
      esphome::now_ms += 250;
      sent += buttons_tick(d);
    }
    return sent;
  };

  // A long press is told once, while the button is held
  open(PAGE_HOME);
  s.touched_ms = esphome::now_ms;
  assert(!button_down(d, true) && !button_held(d, true, 800));
  esphome::now_ms += 801;
  assert(button_held(d, true, 800) && !button_held(d, true, 800) && !button_held(d, false, 800));
  // Home Assistant opens the light: this press does nothing there
  s.details = {};
  s.details.key = "light.table";
  s.details.title = "Eettafel";
  s.details.icon = "\ue335";
  s.details.color = theme_color(THEME_ACCENT);
  s.details.state = "Aan";
  const char *names[] = {"Aan/uit", "Dimmer", "Feller"}, *icons[] = {"\ue424", "\ue0de", "\ue0df"};
  for (int n = 0; n < 3; n++) s.details.buttons[n] = {icons[n], names[n], n == 0};
  s.details.slider_label = "Helderheid";
  open(PAGE_DETAILS);
  set_slider(d, 47);
  start_dim(d, 10);
  assert(wait(1000) == 0 && s.details.slider == 47 && !b.dims[1]);
  button_up(true);

  // A press goes to the next multiple of 10, once
  assert(button_down(d, true) && s.details.slider == 50);
  esphome::now_ms += 100;
  button_up(true);
  assert(b.dims[1] && wait(1000) == 1 && s.details.slider == 50);  // its release does nothing
  assert(!button_held(d, true, 800));
  set_slider(d, 48);  // an older value
  assert(s.details.slider == 50);
  set_slider(d, 51);
  assert(wait(2500) == 0 && s.details.slider == 51 && !b.chosen);

  // Held it goes on, to 1 and never off; then the button no longer counts as use
  assert(button_down(d, false) && s.details.slider == 50);
  assert(wait(500) == 2 && s.details.slider == 45);
  assert(wait(2250) == 9 && s.details.slider == 1);
  assert(wait(9500) == 0 && s.display_page == PAGE_DETAILS && !outbox().page_opening);
  wait(1000);
  assert(outbox().page_opening && outbox().page == PAGE_HOME && !s.details.dim);
  page_opened(PAGE_HOME);
  button_up(false);
  assert(b.dims[0]);

  // Raising turns on a light that is off, lowering leaves it off
  open(PAGE_DETAILS);
  set_slider(d, 0);
  start_dim(d, 10);
  button_down(d, false);
  button_up(false);
  assert(s.details.slider == 0 && wait(250) == 0);
  button_down(d, true);
  button_up(true);
  assert(s.details.slider == 10 && wait(250) == 1);
  set_slider(d, -1);  // it can no longer dim
  assert(s.details.slider == -1 && !button_down(d, true));
  button_up(true);

  // Locked, or with Home Assistant away, the buttons are ordinary again
  set_slider(d, 65);
  s.child_lock = true;
  assert(!button_down(d, true));
  esphome::now_ms += 900;
  assert(!button_held(d, true, 800));
  button_up(true);
  s.child_lock = false;
  assert(button_down(d, true));
  s.offline = true;
  assert(wait(250) == 0 && outbox().page == PAGE_HOME && outbox().page_opening);
  page_opened(PAGE_HOME);
  button_up(true);
  assert(!button_down(d, true));
  esphome::now_ms += 900;
  assert(!button_held(d, true, 800));
  button_up(true);
  s.offline = false;

  // The screensaver came first: the light opens all the same
  open(PAGE_CLOCK);
  start_dim(d, 10);
  assert(outbox().page == PAGE_DETAILS && outbox().page_opening);
  page_opened(PAGE_DETAILS);
  s.details.slider = 65;
  s.details.dim = false;
  picture("details_dim");
  draw_page();
  s.details.dim = true;
  draw_detail_slider(d);
  picture("details_dim_fresh");
  open(PAGE_DETAILS);
  picture("details_dim_done");
  const uint8_t old_page = old_state.display_page;
  s = old_state;
  open(old_page);
}

// The screensaver: when it comes and goes, what it shows, and that nothing of the minute before stays behind.
static void test_saver() {
  auto &s = state();
  auto &st = s.settings;
  const State old_state = s;
  const auto old_now = now;
  s.boot_done = s.tft_current = true;
  st.dim_s = st.sleep_s = 0;
  st.saver_s = 60;
  s.offline = false;
  s.temp_out = "4°";
  s.status = "Cloudy · 1° / 6°";
  s.weather_icon = "\ue58f";
  s.theme = {};
  open(PAGE_GRID);
  s.touched_ms = esphome::now_ms;
  esphome::now_ms += 59999;
  sleep_tick(d);
  assert(s.display_page == PAGE_GRID && !outbox().page_opening);
  esphome::now_ms++;
  s.timer.running = true;
  sleep_tick(d);
  assert(!outbox().page_opening);  // the kitchen timer keeps the page
  s.timer.running = false;
  sleep_tick(d);
  assert(outbox().page == PAGE_CLOCK && page_opened(PAGE_CLOCK));
  wake(d);  // e.g. motion in the room
  sleep_tick(d);
  assert(outbox().page == wake_page() && page_opened(wake_page()));
  sleep_tick(d);
  assert(!outbox().page_opening);
  st.saver_s = 0;
  esphome::now_ms += 10000000;
  assert(!resting());

  assert(st.saver == SAVER_WEATHER && saver_wall(0) == -1);
  st.saver = SAVER_PICTURES;
  assert(saver_wall(9) == 0 && saver_wall(10) == 1 && saver_wall(50) == 0);
  st.saver = SAVER_PICTURE + 4;
  assert(saver_wall(9) == 4);
  s.tft_current = false;
  assert(saver_wall(9) == -1);
  s.tft_current = true;

  static const char *const NAMES[] = {"clock", "weather", "pictures", "canal-houses", "polder", "horizon", "dunes", "contours"};
  for (int look = 0; look < 8; look++) {
    const std::string name = std::string("saver_") + NAMES[look];
    st.saver = look;
    now = old_now;
    picture(name.c_str());
    open(PAGE_CLOCK);
    draw_clock(d, now);
    picture((name + "_later").c_str());
    now.minute = 59;
    draw_clock(d, now);
    picture((name + "_later_fresh").c_str());
    open(PAGE_CLOCK);
  }
  now = old_now;
  // The cleaning mode stands still and counts down
  picture("saver_cleaning");
  s.cleaning_left = 30;
  open(PAGE_CLOCK);
  s.cleaning_left = 9;
  draw_clock(d, now);
  picture("saver_cleaning_fresh");
  open(PAGE_CLOCK);
  s.cleaning_left = 0;
  st.saver = SAVER_WEATHER;
  st.time_format = "%I:%M %p";
  picture("saver_12h");
  open(PAGE_CLOCK);
  picture("saver_light");
  st.time_format = old_state.settings.time_format;
  light_theme();
  picture("saver_end");
  s = old_state;
  open(s.display_page);
}

// Home Assistant goes away and comes back while each page is open.
// The weather page: what an older integration sends, what changes on an open page, and every icon.
static void test_weather() {
  auto &s = state();
  const State old_state = s;
  const auto both = [](const std::string &name) {  // drawn over the page, and anew
    picture(name.c_str());
    draw_weather(d);
    picture((name + "_fresh").c_str());
    open(PAGE_WEATHER);
  };
  s.weather_now = {"\ue594", "Gedeeltelijk bewolkt", "KNMI", "-12,2 °C", "-11° / -10°"};
  open(PAGE_WEATHER);
  both("weather_now");
  s.weather_now = {"\ue598", "Zonnig", "KNMI", "8 °C", ""};
  s.weather[1].icon = "\ue58f";
  s.weather[4] = {};
  both("weather_changed");
  std::vector<const char *> icons;
  for (const auto &l : WEATHER_LAYERS)
    if (icons.empty() || strcmp(icons.back(), l.icon) != 0) icons.push_back(l.icon);
  icons.push_back("\ue5d5");  // no layers: one colour
  for (size_t n = 0; n < icons.size(); n += WEATHER_DAYS) {
    for (size_t i = 0; i < WEATHER_DAYS; i++) s.weather[i] = {"vr", n + i < icons.size() ? icons[n + i] : "", "11°", "10°", "0,4 mm"};
    s.weather_now.icon = icons[n];
    both("weather_icons" + std::to_string(n / WEATHER_DAYS));
  }
  s.weather_now = {"\ue594", "Gedeeltelijk bewolkt", "KNMI", "12,2 °C", "13° / 10°"};
  for (int n = 0; n < WEATHER_DAYS; n++) s.weather[n].icon = icons[n + 5];
  picture("weather_light");
  light_theme();
  picture("weather_light_fresh");
  open(PAGE_WEATHER);
  picture("weather_after");
  s = old_state;
  open(PAGE_WEATHER);
}

static void test_offline() {
  auto &s = state();
  static esphome::api::APIConnection ha{"Home Assistant 2026.12.3"};
  auto *api = esphome::api::global_api_server;
  const auto old_state = s;
  s.config_done = true;
  s.grid_shown = 1;
  s.grid_part = 0;
  s.ent_shown = 1;
  s.climate_shown = s.media_shown = SOURCE_RING;
  s.grid[0][2].relay = 1;
  s.relay[0] = true;
  s.own_temp = 21.4f;
  s.settings.home_after_s = 0;
  s.alarm.title = "Alarm";
  s.alarm.state = "Disarmed";
  for (auto &mode : s.alarm.modes) mode = {"Arm away", "arm"};
  s.details.title = s.details.key = "Ceiling";
  s.details.state = "On";
  for (auto &b : s.details.buttons) b = {"\ue335", "On", true};
  s.details.slider = 40;
  s.details.slider_label = "Speed";
  s.wakeups.on = true;
  s.wakeups.has = 7;
  s.wakeups.list = {{"w1", "Work days", "Mo Tu We Th Fr", 7 * 60, 0x1F, false, true}};
  s.wakeups.edit = s.wakeups.list[0];
  s.wakeups.option_title = "Music";
  s.wakeups.options[0] = {"Player", "Bedroom", true};
  auto m = message("bell", "Doorbell", "Front door");
  m.action = "Open door";
  s.messages = {m};
  s.cover.key = "cover.living_room";
  s.cover.title = "Curtains";
  s.cover.position = 60;
  s.graph.title = "Humidity";
  s.graph.now = "54%";
  s.graph.points = std::vector<uint8_t>(GRAPH_POINTS, 90);
  for (const uint8_t page : {PAGE_HOME, PAGE_GRID, PAGE_ENTITIES, PAGE_WEATHER, PAGE_UTILITIES, PAGE_THERMOSTAT, PAGE_MEDIA,
                             PAGE_ALARM, PAGE_DETAILS, PAGE_NOTIFY, PAGE_WAKEUPS, PAGE_WAKEUP, PAGE_WAKEUP_OPT, PAGE_GRAPH, PAGE_COVER, PAGE_ALARM_CODE}) {
    const std::string name = PAGE_NAMES[page];
    api->clients = {&ha};
    api->states = true;
    offline_tick(now);
    picture((name + "_before").c_str());
    open(page);
    picture((name + "_offline").c_str());
    api->clients.clear();
    assert(offline_tick(now) && s.offline && s.offline_since == "21:48" && !offline_tick(now));
    draw_page();
    picture((name + "_offline_fresh").c_str());
    open(page);
    picture((name + "_hint").c_str());
    show_hint();
    draw_page();
    picture((name + "_hint_over").c_str());
    esphome::now_ms += 2999;
    assert(!offline_tick(now));
    esphome::now_ms++;
    assert(offline_tick(now) && !s.hint);
    draw_page();
    picture((name + "_hint_over_fresh").c_str());
    open(page);
    // Back: grey until the configuration has come again; the page stays open
    api->clients = {&ha};
    ha_connected();
    assert(!offline_tick(now) && s.offline);
    s.config_done = true;  // as the action config_done
    s.refreshing = false;
    picture((name + "_returned").c_str());
    assert(offline_tick(now) && !s.offline && s.display_page == page);
    draw_page();
    picture((name + "_returned_fresh").c_str());
    open(page);
  }
  // A firmware used without NSPanel Control never gets a configuration, so nothing is waited for
  s.config_done = false;
  ha_connected();
  assert(!s.refreshing);

  // A hardware button for something of Home Assistant switches its relay only while that is away
  s.settings.relay1_local = s.settings.relay2_local = false;
  s.settings.relay_fallback[1] = true;
  s.offline = false;
  assert(!button_switches(0) && !button_switches(1));
  s.offline = true;
  assert(!button_switches(0) && button_switches(1));
  s.settings.relay1_local = true;
  assert(button_switches(0));

  s.display_page = PAGE_GRID;
  int first = 0, relay = 0;
  for (int id = 1; id < 100; id++) {
    if (tile_for(id) == 1) first = id;
    if (tile_for(id) == 3) relay = id;
  }
  assert(needs_ha(PAGE_GRID, first) && !needs_ha(PAGE_GRID, relay));
  assert(!needs_ha(PAGE_HOME, HOME_CLOCK) && !needs_ha(PAGE_DETAILS, DETAILS_BACK) && !needs_ha(PAGE_TIMER, TIMER_START));
  assert(needs_ha(PAGE_NOTIFY, NOTIFY_ACTION) && !needs_ha(PAGE_NOTIFY, NOTIFY_OK));
  assert(needs_ha(PAGE_WAKEUP, WAKEUP_SAVE) && !needs_ha(PAGE_WAKEUP, WAKEUP_CANCEL) && !needs_ha(PAGE_WAKEUP_OPT, WAKEUP_BACK));
  assert(needs_ha(PAGE_THERMOSTAT, CLIMATE_UP) && needs_ha(PAGE_ALARM, MODE_ZONE) &&
         needs_ha(PAGE_ALARM_CODE, ALARM_KEY_1) && !needs_ha(PAGE_ALARM_CODE, ALARM_CODE_BACK));
  s.climate_shown = SOURCE_PANEL;
  assert(!needs_ha(PAGE_THERMOSTAT, CLIMATE_UP));
  assert(temp_in_text().substr(0, 4) == "21.4");  // the panel's own sensor, not the last value of Home Assistant
  s.timer.running = true;
  assert(status_text().substr(0, 5) == "Timer");
  api->clients.clear();
  s = old_state;
}

// The alarm page (ADR 0053): which button a touch is, what the check sends, and that no code stays on the panel.
static void test_alarm() {
  auto &s = state();
  const auto old_state = s;
  auto &a = s.alarm;
  a = {};
  const auto keys = [] {
    std::string out;
    for (int zone = 0; zone < MODE_ZONES; zone += 3) {
      const auto *m = alarm_mode_for(MODE_ZONE + zone);
      out += m == nullptr ? "-" : m->key;
    }
    return out;
  };
  assert(keys() == "----");
  a.modes[1] = {"Off", "x"};  // a gap before it
  assert(keys() == "xxxx");
  a.modes[3] = {"Night", "n"};
  assert(keys() == "xxnn");
  a.modes[0] = {"Home", "h"};
  a.modes[2] = {"Away", "a"};
  assert(keys() == "hxan" && alarm_mode_for(MODE_ZONE + MODE_ZONES) == nullptr && alarm_mode_for(TOP_CLOSE) == nullptr);
  assert(alarm_page() == PAGE_ALARM);
  a.ok = "x";
  assert(alarm_page() == PAGE_ALARM_CODE && a.chosen == "x");
  a.code_required = false;
  assert(alarm_page() == PAGE_ALARM);
  a.error = "Wrong code";
  a.tap(ALARM_KEY_4), a.tap(ALARM_KEY_0);
  assert(a.code == "40" && a.error.empty());
  a.tap(ALARM_KEY_DEL);
  assert(a.code == "4");
  for (int n = 0; n < 20; n++) a.tap(ALARM_KEY_1);
  assert(a.code.size() == ALARM_CODE_MAX);
  a.forget();
  assert(a.code.empty());

  // Each change over the open page looks the same as the page drawn anew
  s.display_page = PAGE_HOME;
  a = {};
  a.title = "Alarm Systeem";
  static const uint16_t green = 0x07E8, red = 0xF8A2;
  const auto steps = {
      +[](Alarm &x) { x.state = "Uitgeschakeld", x.color = green, x.icon = ICON_SHIELD_OFF, x.info = "Sinds 08:12", x.active = "disarm";
                      x.modes[0] = {"Uit", "disarm"}, x.modes[1] = {"Afwezig", "arm_away"}, x.modes[2] = {"Thuis", "arm_home"};
                      x.modes[3] = {"Vakantie", "arm_vacation"}; },
      +[](Alarm &x) { x.state = "Afwezig", x.color = red, x.icon = ICON_LOCK, x.info = "Sinds 21:14", x.active = "arm_away"; },
      +[](Alarm &x) { x.error = "Er staat een raam open"; },
      +[](Alarm &x) { x.modes[3] = {}, x.modes[2] = {"Nacht", "arm_night"}, x.error = "", x.info = ""; },
      +[](Alarm &x) { x.modes[1] = x.modes[2] = {}, x.state = "Alarm!", x.icon = "", x.active = ""; },
      +[](Alarm &x) { x.modes[0] = {}; },
      +[](Alarm &x) { x.modes[0] = {"Uit", "disarm"}, x.chosen = "disarm", x.color = red; },  // from here the keypad
      +[](Alarm &x) { x.code = "12"; },
      +[](Alarm &x) { x.code = "1234567"; },
      +[](Alarm &x) { x.code = "", x.error = "Verkeerde code"; },
      +[](Alarm &x) { x.error = "", x.chosen = "arm_away", x.color = green, x.modes[1] = {"Afwezig", "arm_away"}; }};
  s.settings.language = "nl";
  int n = 0;
  picture("alarm_0");
  open(PAGE_ALARM);
  for (const auto step : steps) {
    const std::string name = "alarm_" + std::to_string(++n);
    picture(name.c_str());
    step(a);
    const uint8_t page = n < 7 ? PAGE_ALARM : PAGE_ALARM_CODE;
    if (s.display_page == page) draw_page();
    else open(page);
    picture((name + "_fresh").c_str());
    open(page);
  }
  s = old_state;
}
