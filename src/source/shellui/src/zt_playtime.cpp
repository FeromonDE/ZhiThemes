/* ZhiThemes - the Home thread never opens or queries the database. */
#if (defined(ZHITHEMES) && ZHITHEMES) || defined(ZT_PLAYTIME_TEST)
#include "zt_playtime.hpp"
#if defined(ZHITHEMES) && ZHITHEMES
#include "zt_log.hpp"
#include "zt_playtime_history.hpp"
#endif
#include <sqlite3.h>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <utility>

bool zt_playtime_title(const char *id) {
  if (!id || std::strlen(id) != 9 ||
      (std::strncmp(id, "PPSA", 4) && std::strncmp(id, "CUSA", 4)))
    return false;
  for (int i = 4; i < 9; ++i)
    if (id[i] < '0' || id[i] > '9') return false;
  return true;
}

namespace {
/* Resolve the exact active profile; never merge or choose a different user's table. */
struct PlaytimeColumns {
  bool exists = false, title = false, local = false, total = false;
};
int playtime_columns(sqlite3 *db, const char *table, PlaytimeColumns &cols) {
  char sql[96];
  std::snprintf(sql, sizeof(sql), "PRAGMA table_info(\"%s\")", table);
  sqlite3_stmt *stmt = nullptr;
  int rc = sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr);
  if (rc == SQLITE_OK) {
    while ((rc = sqlite3_step(stmt)) == SQLITE_ROW) {
      cols.exists = true;
      const char *name = reinterpret_cast<const char *>(sqlite3_column_text(stmt, 1));
      if (!name) continue;
      if (sqlite3_stricmp(name, "titleId") == 0) cols.title = true;
      if (sqlite3_stricmp(name, "playedTimeOnConsole") == 0) cols.local = true;
      if (sqlite3_stricmp(name, "gltTotalPlayedTime") == 0) cols.total = true;
    }
  }
  if (stmt) sqlite3_finalize(stmt);
  return rc;
}

/* SQLite columns can have different affinities. Accept only numeric, bounded seconds. */
int64_t playtime_seconds(sqlite3_stmt *stmt, int col) {
  const int type = sqlite3_column_type(stmt, col);
  if (type == SQLITE_INTEGER) {
    const int64_t n = sqlite3_column_int64(stmt, col);
    return n >= 0 && n <= 400000000 ? n : -1;
  }
  if (type == SQLITE_FLOAT) {
    const double n = sqlite3_column_double(stmt, col);
    return n >= 0 && n <= 400000000 ? static_cast<int64_t>(n) : -1;
  }
  if (type == SQLITE_TEXT) {
    const unsigned char *p = sqlite3_column_text(stmt, col);
    const int len = sqlite3_column_bytes(stmt, col);
    if (!p || len <= 0 || len > 12) return -1;
    int64_t n = 0;
    for (int i = 0; i < len; ++i) {
      if (p[i] < '0' || p[i] > '9') return -1;
      n = n * 10 + p[i] - '0';
      if (n > 400000000) return -1;
    }
    return n;
  }
  return -1;
}

/* State-only diagnostics: no user identifier, title, time or database contents. */
void playtime_report(const char *state, int rc, size_t count) {
#if defined(ZHITHEMES) && ZHITHEMES
  static std::string last;
  static int last_rc = -999;
  static size_t last_count = static_cast<size_t>(-1);
  if (last == state && last_rc == rc && last_count == count) return;
  last = state;
  last_rc = rc;
  last_count = count;
  zt_log("play time: %s (sqlite %d, rows %zu)", state, rc, count);
#else
  (void)state; (void)rc; (void)count;
#endif
}
}

bool zt_playtime_read(const char *path, int user, std::map<std::string, int64_t> &out) {
  out.clear();
  if (user < 0) return false;
  sqlite3 *db = nullptr;
  int rc = sqlite3_open_v2(path, &db, SQLITE_OPEN_READONLY | SQLITE_OPEN_FULLMUTEX, nullptr);
  if (rc != SQLITE_OK) {
    playtime_report("database open failed", rc, 0);
    if (db) sqlite3_close(db);
    return false;
  }
  sqlite3_busy_timeout(db, 100);
  char padded[40], plain[40], hex[40];
  const unsigned uid = static_cast<unsigned>(user);
  std::snprintf(padded, sizeof(padded), "tbl_iconinfo_%010u", uid);
  std::snprintf(plain, sizeof(plain), "tbl_iconinfo_%u", uid);
  std::snprintf(hex, sizeof(hex), "tbl_iconinfo_%08x", uid);
  /* Canonical ten-digit decimal first. Legacy names are exact matches only.
     An all-decimal, non-zero-prefixed hex suffix is ambiguous with decimal. */
  const bool hex_unambiguous = std::strpbrk(hex + 13, "abcdef") != nullptr || hex[13] == '0';
  const char *candidates[] = {padded, plain, hex_unambiguous ? hex : nullptr};
  const char *table = nullptr;
  PlaytimeColumns cols;
  for (const char *candidate : candidates) {
    if (!candidate) continue;
    PlaytimeColumns check;
    rc = playtime_columns(db, candidate, check);
    if (rc != SQLITE_DONE) break;
    if (check.exists) { table = candidate; cols = check; break; }
  }
  if (rc != SQLITE_DONE || !table || !cols.title || (!cols.local && !cols.total)) {
    playtime_report(rc != SQLITE_DONE ? "schema query failed" : !table ? "profile table not found" :
                    "play-time column unavailable", rc, 0);
    sqlite3_close(db);
    return false;
  }

  char sql[300];
  std::snprintf(sql, sizeof(sql),
    "SELECT titleId, %s, %s FROM \"%s\" WHERE titleId LIKE 'PPSA%%' OR titleId LIKE 'CUSA%%' LIMIT 4096",
    cols.local ? "playedTimeOnConsole" : "NULL", cols.total ? "gltTotalPlayedTime" : "NULL", table);
  sqlite3_stmt *stmt = nullptr;
  rc = sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr);
  if (rc == SQLITE_OK) {
    while ((rc = sqlite3_step(stmt)) == SQLITE_ROW) {
      if (sqlite3_column_type(stmt, 0) != SQLITE_TEXT || sqlite3_column_bytes(stmt, 0) != 9) continue;
      const char *id = reinterpret_cast<const char *>(sqlite3_column_text(stmt, 0));
      if (!zt_playtime_title(id)) continue;
      int64_t seconds = playtime_seconds(stmt, 1);
      if (seconds < 0) seconds = playtime_seconds(stmt, 2);
      if (seconds < 0) continue;
      auto it = out.find(id);
      if (it == out.end() || it->second < seconds) out[id] = seconds;
    }
  }
  if (stmt) sqlite3_finalize(stmt);
  sqlite3_close(db);
  if (rc != SQLITE_DONE) out.clear();
  playtime_report(rc == SQLITE_DONE ? (out.empty() ? "no usable time values" : cols.local ? "local time available" : "alternate total available") :
                  "play-time query failed", rc, out.size());
  return rc == SQLITE_DONE;
}

namespace {
using Clock = std::chrono::steady_clock;
std::mutex lock;
int active_user = -1;
uint64_t revision = 0;
Clock::time_point requested{}, due{};
std::map<std::string, int64_t> cache;
}

int64_t zt_playtime_get(int user, const char *id) {
#if defined(ZHITHEMES) && ZHITHEMES
  if (user >= 0 && zt_playtime_title(id)) {
    const int64_t stored = zt_playtime_history_get(user,id);
    if (stored >= 0) return stored;
  }
#endif
  std::lock_guard<std::mutex> guard(lock);
  if (active_user != user) {
    active_user = user;
    ++revision;
    cache.clear();
    due = Clock::time_point{};
  }
  if (user < 0 || !zt_playtime_title(id)) return -1;
  requested = Clock::now();
  auto it = cache.find(id);
  return it == cache.end() ? -1 : it->second;
}

void zt_playtime_tick() {
#if defined(ZHITHEMES) && ZHITHEMES
  zt_playtime_history_tick();
#endif
  int user;
  uint64_t generation;
  {
    std::lock_guard<std::mutex> guard(lock);
    auto now = Clock::now();
    if (active_user < 0 || now - requested > std::chrono::seconds(10) || now < due)
      return;
    user = active_user;
    generation = revision;
    due = now + std::chrono::seconds(30);
  }
  std::map<std::string, int64_t> result;
  const bool ok = zt_playtime_read("/system_data/priv/mms/app.db", user, result);
  std::lock_guard<std::mutex> guard(lock);
  if (revision != generation || active_user != user) return;
  if (ok) cache = std::move(result);
  else {
    cache.clear();
    due = Clock::now() + std::chrono::seconds(10);
  }
}
#endif
