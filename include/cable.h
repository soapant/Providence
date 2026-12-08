#pragma once
#include "energy_tier.h"
#include <stdbool.h>

#define MAX_CABLES 4096

typedef struct {
  const char *name;
  const char *endTex;
  const char *sideTex;
  const char *drop;
  float hardness;
  const char *slotTex;
  uint16_t amps;
  VoltageTier maxTier;
  uint32_t euLossPerBlock;
} CableDef;

typedef struct {
  uint16_t amps;
  float thickness;
} CableRating;

bool Cable_RegisterMaterials(void);
