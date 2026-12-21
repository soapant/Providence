#include "energy_tier.h"
#include <assert.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>

int main(void) {
  VoltageTier_LoadData("core/voltage_data.json");
  assert(VOLT_COUNT == 16);
  assert(strcmp(VoltageTier_Name(VOLT_ULV), "ULV") == 0);
  assert(strcmp(VoltageTier_Name(VOLT_MAX), "MAX") == 0);
  assert(VoltageTier_EuPerTick(VOLT_ULV) == 2u);
  assert(VoltageTier_EuPerTick(VOLT_LV) == 8u);
  assert(VoltageTier_EuPerTick(VOLT_MAX) == 2147483648ull);
  for (int i = VOLT_LV; i < VOLT_COUNT; i++) {
    assert(VoltageTier_EuPerTick((VoltageTier)i) ==
           VoltageTier_EuPerTick((VoltageTier)(i - 1)) * 4ull);
  }
  assert(!VoltageTier_CanOverclock(VOLT_ULV));
  assert(VoltageTier_CanOverclock(VOLT_LV));

  assert(VoltageTier_OverclockSteps(VOLT_LV, VOLT_LV) == 0);
  assert(VoltageTier_OverclockSteps(VOLT_MV, VOLT_LV) == 1);
  assert(VoltageTier_OverclockSteps(VOLT_ULV, VOLT_ULV) == 0);
  assert(VoltageTier_OverclockSteps(VOLT_ULV, VOLT_LV) == 0);
  assert(VoltageTier_OverclockSteps(VOLT_MV, VOLT_ULV) == 2);

  assert(VoltageTier_OcEuPerTick(VOLT_LV, 0) == 8ull);
  assert(VoltageTier_OcEuPerTick(VOLT_LV, 1) == 32ull);
  assert(VoltageTier_OcEuPerTick(VOLT_LV, 2) == 128ull);
  assert(VoltageTier_OcEuPerTick(VOLT_ULV, 15) == 2147483648ull);

  assert(VoltageTier_OcMinTicks(100, 0) == 100);
  assert(VoltageTier_OcMinTicks(100, 1) == 50);
  assert(VoltageTier_OcMinTicks(100, 2) == 25);
  assert(VoltageTier_OcMinTicks(1, 10) == 1);
  assert(VoltageTier_OcMinTicks(3, 2) == 1);

  assert(VoltageTier_PerfectOcMinTicks(100, 0) == 100);
  assert(VoltageTier_PerfectOcMinTicks(100, 1) == 25);
  assert(VoltageTier_PerfectOcMinTicks(100, 2) == 7);
  assert(VoltageTier_PerfectOcMinTicks(1, 10) == 1);
  assert(VoltageTier_PerfectOcMinTicks(5, 1) == 2);
  assert(VoltageTier_PerfectOcMinTicks(100, 1) <
         VoltageTier_OcMinTicks(100, 1));

  assert(VoltageTier_FromVoltage(2) == VOLT_ULV);
  assert(VoltageTier_FromVoltage(128) == VOLT_HV);
  assert(VoltageTier_FromVoltage(2147483648ull) == VOLT_MAX);
  assert(VoltageTier_FromVoltage(100) == VOLT_COUNT);
  assert(VoltageTier_FromVoltage(0) == VOLT_COUNT);

  const VoltageTierDef *d = VoltageTier_Find("LuV");
  assert(d && d->tier == VOLT_LUV);
  assert(VoltageTier_Find("luv") && VoltageTier_Find("luv")->tier == VOLT_LUV);
  assert(VoltageTier_Find("nope") == NULL);

  printf("ok\n");
  return 0;
}
