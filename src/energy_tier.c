#include "energy_tier.h"
#include "json.h"
#include "module_init.h"
#include <limits.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#define TIER_NAME_MAX 16
#define TIER_COLOR_MAX 16

static char kTierNames[VOLT_COUNT][TIER_NAME_MAX];
static char kTierColors[VOLT_COUNT][TIER_COLOR_MAX];
static char kTierMaterials[VOLT_COUNT][32];
static VoltageTierDef kTiers[VOLT_COUNT];
static bool kTiersLoaded;

bool VoltageTier_LoadData(const char *jsonPath) {
  if (kTiersLoaded)
    return true;
  if (jsonPath == NULL)
    return false;
  Json *root = Json_ParseFile(jsonPath);
  if (root == NULL) {
    fprintf(stderr, "WARN: could not load voltage data: %s\n", jsonPath);
    return false;
  }
  const Json *rows = Json_RootArray(root, "tiers");
  VoltageTierDef defs[VOLT_COUNT] = {0};
  char names[VOLT_COUNT][TIER_NAME_MAX] = {{0}};
  char colors[VOLT_COUNT][TIER_COLOR_MAX] = {{0}};
  char mats[VOLT_COUNT][32] = {{0}};
  int row = 0;
  int count = Json_Len(rows);
  for (int i = 0; i < count && row < VOLT_COUNT; i++) {
    const Json *el = Json_At(rows, i);
    if (Json_Type(el) != JSON_OBJECT)
      continue;
    const char *name = Json_Str(Json_Get(el, "name"));
    if (name == NULL || name[0] == '\0')
      continue;
    const char *color = Json_Str(Json_Get(el, "color"));
    const char *eu = Json_Str(Json_Get(el, "eu_per_tick"));
    const char *oc = Json_Str(Json_Get(el, "can_overclock"));
    snprintf(names[row], TIER_NAME_MAX, "%s", name);
    snprintf(colors[row], TIER_COLOR_MAX, "%s", color != NULL ? color : "");
    defs[row].tier = (VoltageTier)row;
    defs[row].name = names[row];
    defs[row].euPerTick = (uint64_t)strtoull(eu != NULL ? eu : "0", NULL, 10);
    defs[row].canOverclock =
        oc != NULL && (strcasecmp(oc, "true") == 0 ||
                       strcasecmp(oc, "yes") == 0 || strcmp(oc, "1") == 0);
    defs[row].color = colors[row];
    const char *mat = Json_Str(Json_Get(el, "ingotMaterial"));
    snprintf(mats[row], sizeof(mats[row]), "%s", mat != NULL ? mat : "");
    defs[row].ingotMaterial = mats[row];
    row++;
  }
  Json_Free(root);
  if (row != VOLT_COUNT) {
    fprintf(stderr, "WARN: voltage data has %d rows, expected %d: %s\n", row,
            VOLT_COUNT, jsonPath);
    return false;
  }
  memcpy(kTierNames, names, sizeof(kTierNames));
  memcpy(kTierColors, colors, sizeof(kTierColors));
  memcpy(kTiers, defs, sizeof(kTiers));
  memcpy(kTierMaterials, mats, sizeof(kTierMaterials));
  for (int i = 0; i < VOLT_COUNT; i++) {
    kTiers[i].name = kTierNames[i];
    kTiers[i].color = kTierColors[i];
    kTiers[i].ingotMaterial = kTierMaterials[i];
  }
  kTiersLoaded = true;
  return true;
}

const VoltageTierDef *VoltageTier_Get(VoltageTier tier) {
  if (!kTiersLoaded || tier < 0 || tier >= VOLT_COUNT)
    return NULL;
  return &kTiers[tier];
}

const VoltageTierDef *VoltageTier_First(void) {
  return kTiersLoaded ? &kTiers[0] : NULL;
}

const VoltageTierDef *VoltageTier_Next(const VoltageTierDef *td) {
  if (td == NULL)
    return NULL;
  const VoltageTierDef *next = td + 1;
  return next < kTiers + VOLT_COUNT ? next : NULL;
}

const VoltageTierDef *VoltageTier_Find(const char *name) {
  if (name == NULL)
    return NULL;
  for (int i = 0; i < VOLT_COUNT; i++) {
    if (kTiers[i].name != NULL && strcasecmp(kTiers[i].name, name) == 0)
      return &kTiers[i];
  }
  return NULL;
}

const char *VoltageTier_Name(VoltageTier tier) {
  const VoltageTierDef *d = VoltageTier_Get(tier);
  return d ? d->name : NULL;
}

const char *VoltageTier_Color(VoltageTier tier) {
  const VoltageTierDef *d = VoltageTier_Get(tier);
  return (d && d->color) ? d->color : "FFFFFF";
}

uint64_t VoltageTier_EuPerTick(VoltageTier tier) {
  const VoltageTierDef *d = VoltageTier_Get(tier);
  return d ? (uint64_t)d->euPerTick : 0;
}

bool VoltageTier_CanOverclock(VoltageTier tier) {
  const VoltageTierDef *d = VoltageTier_Get(tier);
  return d && d->canOverclock;
}

int VoltageTier_OverclockSteps(VoltageTier machineTier,
                               VoltageTier recipeTier) {
  if (machineTier < 0 || machineTier >= VOLT_COUNT)
    return 0;
  if (recipeTier < 0 || recipeTier >= VOLT_COUNT)
    return 0;
  if (!VoltageTier_CanOverclock(machineTier))
    return 0;
  if (machineTier <= recipeTier)
    return 0;
  return (int)machineTier - (int)recipeTier;
}

uint64_t VoltageTier_OcEuPerTick(VoltageTier recipeTier, int steps) {
  uint64_t eu = VoltageTier_EuPerTick(recipeTier);
  if (eu == 0)
    return 0;
  if (steps < 0)
    steps = 0;
  for (int i = 0; i < steps; i++) {
    if (eu > (UINT64_MAX / 4u))
      return UINT64_MAX;
    eu *= 4u;
  }
  return eu;
}

uint32_t VoltageTier_OcMinTicks(uint32_t baseTicks, int steps) {
  uint32_t t = baseTicks == 0 ? 1u : baseTicks;
  if (steps < 0)
    steps = 0;
  for (int i = 0; i < steps && t > 1u; i++) {
    t = (t + 1u) / 2u;
  }
  return t == 0 ? 1u : t;
}

uint32_t VoltageTier_PerfectOcMinTicks(uint32_t baseTicks, int steps) {
  uint32_t t = baseTicks == 0 ? 1u : baseTicks;
  if (steps < 0)
    steps = 0;
  for (int i = 0; i < steps && t > 1u; i++)
    t = t / 4u + (t % 4u != 0u);
  return t == 0 ? 1u : t;
}

VoltageTier VoltageTier_FromVoltage(uint64_t voltage) {
  for (int i = 0; i < VOLT_COUNT; i++)
    if (VoltageTier_EuPerTick((VoltageTier)i) == voltage)
      return (VoltageTier)i;
  return VOLT_COUNT;
}

static void VoltageTierModule(void) {
  VoltageTier_LoadData("core/voltage_data.json");
}

REGISTER_MODULE(MODULE_PRIO_VOLTAGE_DATA, VoltageTierModule);
