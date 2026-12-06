#pragma once

#include <string>

/* Apply and render on the ShellUI thread. Sample on the existing worker. */
#if defined(ZHITHEMES) && ZHITHEMES
void zt_game_fps_apply(const std::string &theme, bool theme_enabled);
void zt_game_fps_tick();
void zt_game_fps_sample(bool power_ready);
void zt_game_fps_stop();
#else
inline void zt_game_fps_apply(const std::string &, bool) {}
inline void zt_game_fps_tick() {}
inline void zt_game_fps_sample(bool) {}
inline void zt_game_fps_stop() {}
#endif
