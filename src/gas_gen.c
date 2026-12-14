#include "gas_gen.h"
#include "json.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define GAS_MAX_NODES 64

typedef struct {
  FluidId fluid;
  int weight;
} GasNodeEntry;

static GasNodeEntry gasNodes[GAS_MAX_NODES];
static int gasNodeCount = 0;
static int gasTotalWeight = 0;
static int gasChancePercent = 35;
static bool gasLoaded = false;

static uint64_t GasMix(uint64_t x) {
  x ^= x >> 30;
  x *= 0xBF58476D1CE4E5B9ULL;
  x ^= x >> 27;
  x *= 0x94D049BB133111EBULL;
  x ^= x >> 31;
  return x;
}

void GasGen_LoadData(const char *path) {
  if (gasLoaded)
    return;
  gasLoaded = true;
  Json *root = Json_ParseFile(path);
  if (root == NULL) {
    fprintf(stderr, "WARN: could not load gas node data: %s\n", path);
    return;
  }
  gasChancePercent = (int)Json_Num(Json_Get(root, "chancePercent"), 35);
  const Json *arr = Json_Get(root, "nodes");
  int n = Json_Len(arr);
  for (int i = 0; i < n && gasNodeCount < GAS_MAX_NODES; i++) {
    const Json *j = Json_At(arr, i);
    const char *name = Json_Str(Json_Get(j, "fluid"));
    int weight = (int)Json_Num(Json_Get(j, "weight"), 0);
    if (name == NULL || weight <= 0)
      continue;
    FluidId id = Fluid_FromName(name);
    if (id == FLUID_NONE) {
      fprintf(stderr, "WARN: gas node fluid not found, skipping %s\n", name);
      continue;
    }
    gasNodes[gasNodeCount].fluid = id;
    gasNodes[gasNodeCount].weight = weight;
    gasNodeCount++;
    gasTotalWeight += weight;
  }
  Json_Free(root);
}

bool GasGen_IsCollectedFluid(FluidId id) {
  if (id == FLUID_NONE)
    return false;
  for (int i = 0; i < gasNodeCount; i++)
    if (gasNodes[i].fluid == id)
      return true;
  return id == Fluid_FromName("air");
}

int GasGen_ChancePercent(void) { return gasChancePercent; }

int GasGen_TotalWeight(void) { return gasTotalWeight; }

int GasGen_FluidWeight(FluidId id) {
  for (int i = 0; i < gasNodeCount; i++)
    if (gasNodes[i].fluid == id)
      return gasNodes[i].weight;
  return 0;
}

bool GasGen_NodeAt(uint64_t seed, int chunkX, int chunkZ, GasNodeInfo *out) {
  if (out == NULL || gasNodeCount <= 0 || gasTotalWeight <= 0)
    return false;
  uint64_t h = seed ^ 0x4741534E4F4445ULL;
  h ^= (uint64_t)(uint32_t)chunkX * 0x9E3779B97F4A7C15ULL;
  h ^= (uint64_t)(uint32_t)chunkZ * 0xC2B2AE3D27D4EB4FULL;
  h = GasMix(h);
  if ((int)(h % 100u) >= gasChancePercent)
    return false;
  uint32_t roll = (uint32_t)((h >> 8) % (uint64_t)gasTotalWeight);
  FluidId fluid = gasNodes[gasNodeCount - 1].fluid;
  for (int i = 0; i < gasNodeCount; i++) {
    if (roll < (uint32_t)gasNodes[i].weight) {
      fluid = gasNodes[i].fluid;
      break;
    }
    roll -= (uint32_t)gasNodes[i].weight;
  }
  uint32_t richRoll = (uint32_t)((h >> 32) % 100u);
  out->fluid = fluid;
  out->richness = richRoll < 75u ? 1 : (richRoll < 95u ? 2 : 4);
  return true;
}
