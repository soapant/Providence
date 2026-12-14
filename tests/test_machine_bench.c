#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "world.h"
#include "game.h"
#include "items.h"
#include "block.h"
#include "recipes.h"
#include "machines.h"
#include "fluids.h"
#include "energy_tier.h"
#include "platform.h"

#define BENCH_MACHINES 500
#define BENCH_TICKS 200

static void PlaceMachines(World *w, const char *blockName, int *xs, int *ys,
                          int *zs, int count) {
  BlockId id = Block_FromName(blockName);
  assert(id != BLOCK_AIR);
  int placed = 0;
  for (int cx = -3; cx <= 3 && placed < count; cx++) {
    for (int cz = -3; cz <= 3 && placed < count; cz++) {
      for (int ox = 0; ox < 4 && placed < count; ox++) {
        for (int oz = 0; oz < 4 && placed < count; oz++) {
          int x = cx * 16 + ox * 4 + 2, z = cz * 16 + oz * 4 + 2, y = -20;
          World_SetBlock(w, x, y, z, id);
          World_SetBlockFacing(w, x, y, z, BLOCK_FACING_NEG_Z);
          xs[placed] = x;
          ys[placed] = y;
          zs[placed] = z;
          placed++;
        }
      }
    }
  }
}

static void BenchVariant(const char *label, const char *blockName,
                         int expectSlots, int withItems) {
  World w;
  World_Init(&w, 0);
  w.render_distance = 6;
  for (int i = 0; i < 300; i++)
    World_Update(&w, (Vector3){0, 0, 0});
  for (int spin = 0; spin < 5000; spin++) {
    if (World_GetBlock(&w, 0, -20, 0) != BLOCK_AIR ||
        World_EnsureBlockState(&w, 0, -20, 0) != NULL)
      break;
    World_Update(&w, (Vector3){0, 0, 0});
    Platform_Sleep(2);
  }

  int xs[BENCH_MACHINES], ys[BENCH_MACHINES], zs[BENCH_MACHINES];
  PlaceMachines(&w, blockName, xs, ys, zs, BENCH_MACHINES);

  for (int spin = 0; spin < 5000; spin++) {
    bool ready = true;
    for (int i = 0; i < BENCH_MACHINES; i++) {
      if (World_EnsureBlockState(&w, xs[i], ys[i], zs[i]) == NULL) {
        ready = false;
        break;
      }
    }
    if (ready)
      break;
    World_Update(&w, (Vector3){0, 0, 0});
    Platform_Sleep(2);
  }

  ItemId sand = Item_FromName("Sand");
  ItemId stick = Item_FromName("Stick");
  for (int i = 0; i < BENCH_MACHINES; i++) {
    BlockState *st = World_EnsureBlockState(&w, xs[i], ys[i], zs[i]);
    assert(st != NULL);
    BlockState_EnsureSlots(st, expectSlots);
    if (withItems) {
      if (sand != ITEM_NONE)
        st->slots[0] = (ItemStack){sand, 1};
      if (stick != ITEM_NONE && expectSlots > 1)
        st->slots[1] = (ItemStack){stick, 1};
    }
  }

  uint64_t t0 = Platform_NowMicros();
  for (int t = 0; t < BENCH_TICKS; t++) {
    World_Tick(&w);
    if (t == BENCH_TICKS / 2) {
      BlockState *st = World_GetBlockState(&w, xs[0], ys[0], zs[0]);
      if (st != NULL && expectSlots > 0) {
        st->slots[0].count += 1;
      }
    }
  }
  uint64_t total = Platform_NowMicros() - t0;

  long machineTicks = 0;
  for (int i = 0; i < BENCH_MACHINES; i++) {
    BlockState *st = World_GetBlockState(&w, xs[i], ys[i], zs[i]);
    if (st != NULL)
      machineTicks += (long)st->progress;
  }

  printf("%-28s %4d machines x %3d ticks: %llu us total (%.2f "
         "us/machine-tick), progress sum=%ld\n",
         label, BENCH_MACHINES, BENCH_TICKS, (unsigned long long)total,
         (double)total / ((double)BENCH_MACHINES * (double)BENCH_TICKS),
         machineTicks);
  World_Unload(&w);
}

int main(void) {
  SetTraceLogLevel(LOG_NONE);
  SetConfigFlags(FLAG_WINDOW_HIDDEN);
  GameState game = {0};
  uint64_t startupT0 = Platform_NowMicros();
  Game_Init(&game);
  uint64_t startupUs = Platform_NowMicros() - startupT0;
  printf("game startup (Game_Init): %.2f ms (%d recipes, %d items)\n",
         (double)startupUs / 1000.0, Recipes_Count(), (int)Item_Count());
  const GameInitDataStats *ds = Game_GetInitDataStats();
  printf("  data phases: embedded %.2f ms | modules %.2f ms | items %.2f "
         "ms | fluids %.2f ms | recipes %.2f ms | tech %.2f ms (data "
         "total %.2f ms)\n",
         (double)ds->embeddedUs / 1000.0, (double)ds->modulesUs / 1000.0,
         (double)ds->itemsUs / 1000.0, (double)ds->fluidsUs / 1000.0,
         (double)ds->recipesUs / 1000.0, (double)ds->techUs / 1000.0,
         (double)ds->totalUs / 1000.0);
  BenchVariant("electric furnace (idle)", "Electric Furnace", 3, 0);
  BenchVariant("electric furnace (sand+fuel)", "Electric Furnace", 3, 1);
  BenchVariant("chest (27 slots)", "Chest", 27, 1);
  CloseWindow();
  printf("ok\n");
  return 0;
}
