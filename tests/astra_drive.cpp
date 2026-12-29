#include "../astra_car/Drive.h"
#define CHECK(x) do { if (!(x)) return __LINE__; } while (false)

int main() {
  Drive d;
  CHECK(!d.session && !d.duty && d.pulseUs()==1600);
  CHECK(!d.command(1,42,70,0));
  CHECK(d.arm(1,42) && !d.arm(2,99));
  CHECK(d.command(3,42,70,-100) && d.pulseUs()==1700 && d.duty==70);
  CHECK(d.command(4,42,-70,100) && d.pulseUs()==1440 && !d.duty);
  d.tick(280,false);
  CHECK(d.command(280,42,-70,0) && !d.duty);
  d.tick(405,false);
  CHECK(d.command(405,42,-70,0) && d.duty==-70);
  d.tick(755,false);
  CHECK(!d.duty && !d.session && !d.command(756,42,70,0));
  CHECK(d.arm(800,43) && !d.command(801,43,71,0) && !d.session);
  CHECK(d.arm(900,44) && d.command(901,44,60,80));
  d.tick(902,true);
  CHECK(!d.duty && d.pulseUs()==1600 && !d.arm(903,45));
  d.tick(904,false);
  CHECK(!d.command(905,44,65,0));
  CHECK(d.arm(0xffffff00U,46));
  d.tick(0x60,false);
  CHECK(!d.session);
  return 0;
}
