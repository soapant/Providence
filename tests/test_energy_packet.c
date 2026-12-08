#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include "energy_tier.h"

int main(void) {
  VoltageTier_LoadData("core/voltage_data.csv");
  EnergyPacket p = EnergyPacket_ForTier(VOLT_HV, 8);
  assert(p.voltage == 128 && p.amperage == 8);
  assert(EnergyPacket_Power(&p) == 1024);
  assert(!EnergyPacket_IsEmpty(&p));

  EnergyPacket empty1 = EnergyPacket_Make(0, 5);
  EnergyPacket empty2 = EnergyPacket_Make(5, 0);
  assert(EnergyPacket_IsEmpty(&empty1));
  assert(EnergyPacket_IsEmpty(&empty2));
  assert(EnergyPacket_IsEmpty(NULL));
  assert(EnergyPacket_Power(&empty1) == 0);

  EnergyPacket huge = EnergyPacket_Make(UINT64_MAX / 2 + 1, 2);
  assert(EnergyPacket_Power(&huge) == UINT64_MAX);

  assert(EnergyPacket_AmpsForEu(128, 128) == 1);
  assert(EnergyPacket_AmpsForEu(129, 128) == 2);
  assert(EnergyPacket_AmpsForEu(0, 128) == 0);
  assert(EnergyPacket_AmpsForEu(100, 0) == 0);
  assert(EnergyPacket_AmpsForEu(UINT64_MAX, 1) == UINT32_MAX);

  assert(VoltageTier_FromVoltage(2) == VOLT_ULV);
  assert(VoltageTier_FromVoltage(128) == VOLT_HV);
  assert(VoltageTier_FromVoltage(2147483648ull) == VOLT_MAX);
  assert(VoltageTier_FromVoltage(100) == VOLT_COUNT);
  assert(VoltageTier_FromVoltage(0) == VOLT_COUNT);

  EnergyPacket resized = EnergyPacket_WithAmps(&p, 3);
  assert(resized.voltage == 128 && resized.amperage == 3);
  assert(EnergyPacket_Power(&resized) == 384);
  EnergyPacket none = EnergyPacket_WithAmps(NULL, 5);
  assert(EnergyPacket_IsEmpty(&none));

  printf("ok\n");
  return 0;
}
