// SPDX-License-Identifier: MIT
// Verify browser presentation accounting against controlled wall-clock time.
#include <cassert>
#include <cstdlib>
#include <cstring>
#include <string>
extern "C" {
int vibes_init(int, int);
void vibes_clock(unsigned);
void vibes_present(unsigned);
void vibes_step(unsigned);
void vibes_render_now();
void vibes_set_mode(int);
void vibes_select_scene(int);
void vibes_select_algo(int);
void vibes_set_param(int, int);
void vibes_set_playing(int);
void vibes_set_overlay(int);
const char *vibes_state_json();
}
unsigned field(const char *key) {
  const std::string text = vibes_state_json(),
                    tag = std::string("\"") + key + "\":";
  const auto pos = text.find(tag);
  assert(pos != std::string::npos);
  return unsigned(std::strtoul(text.c_str() + pos + tag.size(), nullptr, 10));
}
bool state(const char *s) {
  return std::string(vibes_state_json())
             .find(std::string("\"contentState\":\"") + s + "\"") !=
         std::string::npos;
}
int main() {
  assert(vibes_init(400, 300));
  vibes_clock(1000);
  vibes_set_mode(1);
  vibes_select_scene(8);
  for (int i = 0; i < 5; ++i)
    vibes_step(40);
  assert(field("changedContentCount") ==
         0); // Rendering thumbnails is not presentation.
  for (unsigned i = 0; i <= 50; ++i) {
    vibes_clock(1000 + i * 40);
    vibes_step(40);
    vibes_present(1000 + i * 40);
  }
  assert(field("contentFps") == 25);
  const auto count = field("changedContentCount"), hash = field("contentHash");
  for (int i = 0; i < 8; ++i) {
    vibes_clock(3000);
    vibes_set_overlay(i % 2);
    vibes_render_now();
    vibes_present(3000);
  }
  assert(field("changedContentCount") == count);
  assert(field("contentHash") == hash);
  vibes_clock(3040);
  vibes_set_playing(0);
  vibes_present(3040);
  assert(state("paused"));
  assert(field("contentFps") == 0);
  vibes_clock(3080);
  vibes_set_playing(1);
  vibes_step(40);
  vibes_present(3080);
  assert(field("contentFps") <= 1);
  vibes_clock(3400);
  vibes_set_mode(0);
  vibes_present(3400);
  const auto browse = field("contentHash");
  vibes_clock(3440);
  vibes_step(40);
  vibes_present(3440);
  assert(state("idle"));
  assert(field("contentHash") == browse);
  vibes_set_mode(1);
  vibes_select_scene(11);
  vibes_set_param(2, 1);
  vibes_select_algo(5);
  vibes_present(3440);
  const auto staticHash = field("contentHash"),
             staticCount = field("changedContentCount");
  for (int i = 0; i < 10; ++i) {
    vibes_clock(3500 + i * 40);
    vibes_step(i == 0 ? 0 : 40);
    vibes_present(3500 + i * 40);
  }
  assert(state("static"));
  assert(field("contentHash") == staticHash);
  assert(field("changedContentCount") == staticCount);
  vibes_select_algo(1);
  vibes_set_param(2, 0);
  bool hold = false;
  for (int i = 0; i < 60; ++i) {
    vibes_clock(4000 + i * 40);
    vibes_step(40);
    vibes_present(4000 + i * 40);
    hold = hold || state("hold");
  }
  assert(hold);
  vibes_clock(9000);
  vibes_render_now();
  vibes_present(9000);
  assert(field("contentFps") == 0);
}
