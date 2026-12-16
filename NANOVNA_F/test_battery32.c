// SPDX-License-Identifier: GPL-3.0-or-later
#include <assert.h>
#include <stdio.h>
#include "battery32.h"
int main(void) {
  for (int mv=3000; mv<=4200; ++mv) {
    unsigned sum=(mv*4095u*JM_BAT_SAMPLES+18315u)/36630u;
    int calculated=jm_battery_mv(sum,JM_BAT_SAMPLES);
    assert(calculated>=mv-1 && calculated<=mv+1);
    unsigned half=(mv*4095u*JM_BAT_SAMPLES+3300u)/6600u;
    calculated=jm_battery_mv(half,JM_BAT_SAMPLES);
    assert(calculated>=mv-1 && calculated<=mv+1);
  }
  assert(jm_battery_mv(0,32)==-1);
  assert(jm_battery_mv(4095u*32,32)==-1);
  assert(jm_battery_mv(1,0)==-1);
  assert(jm_battery_pct(-1)==-1);
  assert(jm_battery_pct(3200)==0 && jm_battery_pct(4200)==100);
  assert(jm_battery_pct(4060)==84);
  for (int mv=2700;mv<4400;++mv)
    assert(jm_battery_pct(mv)<=jm_battery_pct(mv+1));
  puts("Battery conversion, divider compatibility, range validation and nonlinear estimate passed");
}
