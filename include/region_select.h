#pragma once
#include "block.h"
#include <stdbool.h>
#include <stdint.h>

struct World;
struct GameState;

typedef struct {
  int minX, minY, minZ;
  int maxX, maxY, maxZ;
} BlockRegion;

typedef bool (*RegionSelectFn)(const BlockRegion *region, void *user);
typedef void (*RegionBlockFn)(int x, int y, int z, BlockId id, void *user);

BlockRegion Region_FromCorners(int ax, int ay, int az, int bx, int by, int bz);
bool Region_Contains(BlockRegion r, int x, int y, int z);
uint64_t Region_Volume(BlockRegion r);

uint64_t Region_ForEachBlock(struct World *world, BlockRegion r,
                             RegionBlockFn fn, void *user);
int Region_CollectBlocks(struct World *world, BlockRegion r, BlockId *out,
                         int max, bool skipAir);

bool Region_SelectStart(RegionSelectFn onDone, void *user);
bool Region_SelectStartClick(RegionSelectFn onDone, void *user, int x, int y,
                             int z);
bool Region_SelectStartAtTarget(struct GameState *game, RegionSelectFn onDone,
                                void *user);
bool Region_TargetBlock(const struct GameState *game, int *x, int *y, int *z);
void Region_SelectCancel(void);
bool Region_SelectActive(void);
bool Region_SelectCurrent(BlockRegion *out);
void Region_SelectUpdate(struct GameState *game);
void Region_SelectDraw(void);
void Region_PreviewSet(BlockRegion region);
void Region_PreviewClear(void);
