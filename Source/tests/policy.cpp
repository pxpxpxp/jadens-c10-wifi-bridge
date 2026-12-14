#include "../C10Bridge/C10Policy.h"
#include <cassert>
int main() {
  using namespace c10;
  assert(expectedName("Beeprt BY-C10"));
  assert(expectedName("JADENS c10"));
  assert(expectedName("C10 USB"));
  assert(!expectedName("C100"));
  assert(!expectedName("Beeprt BY-426"));
  assert(!expectedName(nullptr));
  assert(!expectedName("C1"));
  assert(expectedDevice(0x353d,0x124d,"Printer"));
  assert(!expectedDevice(0x353d,0x124c,"Printer"));
  assert(!expectedDevice(0x353c,0x124d,"Printer"));
  assert(!expectedDevice(0x353d,0x124d,nullptr));
  assert(!expectedDevice(0x353d,0x124d,"Unknown"));
  assert(expectedDevice(0x1234,0x5678,"Beeprt BY-C10"));
  assert(printerInterface(7,1,2,0) && bulkOut(0x02,0x02) && !bulkOut(0x81,0x02));
  assert(printerInterface(7,1,1,0) && printerInterface(7,1,2,0));
  assert(!printerInterface(2,2,1,0) && !printerInterface(7,1,3,0));
  assert(!printerInterface(7,1,2,1) && !printerInterface(7,0,2,0));
  assert(bulkOut(1,2) && bulkOut(5,2));
  assert(!bulkOut(0x81,2) && !bulkOut(0,2) && !bulkOut(1,3));
  assert(jobFits(JobLimit-1,1) && !jobFits(JobLimit-1,2));
  assert(!jobFits(size_t(-1),0));
  assert(!expired(9,0,10) && expired(10,0,10));
  assert(expired(10,UINT32_MAX-4,15));
}
