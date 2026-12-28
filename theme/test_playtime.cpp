#include "zt_playtime.hpp"
#include <sqlite3.h>
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <unistd.h>

int main() {
  char path[] = "/tmp/zt-playtime-XXXXXX";
  int fd = mkstemp(path);
  assert(fd >= 0);
  close(fd);
  sqlite3 *db = nullptr;
  assert(sqlite3_open(path, &db) == SQLITE_OK);
  assert(sqlite3_exec(db,
    "CREATE TABLE tbl_iconinfo_0000000042(titleId,playedTimeOnConsole);"
    "INSERT INTO tbl_iconinfo_0000000042 VALUES ('PPSA12345',7200),('PPSA12345',60),"
    "('CUSA00001',0),('PPSA22222',NULL),('PPSA33333',-1),('PPSA44444','7'),('PPSA44445','7x'),"
    "('PPSAabcde',3000),('NPXS12345',50),('PPSA55555',400000001);"
    "CREATE TABLE tbl_iconinfo_42(titleId,playedTimeOnConsole);"
    "INSERT INTO tbl_iconinfo_42 VALUES ('PPSA12345',99999);"
    "CREATE TABLE tbl_iconinfo_43(titleId,playedTimeOnConsole);"
    "INSERT INTO tbl_iconinfo_43 VALUES ('PPSA12345',1800);"
    "CREATE TABLE tbl_iconinfo_44(titleId);"
    "INSERT INTO tbl_iconinfo_44 VALUES ('PPSA12345');"
    "CREATE TABLE tbl_iconinfo_0000048059(titleId,gltTotalPlayedTime);"
    "INSERT INTO tbl_iconinfo_0000048059 VALUES ('PPSA12345',5400),('CUSA00001',NULL);"
    "CREATE TABLE tbl_iconinfo_0000cccc(titleId,playedTimeOnConsole,gltTotalPlayedTime);"
    "INSERT INTO tbl_iconinfo_0000cccc VALUES ('PPSA12345',NULL,3600),('CUSA00001',0,900);"
    "CREATE TABLE tbl_iconinfo_0000009999(titleId,playedTimeOnConsole);"
    "INSERT INTO tbl_iconinfo_0000009999 VALUES ('PPSA12345',99999);",
    nullptr, nullptr, nullptr) == SQLITE_OK);
  sqlite3_close(db);
  std::map<std::string,int64_t> out;
  assert(zt_playtime_read(path, 42, out));
  assert(out.size() == 3 && out.at("PPSA12345") == 7200 && out.at("CUSA00001") == 0 && out.at("PPSA44444") == 7);
  assert(zt_playtime_read(path, 43, out));
  assert(out.size() == 1 && out.at("PPSA12345") == 1800);
  assert(zt_playtime_read(path, 48059, out));
  assert(out.size() == 1 && out.at("PPSA12345") == 5400);
  assert(zt_playtime_read(path, 52428, out));
  assert(out.size() == 2 && out.at("PPSA12345") == 3600 && out.at("CUSA00001") == 0);
  assert(!zt_playtime_read(path, 44, out) && out.empty());
  assert(!zt_playtime_read(path, 99, out) && out.empty());
  assert(!zt_playtime_read(path, -1, out) && out.empty());
  assert(!zt_playtime_title("PPSA1234") && !zt_playtime_title("PPSA12345'") && !zt_playtime_title(nullptr));
  assert(zt_playtime_get(42, "PPSA12345") == -1);
  assert(zt_playtime_get(43, "PPSA12345") == -1);
  assert(zt_playtime_get(-1, "PPSA12345") == -1);
  unlink(path);
  assert(!zt_playtime_read(path, 42, out));
  assert(access(path, F_OK) != 0); // read-only open must not create it
  std::puts("Play time database tests passed: local profile isolation, units, invalid/missing data and read-only access.");
}
