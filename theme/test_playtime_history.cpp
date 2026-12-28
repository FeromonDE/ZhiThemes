#include "zt_playtime_history.hpp"
#include <cassert>
#include <iostream>

int main() {
  ZtPlaytimeHistory h;
  const std::string id = "PPSA12345";
  assert(h.get(12,id)==-1);
  assert(h.observe(12,id,3600)==3600);
  assert(h.observe(12,id,3600)==3600);
  assert(h.observe(12,id,3700)==3700);
  assert(h.observe(12,id,0)==3700);
  assert(h.observe(12,id,3700)==3700);
  assert(h.observe(12,id,0)==3700);
  h.started(12,id);
  h.closed(12,id);
  assert(h.observe(12,id,0)==3700);
  assert(h.observe(12,id,60)==3760);
  assert(h.observe(12,id,60)==3760);
  assert(h.observe(12,id,180)==3880);
  assert(h.observe(99,id,3)==3);
  assert(h.get(12,id)==3880);
  assert(h.observe(12,"NPXS00001",100)==-1);
  assert(h.observe(-1,id,1)==-1);
  assert(h.observe(12,id,-1)==-1);
  ZtPlaytimeHistory restarted;
  assert(restarted.deserialize(h.serialize()));
  assert(restarted.get(12,id)==3880);
  assert(restarted.observe(12,id,180)==3880);
  assert(restarted.observe(12,id,240)==3940);
  // Close before a native sample appears, then reload the history.
  restarted.closed(12,id);
  ZtPlaytimeHistory afterClose;
  assert(afterClose.deserialize(restarted.serialize()));
  assert(afterClose.observe(12,id,0)==3940);
  assert(afterClose.observe(12,id,30)==3970);
  assert(afterClose.observe(12,id,30)==3970);
  assert(!afterClose.deserialize("ZHITHEMES_PLAYTIME_V1\n12\t"));
  assert(afterClose.get(12,id)==3970);
  assert(!afterClose.deserialize("ZHITHEMES_PLAYTIME_V1\n12\tPPSA12345\t1\t2\t-1\t0\t0\n"));
  assert(afterClose.get(12,id)==3970);
  ZtPlaytimeHistory zero;
  assert(zero.observe(12,id,0)==0);
  assert(restarted.deserialize(zero.serialize()));
  assert(restarted.get(12,id)==0);
  std::cout << "Playtime history tests passed\n";
}
