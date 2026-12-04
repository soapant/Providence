#include "energy_tier.h"
#include <stddef.h>
#include <strings.h>

static const VoltageTierDef kTiers[VOLT_COUNT] = {
    [VOLT_ULV] = {VOLT_ULV, "ULV", 2u, false},
    [VOLT_LV]  = {VOLT_LV,  "LV",  8u, true},
    [VOLT_MV]  = {VOLT_MV,  "MV",  32u, true},
    [VOLT_HV]  = {VOLT_HV,  "HV",  128u, true},
    [VOLT_EV]  = {VOLT_EV,  "EV",  512u, true},
    [VOLT_IV]  = {VOLT_IV,  "IV",  2048u, true},
    [VOLT_LUV] = {VOLT_LUV, "LuV", 8192u, true},
    [VOLT_ZPM] = {VOLT_ZPM, "ZPM", 32768u, true},
    [VOLT_UV]  = {VOLT_UV,  "UV",  131072u, true},
    [VOLT_UHV] = {VOLT_UHV, "UHV", 524288u, true},
    [VOLT_UEV] = {VOLT_UEV, "UEV", 2097152u, true},
    [VOLT_UIV] = {VOLT_UIV, "UIV", 8388608u, true},
    [VOLT_UMV] = {VOLT_UMV, "UMV", 33554432u, true},
    [VOLT_UXV] = {VOLT_UXV, "UXV", 134217728u, true},
    [VOLT_OPV] = {VOLT_OPV, "OpV", 536870912u, true},
    [VOLT_MAX] = {VOLT_MAX, "MAX", 2147483648u, true},
};

const VoltageTierDef *VoltageTier_Get(VoltageTier tier) {
  if (tier < 0 || tier >= VOLT_COUNT) return NULL;
  return &kTiers[tier];
}

const VoltageTierDef *VoltageTier_Find(const char *name) {
  if (name == NULL) return NULL;
  for (int i = 0; i < VOLT_COUNT; i++) {
    if (strcasecmp(kTiers[i].name, name) == 0) return &kTiers[i];
  }
  return NULL;
}

const char *VoltageTier_Name(VoltageTier tier) {
  const VoltageTierDef *d = VoltageTier_Get(tier);
  return d ? d->name : NULL;
}

uint64_t VoltageTier_EuPerTick(VoltageTier tier) {
  const VoltageTierDef *d = VoltageTier_Get(tier);
  return d ? (uint64_t)d->euPerTick : 0;
}

bool VoltageTier_CanOverclock(VoltageTier tier) {
  const VoltageTierDef *d = VoltageTier_Get(tier);
  return d && d->canOverclock;
}

int VoltageTier_OverclockSteps(VoltageTier machineTier, VoltageTier recipeTier) {
  if (machineTier < 0 || machineTier >= VOLT_COUNT) return 0;
  if (recipeTier < 0 || recipeTier >= VOLT_COUNT) return 0;
  if (!VoltageTier_CanOverclock(machineTier)) return 0;
  if (machineTier <= recipeTier) return 0;
  return (int)machineTier - (int)recipeTier;
}

uint64_t VoltageTier_OcEuPerTick(VoltageTier recipeTier, int steps) {
  uint64_t eu = VoltageTier_EuPerTick(recipeTier);
  if (eu == 0) return 0;
  if (steps < 0) steps = 0;
  for (int i = 0; i < steps; i++) {
    if (eu > (UINT64_MAX / 4u)) return UINT64_MAX;
    eu *= 4u;
  }
  return eu;
}

uint32_t VoltageTier_OcMinTicks(uint32_t baseTicks, int steps) {
  uint32_t t = baseTicks == 0 ? 1u : baseTicks;
  if (steps < 0) steps = 0;
  for (int i = 0; i < steps && t > 1u; i++) {
    t = (t + 1u) / 2u;
  }
  return t == 0 ? 1u : t;
}
