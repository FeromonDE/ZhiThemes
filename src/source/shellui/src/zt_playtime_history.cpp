#include "zt_playtime_history.hpp"
#include <algorithm>
#include <climits>
#include <sstream>
#include <vector>

constexpr int64_t ZtPlaytimeHistory::limit;
bool ZtPlaytimeHistory::valid_title(const std::string &id) {
  return id.size() == 9 && (id.compare(0, 4, "PPSA") == 0 || id.compare(0, 4, "CUSA") == 0) &&
      std::all_of(id.begin()+4, id.end(), [](char c){ return c >= '0' && c <= '9'; });
}
int64_t ZtPlaytimeHistory::get(int user, const std::string &id) const {
  auto it = entries_.find({user, id});
  return it == entries_.end() ? -1 : it->second.total;
}
void ZtPlaytimeHistory::reset_epoch(Entry &e, int64_t raw) {
  e.total = std::min(limit, e.total + raw);
  e.raw = raw;
  e.lower = -1;
  e.progressed = e.closed = false;
}
int64_t ZtPlaytimeHistory::observe(int user, const std::string &id, int64_t raw) {
  if (user < 0 || !valid_title(id) || raw < 0 || raw > limit) return -1;
  auto it = entries_.find({user, id});
  if (it == entries_.end()) {
    if (entries_.size() >= 16384) return raw;
    Entry entry;
    entry.total = entry.raw = raw;
    entries_.emplace(Key{user,id}, entry);
    ++revision_;
    return raw;
  }
  Entry &e = it->second;
  Entry old = e;
  if (raw >= e.raw) {
    if (raw > e.raw) {
      e.total = std::min(limit, e.total + raw - e.raw);
      e.raw = raw;
      e.closed = false;
    }
    // A previous high value may still be cached just after close.
    e.lower = -1;
    e.progressed = false;
  } else {
    // A zero or an isolated lower reading cannot erase the stored history.
    if (e.lower >= 0 && raw > e.lower) e.progressed = true;
    if (raw < e.lower || e.lower < 0) e.progressed = false;
    e.lower = raw;
    // Accept a new native counter epoch only on a validated lower value
    // after a game closed, never on a transient zero.
    if (e.closed && raw > 0) reset_epoch(e, raw);
  }
  // Alternating intermediate UI values must not cause repeated disk writes.
  // Lower candidates are captured in the snapshot on a confirmed close.
  if (old.total != e.total || old.raw != e.raw || old.closed != e.closed) ++revision_;
  return e.total;
}
void ZtPlaytimeHistory::closed(int user, const std::string &id) {
  auto it = entries_.find({user,id});
  if (it == entries_.end()) return;
  Entry &e = it->second;
  if (e.progressed && e.lower > 0) reset_epoch(e, e.lower);
  else e.closed = true;
  ++revision_;
}
void ZtPlaytimeHistory::started(int user, const std::string &id) {
  auto it = entries_.find({user,id});
  if (it == entries_.end()) return;
  // Do not attribute a new session's samples to an unrelated earlier close.
  if (it->second.closed) { it->second.closed = false; ++revision_; }
}
std::string ZtPlaytimeHistory::serialize() const {
  std::string out = "ZHITHEMES_PLAYTIME_V1\n";
  for (const auto &row : entries_) {
    const Entry &e = row.second;
    out += std::to_string(row.first.first) + "\t" + row.first.second + "\t" +
        std::to_string(e.total) + "\t" + std::to_string(e.raw) + "\t" +
        std::to_string(e.lower) + "\t" + (e.closed ? "1" : "0") + "\t" +
        (e.progressed ? "1" : "0") + "\n";
  }
  return out;
}
bool ZtPlaytimeHistory::deserialize(const std::string &text) {
  if (text.size() > 2u*1024*1024 || text.empty() || text.back() != '\n') return false;
  std::istringstream input(text);
  std::string line;
  if (!std::getline(input, line) || line != "ZHITHEMES_PLAYTIME_V1") return false;
  ZtPlaytimeHistory parsed;
  while (std::getline(input,line)) {
    if (line.empty() || line.size() > 100 || parsed.entries_.size() >= 16384) return false;
    std::istringstream row(line);
    int64_t user, total, raw, lower, closed, progressed;
    std::string id, extra;
    if (!(row >> user >> id >> total >> raw >> lower >> closed >> progressed) || row >> extra ||
        user < 0 || user > INT_MAX || !valid_title(id) || total < 0 || total > limit ||
        raw < 0 || raw > total || lower < -1 || lower >= raw ||
        (closed != 0 && closed != 1) || (progressed != 0 && progressed != 1) ||
        (progressed && lower <= 0)) return false;
    Entry e;
    e.total = total; e.raw = raw; e.lower = lower;
    e.closed = closed != 0; e.progressed = progressed != 0;
    if (!parsed.entries_.emplace(Key{static_cast<int>(user),id},e).second) return false;
  }
  if (parsed.serialize() != text) return false;
  entries_.swap(parsed.entries_);
  ++revision_;
  return true;
}

#if defined(ZHITHEMES) && ZHITHEMES
#include "zt_paths.hpp"
#include "zt_log.hpp"
#include <cerrno>
#include <chrono>
#include <fcntl.h>
#include <mutex>
#include <cstdio>
#include <unistd.h>

namespace {
using Clock = std::chrono::steady_clock;
const char *const path = ZT_DIR "/playtime.tsv";
const char *const temp = ZT_DIR "/playtime.tsv.tmp";
std::mutex history_lock;
ZtPlaytimeHistory history;
enum Kind { Observation, Closed, Started };
struct Event {
  Kind kind;
  int user;
  std::string id;
  int64_t raw;
};
std::vector<Event> queued;
bool loaded = false, writable = true, reported = false;
uint64_t saved = 0;
Clock::time_point next_save{};

int64_t apply(const Event &e) {
  if (e.kind == Observation) return history.observe(e.user,e.id,e.raw);
  if (e.kind == Closed) history.closed(e.user,e.id);
  if (e.kind == Started) history.started(e.user,e.id);
  return history.get(e.user,e.id);
}
int64_t submit(const Event &e) {
  if (e.user < 0 || !ZtPlaytimeHistory::valid_title(e.id)) return -1;
  std::lock_guard<std::mutex> guard(history_lock);
  if (!loaded) {
    if (queued.size() < 4096) queued.push_back(e);
    return e.kind == Observation ? e.raw : -1;
  }
  if (e.kind == Closed) next_save = Clock::time_point{};
  return apply(e);
}
bool read_history(std::string &data, bool &missing) {
  const int fd = open(path, O_RDONLY);
  if (fd < 0) { missing = errno == ENOENT; return missing; }
  char buf[4096];
  bool ok = true;
  for (;;) {
    ssize_t n = read(fd,buf,sizeof(buf));
    if (n < 0 && errno == EINTR) continue;
    if (n < 0) { ok=false; break; }
    if (n == 0) break;
    data.append(buf,static_cast<size_t>(n));
    if (data.size() > 2u*1024*1024) { ok=false; break; }
  }
  close(fd);
  return ok;
}
bool save_history(const std::string &data) {
  int fd = open(temp, O_WRONLY | O_CREAT | O_TRUNC, 0600);
  if (fd < 0) return false;
  size_t pos = 0;
  bool ok = true;
  while (pos < data.size()) {
    ssize_t n = write(fd,data.data()+pos,data.size()-pos);
    if (n < 0 && errno == EINTR) continue;
    if (n <= 0) { ok=false; break; }
    pos += static_cast<size_t>(n);
  }
  if (ok && fsync(fd) != 0) ok = false;
  if (close(fd) != 0) ok=false;
  if (ok && rename(temp,path) == 0) return true;
  unlink(temp);
  return false;
}
}
int64_t zt_playtime_history_observe(int user, const std::string &id, int64_t raw) {
  if (raw < 0 || raw > ZtPlaytimeHistory::limit) return -1;
  return submit({Observation,user,id,raw});
}
int64_t zt_playtime_history_get(int user, const std::string &id) {
  std::lock_guard<std::mutex> guard(history_lock);
  return history.get(user,id);
}
void zt_playtime_history_closed(int user, const std::string &id) {
  submit({Closed,user,id,0});
}
void zt_playtime_history_started(int user, const std::string &id) {
  submit({Started,user,id,0});
}
void zt_playtime_history_tick() {
  // Called on the existing statistics worker, never on a rendering thread.
  if (!loaded) {
    std::string data;
    bool missing = false;
    const bool read_ok = read_history(data,missing);
    std::lock_guard<std::mutex> guard(history_lock);
    writable = read_ok && (missing || history.deserialize(data));
    if (!writable) zt_log("play time: history unreadable; original file preserved");
    saved = history.revision();
    for (const auto &e : queued) apply(e);
    queued.clear();
    loaded = true;
  }
  std::string snapshot;
  uint64_t revision;
  {
    std::lock_guard<std::mutex> guard(history_lock);
    revision = history.revision();
    if (!writable || revision == saved || Clock::now() < next_save) return;
    snapshot = history.serialize();
    next_save = Clock::now() + std::chrono::seconds(1);
  }
  const bool ok = save_history(snapshot);
  std::lock_guard<std::mutex> guard(history_lock);
  if (ok) { saved = revision; reported=false; }
  else {
    next_save = Clock::now()+std::chrono::seconds(10);
    if (!reported) zt_log("play time: could not save history");
    reported=true;
  }
}
#endif
