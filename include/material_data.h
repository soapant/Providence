#pragma once
#include <stdbool.h>
#include <stddef.h>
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
  uint32_t fuelValue;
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
  char tooltip[128];
  bool hasPLS;
} MaterialData;

void Material_ColorDisplay(const char *name, char *out, size_t cap);
void Material_FormName(char *out, size_t cap, const char *form,
                       const char *color);

bool MaterialData_Load(const char *jsonPath);
int MaterialData_Count(void);
int Material_VoltageTierIndex(const MaterialData *mat);
const MaterialData *MaterialData_Get(int index);
const MaterialData *MaterialData_Find(const char *name);
const MaterialData *MaterialData_First(void);
const MaterialData *MaterialData_Next(const MaterialData *mat);

#define MATERIALS_FOR_EACH(mat)                                                \
  for (const MaterialData *(mat) = MaterialData_First(); (mat) != NULL;        \
       (mat) = MaterialData_Next(mat))

#define MATERIALS_FOR_EACH_VOLTAGE(mat)                                        \
  MATERIALS_FOR_EACH(mat)                                                      \
  if (Material_VoltageTierIndex(mat) >= 0)
