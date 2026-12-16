// SPDX-License-Identifier: GPL-3.0-or-later
// Experimental DeepVNA 101 battery indication. No charge-control functions.
#pragma once
#include <stdint.h>
#include <stdbool.h>

enum { JM_BAT_SAMPLES = 32 };

// Effective scale from stock 1.0.5: 3300 mV * 11.1 / 4095.
// Reduce 36630/4095 to 2442/273 to preserve precision without 64-bit division.
static inline int jm_battery_mv(uint32_t sum, unsigned count) {
  if (!count || count > 100 || sum > 4095u * count) return -1;
  const uint32_t denom = 273u * count;
  // Older F boards use a half-voltage divider. Retain the existing distinction.
  const bool low_divider = sum * 3300u < 800u * 4095u * count;
  const uint32_t factor = low_divider ? 2442u : 440u;
  const int voltage = (int)((sum * factor + denom / 2) / denom);
  return voltage >= 2700 && voltage <= 4400 ? voltage : -1;
}

// Provisional single-cell Li-ion voltage-to-charge curve under light load.
// Estimate only: temperature, load, cell age and chemistry shift the curve.
static inline int jm_battery_pct(int mv) {
  static const struct { uint16_t mv; uint8_t pct; } points[] = {
    {3200, 0}, {3400, 5}, {3500, 10}, {3600, 20}, {3700, 40},
    {3800, 55}, {3900, 65}, {4000, 75}, {4100, 90}, {4200, 100}
  };
  if (mv < 2700 || mv > 4400) return -1;
  if (mv <= points[0].mv) return 0;
  for (unsigned i = 1; i < sizeof points / sizeof points[0]; ++i) {
    if (mv <= points[i].mv) {
      const int span = points[i].mv - points[i-1].mv;
      return points[i-1].pct + ((mv - points[i-1].mv) *
             (points[i].pct - points[i-1].pct) + span / 2) / span;
    }
  }
  return 100;
}
