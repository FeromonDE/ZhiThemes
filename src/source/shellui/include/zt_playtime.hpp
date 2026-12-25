/* ZhiThemes - read-only local play time for the active Home user. */
#pragma once
#include <cstdint>
#include <map>
#include <string>

bool zt_playtime_title(const char *id);
bool zt_playtime_read(const char *path, int user, std::map<std::string, int64_t> &out);
int64_t zt_playtime_get(int user, const char *id);
void zt_playtime_tick();
