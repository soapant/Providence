#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef enum VoltageTier {
  VOLT_ULV = 0,
  VOLT_LV,
  VOLT_MV,
  VOLT_HV,
  VOLT_EV,
  VOLT_IV,
  VOLT_LUV,
  VOLT_ZPM,
  VOLT_UV,
  VOLT_UHV,
  VOLT_UEV,
  VOLT_UIV,
  VOLT_UMV,
  VOLT_UXV,
  VOLT_OPV,
  VOLT_MAX,
  VOLT_COUNT
} VoltageTier;

typedef struct VoltageTierDef {
  VoltageTier tier;
  const char *name;
  uint64_t euPerTick;
  bool canOverclock;
  const char *color;
  const char *ingotMaterial;
} VoltageTierDef;

bool VoltageTier_LoadData(const char *jsonPath);
const VoltageTierDef *VoltageTier_Get(VoltageTier tier);
const VoltageTierDef *VoltageTier_Find(const char *name);
const char *VoltageTier_Name(VoltageTier tier);
const char *VoltageTier_Color(VoltageTier tier);
uint64_t VoltageTier_EuPerTick(VoltageTier tier);
bool VoltageTier_CanOverclock(VoltageTier tier);

int VoltageTier_OverclockSteps(VoltageTier machineTier, VoltageTier recipeTier);
uint64_t VoltageTier_OcEuPerTick(VoltageTier recipeTier, int steps);
uint32_t VoltageTier_OcMinTicks(uint32_t baseTicks, int steps);
uint32_t VoltageTier_PerfectOcMinTicks(uint32_t baseTicks, int steps);

VoltageTier VoltageTier_FromVoltage(uint64_t voltage);

const VoltageTierDef *VoltageTier_First(void);
const VoltageTierDef *VoltageTier_Next(const VoltageTierDef *td);

#define VOLTAGES_FOR_EACH(td)                                                  \
  for (const VoltageTierDef *(td) = VoltageTier_First(); (td) != NULL;         \
       (td) = VoltageTier_Next(td))
