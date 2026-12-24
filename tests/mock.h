#pragma once
// Just enough of ESPHome to compile esphome/nspanel_custom.h on a computer. The display prints its commands.
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <map>
#include <string>
#include <vector>

#define ESPHOME_PROJECT_VERSION "0.13.10"
#define ESP_LOGE(...)
#define ESP_LOGW(...)
#define ESP_LOGI(...)
#define ESP_LOGD(...)
#define ESP_OK 0
#define HTTP_METHOD_HEAD 0
typedef int esp_err_t;
struct esp_http_client_config_t { const char *url; int method, timeout_ms; };
typedef void *esp_http_client_handle_t;
inline void *esp_http_client_init(void *) { return nullptr; }
inline int esp_http_client_perform(void *) { return 0; }
inline int esp_http_client_get_status_code(void *) { return 0; }
inline void esp_http_client_cleanup(void *) {}
inline const char *esp_err_to_name(int) { return ""; }
struct wifi_sta_list_t { int num; };
inline int esp_wifi_ap_get_sta_list(wifi_sta_list_t *) { return 1; }
// Flash with one value per key
enum { NVS_READONLY, NVS_READWRITE };
typedef int nvs_handle_t;
inline std::map<std::string, std::string> flash;
inline int flash_writes = 0;
inline int nvs_open(const char *, int, nvs_handle_t *) { return ESP_OK; }
inline int nvs_get_blob(nvs_handle_t, const char *key, void *out, size_t *size) {
  if (!flash.count(key)) return 1;
  if (out) memcpy(out, flash[key].data(), *size);
  *size = flash[key].size();
  return ESP_OK;
}
inline int nvs_set_blob(nvs_handle_t, const char *key, const void *data, size_t size) {
  flash[key].assign(static_cast<const char *>(data), size);
  flash_writes++;
  return ESP_OK;
}
inline int nvs_commit(nvs_handle_t) { return ESP_OK; }
inline void nvs_close(nvs_handle_t) {}

namespace esphome {
inline uint32_t now_ms = 0;
inline uint32_t millis() { return now_ms; }
inline void delay(uint32_t) {}
inline uint32_t fnv1_hash(const char *) { return 0; }
struct ESPPreferenceObject {
  template<typename T> bool load(T *) { return false; }
  template<typename T> bool save(const T *) { return true; }
};
struct Preferences {
  template<typename T> ESPPreferenceObject make_preference(uint32_t, bool) { return {}; }
  bool sync() { return true; }
};
static Preferences *global_preferences = nullptr;
namespace time {
struct ParsedTimezone { int32_t std_offset_seconds; };
inline ParsedTimezone global_tz{};
inline void set_global_tz(const ParsedTimezone &tz) { global_tz = tz; }
inline const ParsedTimezone &get_global_tz() { return global_tz; }
}  // namespace time
namespace watchdog { struct WatchdogManager { explicit WatchdogManager(uint32_t) {} }; }
namespace uart {
struct UARTComponent {
  uint32_t get_baud_rate() { return 0; }
  void set_baud_rate(uint32_t) {}
  void load_settings(bool) {}
  void write_str(const char *) {}
  void write_array(const uint8_t *, size_t) {}
  void write_byte(uint8_t) {}
  void flush() {}
};
}  // namespace uart
struct ESPTime {
  uint8_t hour, minute, day_of_week, month;
  tm t;
  bool is_valid() const { return true; }
  std::string strftime(const std::string &format) {
    char out[128];
    return std::string(out, ::strftime(out, sizeof(out), format.c_str(), &t));
  }
};
namespace api {
struct APIConnection {
  const char *name;
  const char *get_name() const { return name; }
};
struct APIServer {
  std::vector<APIConnection *> clients;
  bool states{false};  // a client subscribed to the states
  bool is_connected(bool) const { return states; }
  const std::vector<APIConnection *> &active_clients() const { return clients; }
};
inline APIServer *global_api_server = new APIServer;
}  // namespace api
namespace nextion {
struct Nextion {
  bool sleeping{false};
  void (*on_command)(Nextion *){nullptr};
  bool send_command_printf(const char *format, ...) {
    if (sleeping) return false;  // as ESPHome does
    if (on_command) {
      on_command(this);
      return true;
    }
    va_list args;
    va_start(args, format);
    vprintf(format, args);
    va_end(args);
    puts("");
    return true;
  }
  bool send_command(const char *command) { return send_command_printf("%s", command); }
  void set_component_text(const char *c, const char *v) { send_command_printf("%s.txt=\"%s\"", c, v); }
  void set_component_font_color(const char *c, uint16_t v) { send_command_printf("%s.pco=%u", c, v); }
  void set_component_pressed_font_color(const char *c, uint16_t v) { send_command_printf("%s.pco2=%u", c, v); }
  void set_component_background_color(const char *c, uint16_t v) { send_command_printf("%s.bco=%u", c, v); }
  void set_component_pressed_background_color(const char *c, uint16_t v) { send_command_printf("%s.bco2=%u", c, v); }
  void show_component(const char *c) { send_command_printf("vis %s,1", c); }
  void hide_component(const char *c) { send_command_printf("vis %s,0", c); }
  void add_waveform_data(int c, int channel, int v) { send_command_printf("add %d,%d,%d", c, channel, v); }
  void goto_page(const char *page) { send_command_printf("page %s", page); }
  void sleep(bool on) { if (!on) puts("sleep=0"); }
  bool is_sleeping() { return sleeping; }
  bool is_setup() { return true; }
  void set_backlight_brightness(float) {}
  size_t queued{0}, answers{0};
  size_t queue_size() { return queued; }
  size_t available() { return answers * 4; }
  void upload_tft(uint32_t) {}
};
}  // namespace nextion
}  // namespace esphome
