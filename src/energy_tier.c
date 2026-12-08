#include "energy_tier.h"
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
static VoltageTierDef kTiers[VOLT_COUNT];
static bool kTiersLoaded;

static char *TrimField(char *s) {
  while (*s == ' ' || *s == '\t')
    s++;
  size_t len = strlen(s);
  while (len > 0 && (s[len - 1] == ' ' || s[len - 1] == '\t' ||
                     s[len - 1] == '\r' || s[len - 1] == '\n'))
    s[--len] = '\0';
  return s;
}

bool VoltageTier_LoadData(const char *csvPath) {
  if (kTiersLoaded)
    return true;
  if (csvPath == NULL)
    return false;
  FILE *f = fopen(csvPath, "r");
  if (f == NULL) {
    fprintf(stderr, "WARN: could not load voltage data: %s\n", csvPath);
    return false;
  }
  VoltageTierDef defs[VOLT_COUNT] = {0};
  char names[VOLT_COUNT][TIER_NAME_MAX] = {{0}};
  char colors[VOLT_COUNT][TIER_COLOR_MAX] = {{0}};
  char line[256];
  bool header = true;
  int row = 0;
  while (row < VOLT_COUNT && fgets(line, sizeof(line), f) != NULL) {
    char *trimmed = TrimField(line);
    if (*trimmed == '\0' || *trimmed == '#')
      continue;
    if (header) {
      header = false;
      continue;
    }
    char *fields[4] = {0};
    int n = 0;
    char *cursor = trimmed;
    while (n < 4) {
      fields[n++] = cursor;
      char *comma = strchr(cursor, ',');
      if (comma == NULL)
        break;
      *comma = '\0';
      cursor = comma + 1;
    }
    if (n < 4)
      continue;
    for (int i = 0; i < n; i++)
      fields[i] = TrimField(fields[i]);
    if (fields[0][0] == '\0')
      continue;
    snprintf(names[row], TIER_NAME_MAX, "%s", fields[0]);
    snprintf(colors[row], TIER_COLOR_MAX, "%s", fields[1]);
    defs[row].tier = (VoltageTier)row;
    defs[row].name = names[row];
    defs[row].euPerTick = (uint32_t)strtoul(fields[2], NULL, 10);
    defs[row].canOverclock = strcasecmp(fields[3], "true") == 0 ||
                             strcasecmp(fields[3], "yes") == 0 ||
                             strcmp(fields[3], "1") == 0;
    defs[row].color = colors[row];
    row++;
  }
  fclose(f);
  if (row != VOLT_COUNT) {
    fprintf(stderr, "WARN: voltage data has %d rows, expected %d: %s\n", row,
            VOLT_COUNT, csvPath);
    return false;
  }
  memcpy(kTierNames, names, sizeof(kTierNames));
  memcpy(kTierColors, colors, sizeof(kTierColors));
  memcpy(kTiers, defs, sizeof(kTiers));
  for (int i = 0; i < VOLT_COUNT; i++) {
    kTiers[i].name = kTierNames[i];
    kTiers[i].color = kTierColors[i];
  }
  kTiersLoaded = true;
  return true;
}

const VoltageTierDef *VoltageTier_Get(VoltageTier tier) {
  if (!kTiersLoaded || tier < 0 || tier >= VOLT_COUNT)
    return NULL;
  return &kTiers[tier];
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

EnergyPacket EnergyPacket_Make(uint64_t voltage, uint32_t amperage) {
  EnergyPacket packet = {voltage, amperage};
  return packet;
}

EnergyPacket EnergyPacket_ForTier(VoltageTier tier, uint32_t amperage) {
  return EnergyPacket_Make(VoltageTier_EuPerTick(tier), amperage);
}

bool EnergyPacket_IsEmpty(const EnergyPacket *packet) {
  return packet == NULL || packet->voltage == 0 || packet->amperage == 0;
}

uint64_t EnergyPacket_Power(const EnergyPacket *packet) {
  if (EnergyPacket_IsEmpty(packet))
    return 0;
  if (packet->voltage > UINT64_MAX / packet->amperage)
    return UINT64_MAX;
  return packet->voltage * packet->amperage;
}

uint32_t EnergyPacket_AmpsForEu(uint64_t euPerTick, uint64_t voltage) {
  if (euPerTick == 0 || voltage == 0)
    return 0;
  uint64_t amps = euPerTick / voltage + (euPerTick % voltage != 0 ? 1 : 0);
  if (amps > UINT32_MAX)
    return UINT32_MAX;
  return (uint32_t)amps;
}

VoltageTier VoltageTier_FromVoltage(uint64_t voltage) {
  for (int i = 0; i < VOLT_COUNT; i++)
    if (VoltageTier_EuPerTick((VoltageTier)i) == voltage)
      return (VoltageTier)i;
  return VOLT_COUNT;
}

EnergyPacket EnergyPacket_WithAmps(const EnergyPacket *packet,
                                   uint32_t amperage) {
  if (packet == NULL)
    return EnergyPacket_Make(0, 0);
  return EnergyPacket_Make(packet->voltage, amperage);
}

static void VoltageTierModule(void) {
  VoltageTier_LoadData("core/voltage_data.csv");
}
REGISTER_MODULE(120, VoltageTierModule);
