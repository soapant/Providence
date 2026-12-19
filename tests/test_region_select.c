#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdio.h>
#include "world.h"
#include "block.h"
#include "region_select.h"
#include "deps/raylib.h"

static World w;

typedef struct {
  int count;
  int solid;
} Tally;

static void CountBlock(int x, int y, int z, BlockId id, void *user) {
  (void)x;
  (void)y;
  (void)z;
  Tally *t = user;
  t->count++;
  if (id != BLOCK_AIR)
    t->solid++;
}

int main(void) {
  SetTraceLogLevel(LOG_NONE);
  SetConfigFlags(FLAG_WINDOW_HIDDEN);
  InitWindow(1, 1, "t");
  Block_LoadCoreData("core/blocks_data.json");
  Block_InitRegistry();
  World_Init(&w, 0);
  w.render_distance = 2;
  for (int i = 0; i < 300; i++)
    World_Update(&w, (Vector3){0, 0, 0});

  BlockId stone = Block_FromName("Stone");
  assert(stone != BLOCK_AIR);
  int y = WORLD_HEIGHT_BASE + WORLD_HEIGHT - 2;
  assert(World_GetBlock(&w, 2, y, 2) == BLOCK_AIR);
  assert(World_GetBlock(&w, 3, y, 3) == BLOCK_AIR);
  World_SetBlock(&w, 2, y, 2, stone);
  World_SetBlock(&w, 3, y, 3, stone);

  BlockRegion r = Region_FromCorners(3, y, 3, 2, y, 2);
  assert(r.minX == 2 && r.maxX == 3);
  assert(r.minY == y && r.maxY == y);
  assert(r.minZ == 2 && r.maxZ == 3);
  assert(Region_Volume(r) == 4);
  assert(Region_Contains(r, 2, y, 2));
  assert(Region_Contains(r, 3, y, 3));
  assert(!Region_Contains(r, 4, y, 3));

  Tally t = {0};
  uint64_t n = Region_ForEachBlock(&w, r, CountBlock, &t);
  assert(n == 4);
  assert(t.count == 4);
  assert(t.solid == 2);

  BlockId ids[8];
  int got = Region_CollectBlocks(&w, r, ids, 8, true);
  assert(got == 2);
  assert(ids[0] == stone && ids[1] == stone);

  assert(Region_SelectStart(NULL, NULL));
  assert(Region_SelectActive());
  Region_SelectCancel();
  assert(!Region_SelectActive());
  assert(!Region_SelectCurrent(NULL));

  World_Unload(&w);
  CloseWindow();
  printf("ok\n");
  return 0;
}
