#pragma once
// Developer hardware/firmware panel for OpenToy CrowPanel ESP32-P4 (Weather & Climate + Print Gallery)

#include "esphome/components/light/light_state.h"
#include "esphome/components/logger/logger.h"
#include "esphome/components/wifi/wifi_component.h"
#include "esphome/core/version.h"
#include "esp_heap_caps.h"
#include "esp_ota_ops.h"
#include "lvgl.h"
#include <cmath>
#include <cstring>

namespace home_dashboard {
class DeveloperPanel {
 public:
  static constexpr int FIRMWARE = 1;
  static constexpr int HARDWARE = 2;

  void configure(esphome::light::LightState *backlight, const char *model,
                 const char *display, const char *touch, bool *auto_rotation = nullptr) {
    backlight_ = backlight;
    model_ = model;
    display_ = display;
    touch_ = touch;
    auto_rotation_ = auto_rotation;
  }

  template<class Dashboard>
  void build(Dashboard &ui, lv_obj_t *firmware, lv_obj_t *hardware, lv_event_cb_t back) {
    auto *firmware_details = details(ui, firmware, "Firmware", "Release and connection details", back);
    char build_time[esphome::Application::BUILD_TIME_STR_SIZE];
    esphome::App.get_build_time_string(build_time);
    const auto *partition = esp_ota_get_running_partition();
    row(ui, firmware_details, 0, "Release", ESPHOME_PROJECT_VERSION);
    row(ui, firmware_details, 1, "Compiled", build_time);
    row(ui, firmware_details, 2, "ESPHome", ESPHOME_VERSION);
    row(ui, firmware_details, 3, "Node", esphome::App.get_name().c_str());
    row(ui, firmware_details, 4, "OTA", "Password protected");
    row(ui, firmware_details, 5, "Running slot", partition ? partition->label : "Unavailable");

    auto *firmware_settings = settings(ui, firmware);
    ui.label(firmware_settings, "Logging", 18, 57, 420, ui.body_, ui.WHITE);
    log_buttons_[0] = control(ui, firmware_settings, "Normal", 18, 85, 132, LOG_NORMAL);
    log_buttons_[1] = control(ui, firmware_settings, "Debug", 164, 85, 132, LOG_DEBUG);
    ui.label(firmware_settings, "Debug logging lasts until restart.", 18, 143, 448, ui.body_, ui.MUTED);
    restart_ = control(ui, firmware_settings, "Restart panel", 18, 194, 218, RESTART);
    restart_hint_ = ui.label(firmware_settings, "", 18, 252, 448, ui.body_, ui.MUTED);

    auto *hardware_details = details(ui, hardware, "Hardware", "Board, memory and network", back);
    row(ui, hardware_details, 0, "Board", model_);
    row(ui, hardware_details, 1, "Display", display_);
    row(ui, hardware_details, 2, "Touch", touch_);
    memory_[0] = row(ui, hardware_details, 3, "Internal heap", "");
    memory_[1] = row(ui, hardware_details, 4, "PSRAM", "");
    network_ = row(ui, hardware_details, 5, "Wi-Fi", "");

    auto *hardware_settings = settings(ui, hardware);
    ui.label(hardware_settings, "Display brightness", 18, 57, 420, ui.body_, ui.WHITE);
    const char *labels[] = {"25%", "55%", "100%"};
    for (int i = 0; i < 3; ++i)
      brightness_buttons_[i] = control(ui, hardware_settings, labels[i], 18 + i * 146, 85, 132, BRIGHTNESS_25 + i);
    brightness_ = ui.label(hardware_settings, "", 18, 143, 448, ui.body_, ui.MUTED);
    if (auto_rotation_) {
      rotation_ = control(ui, hardware_settings, "Auto-rotation", 18, 194, 218, ROTATION);
      ui.label(hardware_settings, "Tap to lock or follow the current orientation.", 18, 252, 448, ui.body_, ui.MUTED);
    }
  }

  void on_show(int page) {
    if (page != page_) restart_armed_ = false;
    page_ = page;
    refresh();
  }

  void refresh() {
    if (page_ == FIRMWARE) {
      if (restart_armed_ && millis() - restart_armed_at_ >= 5000) restart_armed_ = false;
      const bool debug = esphome::logger::global_logger->get_log_level() >= ESPHOME_LOG_LEVEL_DEBUG;
      select(log_buttons_[0], !debug);
      select(log_buttons_[1], debug);
      update_label(lv_obj_get_child(restart_, 0), restart_armed_ ? "Confirm restart" : "Restart panel");
      update_label(restart_hint_, restart_armed_ ? "Tap again within 5 seconds." : "Restarts this display.");
      lv_obj_set_style_bg_color(restart_, lv_color_hex(restart_armed_ ? 0x8C463C : 0x101C24), 0);
    } else if (page_ == HARDWARE) {
      show_memory(memory_[0], MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
      show_memory(memory_[1], MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
      char text[80];
      auto *wifi = esphome::wifi::global_wifi_component;
      if (wifi && wifi->is_connected()) {
        char ip[esphome::network::IP_ADDRESS_BUFFER_SIZE];
        wifi->get_ip_addresses()[0].str_to(ip);
        snprintf(text, sizeof(text), "%s  |  %d dBm", ip, int(wifi->wifi_rssi()));
      } else {
        snprintf(text, sizeof(text), "Disconnected");
      }
      update_label(network_, text);

      const int percent = backlight_ && backlight_->remote_values.is_on()
                              ? int(std::lround(backlight_->remote_values.get_brightness() * 100)) : 0;
      snprintf(text, sizeof(text), "Current brightness: %d%%", percent);
      update_label(brightness_, text);
      for (int i = 0; i < 3; ++i) select(brightness_buttons_[i], percent == BRIGHTNESS_PRESETS[i]);
      if (auto_rotation_) {
        update_label(lv_obj_get_child(rotation_, 0), *auto_rotation_ ? "Auto-rotation on" : "Auto-rotation locked");
        select(rotation_, *auto_rotation_);
      }
    }
  }

 private:
  enum Action { LOG_NORMAL, LOG_DEBUG, RESTART, BRIGHTNESS_25, BRIGHTNESS_55, BRIGHTNESS_100, ROTATION };
  static constexpr int BRIGHTNESS_PRESETS[] = {25, 55, 100};
  static constexpr uint32_t BUTTON_BG = 0x101C24;
  esphome::light::LightState *backlight_ = nullptr;
  const char *model_ = "", *display_ = "", *touch_ = "";
  bool *auto_rotation_ = nullptr;
  lv_obj_t *log_buttons_[2]{}, *brightness_buttons_[3]{}, *memory_[2]{};
  lv_obj_t *network_ = nullptr, *brightness_ = nullptr, *rotation_ = nullptr;
  lv_obj_t *restart_ = nullptr, *restart_hint_ = nullptr;
  bool restart_armed_ = false;
  uint32_t restart_armed_at_ = 0;
  int page_ = -1;

  template<class Dashboard>
  lv_obj_t *details(Dashboard &ui, lv_obj_t *view, const char *heading, const char *sub, lv_event_cb_t back) {
    ui.label(view, heading, 24, 0, 740, ui.value_, ui.WHITE);
    ui.label(view, sub, 24, 49, 740, ui.body_, ui.MUTED);
    auto *close = ui.button(view, "Done", 872, 12, 128, 42);
    lv_obj_add_event_cb(close, back, LV_EVENT_CLICKED, &ui);
    auto *card = ui.box(view, 24, 88, 476, 326, ui.CARD, 16);
    ui.label(card, "System", 18, 16, 440, ui.title_, ui.WHITE);
    return card;
  }
  template<class Dashboard>
  lv_obj_t *settings(Dashboard &ui, lv_obj_t *view) {
    auto *card = ui.box(view, 524, 88, 476, 326, ui.CARD, 16);
    ui.label(card, "Controls", 18, 16, 440, ui.title_, ui.WHITE);
    return card;
  }
  template<class Dashboard>
  lv_obj_t *row(Dashboard &ui, lv_obj_t *card, int index, const char *name, const char *value) {
    const int y = 60 + index * 42;
    ui.label(card, name, 18, y, 160, ui.body_, ui.MUTED);
    auto *val = ui.label(card, value, 176, y, 284, ui.body_, ui.WHITE);
    lv_obj_set_style_text_align(val, LV_TEXT_ALIGN_RIGHT, 0);
    return val;
  }
  template<class Dashboard>
  lv_obj_t *control(Dashboard &ui, lv_obj_t *card, const char *text, int x, int y, int w, int action) {
    auto *b = ui.button(card, text, x, y, w, 42);
    lv_obj_set_style_bg_color(b, lv_color_hex(BUTTON_BG), 0);
    lv_obj_set_user_data(b, reinterpret_cast<void *>(intptr_t(action)));
    lv_obj_add_event_cb(b, on_action, LV_EVENT_CLICKED, this);
    return b;
  }
  static void update_label(lv_obj_t *obj, const char *text) {
    if (obj && std::strcmp(lv_label_get_text(obj), text) != 0) lv_label_set_text(obj, text);
  }
  static void select(lv_obj_t *btn, bool active) {
    if (!btn) return;
    lv_obj_set_style_bg_color(btn, lv_color_hex(active ? 0xA9D9BE : BUTTON_BG), 0);
    lv_obj_set_style_text_color(lv_obj_get_child(btn, 0), lv_color_hex(active ? 0x101C24 : 0xEFF4EF), 0);
  }
  static void show_memory(lv_obj_t *lbl, uint32_t caps) {
    if (!lbl) return;
    char text[48];
    snprintf(text, sizeof(text), "%u KB free", unsigned(heap_caps_get_free_size(caps) / 1024));
    update_label(lbl, text);
  }
  static void on_action(lv_event_t *e) {
    auto *self = static_cast<DeveloperPanel *>(lv_event_get_user_data(e));
    auto *target = static_cast<lv_obj_t *>(lv_event_get_target(e));
    int act = int(intptr_t(lv_obj_get_user_data(target)));
    if (act == LOG_NORMAL) {
      esphome::logger::global_logger->set_log_level(ESPHOME_LOG_LEVEL_INFO);
    } else if (act == LOG_DEBUG) {
      esphome::logger::global_logger->set_log_level(ESPHOME_LOG_LEVEL_DEBUG);
    } else if (act == RESTART) {
      if (self->restart_armed_ && millis() - self->restart_armed_at_ < 5000) {
        esphome::App.safe_reboot();
      } else {
        self->restart_armed_ = true;
        self->restart_armed_at_ = millis();
      }
    } else if (act >= BRIGHTNESS_25 && act <= BRIGHTNESS_100) {
      if (self->backlight_) {
        auto call = self->backlight_->turn_on();
        call.set_brightness(BRIGHTNESS_PRESETS[act - BRIGHTNESS_25] / 100.0f);
        call.perform();
      }
    } else if (act == ROTATION && self->auto_rotation_) {
      *self->auto_rotation_ = !*self->auto_rotation_;
    }
    self->refresh();
  }
};
}  // namespace home_dashboard
