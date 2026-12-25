/* ZhiThemes - the Home thread never opens or queries the database. */
#if (defined(ZHITHEMES) && ZHITHEMES) || defined(ZT_PLAYTIME_TEST)
#include "zt_playtime.hpp"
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

bool zt_playtime_read(const char *path, int user, std::map<std::string, int64_t> &out) {
  out.clear();
  if (user < 0) return false;
  sqlite3 *db = nullptr;
  if (sqlite3_open_v2(path, &db, SQLITE_OPEN_READONLY | SQLITE_OPEN_FULLMUTEX, nullptr) != SQLITE_OK) {
    if (db) sqlite3_close(db);
    return false;
  }
  sqlite3_busy_timeout(db, 100);
  char sql[192];
  std::snprintf(sql, sizeof(sql),
    "SELECT titleId, playedTimeOnConsole FROM \"tbl_iconinfo_%d\" WHERE titleId LIKE 'PPSA%%' OR titleId LIKE 'CUSA%%' LIMIT 4096", user);
  sqlite3_stmt *stmt = nullptr;
  int rc = sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr);
  if (rc == SQLITE_OK) {
    while ((rc = sqlite3_step(stmt)) == SQLITE_ROW) {
      if (sqlite3_column_type(stmt, 0) != SQLITE_TEXT ||
          sqlite3_column_bytes(stmt, 0) != 9 ||
          sqlite3_column_type(stmt, 1) != SQLITE_INTEGER) continue;
      const char *id = reinterpret_cast<const char *>(sqlite3_column_text(stmt, 0));
      const int64_t seconds = sqlite3_column_int64(stmt, 1);
      if (!zt_playtime_title(id) || seconds < 0 || seconds > 400000000) continue;
      auto it = out.find(id);
      if (it == out.end() || it->second < seconds) out[id] = seconds;
    }
  }
  if (stmt) sqlite3_finalize(stmt);
  sqlite3_close(db);
  if (rc != SQLITE_DONE) out.clear();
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
