#pragma once
#include <stdbool.h>
#include <stdint.h>

#define PROVIDENCE_MULT_SCALE 1000u
#define PROVIDENCE_MAX_TIERS 64

typedef struct ProvidenceTier {
  int tier;
  uint32_t euMult;
  uint32_t inputMult;
  uint32_t outputMult;
  uint32_t timeMult;
  const char *color;
} ProvidenceTier;

bool Providence_LoadData(const char *jsonPath);
const ProvidenceTier *Providence_Get(int tier);
int Providence_GradeFromName(const char *name);
const char *Providence_Color(int tier);
int Providence_ColorList(int tier, const char **out, int max);
