#pragma once
#include <stdbool.h>
#include <stdint.h>

#define MATERIAL_NAME_MAX 64
#define MATERIAL_HEX_MAX 16
#define MATERIAL_TIER_MAX 16
#define MATERIAL_COMPANIONS_MAX 128

typedef struct MaterialData {
  char name[MATERIAL_NAME_MAX];
  char hex[MATERIAL_HEX_MAX];
  char displayName[MATERIAL_NAME_MAX];
  char maxTier[MATERIAL_TIER_MAX];
  uint32_t euLossPerBlock;
  double timeValue;
  bool hasOre;
  bool hasCrystal;
  int veinWeight;
  char companions[MATERIAL_COMPANIONS_MAX];
  char crushChancedOutputs[192];
  char crushFluid[64];
  char crushOutputFluid[64];
  char concentration[32];
  char washFluid[64];
  char washOutputFluid[64];
  char process[64];
  char routeExtra[160];
  char smeltRoute[64];
  char precipitant[64];
  char purifyFluid[64];
} MaterialData;

bool MaterialData_Load(const char *jsonPath);
int MaterialData_Count(void);
const MaterialData *MaterialData_Get(int index);
const MaterialData *MaterialData_Find(const char *name);
void MaterialData_ForEachMaterial(void (*fn)(const MaterialData *mat));
