#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include "block.h"
#include "block_keys.h"
#include "u128.h"

struct World;

#define MB_ANY_BLOCK ((BlockId)0xFFFF)

typedef struct MultiblockCell {
  int dx, dy, dz;
  BlockId id;
  const BlockId *anyOf;
  int anyOfCount;
  bool optional;
  const char *name;
  BlockId resolvedId;
  bool resolved;
  int busKind;
} MultiblockCell;

typedef struct MbLegendEntry {
  char ch;
  BlockId id;
  const char *name;
  const BlockId *anyOf;
  int anyOfCount;
  bool optional;
  bool anyBlock;
  bool controller;
  int busKind;
} MbLegendEntry;

#define MB_MAP(ch_, ...) {.ch = (ch_), __VA_ARGS__}

typedef struct MbBusHit {
  int x, y, z;
  BlockId bid;
  uint32_t busKindMask;
} MbBusHit;

typedef struct Multiblock {
  const MultiblockCell *cells;
  int cellCount;
  bool ignoreFacing;
  bool anyOrientation;
  int maxBuses;
  bool perfectOverclock;
} Multiblock;

#define MB_CELL(dx_, dy_, dz_, id_) {(dx_), (dy_), (dz_), (id_), NULL, 0, false}
#define MB_CELL_OPTIONAL(dx_, dy_, dz_, id_)                                   \
  {(dx_), (dy_), (dz_), (id_), NULL, 0, true}
#define MB_CELL_ANY(dx_, dy_, dz_)                                             \
  {(dx_), (dy_), (dz_), MB_ANY_BLOCK, NULL, 0, false}
#define MB_CELL_ANYOF(dx_, dy_, dz_, arr_)                                     \
  {(dx_),     (dy_),  (dz_),                                                   \
   BLOCK_AIR, (arr_), (int)(sizeof(arr_) / sizeof((arr_)[0])),                 \
   false}
#define MB_CELL_ANYOF_OPTIONAL(dx_, dy_, dz_, arr_)                            \
  {(dx_),     (dy_),  (dz_),                                                   \
   BLOCK_AIR, (arr_), (int)(sizeof(arr_) / sizeof((arr_)[0])),                 \
   true}
#define MB_CELL_NAME(dx_, dy_, dz_, name_)                                     \
  {(dx_), (dy_), (dz_), BLOCK_AIR, NULL, 0, false, (name_), BLOCK_AIR, false}
#define MB_CELL_NAME_OPTIONAL(dx_, dy_, dz_, name_)                            \
  {(dx_), (dy_), (dz_), BLOCK_AIR, NULL, 0, true, (name_), BLOCK_AIR, false}
#define MB_CELL_BUS(dx_, dy_, dz_, kind_)                                      \
  {(dx_), (dy_), (dz_),     BLOCK_AIR, NULL,   0,                              \
   false, NULL,  BLOCK_AIR, false,     (kind_)}
#define MB_PATTERN_AO(arr_)                                                    \
  {(arr_), (int)(sizeof(arr_) / sizeof((arr_)[0])), false, true}
#define MB_PATTERN_AO_MAX(arr_, max_)                                          \
  {(arr_), (int)(sizeof(arr_) / sizeof((arr_)[0])), false, true, (max_)}
#define MB_PATTERN(arr_)                                                       \
  {(arr_), (int)(sizeof(arr_) / sizeof((arr_)[0])), false}
#define MB_PATTERN_NF(arr_)                                                    \
  {(arr_), (int)(sizeof(arr_) / sizeof((arr_)[0])), true}

typedef enum MultiblockStatus {
  MB_OK = 0,
  MB_INCOMPLETE,
  MB_UNAVAILABLE,
} MultiblockStatus;

void Multiblock_CellPos(struct World *world, int x, int y, int z,
                        const Multiblock *pattern, const MultiblockCell *cell,
                        int facingOverride, int rotOverride, int *outX,
                        int *outY, int *outZ);
bool Multiblock_CellMatches(const MultiblockCell *cell, BlockId actual);
const char *Multiblock_BusKindName(int busKind);

MultiblockStatus Multiblock_Check(struct World *world, int x, int y, int z,
                                  const Multiblock *pattern);
bool Multiblock_Form(struct World *world, int x, int y, int z,
                     const Multiblock *pattern);
bool Multiblock_Invalidate(struct World *world, int x, int y, int z,
                           const Multiblock *pattern);
bool Multiblock_TickValidate(struct World *world, int x, int y, int z,
                             const Multiblock *pattern);

typedef struct MultiblockSet {
  const Multiblock *patterns;
  int patternCount;
} MultiblockSet;

bool Multiblock_BestView(struct World *world, int x, int y, int z,
                         const MultiblockSet *set,
                         const Multiblock **outPattern, int *outRot,
                         int *outFacing);
void Multiblock_DumpSet(const MultiblockSet *set, const char *title, FILE *out);

bool Multiblock_FromLayers(const char *const *layers, int layerCount,
                           int layerRows, const MbLegendEntry *legend,
                           int legendCount, Multiblock *out);

#define MB_FROM_LAYERS(layers, legend, out)                                    \
  Multiblock_FromLayers(                                                       \
      &(layers)[0][0], (int)(sizeof(layers) / sizeof((layers)[0])),            \
      (int)(sizeof((layers)[0]) / sizeof((layers)[0][0])), (legend),           \
      (int)(sizeof(legend) / sizeof((legend)[0])), (out))

bool Multiblock_TickValidateSet(struct World *world, int x, int y, int z,
                                const MultiblockSet *set,
                                struct BlockState *state);
bool Multiblock_TickValidateSetEx(struct World *world, int x, int y, int z,
                                  const MultiblockSet *set,
                                  struct BlockState *state,
                                  const Multiblock **outPattern, int *outRot);
bool Multiblock_IsFormed(struct World *world, int x, int y, int z);
bool Multiblock_PumpBuses(struct World *world, int x, int y, int z,
                          const MultiblockSet *set,
                          struct BlockState *ctrlState);
U128 Multiblock_EnergyAvailable(struct World *world, int x, int y, int z,
                                struct BlockState *ctrlState);
U128 Multiblock_EnergyReceive(struct World *world, int x, int y, int z,
                              struct BlockState *ctrlState);
U128 Multiblock_PayEnergy(struct World *world, int x, int y, int z,
                          struct BlockState *ctrlState, U128 amount);
U128 Multiblock_AddEnergy(struct World *world, int x, int y, int z,
                          struct BlockState *ctrlState, U128 amount);
U128 Multiblock_EnergySpace(struct World *world, int x, int y, int z,
                            struct BlockState *ctrlState);
uint32_t Multiblock_FluidSpace(struct World *world, int x, int y, int z,
                               struct BlockState *ctrlState);
uint32_t Multiblock_AddFluid(struct World *world, int x, int y, int z,
                             struct BlockState *ctrlState, FluidId id,
                             uint32_t amount);
bool Multiblock_PumpBusesEx(struct World *world, int x, int y, int z,
                            const Multiblock *pattern, int matchedRot,
                            struct BlockState *ctrlState);
int Multiblock_BusHits(struct World *world, int x, int y, int z,
                       const Multiblock *pattern, int rot, MbBusHit *out,
                       int cap);
bool Multiblock_ExplainIncomplete(struct World *world, int x, int y, int z,
                                  const MultiblockSet *set, char *out,
                                  size_t outSize);
void Buses_Init(void);
#define BUS_MAX_ITEM_SLOTS 1024
