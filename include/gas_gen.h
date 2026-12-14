#pragma once
#include "fluids.h"
#include <stdbool.h>
#include <stdint.h>

typedef struct {
  FluidId fluid;
  int richness;
} GasNodeInfo;

void GasGen_LoadData(const char *path);
bool GasGen_NodeAt(uint64_t seed, int chunkX, int chunkZ, GasNodeInfo *out);
bool GasGen_IsCollectedFluid(FluidId id);
int GasGen_ChancePercent(void);
int GasGen_FluidWeight(FluidId id);
int GasGen_TotalWeight(void);
