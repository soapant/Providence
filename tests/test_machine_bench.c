#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "world.h"
#include "game.h"
#include "items.h"
#include "block.h"
#include "multiblock.h"
#include "recipes.h"
#include "machines.h"
#include "fluids.h"
#include "energy_tier.h"
#include "platform.h"

#define BENCH_MACHINES 500
#define BENCH_TICKS 200
#define MB_BENCH_STRUCTURES 100
#define MB_BENCH_ITERS 200

static double benchMachineMs = 0.0;
static long benchMachineTicks = 0;
static double benchMbMs = 0.0;
static long benchMbChecks = 0;
static long benchMbCells = 0;
static double benchConduitMs = 0.0;
static long benchConduitTicks = 0;
static double benchCableMs = 0.0;
static long benchCableTicks = 0;

static void InitBenchWorld(World *w) {
  World_Init(w, 0);
  w->render_distance = 6;
  for (int i = 0; i < 300; i++)
    World_Update(w, (Vector3){0, 0, 0});
  for (int spin = 0; spin < 5000; spin++) {
    if (World_GetBlock(w, 0, -20, 0) != BLOCK_AIR ||
        World_EnsureBlockState(w, 0, -20, 0) != NULL)
      break;
    World_Update(w, (Vector3){0, 0, 0});
    Platform_Sleep(2);
  }
}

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
                         int expectSlots, int withItems,
                         const char *coreItemName) {
  World w;
  InitBenchWorld(&w);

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
  ItemId core = coreItemName != NULL ? Item_FromName(coreItemName) : ITEM_NONE;
  assert(coreItemName == NULL || core != ITEM_NONE);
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
    if (core != ITEM_NONE && expectSlots > 0)
      st->slots[expectSlots - 1] = (ItemStack){core, 1};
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

  double totalMs = (double)total / 1000.0;
  printf("%-28s %4d machines x %3d ticks: %.2f ms total (%.4g "
         "ms/machine-tick), progress sum=%ld\n",
         label, BENCH_MACHINES, BENCH_TICKS, totalMs,
         totalMs / ((double)BENCH_MACHINES * (double)BENCH_TICKS),
         machineTicks);
  benchMachineMs += totalMs;
  benchMachineTicks += (long)BENCH_MACHINES * (long)BENCH_TICKS;
  World_Unload(&w);
}

static MultiblockCell dummySmallCells[] = {
    MB_CELL(0, 0, 0, 0), MB_CELL(1, 0, 0, 0),  MB_CELL(-1, 0, 0, 0),
    MB_CELL(0, 0, 1, 0), MB_CELL(0, 0, -1, 0),
};
static MultiblockCell dummyLargeCells[] = {
    MB_CELL(0, 0, 0, 0),   MB_CELL(1, 0, 0, 0),  MB_CELL(-1, 0, 0, 0),
    MB_CELL(0, 0, 1, 0),   MB_CELL(0, 0, -1, 0), MB_CELL(1, 0, 1, 0),
    MB_CELL(1, 0, -1, 0),  MB_CELL(-1, 0, 1, 0), MB_CELL(-1, 0, -1, 0),
    MB_CELL(1, 1, 1, 0),   MB_CELL(1, 1, -1, 0), MB_CELL(-1, 1, 1, 0),
    MB_CELL(-1, 1, -1, 0), MB_CELL(0, 1, 0, 0),
};

static void BenchMultiblock(const char *label, MultiblockCell *cells,
                            int cellCount, int spacing, int structures,
                            int iters, bool anyOrientation,
                            bool ignoreFacing) {
  BlockId ctrlId = Block_FromName("Electric Furnace");
  BlockId stoneId = Block_FromName("Stone");
  assert(ctrlId != BLOCK_AIR && stoneId != BLOCK_AIR);
  for (int i = 0; i < cellCount; i++)
    cells[i].id = i == 0 ? ctrlId : stoneId;
  Multiblock pattern = {.cells = cells,
                        .cellCount = cellCount,
                        .ignoreFacing = ignoreFacing,
                        .anyOrientation = anyOrientation,
                        .maxBuses = 0};

  World w;
  InitBenchWorld(&w);
  int xs[MB_BENCH_STRUCTURES], ys[MB_BENCH_STRUCTURES], zs[MB_BENCH_STRUCTURES];
  int placed = 0;
  for (int gx = 0; gx < 10 && placed < structures; gx++) {
    for (int gz = 0; gz < 10 && placed < structures; gz++) {
      int x = -22 + gx * spacing, z = -22 + gz * spacing, y = -20;
      for (int i = 0; i < cellCount; i++)
        World_SetBlock(&w, x + cells[i].dx, y + cells[i].dy, z + cells[i].dz,
                       cells[i].id);
      World_SetBlockFacing(&w, x, y, z, BLOCK_FACING_NEG_Z);
      xs[placed] = x;
      ys[placed] = y;
      zs[placed] = z;
      placed++;
    }
  }
  for (int spin = 0; spin < 5000; spin++) {
    bool allFormed = true;
    for (int i = 0; i < placed; i++)
      if (!Multiblock_Form(&w, xs[i], ys[i], zs[i], &pattern))
        allFormed = false;
    if (allFormed)
      break;
    World_Update(&w, (Vector3){0, 0, 0});
    Platform_Sleep(2);
  }

  {
    int unformed = 0;
    for (int i = 0; i < placed; i++) {
      if (!Multiblock_Form(&w, xs[i], ys[i], zs[i], &pattern)) {
        if (unformed == 0) {
          MultiblockSet set = {&pattern, 1};
          char reason[128];
          bool explained = Multiblock_ExplainIncomplete(
              &w, xs[i], ys[i], zs[i], &set, reason, sizeof(reason));
          printf("  warning: structure at (%d,%d,%d) not formed%s%s\n",
                 xs[i], ys[i], zs[i], explained ? ": " : "",
                 explained ? reason : "");
        }
        unformed++;
      }
    }
    if (unformed > 0)
      printf("  warning: %d/%d structures not formed\n", unformed, placed);
  }

  uint64_t t0 = Platform_NowMicros();
  long formedChecks = 0;
  for (int t = 0; t < iters; t++)
    for (int i = 0; i < placed; i++)
      if (Multiblock_TickValidate(&w, xs[i], ys[i], zs[i], &pattern))
        formedChecks++;
  uint64_t total = Platform_NowMicros() - t0;
  double totalMs = (double)total / 1000.0;
  printf("%-28s %3d structures x %3d validations: %.2f ms total (%.4g "
         "ms/check), formed=%ld/%ld\n",
         label, placed, iters, totalMs,
         totalMs / ((double)placed * (double)iters), formedChecks,
         (long)placed * (long)iters);
  benchMbMs += totalMs;
  benchMbChecks += (long)placed * (long)iters;
  benchMbCells += (long)placed * (long)iters * (long)cellCount;
  World_Unload(&w);
}

/* Hollow 10x6x10 shell: 600 - 256 interior = 344 cells. */
static MultiblockCell *MakeHugeCells(int *outCount) {
  static MultiblockCell cells[400];
  int n = 0;
  cells[n++] = (MultiblockCell)MB_CELL(0, 0, 0, 0);
  for (int dx = 0; dx < 10; dx++)
    for (int dy = 0; dy < 6; dy++)
      for (int dz = 0; dz < 10; dz++) {
        if (dx == 0 && dy == 0 && dz == 0)
          continue;
        bool shell = dx == 0 || dx == 9 || dy == 0 || dy == 5 || dz == 0 ||
                     dz == 9;
        if (!shell)
          continue;
        cells[n++] = (MultiblockCell)MB_CELL(dx, dy, dz, 0);
      }
  *outCount = n;
  return cells;
}

static void BenchConduits(void) {
  enum { LINES = 10, LEN = 20, TICKS = 200, MAXBLOCKS = 512 };
  World w;
  InitBenchWorld(&w);
  ItemId sand = Item_FromName("Sand");
  BlockId itemConduit = Block_FromName("Item Conduit");
  BlockId fluidConduit = Block_FromName("Fluid Conduit");
  BlockId chestId = Block_FromName("Chest");
  BlockId reservoirId = Block_FromName("Water Reservoir");
  BlockId drumId = Block_FromName("Drum");
  assert(sand != ITEM_NONE && itemConduit != BLOCK_AIR &&
         fluidConduit != BLOCK_AIR && chestId != BLOCK_AIR &&
         reservoirId != BLOCK_AIR && drumId != BLOCK_AIR);
  int xs[MAXBLOCKS], zs[MAXBLOCKS], ids[MAXBLOCKS], placed = 0;
  int sourceXs[LINES * 2];
  const int y = -20;
  for (int line = 0; line < LINES; line++) {
    int z = -30 + line * 3;
    World_SetBlock(&w, -22, y, z, chestId);
    sourceXs[line] = -22;
    for (int i = 0; i < LEN; i++) {
      int x = -21 + i;
      World_SetBlock(&w, x, y, z, itemConduit);
      xs[placed] = x;
      zs[placed] = z;
      ids[placed++] = itemConduit;
    }
    World_SetBlock(&w, -1, y, z, chestId);
  }
  for (int line = 0; line < LINES; line++) {
    int z = 10 + line * 3;
    World_SetBlock(&w, -22, y, z, reservoirId);
    for (int i = 0; i < LEN; i++) {
      int x = -21 + i;
      World_SetBlock(&w, x, y, z, fluidConduit);
      xs[placed] = x;
      zs[placed] = z;
      ids[placed++] = fluidConduit;
    }
    World_SetBlock(&w, -1, y, z, drumId);
  }
  for (int spin = 0; spin < 5000; spin++) {
    bool ready = true;
    for (int i = 0; i < placed; i++) {
      if (World_GetBlock(&w, xs[i], y, zs[i]) != ids[i]) {
        ready = false;
        break;
      }
    }
    if (ready)
      break;
    World_Update(&w, (Vector3){0, 0, 0});
    Platform_Sleep(2);
  }
  for (int line = 0; line < LINES; line++) {
    int z = -30 + line * 3;
    for (int slot = 0; slot < 27; slot++)
      assert(World_BlockStateSetSlot(&w, sourceXs[line], y, z, slot,
                                     (ItemStack){sand, 64}));
  }
  uint64_t t0 = Platform_NowMicros();
  for (int t = 0; t < TICKS; t++)
    World_Tick(&w);
  uint64_t total = Platform_NowMicros() - t0;
  double totalMs = (double)total / 1000.0;
  long blockTicks = (long)placed * (long)TICKS;
  printf("%-28s %4d blocks x %3d ticks: %.2f ms total (%.4g "
         "ms/block-tick)\n",
         "conduits (item+fluid)", placed, TICKS, totalMs,
         totalMs / (double)blockTicks);
  benchConduitMs += totalMs;
  benchConduitTicks += blockTicks;
  World_Unload(&w);
}

static BlockId BenchCableId(void) {
  static const char *names[] = {"Copper 64x Wire", "Tin 64x Wire",
                                "Copper 1x Wire", "Tin 1x Wire"};
  for (int i = 0; i < (int)(sizeof(names) / sizeof(names[0])); i++) {
    BlockId id = Block_FromName(names[i]);
    if (id != BLOCK_AIR)
      return id;
  }
  return BLOCK_AIR;
}

/* grid=0: straight energized runs source -> cables -> furnace sink.
   grid=1: 20x20 cable sheet fed from two corners (worst case: every
   interior cable has 4 cable neighbours doing pull/push/equalise). */
static void BenchCables(const char *label, int grid) {
  enum { LINES = 10, LEN = 20, GSIZE = 20, TICKS = 200, MAXBLOCKS = 1024 };
  World w;
  InitBenchWorld(&w);
  BlockId cableId = BenchCableId();
  BlockId sourceId = Block_FromName("ULV Infinite Source");
  BlockId sinkId = Block_FromName("Electric Furnace");
  ItemId sand = Item_FromName("Sand");
  assert(cableId != BLOCK_AIR && sourceId != BLOCK_AIR &&
         sinkId != BLOCK_AIR && sand != ITEM_NONE);
  int xs[MAXBLOCKS], zs[MAXBLOCKS], placed = 0;
  const int y = -20;
  if (!grid) {
    for (int line = 0; line < LINES; line++) {
      int z = -30 + line * 3;
      World_SetBlock(&w, -22, y, z, sourceId);
      for (int i = 0; i < LEN; i++) {
        int x = -21 + i;
        World_SetBlock(&w, x, y, z, cableId);
        xs[placed] = x;
        zs[placed] = z;
        placed++;
      }
      World_SetBlock(&w, -1, y, z, sinkId);
    }
  } else {
    World_SetBlock(&w, -21, y, 20, sourceId);
    for (int gx = 0; gx < GSIZE; gx++)
      for (int gz = 0; gz < GSIZE; gz++) {
        int x = -20 + gx, z = 20 + gz;
        World_SetBlock(&w, x, y, z, cableId);
        xs[placed] = x;
        zs[placed] = z;
        placed++;
      }
    World_SetBlock(&w, 0, y, 39, sourceId);
  }
  for (int spin = 0; spin < 5000; spin++) {
    bool ready = true;
    for (int i = 0; i < placed; i++) {
      if (World_GetBlock(&w, xs[i], y, zs[i]) != cableId) {
        ready = false;
        break;
      }
    }
    if (ready)
      break;
    World_Update(&w, (Vector3){0, 0, 0});
    Platform_Sleep(2);
  }
  if (!grid) {
    for (int line = 0; line < LINES; line++) {
      int z = -30 + line * 3;
      assert(World_BlockStateSetSlot(&w, -1, y, z, 0,
                                     (ItemStack){sand, 64}));
    }
  }
  uint64_t t0 = Platform_NowMicros();
  for (int t = 0; t < TICKS; t++)
    World_Tick(&w);
  uint64_t total = Platform_NowMicros() - t0;
  double totalMs = (double)total / 1000.0;
  long blockTicks = (long)placed * (long)TICKS;
  printf("%-28s %4d blocks x %3d ticks: %.2f ms total (%.4g "
         "ms/block-tick)\n",
         label, placed, TICKS, totalMs, totalMs / (double)blockTicks);
  benchCableMs += totalMs;
  benchCableTicks += blockTicks;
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
  BenchVariant("electric furnace (idle)", "Electric Furnace", 3, 0, NULL);
  BenchVariant("electric furnace (sand+fuel)", "Electric Furnace", 3, 1, NULL);
  BenchVariant("electric furnace (+core)", "Electric Furnace", 3, 1,
               "Providence 1 Core");
  BenchVariant("uv smelter (idle)", "UV Smelter", 5, 0, NULL);
  BenchVariant("lv ore mill (idle)", "LV Ore Mill", 8, 0, NULL);
  BenchVariant("lv chemical reactor (idle)", "LV Chemical Reactor", 5, 0, NULL);
  BenchVariant("lv assembler (idle)", "LV Assembler", 11, 0, NULL);
  BenchVariant("mv centrifuge (idle)", "MV Centrifuge", 8, 0, NULL);
  BenchVariant("ulv extruder (idle)", "ULV Extruder", 4, 0, NULL);
  BenchVariant("lv crystal puller (idle)", "LV Crystal Puller", 4, 0, NULL);
  BenchVariant("lv crystal puller (+core)", "LV Crystal Puller", 4, 0,
               "Providence 1 Core");
  BenchVariant("chest (27 slots)", "Chest", 27, 1, NULL);
  BenchMultiblock("dummy multiblock small (5c)", dummySmallCells,
                  (int)(sizeof(dummySmallCells) / sizeof(dummySmallCells[0])),
                  5, MB_BENCH_STRUCTURES, MB_BENCH_ITERS, true, false);
  BenchMultiblock("dummy multiblock large (14c)", dummyLargeCells,
                  (int)(sizeof(dummyLargeCells) / sizeof(dummyLargeCells[0])),
                  5, MB_BENCH_STRUCTURES, MB_BENCH_ITERS, true, false);
  {
    int hugeCount = 0;
    MultiblockCell *hugeCells = MakeHugeCells(&hugeCount);
    char hugeLabel[64];
    snprintf(hugeLabel, sizeof(hugeLabel), "dummy multiblock huge (%dc)",
             hugeCount);
    BenchMultiblock(hugeLabel, hugeCells, hugeCount, 12, 36, 50, false, true);
  }
  BenchConduits();
  BenchCables("cables lines (energized)", 0);
  BenchCables("cables grid 20x20", 1);
  printf("--- bench summary ---\n");
  printf("machines:    %ld machine-ticks in %.2f ms (avg %.4g "
         "ms/machine-tick)\n",
         benchMachineTicks, benchMachineMs,
         benchMachineMs / (double)benchMachineTicks);
  printf("multiblocks: %ld validations, %ld cell checks in %.2f ms (avg %.4g "
         "ms/check, %.4g ms/cell)\n",
         benchMbChecks, benchMbCells, benchMbMs,
         benchMbMs / (double)benchMbChecks,
         benchMbMs / (double)benchMbCells);
  printf("conduits:    %ld block-ticks in %.2f ms (avg %.4g "
         "ms/block-tick)\n",
         benchConduitTicks, benchConduitMs,
         benchConduitMs / (double)benchConduitTicks);
  printf("cables:      %ld block-ticks in %.2f ms (avg %.4g "
         "ms/block-tick)\n",
         benchCableTicks, benchCableMs,
         benchCableMs / (double)benchCableTicks);
  printf("timed sections total: %.2f ms\n",
         benchMachineMs + benchMbMs + benchConduitMs + benchCableMs);
  CloseWindow();
  printf("ok\n");
  return 0;
}
