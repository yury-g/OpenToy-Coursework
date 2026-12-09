#pragma once
// Print Gallery LVGL view for CrowPanel ESP32-P4 (1024x600 MIPI-DSI + GT911 touch)
// Decodes embedded 1024x600 baseline JPEGs into PSRAM via JPEGDEC and displays them 1:1
// alongside a toggleable floating bar with Home / Weather / Prev / Pause / Next / Hide controls.

#include "esphome/core/log.h"
#include "esp_heap_caps.h"
#include "lvgl.h"
#include "src/misc/cache/instance/lv_image_cache.h"
#include <JPEGDEC.h>
#include <cstring>
#include <string>
#include "p4_gallery_data.h"

namespace home_dashboard {

class PrintGalleryView {
 public:
  static constexpr int PAGE_ID = 7;
  static constexpr uint32_t SLIDE_INTERVAL_MS = 12000;

  template <class Dashboard>
  void build(Dashboard &ui, lv_obj_t *parent, lv_event_cb_t go_home_cb, lv_event_cb_t go_weather_cb) {
    parent_ = parent;
    lv_obj_set_pos(parent_, 0, 0);
    lv_obj_set_size(parent_, p4_gallery::SLIDE_W, p4_gallery::SLIDE_H);
    lv_obj_set_style_bg_color(parent_, lv_color_hex(0xF7F2E5), 0);
    lv_obj_set_style_pad_all(parent_, 0, 0);
    lv_obj_remove_flag(parent_, LV_OBJ_FLAG_SCROLLABLE);

    img_ = lv_image_create(parent_);
    lv_obj_set_pos(img_, 0, 0);
    lv_obj_set_size(img_, p4_gallery::SLIDE_W, p4_gallery::SLIDE_H);
    lv_obj_add_flag(img_, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(img_, canvas_tap_cb, LV_EVENT_CLICKED, this);

    // Sleek translucent dark floating control bar along the clean bottom margin (y=536..592)
    bar_ = lv_obj_create(parent_);
    lv_obj_remove_style_all(bar_);
    lv_obj_set_pos(bar_, 16, 534);
    lv_obj_set_size(bar_, 992, 54);
    lv_obj_set_style_bg_color(bar_, lv_color_hex(0x101C24), 0);
    lv_obj_set_style_bg_opa(bar_, LV_OPA_90, 0);
    lv_obj_set_style_radius(bar_, 14, 0);
    lv_obj_set_style_border_width(bar_, 1, 0);
    lv_obj_set_style_border_color(bar_, lv_color_hex(0xA9D9BE), 0);
    lv_obj_set_style_border_opa(bar_, LV_OPA_50, 0);
    lv_obj_remove_flag(bar_, LV_OBJ_FLAG_SCROLLABLE);

    auto make_btn = [&](const char *txt, int x, int w, uint32_t bg, uint32_t fg) -> lv_obj_t * {
      auto *b = lv_obj_create(bar_);
      lv_obj_remove_style_all(b);
      lv_obj_set_pos(b, x, 7);
      lv_obj_set_size(b, w, 40);
      lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
      lv_obj_set_style_bg_color(b, lv_color_hex(bg), 0);
      lv_obj_set_style_bg_color(b, lv_color_hex(0x45665D), LV_STATE_PRESSED);
      lv_obj_set_style_radius(b, 10, 0);
      lv_obj_add_flag(b, LV_OBJ_FLAG_CLICKABLE);
      lv_obj_remove_flag(b, LV_OBJ_FLAG_SCROLLABLE);
      auto *l = lv_label_create(b);
      lv_obj_set_width(l, w);
      lv_obj_set_pos(l, 0, 9);
      lv_obj_set_style_text_font(l, ui.body_, 0);
      lv_obj_set_style_text_color(l, lv_color_hex(fg), 0);
      lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
      lv_label_set_text(l, txt);
      return b;
    };

    auto *b_home = make_btn("Home", 10, 88, 0x1C2C35, 0xEFF4EF);
    lv_obj_add_event_cb(b_home, go_home_cb, LV_EVENT_CLICKED, &ui);

    auto *b_weather = make_btn("Weather", 106, 108, 0x1C2C35, 0xA9D9BE);
    lv_obj_add_event_cb(b_weather, go_weather_cb, LV_EVENT_CLICKED, &ui);

    auto *b_prev = make_btn("<", 232, 54, 0x1C2C35, 0xEFF4EF);
    lv_obj_add_event_cb(b_prev, prev_cb, LV_EVENT_CLICKED, this);

    pause_btn_ = make_btn("Pause", 294, 88, 0x1C2C35, 0xEFF4EF);
    lv_obj_add_event_cb(pause_btn_, pause_cb, LV_EVENT_CLICKED, this);

    auto *b_next = make_btn(">", 390, 54, 0x1C2C35, 0xEFF4EF);
    lv_obj_add_event_cb(b_next, next_cb, LV_EVENT_CLICKED, this);

    caption_ = lv_label_create(bar_);
    lv_obj_set_pos(caption_, 458, 16);
    lv_obj_set_width(caption_, 424);
    lv_obj_set_style_text_font(caption_, ui.body_, 0);
    lv_obj_set_style_text_color(caption_, lv_color_hex(0xEFF4EF), 0);
    lv_label_set_long_mode(caption_, LV_LABEL_LONG_CLIP);
    lv_label_set_text(caption_, "Print Gallery · 17 slides");

    auto *b_hide = make_btn("Hide", 894, 86, 0x1C2C35, 0x9AAEB4);
    lv_obj_add_event_cb(b_hide, hide_cb, LV_EVENT_CLICKED, this);
  }

  void on_show() {
    if (!pixels_) {
      const size_t bytes = size_t(p4_gallery::SLIDE_W) * p4_gallery::SLIDE_H * 2;
      pixels_ = static_cast<uint16_t *>(heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
      if (!pixels_) {
        ESP_LOGE("print_gallery", "PSRAM allocation failed (%u bytes)", unsigned(bytes));
        return;
      }
      dsc_ = {};
      dsc_.header.magic = LV_IMAGE_HEADER_MAGIC;
      dsc_.header.cf = LV_COLOR_FORMAT_RGB565;
      dsc_.header.w = p4_gallery::SLIDE_W;
      dsc_.header.h = p4_gallery::SLIDE_H;
      dsc_.header.stride = p4_gallery::SLIDE_W * 2;
      dsc_.data_size = bytes;
      dsc_.data = reinterpret_cast<const uint8_t *>(pixels_);
    }
    if (decoded_index_ < 0) {
      show_slide(0);
    } else {
      shown_at_ = millis();
    }
  }

  void tick() {
    if (!pixels_ || paused_) return;
    if (millis() - shown_at_ >= SLIDE_INTERVAL_MS) {
      show_slide(index_ + 1);
    }
  }

  void next() { show_slide(index_ + 1); }
  void prev() { show_slide(index_ - 1); }

  void toggle_pause() {
    paused_ = !paused_;
    shown_at_ = millis();
    update_caption();
  }

  void set_bar_visible(bool visible) {
    bar_visible_ = visible;
    if (!bar_) return;
    if (visible) lv_obj_remove_flag(bar_, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(bar_, LV_OBJ_FLAG_HIDDEN);
  }

  void show_slide(int idx) {
    if (!pixels_) return;
    idx = ((idx % p4_gallery::SLIDE_COUNT) + p4_gallery::SLIDE_COUNT) % p4_gallery::SLIDE_COUNT;
    const auto &meta = p4_gallery::kSlides[idx];

    uint32_t t0 = millis();
    JPEGDEC decoder;
    s_target_buf_ = pixels_;
    if (!decoder.openRAM(const_cast<uint8_t *>(meta.jpg), int(meta.jpg_len), jpeg_draw_cb)) {
      ESP_LOGE("print_gallery", "JPEG openRAM failed slide=%d err=%d", idx, decoder.getLastError());
      return;
    }
    decoder.setPixelType(RGB565_LITTLE_ENDIAN);
    const int ok = decoder.decode(0, 0, 0);
    decoder.close();
    if (!ok) {
      ESP_LOGE("print_gallery", "JPEG decode failed slide=%d", idx);
      return;
    }

    index_ = decoded_index_ = idx;
    shown_at_ = millis();
    lv_image_cache_drop(&dsc_);
    lv_image_set_src(img_, &dsc_);
    lv_obj_invalidate(img_);
    update_caption();
    ESP_LOGI("print_gallery", "Slide %02d/%02d (%s) decoded in %lu ms",
             idx + 1, p4_gallery::SLIDE_COUNT, meta.slug,
             static_cast<unsigned long>(millis() - t0));
  }

  int current_index() const { return index_; }
  bool is_paused() const { return paused_; }

 private:
  static inline uint16_t *s_target_buf_ = nullptr;

  static int jpeg_draw_cb(JPEGDRAW *pDraw) {
    if (!s_target_buf_ || !pDraw || !pDraw->pPixels) return 0;
    const int x0 = pDraw->x;
    const int y0 = pDraw->y;
    const int w = pDraw->iWidth;
    const int h = pDraw->iHeight;
    for (int r = 0; r < h; ++r) {
      const int dy = y0 + r;
      if (dy < 0 || dy >= p4_gallery::SLIDE_H) continue;
      int copy_w = w;
      if (x0 + copy_w > p4_gallery::SLIDE_W) copy_w = p4_gallery::SLIDE_W - x0;
      if (copy_w > 0 && x0 >= 0) {
        std::memcpy(s_target_buf_ + dy * p4_gallery::SLIDE_W + x0,
                    pDraw->pPixels + r * w,
                    size_t(copy_w) * sizeof(uint16_t));
      }
    }
    return 1;
  }

  void update_caption() {
    if (pause_btn_) {
      lv_label_set_text(lv_obj_get_child(pause_btn_, 0), paused_ ? "Play" : "Pause");
      lv_obj_set_style_bg_color(pause_btn_, lv_color_hex(paused_ ? 0xA9D9BE : 0x1C2C35), 0);
      lv_obj_set_style_text_color(lv_obj_get_child(pause_btn_, 0),
                                  lv_color_hex(paused_ ? 0x101C24 : 0xEFF4EF), 0);
    }
    if (caption_) {
      const auto &meta = p4_gallery::kSlides[index_];
      char buf[96];
      snprintf(buf, sizeof(buf), "%s%02d/%02d · %s",
               paused_ ? "Paused · " : "",
               index_ + 1, p4_gallery::SLIDE_COUNT, meta.title);
      lv_label_set_text(caption_, buf);
    }
  }

  static void prev_cb(lv_event_t *e) { static_cast<PrintGalleryView *>(lv_event_get_user_data(e))->prev(); }
  static void next_cb(lv_event_t *e) { static_cast<PrintGalleryView *>(lv_event_get_user_data(e))->next(); }
  static void pause_cb(lv_event_t *e) { static_cast<PrintGalleryView *>(lv_event_get_user_data(e))->toggle_pause(); }
  static void hide_cb(lv_event_t *e) { static_cast<PrintGalleryView *>(lv_event_get_user_data(e))->set_bar_visible(false); }
  static void canvas_tap_cb(lv_event_t *e) {
    auto *self = static_cast<PrintGalleryView *>(lv_event_get_user_data(e));
    self->set_bar_visible(!self->bar_visible_);
  }

  lv_obj_t *parent_ = nullptr;
  lv_obj_t *img_ = nullptr;
  lv_obj_t *bar_ = nullptr;
  lv_obj_t *pause_btn_ = nullptr;
  lv_obj_t *caption_ = nullptr;
  uint16_t *pixels_ = nullptr;
  lv_image_dsc_t dsc_{};
  int index_ = 0;
  int decoded_index_ = -1;
  bool paused_ = false;
  bool bar_visible_ = true;
  uint32_t shown_at_ = 0;
};

}  // namespace home_dashboard
