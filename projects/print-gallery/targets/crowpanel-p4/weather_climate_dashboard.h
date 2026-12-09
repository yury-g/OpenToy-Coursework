#pragma once
// OpenToy CrowPanel ESP32-P4 Dashboard (0.7.0):
//   - Unified single-panel Weather & Climate screen (current conditions, clothing advice,
//     3-day forecast, next 6 hours forecast, and 24-hour outdoor temperature & humidity trends).
//   - Full-screen 1024x600 Print Gallery (17 public-domain artworks).
//   - No indoor air-quality sensors and no cameras.

#include "esphome.h"
#include "esphome/components/json/json_util.h"
#include "lvgl.h"
#include "developer_panel.h"
#include "gallery_view.h"
#include "esp_ota_ops.h"
#include "esp_partition.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>

namespace home_dashboard {

class Dashboard {
  friend class DeveloperPanel;
  friend class PrintGalleryView;

 public:
  void configure_developer(esphome::light::LightState *backlight) {
    developer_.configure(backlight, "CrowPanel DHE04209D · ESP32-P4", "1024 x 600 MIPI DSI", "GT911 capacitive");
  }

  void begin(const lv_font_t *body, const lv_font_t *title, const lv_font_t *value, const lv_font_t *hero) {
    body_ = body;
    title_ = title;
    value_ = value;
    hero_ = hero;

    root_ = lv_screen_active();
    lv_obj_set_style_bg_color(root_, color(BG), 0);
    lv_obj_set_style_pad_all(root_, 0, 0);
    lv_obj_remove_flag(root_, LV_OBJ_FLAG_SCROLLABLE);

    label(root_, "WEATHER & CLIMATE", 24, 18, 380, title_, WHITE);
    build_wifi_icon();
    status_ = label(root_, "Connecting...", 78, 52, 590, body_, MUTED);
    clock_ = label(root_, "--:--", 710, 7, 290, value_, WHITE);
    date_ = label(root_, "Setting local time", 700, 55, 300, body_, MUTED);
    lv_obj_set_style_text_align(clock_, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_set_style_text_align(date_, LV_TEXT_ALIGN_RIGHT, 0);

    // Page 0: Unified Weather & Climate, Page 1: Firmware, Page 2: Hardware, Page 3: Print Gallery
    for (int i = 0; i <= DeveloperPanel::HARDWARE; ++i) {
      views_[i] = box(root_, 0, 96, 1024, 428, BG, 0);
      lv_obj_add_flag(views_[i], LV_OBJ_FLAG_HIDDEN);
    }
    views_[PrintGalleryView::PAGE_ID] = box(root_, 0, 0, 1024, 600, 0xF7F2E5, 0);
    lv_obj_add_flag(views_[PrintGalleryView::PAGE_ID], LV_OBJ_FLAG_HIDDEN);

    build_weather_climate();
    developer_.build(*this, views_[DeveloperPanel::FIRMWARE], views_[DeveloperPanel::HARDWARE], developer_back_event);

    // Clean 2-tab bottom navigation bar: Weather & Climate | Print Gallery
    nav_[0] = button(root_, "Weather & Climate", 24, 542, 220, 42);
    lv_obj_set_user_data(nav_[0], reinterpret_cast<void *>(intptr_t(0)));
    lv_obj_add_event_cb(nav_[0], nav_event, LV_EVENT_CLICKED, this);

    nav_[1] = button(root_, "Print Gallery", 258, 542, 184, 42);
    lv_obj_set_user_data(nav_[1], reinterpret_cast<void *>(intptr_t(1)));
    lv_obj_add_event_cb(nav_[1], nav_event, LV_EVENT_CLICKED, this);

    footer_ = label(root_, "OpenToy · Weather, Climate & 17-Slide Gallery", 460, 555, 540, body_, MUTED);
    lv_obj_set_style_text_align(footer_, LV_TEXT_ALIGN_RIGHT, 0);

    gallery_.build(*this, views_[PrintGalleryView::PAGE_ID], gallery_weather_event);
    lv_obj_move_foreground(views_[PrintGalleryView::PAGE_ID]);

    lv_obj_remove_flag(root_, LV_OBJ_FLAG_GESTURE_BUBBLE);
    lv_obj_add_event_cb(root_, gesture_event, LV_EVENT_GESTURE, this);

    show(0);
    if (!payload_.empty()) receive(payload_);
    if (!outdoor_payload_.empty()) receive_outdoor(outdoor_payload_);
  }

  void show(int page) {
    if (!root_ || page < 0 || page > PrintGalleryView::PAGE_ID) return;
    if (page == 0 || page == PrintGalleryView::PAGE_ID) prior_page_ = page;
    page_ = page;
    developer_.on_show(page);
    for (int i = 0; i <= PrintGalleryView::PAGE_ID; ++i) {
      if (i == page) lv_obj_remove_flag(views_[i], LV_OBJ_FLAG_HIDDEN);
      else lv_obj_add_flag(views_[i], LV_OBJ_FLAG_HIDDEN);
    }
    for (int i = 0; i < 2; ++i) {
      const bool active = (i == 0 && page == 0) || (i == 1 && page == PrintGalleryView::PAGE_ID);
      lv_obj_set_style_bg_color(nav_[i], color(active ? ACCENT : CARD), 0);
      lv_obj_set_style_text_color(lv_obj_get_child(nav_[i], 0), color(active ? BG : WHITE), 0);
    }
    if (page == PrintGalleryView::PAGE_ID) {
      lv_obj_move_foreground(views_[PrintGalleryView::PAGE_ID]);
      gallery_.on_show();
    }
    ESP_LOGI("home_dashboard", "Screen %d selected", page);
  }

  void set_icon(int index, esphome::image::Image *image) { art_sources_[index] = image->get_lv_image_dsc(); }

  void receive_outdoor(const std::string &payload) {
    outdoor_payload_ = payload;
    esphome::json::parse_json(payload, [this](JsonObject data) {
      for (int m = 0; m < 2; ++m) {
        HistorySeries &s = outdoor_history_[m];
        s.count = 0;
        JsonArray points = data["points"].as<JsonArray>();
        for (JsonArray point : points) {
          if (s.count == 24) break;
          if (point[0].isNull() || point[m + 1].isNull()) continue;
          s.times[s.count] = point[0].as<uint32_t>();
          s.values[s.count++] = point[m + 1].as<float>();
        }
      }
      ESP_LOGI("home_dashboard", "Outdoor climate history loaded: %d temp, %d humidity hours",
               outdoor_history_[0].count, outdoor_history_[1].count);
      return true;
    });
    if (root_) update_outdoor_plots();
  }

  void receive(const std::string &payload) {
    payload_ = payload;
    if (!root_) return;
    bool parsed = esphome::json::parse_json(payload, [this](JsonObject data) {
      JsonObject weather = data["weather"];
      condition_ = weather["condition"] | "unavailable";
      outdoor_temp_ = weather["temperature"].isNull() ? NAN : weather["temperature"].as<float>();
      outdoor_humidity_ = weather["humidity"].isNull() ? NAN : weather["humidity"].as<float>();

      set(temp_, number(weather["temperature"], 0, "°"));
      set(condition_label_, human(condition_));
      draw_weather(main_art_, condition_);
      set(weather_line_,
          "Wind " + number(weather["wind"], 0, " mph") +
          "   Humidity " + number(weather["humidity"], 0, "%") +
          (weather["apparent"].isNull() ? "" : "   Feels " + number(weather["apparent"], 0, "°")));

      JsonObject forecast = data["forecast"];
      JsonArray days = forecast["daily"];
      JsonObject today = days.size() ? days[0].as<JsonObject>() : JsonObject();
      set(range_, "High " + number(today["high"], 0, "°") + "   Low " + number(today["low"], 0, "°"));

      double temp = weather["apparent"].isNull()
                        ? (weather["temperature"].isNull() ? NAN : weather["temperature"].as<double>())
                        : weather["apparent"].as<double>();
      JsonArray hours = forecast["hourly"];
      double outing_min = temp, outing_max = temp;
      bool rain = false, snow = false;
      for (JsonObject hour : hours) {
        if (!hour["temperature"].isNull()) {
          double t = hour["temperature"].as<double>();
          outing_min = std::isnan(outing_min) ? t : std::min(outing_min, t);
          outing_max = std::isnan(outing_max) ? t : std::max(outing_max, t);
        }
        std::string c = hour["condition"] | "";
        rain = rain || c.find("rain") != std::string::npos || c == "pouring" ||
               (!hour["rain"].isNull() && hour["rain"].as<double>() > 0.03);
        snow = snow || c.find("snow") != std::string::npos;
      }

      std::string dress = "Now: " + clothing(temp);
      if (!std::isnan(outing_max) && !std::isnan(temp) && outing_max - temp >= 8) dress += " · Lighter layers later";
      else if (!std::isnan(outing_min) && !std::isnan(temp) && temp - outing_min >= 8) dress += " · Extra layer later";
      else if (snow) dress += " · Warm, grippy shoes";
      else if (rain) dress += " · Bring an umbrella";
      set(dress_, dress);

      lv_image_set_src(clothing_icon_, art_sources_[!std::isnan(temp) && temp < 65 ? 8 : 9]);
      lv_image_set_src(accessory_icon_, art_sources_[rain || snow ? 10 : 11]);
      if (rain || snow || condition_ == "sunny") lv_obj_remove_flag(accessory_icon_, LV_OBJ_FLAG_HIDDEN);
      else lv_obj_add_flag(accessory_icon_, LV_OBJ_FLAG_HIDDEN);

      std::string outing = "Wear: " + clothing(outing_min);
      if (snow) outing += " · Warm shoes";
      else if (rain) outing += " · Umbrella";
      else if (condition_ == "sunny") outing += " · Sunglasses";
      else if (!weather["wind"].isNull() && weather["wind"].as<double>() >= 15) outing += " · Windproof";
      set(outing_hint_, outing);

      for (int i = 0; i < 6; ++i) {
        JsonObject hour = i < int(hours.size()) ? hours[i].as<JsonObject>() : JsonObject();
        set(hour_times_[i], hour["time"] | "--");
        set(hour_temps_[i], number(hour["temperature"], 0, "°"));
        set(hour_conditions_[i], short_condition(hour["condition"] | "unknown"));
        draw_weather(hour_art_[i], hour["condition"] | "unknown");
        set(hour_rain_[i], number(hour["rain"], 2, "\""));
      }
      for (int i = 0; i < 3; ++i) {
        JsonObject day = i < int(days.size()) ? days[i].as<JsonObject>() : JsonObject();
        set(day_labels_[i], day["day"] | "Forecast");
        set(day_values_[i], number(day["high"], 0, "°") + " / " + number(day["low"], 0, "°"));
        set(day_conditions_[i], human(day["condition"] | "unknown"));
        draw_weather(day_art_[i], day["condition"] | "unknown");
      }

      last_received_ = millis();
      update_outdoor_headers();
      ESP_LOGI("home_dashboard", "Rendered weather & climate snapshot");
      return true;
    });
    if (!parsed) ESP_LOGW("home_dashboard", "Invalid weather payload");
  }

  void tick(esphome::ESPTime now, bool connected) {
    if (!root_) return;
    developer_.refresh();
    if (page_ == PrintGalleryView::PAGE_ID) gallery_.tick();
    if (now.is_valid()) {
      char text[20];
      snprintf(text, sizeof(text), "%u:%02u %s",
               unsigned(now.hour % 12 ? now.hour % 12 : 12), unsigned(now.minute), now.hour < 12 ? "AM" : "PM");
      set(clock_, text);
      set(date_, now.strftime("%A, %B %d"));
    }
    const bool fresh = last_received_ && millis() - last_received_ < 120000;
    update_wifi_icon();
    set(status_, connected && fresh ? ("Live weather · Wi-Fi " + wifi_description_)
                                    : (last_received_ ? "Offline · Last received forecast" : "Waiting for weather data"));
    lv_obj_set_style_text_color(status_, color(connected && fresh ? ACCENT : MUTED), 0);
  }

  void network_signal(float value) { wifi_dbm_ = value; }

  void firmware_status() {
    const esp_partition_t *p = esp_ota_get_running_partition();
    uint8_t digest[32];
    char hex[65];
    if (!p || esp_partition_get_sha256(p, digest) != ESP_OK) return;
    for (int i = 0; i < 32; ++i) snprintf(hex + 2 * i, 3, "%02x", digest[i]);
    ESP_LOGI("firmware_status", "RUNNING %s 0x%08x SHA256 %s", p->label, unsigned(p->address), hex);
  }

  void capture_release() {
    if (capture_) {
      lv_draw_buf_destroy(capture_);
      capture_ = nullptr;
    }
  }
  void capture() {
    if (!root_) return;
    capture_release();
    lv_obj_update_layout(root_);
    capture_ = lv_snapshot_take(lv_screen_active(), LV_COLOR_FORMAT_RGB565);
    if (!capture_) {
      ESP_LOGE("dash_capture", "Snapshot allocation failed");
      return;
    }
    capture_offset_ = millis();
    ESP_LOGI("dash_capture", "BEGIN %u %u %u %u", unsigned(capture_->header.w), unsigned(capture_->header.h),
             unsigned(capture_->header.stride), unsigned(capture_->data_size));
  }
  void capture_read(int offset) {
    if (!capture_ || offset < 0 || uint32_t(offset) >= capture_->data_size) return;
    const uint32_t count = std::min<uint32_t>(768, capture_->data_size - uint32_t(offset));
    char line[1537];
    constexpr char hex[] = "0123456789abcdef";
    for (uint32_t i = 0; i < count; ++i) {
      uint8_t b = capture_->data[offset + i];
      line[2 * i] = hex[b >> 4];
      line[2 * i + 1] = hex[b & 15];
    }
    line[count * 2] = 0;
    ESP_LOGI("dash_capture", "DATA %u %s", unsigned(offset), line);
  }
  void stream_capture() {
    if (capture_ && millis() - capture_offset_ > 600000) capture_release();
  }

 private:
  static constexpr uint32_t BG = 0x101C24, CARD = 0x1C2C35, WHITE = 0xEFF4EF, MUTED = 0x9AAEB4, ACCENT = 0xA9D9BE;
  DeveloperPanel developer_;
  PrintGalleryView gallery_;
  int prior_page_ = 0, page_ = 0;
  lv_obj_t *root_ = nullptr, *views_[PrintGalleryView::PAGE_ID + 1]{}, *nav_[2]{};
  lv_obj_t *clock_ = nullptr, *date_ = nullptr, *status_ = nullptr, *footer_ = nullptr;
  lv_obj_t *temp_ = nullptr, *condition_label_ = nullptr, *range_ = nullptr, *weather_line_ = nullptr, *dress_ = nullptr;
  lv_obj_t *outing_hint_ = nullptr, *clothing_icon_ = nullptr, *accessory_icon_ = nullptr;
  lv_obj_t *day_labels_[3]{}, *day_values_[3]{}, *day_conditions_[3]{};
  lv_obj_t *hour_times_[6]{}, *hour_temps_[6]{}, *hour_conditions_[6]{}, *hour_rain_[6]{};
  const lv_font_t *body_ = nullptr, *title_ = nullptr, *value_ = nullptr, *hero_ = nullptr;
  lv_image_dsc_t *art_sources_[12]{};
  struct WeatherArt { lv_obj_t *root = nullptr; std::string condition = "initial"; int width = 0, height = 0; };
  WeatherArt main_art_, day_art_[3], hour_art_[6];
  std::string payload_, outdoor_payload_, condition_;
  uint32_t last_received_ = 0, capture_offset_ = 0;
  lv_draw_buf_t *capture_ = nullptr;

  struct HistorySeries { uint32_t times[24]{}; float values[24]{}; int count = 0; };
  HistorySeries outdoor_history_[2];
  float outdoor_temp_ = NAN, outdoor_humidity_ = NAN;
  struct MiniPlot {
    lv_obj_t *root = nullptr, *val = nullptr, *high = nullptr, *low = nullptr, *hint = nullptr;
    lv_obj_t *line[23]{}, *dots[24]{};
    lv_point_precise_t points[23][2]{};
    int width = 0, height = 0;
  };
  MiniPlot climate_plots_[2];

  lv_obj_t *wifi_arcs_[3]{}, *wifi_dot_ = nullptr;
  lv_point_precise_t wifi_points_[3][17]{};
  int wifi_level_ = -2;
  float wifi_dbm_ = NAN;
  std::string wifi_description_ = "connecting";

  static lv_color_t color(uint32_t v) { return lv_color_hex(v); }
  static void set(lv_obj_t *lbl, const std::string &text) { if (lbl) lv_label_set_text(lbl, text.c_str()); }

  static std::string clothing(double t) {
    if (std::isnan(t)) return "Weather unavailable";
    if (t < 35) return "Coat, warm layers";
    if (t < 50) return "Jacket + sweater";
    if (t < 65) return "Light jacket";
    if (t < 75) return "Shirt + light layer";
    return "Light, breathable clothes";
  }
  static std::string number(JsonVariantConst v, int precision, const char *suffix) {
    if (v.isNull() || (!v.is<double>() && !v.is<int>())) return "--";
    double value = v.as<double>();
    if (!std::isfinite(value)) return "--";
    char text[48];
    snprintf(text, sizeof(text), "%.*f%s", precision, value, suffix);
    return text;
  }
  static std::string formatted(float value, int decimals = 0, const char *suffix = "") {
    if (!std::isfinite(value)) return "--";
    char text[48];
    snprintf(text, sizeof(text), "%.*f%s", decimals, double(value), suffix);
    return text;
  }
  static std::string human(std::string value) {
    if (value == "unavailable" || value == "unknown" || value.empty()) return "Unavailable";
    if (value == "partlycloudy") return "Partly cloudy";
    if (value == "clear-night") return "Clear night";
    for (char &c : value) if (c == '-') c = ' ';
    value[0] = toupper(value[0]);
    return value;
  }
  static std::string short_condition(std::string value) {
    if (value == "partlycloudy") return "Partly";
    if (value == "clear-night") return "Clear";
    if (value == "lightning-rainy") return "Storm";
    if (value == "pouring") return "Heavy rain";
    return human(value);
  }

  lv_obj_t *box(lv_obj_t *parent, int x, int y, int w, int h, uint32_t fill, int radius = 18) {
    auto *o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(o, color(fill), 0);
    lv_obj_set_style_radius(o, radius, 0);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    return o;
  }
  lv_obj_t *label(lv_obj_t *parent, const std::string &text, int x, int y, int width, const lv_font_t *font, uint32_t ink) {
    auto *l = lv_label_create(parent);
    lv_obj_set_pos(l, x, y);
    lv_obj_set_width(l, width);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, color(ink), 0);
    lv_label_set_long_mode(l, LV_LABEL_LONG_CLIP);
    set(l, text);
    return l;
  }
  lv_obj_t *button(lv_obj_t *parent, const char *text, int x, int y, int w, int h) {
    auto *o = box(parent, x, y, w, h, CARD, 12);
    lv_obj_add_flag(o, LV_OBJ_FLAG_CLICKABLE);
    auto *l = label(o, text, 0, 9, w, body_, WHITE);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_bg_color(o, color(0x45665D), LV_STATE_PRESSED);
    return o;
  }
  void init_art(WeatherArt &art, lv_obj_t *parent, int x, int y, int w, int h) {
    art.root = box(parent, x, y, w, h, BG, 0);
    lv_obj_set_style_bg_opa(art.root, LV_OPA_TRANSP, 0);
    art.width = w;
    art.height = h;
  }
  void draw_weather(WeatherArt &art, const std::string &condition) {
    if (art.condition == condition) return;
    art.condition = condition;
    lv_obj_clean(art.root);
    int index = condition == "sunny" ? 0
              : condition == "partlycloudy" ? 1
              : condition == "clear-night" ? 6
              : condition == "fog" ? 7
              : condition.find("snow") != std::string::npos ? 4
              : condition.find("lightning") != std::string::npos ? 5
              : condition.find("rain") != std::string::npos || condition == "pouring" ? 3 : 2;
    if (condition == "unknown" || condition == "unavailable" || condition.empty()) {
      label(art.root, "--", 10, 10, art.width, body_, MUTED);
      return;
    }
    auto *icon = lv_image_create(art.root);
    lv_image_set_src(icon, art_sources_[index]);
    lv_obj_center(icon);
    lv_image_set_scale(icon, std::min(art.width, art.height) * 256 / 72);
  }
  lv_obj_t *emoji(lv_obj_t *parent, int x, int y, int size, int index) {
    auto *icon = lv_image_create(parent);
    lv_image_set_src(icon, art_sources_[index]);
    lv_obj_set_pos(icon, x - (72 - size) / 2, y - (72 - size) / 2);
    lv_image_set_scale(icon, size * 256 / 72);
    return icon;
  }

  void build_wifi_icon() {
    auto *holder = box(root_, 24, 45, 44, 36, BG, 0);
    lv_obj_remove_flag(holder, LV_OBJ_FLAG_CLICKABLE);
    for (int i = 0; i < 3; ++i) {
      float radius = 8 + 8 * i;
      for (int j = 0; j < 17; ++j) {
        float angle = (225.0f + 90.0f * j / 16.0f) * 3.14159265f / 180.0f;
        wifi_points_[i][j] = {22 + radius * std::cos(angle), 31 + radius * std::sin(angle)};
      }
      wifi_arcs_[i] = lv_line_create(holder);
      lv_line_set_points(wifi_arcs_[i], wifi_points_[i], 17);
      lv_obj_set_style_line_width(wifi_arcs_[i], 3, 0);
      lv_obj_set_style_line_rounded(wifi_arcs_[i], true, 0);
      lv_obj_set_style_line_color(wifi_arcs_[i], color(0x354B50), 0);
    }
    wifi_dot_ = box(holder, 19, 28, 6, 6, 0x354B50, 3);
    lv_obj_remove_flag(wifi_dot_, LV_OBJ_FLAG_CLICKABLE);
  }
  void update_wifi_icon() {
    bool online = esphome::wifi::global_wifi_component && esphome::wifi::global_wifi_component->is_connected();
    int level = !online ? -1 : !std::isfinite(wifi_dbm_) ? 0 : wifi_dbm_ >= -60 ? 3 : wifi_dbm_ >= -70 ? 2 : 1;
    wifi_description_ = level == 3 ? "strong" : level == 2 ? "fair" : level == 1 ? "weak" : level == 0 ? "connected" : "offline";
    if (level == wifi_level_) return;
    wifi_level_ = level;
    uint32_t ink = level == 1 ? 0xFFD078 : ACCENT;
    for (int i = 0; i < 3; ++i) lv_obj_set_style_line_color(wifi_arcs_[i], color(i < level ? ink : 0x354B50), 0);
    lv_obj_set_style_bg_color(wifi_dot_, color(level >= 0 ? ink : 0xE89572), 0);
  }

  void make_mini_plot(MiniPlot &p, lv_obj_t *parent, int x, int y, int w, int h, const char *title, uint32_t stroke) {
    p.root = box(parent, x, y, w, h, 0x14222B, 12);
    p.width = w - 62;
    p.height = h - 38;
    label(p.root, title, 10, 6, 170, body_, MUTED);
    p.val = label(p.root, "--", w - 120, 6, 110, body_, stroke);
    lv_obj_set_style_text_align(p.val, LV_TEXT_ALIGN_RIGHT, 0);
    p.high = label(p.root, "--", 8, 28, 44, body_, MUTED);
    p.low = label(p.root, "--", 8, h - 22, 44, body_, MUTED);
    for (int i = 0; i < 3; ++i) box(p.root, 52, 30 + i * p.height / 2, p.width, 1, 0x2B3D46, 0);
    p.hint = label(p.root, "Waiting for 24h data", 62, h / 2 - 4, w - 72, body_, MUTED);
    for (int k = 0; k < 23; ++k) {
      p.line[k] = lv_line_create(p.root);
      lv_obj_set_pos(p.line[k], 52, 30);
      lv_obj_set_style_line_color(p.line[k], color(stroke), 0);
      lv_obj_set_style_line_width(p.line[k], 3, 0);
      lv_obj_add_flag(p.line[k], LV_OBJ_FLAG_HIDDEN);
    }
    for (int k = 0; k < 24; ++k) {
      p.dots[k] = box(p.root, 0, 0, 5, 5, stroke, 3);
      lv_obj_add_flag(p.dots[k], LV_OBJ_FLAG_HIDDEN);
    }
  }

  void update_outdoor_headers() {
    set(climate_plots_[0].val, formatted(outdoor_temp_, 0, "°F"));
    set(climate_plots_[1].val, formatted(outdoor_humidity_, 0, "%"));
  }

  void update_outdoor_plots() {
    update_outdoor_headers();
    for (int m = 0; m < 2; ++m) {
      MiniPlot &p = climate_plots_[m];
      HistorySeries &s = outdoor_history_[m];
      const bool humidity = (m == 1);
      const bool hidden = lv_obj_has_flag(p.root, LV_OBJ_FLAG_HIDDEN);
      lv_obj_add_flag(p.root, LV_OBJ_FLAG_HIDDEN);
      for (int k = 0; k < 23; ++k) lv_obj_add_flag(p.line[k], LV_OBJ_FLAG_HIDDEN);
      for (int k = 0; k < 24; ++k) lv_obj_add_flag(p.dots[k], LV_OBJ_FLAG_HIDDEN);

      float lo = NAN, hi = NAN;
      uint32_t t_min = UINT32_MAX, t_max = 0;
      int valid = 0;
      for (int k = 0; k < s.count; ++k) {
        if (!std::isfinite(s.values[k])) continue;
        lo = std::isnan(lo) ? s.values[k] : std::min(lo, s.values[k]);
        hi = std::isnan(hi) ? s.values[k] : std::max(hi, s.values[k]);
        t_min = std::min(t_min, s.times[k]);
        t_max = std::max(t_max, s.times[k]);
        ++valid;
      }
      if (valid < 2 || t_max <= t_min) {
        lv_obj_remove_flag(p.hint, LV_OBJ_FLAG_HIDDEN);
        if (!hidden) lv_obj_remove_flag(p.root, LV_OBJ_FLAG_HIDDEN);
        continue;
      }
      lv_obj_add_flag(p.hint, LV_OBJ_FLAG_HIDDEN);
      if (humidity) {
        lo = 0.0f;
        hi = 100.0f;
      } else {
        float pad = std::max(1.5f, (hi - lo) * 0.14f);
        lo = std::floor(lo - pad);
        hi = std::ceil(hi + pad);
      }
      set(p.high, formatted(hi, 0, ""));
      set(p.low, formatted(lo, 0, ""));

      int prev_x = 0, prev_y = 0;
      bool have_prev = false;
      for (int k = 0; k < s.count; ++k) {
        if (!std::isfinite(s.values[k])) { have_prev = false; continue; }
        int px = int(double(s.times[k] - t_min) * p.width / (t_max - t_min));
        int py = int((hi - s.values[k]) * p.height / (hi - lo));
        lv_obj_set_pos(p.dots[k], 50 + px, 28 + py);
        lv_obj_remove_flag(p.dots[k], LV_OBJ_FLAG_HIDDEN);
        if (have_prev && k > 0 && s.times[k] > s.times[k - 1] && s.times[k] - s.times[k - 1] <= 5400) {
          p.points[k - 1][0] = {lv_value_precise_t(prev_x), lv_value_precise_t(prev_y)};
          p.points[k - 1][1] = {lv_value_precise_t(px), lv_value_precise_t(py)};
          lv_line_set_points(p.line[k - 1], p.points[k - 1], 2);
          lv_obj_remove_flag(p.line[k - 1], LV_OBJ_FLAG_HIDDEN);
        }
        prev_x = px;
        prev_y = py;
        have_prev = true;
      }
      if (!hidden) lv_obj_remove_flag(p.root, LV_OBJ_FLAG_HIDDEN);
    }
  }

  void build_weather_climate() {
    // 1. Top-Left: OUTSIDE NOW hero card (604x180)
    auto *weather = box(views_[0], 24, 0, 604, 180, 0xDDE8D7);
    label(weather, "OUTSIDE NOW", 22, 15, 170, body_, 0x465B4B);
    temp_ = label(weather, "--°", 20, 37, 170, hero_, 0x20392C);
    condition_label_ = label(weather, "Weather loading", 204, 26, 218, title_, 0x20392C);
    range_ = label(weather, "High --   Low --", 204, 66, 218, body_, 0x465B4B);
    weather_line_ = label(weather, "Waiting for weather service", 22, 114, 560, body_, 0x465B4B);
    clothing_icon_ = emoji(weather, 20, 139, 28, 8);
    dress_ = label(weather, "Your day, at a glance", 58, 143, 480, body_, 0x20392C);
    accessory_icon_ = emoji(weather, 554, 139, 28, 11);
    lv_obj_add_flag(accessory_icon_, LV_OBJ_FLAG_HIDDEN);
    init_art(main_art_, weather, 429, 6, 160, 108);

    // 2. Top-Right: COMING UP 3-day forecast card (356x180)
    auto *today = box(views_[0], 644, 0, 356, 180, CARD);
    label(today, "COMING UP", 20, 16, 300, body_, MUTED);
    for (int i = 0; i < 3; ++i) {
      day_labels_[i] = label(today, "--", 20 + 112 * i, 43, 104, body_, MUTED);
      init_art(day_art_[i], today, 25 + 112 * i, 68, 82, 56);
      day_values_[i] = label(today, "-- / --", 20 + 112 * i, 128, 106, title_, WHITE);
      day_conditions_[i] = label(today, "--", 20 + 112 * i, 157, 104, body_, ACCENT);
    }

    // 3. Bottom-Left: NEXT 6 HOURS forecast card (604x232)
    auto *hourly = box(views_[0], 24, 194, 604, 232, CARD);
    label(hourly, "NEXT 6 HOURS", 18, 12, 160, body_, MUTED);
    outing_hint_ = label(hourly, "Forecast updates every 15 min", 176, 12, 412, body_, ACCENT);
    lv_obj_set_style_text_align(outing_hint_, LV_TEXT_ALIGN_RIGHT, 0);
    for (int i = 0; i < 6; ++i) {
      auto *slot = box(hourly, 14 + i * 97, 44, 91, 174, 0x14222B, 12);
      hour_times_[i] = label(slot, "--", 4, 10, 83, body_, MUTED);
      lv_obj_set_style_text_align(hour_times_[i], LV_TEXT_ALIGN_CENTER, 0);
      init_art(hour_art_[i], slot, 21, 36, 48, 44);
      hour_temps_[i] = label(slot, "--°", 4, 86, 83, title_, WHITE);
      lv_obj_set_style_text_align(hour_temps_[i], LV_TEXT_ALIGN_CENTER, 0);
      hour_conditions_[i] = label(slot, "--", 4, 118, 83, body_, ACCENT);
      lv_obj_set_style_text_align(hour_conditions_[i], LV_TEXT_ALIGN_CENTER, 0);
      hour_rain_[i] = label(slot, "--", 4, 144, 83, body_, MUTED);
      lv_obj_set_style_text_align(hour_rain_[i], LV_TEXT_ALIGN_CENTER, 0);
    }

    // 4. Bottom-Right: 24H OUTDOOR CLIMATE trends (356x232)
    auto *climate = box(views_[0], 644, 194, 356, 232, CARD);
    label(climate, "24H OUTDOOR CLIMATE", 16, 12, 320, body_, MUTED);
    make_mini_plot(climate_plots_[0], climate, 12, 40, 332, 88, "Temperature", 0xFFD078);
    make_mini_plot(climate_plots_[1], climate, 12, 134, 332, 88, "Humidity", 0x8EBCE6);
  }

  static void nav_event(lv_event_t *event) {
    auto *self = static_cast<Dashboard *>(lv_event_get_user_data(event));
    auto *target = static_cast<lv_obj_t *>(lv_event_get_target(event));
    int selected = int(intptr_t(lv_obj_get_user_data(target)));
    self->show(selected == 1 ? PrintGalleryView::PAGE_ID : 0);
  }
  static void gallery_weather_event(lv_event_t *event) {
    static_cast<Dashboard *>(lv_event_get_user_data(event))->show(0);
  }
  static void developer_back_event(lv_event_t *event) {
    auto *self = static_cast<Dashboard *>(lv_event_get_user_data(event));
    self->show(self->prior_page_);
  }
  static void gesture_event(lv_event_t *event) {
    auto *self = static_cast<Dashboard *>(lv_event_get_user_data(event));
    auto *input = lv_indev_active();
    if (!input) return;
    const lv_dir_t direction = lv_indev_get_gesture_dir(input);
    if (direction == LV_DIR_TOP || direction == LV_DIR_BOTTOM) {
      lv_indev_wait_release(input);
      self->show(direction == LV_DIR_BOTTOM ? DeveloperPanel::FIRMWARE : DeveloperPanel::HARDWARE);
      return;
    }
    if (direction != LV_DIR_LEFT && direction != LV_DIR_RIGHT) return;
    lv_indev_wait_release(input);
    if (self->page_ == PrintGalleryView::PAGE_ID) {
      if (direction == LV_DIR_LEFT) self->gallery_.next();
      else self->gallery_.prev();
    } else {
      self->show(PrintGalleryView::PAGE_ID);
    }
  }
};

inline Dashboard ui;
}  // namespace home_dashboard
