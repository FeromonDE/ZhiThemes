#if defined(ZHITHEMES) && ZHITHEMES

#include "zt_game_fps.hpp"
#include "external_symbols.hpp"
#include "homeui_js_inject.hpp"
#include "hooked_funcs.hpp"
#include <onion/fps_dce.hpp>
#include <onion/fps_sample.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <unistd.h>

namespace {

using Clock = std::chrono::steady_clock;
constexpr auto kSampleLifetime = std::chrono::seconds(2);

struct Color { float r, g, b, a; };

struct Settings {
  float x, y;
  int size, font_style;
  Color text, background;
  std::string style;
  bool tenths;
};

struct Reading {
  double fps = 0;
  bool display = false;
  Clock::time_point at{};
};

std::atomic<bool> g_enabled{false};
std::atomic<bool> g_stopping{false}, g_has_widget{false};
std::mutex g_reading_lock;
Reading g_reading;
Settings g_game_fps_settings{};
Clock::time_point g_seen{};
MonoObject *g_panel = nullptr, *g_label = nullptr;
uint32_t g_panel_handle = 0, g_label_handle = 0;
bool g_widget_display = false;

Color color(const std::string &s, Color fallback) {
  unsigned r, g, b;
  if (s.size() != 7 || s.find_first_not_of("0123456789abcdefABCDEF", 1) != std::string::npos ||
      std::sscanf(s.c_str(), "#%2x%2x%2x", &r, &g, &b) != 3)
    return fallback;
  return {r / 255.0f, g / 255.0f, b / 255.0f, fallback.a};
}

MonoClass *pui_class(const char *name) {
  return pui_img ? mono_class_from_name(pui_img, "Sce.PlayStation.PUI.UI2", name) : nullptr;
}

MonoObject *game_root() {
  if (!AppSystem_img || !pui_img)
    return nullptr;
  MonoClass *layers = mono_class_from_name(AppSystem_img, "Sce.Vsh.ShellUI.AppSystem", "LayerManager");
  MonoMethod *find = layers ? mono_class_get_method_from_name(layers, "FindContainerSceneByPath", 1) : nullptr;
  if (!find)
    return nullptr;
  void *args[] = {mono_string_new(mono_domain_get(), "Game")};
  MonoObject *exception = nullptr;
  MonoObject *scene = mono_runtime_invoke(find, nullptr, args, &exception);
  return scene && !exception ? Get_Property<MonoObject *>(pui_class("Scene"), scene, "RootWidget") : nullptr;
}

MonoObject *make_panel(float x, float y, float width, float height, const Color &fill) {
  MonoClass *klass = pui_class("Panel");
  MonoObject *panel = klass ? New_Object(klass) : nullptr;
  if (!panel)
    return nullptr;
  mono_runtime_object_init(panel);
  Set_Property(klass, panel, "X", x);
  Set_Property(klass, panel, "Y", y);
  Set_Property(klass, panel, "Width", width);
  Set_Property(klass, panel, "Height", height);
  Set_Property(klass, panel, "BackgroundVisibility", fill.a > 0);
  if (fill.a > 0) {
    Set_Property(klass, panel, "BackgroundStyle", 1);
    Set_Property_Invoke(klass, panel, "BackgroundColor", CreateUIColor(fill.r, fill.g, fill.b, fill.a));
  }
  return panel;
}

void remove_widget() {
  if (g_panel) {
    if (MonoClass *widget = pui_class("Widget"))
      Invoke<void>(pui_img, widget, g_panel, "RemoveFromParent");
    mono_gchandle_free(g_label_handle);
    mono_gchandle_free(g_panel_handle);
    g_panel = g_label = nullptr;
    g_panel_handle = g_label_handle = 0;
  }
  g_has_widget.store(false);
}

bool create_widget(const char *value, bool display) {
  MonoObject *root = game_root();
  if (!root || !mono_gchandle_new || !mono_gchandle_free || !pui_class("Label"))
    return false;
  const bool outline = g_game_fps_settings.style == "outline";
  const bool framed = outline || g_game_fps_settings.style == "badge";
  const float padding = framed ? 8.0f : 0.0f;
  const float width = g_game_fps_settings.size * (display ? 9.5f : 4.5f) + 2 * padding;
  const float height = g_game_fps_settings.size * 1.4f + 2 * padding;
  const float x = std::min(g_game_fps_settings.x, 1920.0f - width);
  const float y = std::min(g_game_fps_settings.y, 1080.0f - height);
  const Color fill = g_game_fps_settings.style == "badge" ? g_game_fps_settings.background : Color{};
  MonoObject *panel = make_panel(x, y, width, height, fill);
  MonoObject *font = CreateUIFont(g_game_fps_settings.size, g_game_fps_settings.font_style, g_game_fps_settings.font_style & 1 ? 700 : 400);
  if (!panel || !font)
    return false;
  const Color text = g_game_fps_settings.text;
  MonoObject *label = CreateLabel("zt-game-fps", padding, padding, value, font,
                                  0, 0, text.r, text.g, text.b, text.a);
  if (!label)
    return false;
  Set_Property(pui_class("Label"), label, "Width", width - 2 * padding);
  if (outline) {
    constexpr float line = 2;
    const float edges[][4] = {{0, 0, width, line}, {0, height - line, width, line},
                              {0, line, line, height - 2 * line},
                              {width - line, line, line, height - 2 * line}};
    for (const auto &edge : edges)
      if (MonoObject *part = make_panel(edge[0], edge[1], edge[2], edge[3], text))
        Widget_Append_Child(panel, part);
  }
  Widget_Append_Child(panel, label);
  g_panel_handle = mono_gchandle_new(panel, true);
  g_label_handle = mono_gchandle_new(label, true);
  Widget_Append_Child(root, panel);
  g_panel = panel;
  g_label = label;
  g_widget_display = display;
  g_has_widget.store(true);
  return true;
}

} // namespace

void zt_game_fps_apply(const std::string &theme, bool theme_enabled) {
  const bool on = theme_enabled && zt_theme_number(theme, "gameFpsOverlay", 0) != 0;
  g_enabled.store(false);
  remove_widget();
  {
    std::lock_guard<std::mutex> lock(g_reading_lock);
    g_reading = {};
  }
  g_seen = {};
  if (!on)
    return;
  const auto font = zt_theme_text(theme, "fpsFontStyle");
  const int style = (font.find("bold") != std::string::npos ? 1 : 0) |
                    (font.find("italic") != std::string::npos ? 2 : 0);
  const float alpha = std::clamp(zt_theme_number(theme, "fpsBgOpacity", .55), 0.0, 1.0);
  g_game_fps_settings = {
      static_cast<float>(std::clamp(zt_theme_number(theme, "fpsX", 1728), 0.0, 1920.0)),
      static_cast<float>(std::clamp(zt_theme_number(theme, "fpsY", 1008), 0.0, 1080.0)),
      static_cast<int>(std::clamp(zt_theme_number(theme, "fpsFontSize", 24), 12.0, 60.0)), style,
      color(zt_theme_text(theme, "fpsColor"), {1, 1, 1, 1}),
      color(zt_theme_text(theme, "fpsBgColor"), {0, 0, 0, alpha}),
      zt_theme_text(theme, "fpsStyle"), zt_theme_number(theme, "fpsTenths", 0) != 0};
  g_enabled.store(true);
}

void zt_game_fps_sample() {
  static onion::fps::DceSource counter(true);
  static int last_app = -1;
  static uint64_t previous_count = 0;
  static Clock::time_point previous_time{};
  int app = -1;
  char title[256] = {};
  if (g_enabled.load() && !g_stopping.load() && sceSystemServiceGetAppIdOfRunningBigApp &&
      sceSystemServiceGetAppTitleId) {
    const int id = sceSystemServiceGetAppIdOfRunningBigApp();
    if (id >= 0 && sceSystemServiceGetAppTitleId(id, title) == 0 &&
        (std::strncmp(title, "PPSA", 4) == 0 || std::strncmp(title, "CUSA", 4) == 0))
      app = id;
  }
  if (app != last_app) {
    last_app = app;
    previous_time = {};
  }
  Reading reading;
  if (app < 0) {
    counter.close();
  } else {
    const auto now = Clock::now();
    OnionFpsSample sample{};
    if (onion_fps_read(&sample) == 0 && std::strncmp(sample.title_id, title, sizeof(sample.title_id)) == 0 &&
        std::isfinite(sample.fps) && sample.fps >= 1 && sample.fps <= 240) {
      reading = {sample.fps, sample.source == ONION_FPS_SRC_SCANOUT, now};
      previous_time = {};
    } else {
      uint64_t count = 0;
      if (counter.sample(&count)) {
        const double seconds = std::chrono::duration<double>(now - previous_time).count();
        if (previous_time != Clock::time_point{} && seconds >= .5 && seconds < 3 && count >= previous_count) {
          const double rate = (count - previous_count) / seconds;
          if (rate >= 1 && rate <= 240)
            reading = {rate, true, now};
        }
        previous_count = count;
        previous_time = now;
      } else {
        previous_time = {};
      }
    }
  }
  std::lock_guard<std::mutex> lock(g_reading_lock);
  g_reading = g_enabled.load() ? reading : Reading{};
}

void zt_game_fps_tick() {
  if (!g_enabled.load() || g_stopping.load()) {
    if (g_panel) remove_widget();
    return;
  }
  Reading reading;
  {
    std::lock_guard<std::mutex> lock(g_reading_lock);
    reading = g_reading;
  }
  if (reading.fps <= 0 || Clock::now() - reading.at > kSampleLifetime) {
    if (g_panel) remove_widget();
    return;
  }
  if (reading.at == g_seen)
    return;
  g_seen = reading.at;
  char label[32];
  std::snprintf(label, sizeof(label), g_game_fps_settings.tenths ? "%.1f %s" : "%.0f %s", reading.fps,
                reading.display ? "FPS (display)" : "FPS");
  if (g_panel && g_widget_display != reading.display)
    remove_widget();
  if (g_panel) {
    if (MonoClass *klass = pui_class("Label"))
      Set_Property(klass, g_label, "Text", mono_string_new(Root_Domain, label));
  } else {
    create_widget(label, reading.display);
  }
}

void zt_game_fps_stop() {
  g_stopping.store(true);
  /* The loader calls this off the UI thread. Give the next UI tick time to detach. */
  for (int i = 0; i < 15 && g_has_widget.load(); ++i)
    usleep(10000);
}

#endif
