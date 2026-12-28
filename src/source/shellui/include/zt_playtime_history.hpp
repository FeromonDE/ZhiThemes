/* ZhiThemes - persistent, per-profile playtime from validated game statistics. */
#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <utility>

class ZtPlaytimeHistory {
public:
  static constexpr int64_t limit = 400000000;
  static bool valid_title(const std::string &id);
  int64_t observe(int user, const std::string &id, int64_t raw);
  int64_t get(int user, const std::string &id) const;
  void closed(int user, const std::string &id);
  void started(int user, const std::string &id);
  std::string serialize() const;
  bool deserialize(const std::string &text);
  uint64_t revision() const { return revision_; }
private:
  struct Entry {
    int64_t total = 0, raw = 0;
    int64_t lower = -1;
    bool closed = false, progressed = false;
  };
  using Key = std::pair<int, std::string>;
  std::map<Key, Entry> entries_;
  uint64_t revision_ = 0;
  void reset_epoch(Entry &entry, int64_t raw);
};

/* App-owned file; observe/get/close/start are memory-only, tick does the I/O. */
int64_t zt_playtime_history_observe(int user, const std::string &id, int64_t raw);
int64_t zt_playtime_history_get(int user, const std::string &id);
void zt_playtime_history_closed(int user, const std::string &id);
void zt_playtime_history_started(int user, const std::string &id);
void zt_playtime_history_tick();
