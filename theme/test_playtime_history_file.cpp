#include "zt_playtime_history.hpp"
#include "zt_paths.hpp"
#include <cassert>
#include <fstream>
#include <string>
#include <iterator>

void zt_log(const char *, ...) {}
int main(int argc, char **argv) {
  assert(argc == 2);
  const std::string mode = argv[1], id = "PPSA12345";
  const std::string file = ZT_DIR "/playtime.tsv";
  if (mode == "first") {
    // Events queued before the worker's initial load must not be lost.
    assert(zt_playtime_history_observe(123,id,3600) == 3600);
    zt_playtime_history_tick();
    assert(zt_playtime_history_get(123,id)==3600);
    zt_playtime_history_closed(123,id);
    zt_playtime_history_tick();
  } else if (mode == "second") {
    zt_playtime_history_tick();
    assert(zt_playtime_history_get(123,id)==3600);
    assert(zt_playtime_history_observe(123,id,0)==3600);
    assert(zt_playtime_history_observe(123,id,60)==3660);
    zt_playtime_history_closed(123,id);
    zt_playtime_history_tick();
  } else if (mode == "third") {
    zt_playtime_history_tick();
    assert(zt_playtime_history_get(123,id)==3660);
    assert(zt_playtime_history_observe(123,id,60)==3660);
    assert(zt_playtime_history_get(124,id)==-1);
  } else {
    assert(mode=="corrupt");
    zt_playtime_history_tick();
    assert(zt_playtime_history_observe(123,id,10)==10);
    zt_playtime_history_tick();
    std::ifstream in(file);
    const std::string contents((std::istreambuf_iterator<char>(in)), {});
    assert(contents=="intentionally damaged\n");
  }
  std::ifstream temporary(ZT_DIR "/playtime.tsv.tmp");
  assert(!temporary.good());
}
