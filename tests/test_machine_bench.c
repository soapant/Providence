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
static double benchMbMachineMs = 0.0;
static long benchMbMachineTicks = 0;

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
        *BlockState_Slot(st, 0) = (ItemStack){sand, 1};
      if (stick != ITEM_NONE && expectSlots > 1)
        *BlockState_Slot(st, 1) = (ItemStack){stick, 1};
    }
    if (core != ITEM_NONE && expectSlots > 0)
      *BlockState_Slot(st, expectSlots - 1) = (ItemStack){core, 1};
  }

  uint64_t t0 = Platform_NowMicros();
  for (int t = 0; t < BENCH_TICKS; t++) {
    World_Tick(&w);
    if (t == BENCH_TICKS / 2) {
      BlockState *st = World_GetBlockState(&w, xs[0], ys[0], zs[0]);
      if (st != NULL && expectSlots > 0) {
        BlockState_Slot(st, 0)->count += 1;
      }
    }
  }
  uint64_t total = Platform_NowMicros() - t0;

  long machineTicks = 0;
  for (int i = 0; i < BENCH_MACHINES; i++) {
    BlockState *st = World_GetBlockState(&w, xs[i], ys[i], zs[i]);
    if (st != NULL)
      machineTicks += (long)BlockState_GetProgress(st);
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

static double benchIsMs = 0.0;
static long benchIsTicks = 0;

static void BenchIntegratedStorage(void) {
  World w;
  InitBenchWorld(&w);
  BlockId ctrl = Block_FromName("Integrated Storage Controller");
  BlockId cable = Block_FromName("Integrated Storage Cable");
  BlockId terminal = Block_FromName("Integrated Storage Terminal");
  BlockId itemBus = Block_FromName("Integrated Storage Item Bus");
  BlockId fluidBus = Block_FromName("Integrated Storage Fluid Bus");
  BlockId crate = Block_FromName("Crate");
  BlockId drum = Block_FromName("Drum");
  ItemId sand = Item_FromName("Sand");
  ItemId stone = Item_FromName("Stone");
  FluidId water = Fluid_FromName("water");
  assert(sand != ITEM_NONE && stone != ITEM_NONE && water != FLUID_NONE);

  int x = 0, y = -20, z = 0;
  World_SetBlock(&w, x, y, z, ctrl);
  World_SetBlock(&w, x + 1, y, z, cable);
  World_SetBlock(&w, x + 2, y, z, terminal);
  World_SetBlock(&w, x + 1, y - 1, z, itemBus);
  World_SetBlock(&w, x + 2, y - 1, z, crate);
  World_SetBlock(&w, x + 1, y + 1, z, fluidBus);
  World_SetBlock(&w, x + 2, y + 1, z, drum);
  for (int i = 0; i < 20; i++)
    World_Update(&w, (Vector3){0, 0, 0});
  World_EnsureBlockRuntimeState(&w, x, y, z, ctrl);
  World_EnsureBlockRuntimeState(&w, x + 1, y - 1, z, itemBus);
  World_EnsureBlockRuntimeState(&w, x + 1, y + 1, z, fluidBus);
  World_EnsureBlockRuntimeState(&w, x + 2, y - 1, z, crate);
  World_EnsureBlockRuntimeState(&w, x + 2, y + 1, z, drum);
  World_BlockStateSetInt(&w, x + 1, y - 1, z, "is_bus_mode", 0);
  World_BlockStateSetInt(&w, x + 1, y + 1, z, "is_bus_mode", 0);
  World_FilterSet(&w, x + 1, y - 1, z, true, 0, (uint32_t)sand);
  World_FilterSet(&w, x + 1, y + 1, z, true, 0, (uint32_t)water);
  U128 ecap = 0;
  U128 eam = 0, emr = 0, eme = 0;
  assert(World_BlockStateGetEnergyEx(&w, x, y, z, 0, &eam, &ecap, &emr, &eme));
  assert(World_BlockStateSetEnergyEx(&w, x, y, z, 0, ecap, ecap, emr, eme));

  typedef struct {
    unsigned char pad[256];
  } ISCtx;

  ISCtx ctx;
  memset(&ctx, 0, sizeof(ctx));
  extern bool IS_Open(void *ctx, World *w, int x, int y, int z);
  extern void IS_Close(void *ctx);
  extern U128 IS_AddItem(void *ctx, ItemId id, uint32_t instanceId,
                         U128 amount);
  extern U128 IS_AddFluid(void *ctx, FluidId id, U128 amount);
  assert(IS_Open(&ctx, &w, x + 2, y, z));
  for (int i = 1; i < 2000; i++)
    IS_AddItem(&ctx, (ItemId)i, 0, 1000000);
  IS_AddFluid(&ctx, water, (U128)1000000 * 1000);
  IS_Close(&ctx);

  World_BlockStateSetSlot(&w, x + 2, y - 1, z, 0, (ItemStack){sand, 64});
  World_BlockStateSetFluid(&w, x + 2, y + 1, z, 0, water, 8000, 8000);
  U128 eBefore = 0;
  World_BlockStateGetEnergyEx(&w, x, y, z, 0, &eBefore, &ecap, &emr, &eme);

  uint64_t t0 = Platform_NowMicros();
  int ticks = 500;
  for (int t = 0; t < ticks; t++) {
    if ((t % 20) == 0) {
      World_BlockStateSetSlot(&w, x + 2, y - 1, z, 0, (ItemStack){sand, 64});
      World_BlockStateSetFluid(&w, x + 2, y + 1, z, 0, water, 8000, 8000);
    }
    World_Tick(&w);
  }
  uint64_t total = Platform_NowMicros() - t0;
  U128 eAfter = 0;
  World_BlockStateGetEnergyEx(&w, x, y, z, 0, &eAfter, &ecap, &emr, &eme);
  ItemStack crateStack = {0};
  World_BlockStateGetSlot(&w, x + 2, y - 1, z, 0, &crateStack);
  FluidStack drumFs = {0};
  U128 drumCap = 0;
  World_BlockStateGetFluid(&w, x + 2, y + 1, z, 0, &drumFs, &drumCap);
  U128 euUsed = eBefore > eAfter ? eBefore - eAfter : 0;
  double totalMs = (double)total / 1000.0;
  benchIsMs = totalMs;
  benchIsTicks = ticks;
  printf("%-28s %d ticks, 2000 item types, 1 fluid, 2 buses: %.2f ms total "
         "(%.4g ms/tick), eu_before=%llu eu_after=%llu eu_used=%llu "
         "crate_rem=%llu drum_rem=%llu\n",
         "integrated storage net", ticks, totalMs, totalMs / (double)ticks,
         (unsigned long long)U128_ToU64(eBefore),
         (unsigned long long)U128_ToU64(eAfter),
         (unsigned long long)U128_ToU64(euUsed),
         (unsigned long long)U128_ToU64(crateStack.count),
         (unsigned long long)U128_ToU64(drumFs.amount));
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
                            int iters, bool anyOrientation, bool ignoreFacing) {
  BlockId ctrlId = Block_FromName("ULV Electric Furnace");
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
          printf("  warning: structure at (%d,%d,%d) not formed%s%s\n", xs[i],
                 ys[i], zs[i], explained ? ": " : "", explained ? reason : "");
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
        bool shell =
            dx == 0 || dx == 9 || dy == 0 || dy == 5 || dz == 0 || dz == 9;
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
  BlockId crateId = Block_FromName("Crate");
  BlockId reservoirId = Block_FromName("Water Reservoir");
  BlockId drumId = Block_FromName("Drum");
  assert(sand != ITEM_NONE && itemConduit != BLOCK_AIR &&
         fluidConduit != BLOCK_AIR && crateId != BLOCK_AIR &&
         reservoirId != BLOCK_AIR && drumId != BLOCK_AIR);
  int xs[MAXBLOCKS], zs[MAXBLOCKS], ids[MAXBLOCKS], placed = 0;
  int sourceXs[LINES * 2];
  const int y = -20;
  for (int line = 0; line < LINES; line++) {
    int z = -30 + line * 3;
    World_SetBlock(&w, -22, y, z, crateId);
    sourceXs[line] = -22;
    for (int i = 0; i < LEN; i++) {
      int x = -21 + i;
      World_SetBlock(&w, x, y, z, itemConduit);
      xs[placed] = x;
      zs[placed] = z;
      ids[placed++] = itemConduit;
    }
    World_SetBlock(&w, -1, y, z, crateId);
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
  BlockId sinkId = Block_FromName("ULV Electric Furnace");
  ItemId sand = Item_FromName("Sand");
  assert(cableId != BLOCK_AIR && sourceId != BLOCK_AIR && sinkId != BLOCK_AIR &&
         sand != ITEM_NONE);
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
      assert(World_BlockStateSetSlot(&w, -1, y, z, 0, (ItemStack){sand, 64}));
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

/* ---- Fake multiblock machine with real buses (full tick path) ---- */
static MultiblockCell mbBenchSmallCells[64];
static MultiblockCell mbBenchHugeCells[400];
static Multiblock mbBenchPattern = {0};
static MultiblockSet mbBenchSet = {&mbBenchPattern, 1};

static void MbBenchTick(MachineContext *ctx) {
  ItemStack *in0 = MachineCtx_Slot(ctx, 0);
  ItemStack *in1 = MachineCtx_Slot(ctx, 1);
  ItemStack *out0 = MachineCtx_Slot(ctx, 2);
  ItemStack *out1 = MachineCtx_Slot(ctx, 3);
  ItemStack *pairs[2][2] = {{in0, out0}, {in1, out1}};
  for (int i = 0; i < 2; i++) {
    ItemStack *src = pairs[i][0], *dst = pairs[i][1];
    if (src == NULL || dst == NULL || src->count == 0 || src->id == ITEM_NONE)
      continue;
    if (dst->count == 0 || dst->id == ITEM_NONE) {
      *dst = *src;
      dst->count = 1;
    } else if (dst->id == src->id && dst->count < 64) {
      dst->count++;
    } else {
      continue;
    }
    if (--src->count == 0)
      ItemStack_Clear(src);
  }
  BlockState *st = ctx->state;
  if (st != NULL) {
    if (st->fluidCount >= 2 && st->fluids[0].amount >= 100 &&
        st->fluids[1].capacity >= st->fluids[1].amount + 100) {
      FluidId fid = st->fluids[0].id;
      st->fluids[0].amount -= 100;
      if (st->fluids[0].amount == 0)
        st->fluids[0].id = FLUID_NONE;
      st->fluids[1].id = fid;
      st->fluids[1].amount += 100;
    }
    if (st->energyCount >= 2) {
      if (st->energy[0].amount >= 10)
        st->energy[0].amount -= 10;
      if (st->energy[1].amount + 5 <= st->energy[1].capacity)
        st->energy[1].amount += 5;
    }
  }
}

#define MB_BENCH_EXTRA_PRIO 299

static MachineDef mbBenchDef = {
    .id = "fake_mb_bench",
    .name = "Fake MB Bench Controller",
    .slotCount = 4,
    .slots = MACHINE_SLOTS(
        [0] = {.role = MACHINE_SLOT_INPUT}, [1] = {.role = MACHINE_SLOT_INPUT},
        [2] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
        [3] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true}),
    .fluidTankCount = 2,
    .fluidTanks = {{.input = true, .capacity = 64000},
                   {.output = true, .capacity = 64000}},
    .energyStorageCount = 2,
    .energyStorages = {{.input = true, .capacity = 1048576},
                       {.output = true, .capacity = 1048576}},
    .tickFn = MbBenchTick,
    .multiblock = &mbBenchSet};

static void MbBenchRegister(void) {
  BlockDef b = {
      .name = "Fake MB Bench Controller",
      .tex = BLOCK_TEX_ALL("assets/block/furnace_front.png"),
      .solid = true,
      .drop = "Fake MB Bench Controller",
  };
  Machine_RegisterBlock(&mbBenchDef, &b, NULL);
}

REGISTER_MODULE(MB_BENCH_EXTRA_PRIO, MbBenchRegister);

typedef struct {
  int dx, dy, dz, kind;
} MbBusSpot;

static int MakeMbBenchPattern(MultiblockCell *cells, int huge) {
  static const MbBusSpot smallBuses[] = {
      {-2, 0, 0, BUS_ITEM_INPUT},  {2, 0, 0, BUS_ITEM_OUTPUT},
      {0, 0, -2, BUS_FLUID_INPUT}, {0, 0, 2, BUS_FLUID_OUTPUT},
      {0, 1, 0, BUS_ENERGY_INPUT}, {2, 1, 0, BUS_ENERGY_OUTPUT},
  };
  static const MbBusSpot hugeBuses[] = {
      {0, 0, 5, BUS_ITEM_INPUT},   {9, 0, 5, BUS_ITEM_OUTPUT},
      {5, 0, 0, BUS_FLUID_INPUT},  {5, 0, 9, BUS_FLUID_OUTPUT},
      {5, 5, 4, BUS_ENERGY_INPUT}, {4, 5, 9, BUS_ENERGY_OUTPUT},
  };
  const MbBusSpot *buses = huge ? hugeBuses : smallBuses;
  int busCount = huge ? 6 : 6;
  int n = 0;
  cells[n++] = (MultiblockCell)MB_CELL(0, 0, 0, 0);
  if (!huge) {
    for (int dx = -2; dx <= 2; dx++)
      for (int dz = -2; dz <= 2; dz++) {
        if (dx == 0 && dz == 0)
          continue;
        int kind = BUS_NONE;
        for (int i = 0; i < busCount; i++)
          if (buses[i].dx == dx && buses[i].dy == 0 && buses[i].dz == dz)
            kind = buses[i].kind;
        cells[n++] = kind != BUS_NONE
                         ? (MultiblockCell)MB_CELL_BUS(dx, 0, dz, kind)
                         : (MultiblockCell)MB_CELL(dx, 0, dz, 0);
      }
  } else {
    for (int dx = 0; dx < 10; dx++)
      for (int dy = 0; dy < 6; dy++)
        for (int dz = 0; dz < 10; dz++) {
          if (dx == 0 && dy == 0 && dz == 0)
            continue;
          bool shell =
              dx == 0 || dx == 9 || dy == 0 || dy == 5 || dz == 0 || dz == 9;
          if (!shell)
            continue;
          int kind = BUS_NONE;
          for (int i = 0; i < busCount; i++)
            if (buses[i].dx == dx && buses[i].dy == dy && buses[i].dz == dz)
              kind = buses[i].kind;
          cells[n++] = kind != BUS_NONE
                           ? (MultiblockCell)MB_CELL_BUS(dx, dy, dz, kind)
                           : (MultiblockCell)MB_CELL(dx, dy, dz, 0);
        }
  }
  for (int i = 0; i < busCount; i++) {
    if (!huge && buses[i].dy != 0)
      cells[n++] = (MultiblockCell)MB_CELL_BUS(buses[i].dx, buses[i].dy,
                                               buses[i].dz, buses[i].kind);
  }
  return n;
}

static BlockId BenchBusBlockForKind(int kind) {
  switch (kind) {
  case BUS_ITEM_INPUT:
    return Block_FromName("EV Input Bus");
  case BUS_ITEM_OUTPUT:
    return Block_FromName("EV Output Bus");
  case BUS_FLUID_INPUT:
    return Block_FromName("EV Input Hatch");
  case BUS_FLUID_OUTPUT:
    return Block_FromName("EV Output Hatch");
  case BUS_ENERGY_INPUT:
    return Block_FromName("EV Energy Input Hatch");
  case BUS_ENERGY_OUTPUT:
    return Block_FromName("EV Energy Output Hatch");
  default:
    return BLOCK_AIR;
  }
}

static void BenchMbMachine(const char *label, MultiblockCell *cells,
                           int cellCount, int spacing, int structures,
                           int ticks) {
  mbBenchPattern.cells = cells;
  mbBenchPattern.cellCount = cellCount;
  mbBenchPattern.ignoreFacing = true;
  mbBenchPattern.anyOrientation = false;
  mbBenchPattern.maxBuses = 0;
  BlockId ctrlId = Block_FromName("Fake MB Bench Controller");
  BlockId stoneId = Block_FromName("Stone");
  ItemId sand = Item_FromName("Sand");
  FluidId water = Fluid_FromName("Water");
  assert(ctrlId != BLOCK_AIR && stoneId != BLOCK_AIR && sand != ITEM_NONE &&
         water != FLUID_NONE);
  for (int i = 0; i < cellCount; i++)
    if (cells[i].busKind == BUS_NONE)
      cells[i].id = (cells[i].dx == 0 && cells[i].dy == 0 && cells[i].dz == 0)
                        ? ctrlId
                        : stoneId;
  World w;
  InitBenchWorld(&w);
  int xs[MB_BENCH_STRUCTURES], ys[MB_BENCH_STRUCTURES], zs[MB_BENCH_STRUCTURES];
  static int busX[MB_BENCH_STRUCTURES][8], busY[MB_BENCH_STRUCTURES][8],
      busZ[MB_BENCH_STRUCTURES][8];
  static bool busPresent[MB_BENCH_STRUCTURES][8];
  memset(busX, 0, sizeof(busX));
  memset(busPresent, 0, sizeof(busPresent));
  int placed = 0;
  for (int gx = 0; gx < 10 && placed < structures; gx++) {
    for (int gz = 0; gz < 10 && placed < structures; gz++) {
      int x = -22 + gx * spacing, z = -22 + gz * spacing, y = -20;
      for (int i = 0; i < cellCount; i++) {
        MultiblockCell *cell = &cells[i];
        int px = x + cell->dx, py = y + cell->dy, pz = z + cell->dz;
        BlockId bid = cell->busKind != BUS_NONE
                          ? BenchBusBlockForKind(cell->busKind)
                          : cell->id;
        assert(bid != BLOCK_AIR);
        World_SetBlock(&w, px, py, pz, bid);
        if (cell->busKind != BUS_NONE) {
          busPresent[placed][cell->busKind] = true;
          busX[placed][cell->busKind] = px;
          busY[placed][cell->busKind] = py;
          busZ[placed][cell->busKind] = pz;
        }
      }
      xs[placed] = x;
      ys[placed] = y;
      zs[placed] = z;
      placed++;
    }
  }
  for (int spin = 0; spin < 5000; spin++) {
    bool allFormed = true;
    for (int i = 0; i < placed; i++)
      if (!Multiblock_Form(&w, xs[i], ys[i], zs[i], &mbBenchPattern))
        allFormed = false;
    if (allFormed)
      break;
    World_Update(&w, (Vector3){0, 0, 0});
    Platform_Sleep(2);
  }
  for (int i = 0; i < placed; i++) {
    assert(Multiblock_IsFormed(&w, xs[i], ys[i], zs[i]));
    World_EnsureBlockRuntimeState(&w, xs[i], ys[i], zs[i], ctrlId);
    for (int k = 1; k < 8; k++)
      if (busPresent[i][k])
        World_EnsureBlockRuntimeState(&w, busX[i][k], busY[i][k], busZ[i][k],
                                      BenchBusBlockForKind(k));
    int bx = busX[i][BUS_ITEM_INPUT], by = busY[i][BUS_ITEM_INPUT],
        bz = busZ[i][BUS_ITEM_INPUT];
    for (int s = 0; s < 32; s++)
      assert(World_BlockStateSetSlot(&w, bx, by, bz, s, (ItemStack){sand, 64}));
    bx = busX[i][BUS_FLUID_INPUT];
    by = busY[i][BUS_FLUID_INPUT];
    bz = busZ[i][BUS_FLUID_INPUT];
    U128 fcap = 0;
    for (int spin = 0; spin < 5000; spin++) {
      World_EnsureBlockRuntimeState(&w, bx, by, bz,
                                    BenchBusBlockForKind(BUS_FLUID_INPUT));
      if (World_BlockStateGetFluid(&w, bx, by, bz, 0, NULL, &fcap) &&
          fcap >= 10000)
        break;
      World_Update(&w, (Vector3){0, 0, 0});
      Platform_Sleep(2);
    }
    assert(fcap >= 10000);
    assert(World_BlockStateSetFluid(&w, bx, by, bz, 0, water,
                                    fcap > 60000 ? 60000 : fcap, fcap));
    bx = busX[i][BUS_ENERGY_INPUT];
    by = busY[i][BUS_ENERGY_INPUT];
    bz = busZ[i][BUS_ENERGY_INPUT];
    U128 eamt = 0, ecap = 0, emr = 0, eme = 0;
    for (int spin = 0; spin < 5000; spin++) {
      World_EnsureBlockRuntimeState(&w, bx, by, bz,
                                    BenchBusBlockForKind(BUS_ENERGY_INPUT));
      if (World_BlockStateGetEnergyEx(&w, bx, by, bz, 0, &eamt, &ecap, &emr,
                                      &eme) &&
          ecap > 0)
        break;
      World_Update(&w, (Vector3){0, 0, 0});
      Platform_Sleep(2);
    }
    assert(ecap > 0);
    assert(
        World_BlockStateSetEnergyEx(&w, bx, by, bz, 0, ecap, ecap, emr, eme));
  }
  uint64_t t0 = Platform_NowMicros();
  for (int t = 0; t < ticks; t++)
    World_Tick(&w);
  uint64_t total = Platform_NowMicros() - t0;
  double totalMs = (double)total / 1000.0;
  long machineTicks = (long)placed * (long)ticks;
  printf("%-28s %3d structures x %3d ticks: %.2f ms total (%.4g "
         "ms/machine-tick)\n",
         label, placed, ticks, totalMs, totalMs / (double)machineTicks);
  benchMbMachineMs += totalMs;
  benchMbMachineTicks += machineTicks;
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
  BenchVariant("electric furnace (idle)", "ULV Electric Furnace", 3, 0, NULL);
  BenchVariant("electric furnace (sand+fuel)", "ULV Electric Furnace", 3, 1,
               NULL);
  BenchVariant("electric furnace (+core)", "ULV Electric Furnace", 3, 1,
               "Providence 1 Core");
  BenchVariant("uv smelter (idle)", "UV Smelter", 5, 0, NULL);
  BenchVariant("lv ore mill (idle)", "LV Ore Mill", 8, 0, NULL);
  BenchVariant("lv chemical reactor (idle)", "LV Chemical Reactor", 5, 0, NULL);
  BenchVariant("lv assembler (idle)", "LV Assembler", 11, 0, NULL);
  BenchVariant("mv centrifuge (idle)", "MV Centrifuge", 8, 0, NULL);
  BenchVariant("ulv extruder (idle)", "ULV Extruder", 4, 0, NULL);
  BenchVariant("hv crystal puller (idle)", "HV Crystal Puller", 4, 0, NULL);
  BenchVariant("hv crystal puller (+core)", "HV Crystal Puller", 4, 0,
               "Providence 1 Core");
  BenchVariant("crate (27 slots)", "Crate", 27, 1, NULL);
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
  BenchMbMachine("mb machine small (27c)", mbBenchSmallCells,
                 MakeMbBenchPattern(mbBenchSmallCells, 0), 6,
                 MB_BENCH_STRUCTURES, MB_BENCH_ITERS);
  BenchMbMachine("mb machine huge (344c)", mbBenchHugeCells,
                 MakeMbBenchPattern(mbBenchHugeCells, 1), 12, 36, 100);
  BenchIntegratedStorage();
  printf("--- bench summary ---\n");
  printf("machines:    %ld machine-ticks in %.2f ms (avg %.4g "
         "ms/machine-tick)\n",
         benchMachineTicks, benchMachineMs,
         benchMachineMs / (double)benchMachineTicks);
  printf("multiblocks: %ld validations, %ld cell checks in %.2f ms (avg %.4g "
         "ms/check, %.4g ms/cell)\n",
         benchMbChecks, benchMbCells, benchMbMs,
         benchMbMs / (double)benchMbChecks, benchMbMs / (double)benchMbCells);
  printf("conduits:    %ld block-ticks in %.2f ms (avg %.4g "
         "ms/block-tick)\n",
         benchConduitTicks, benchConduitMs,
         benchConduitMs / (double)benchConduitTicks);
  printf("cables:      %ld block-ticks in %.2f ms (avg %.4g "
         "ms/block-tick)\n",
         benchCableTicks, benchCableMs, benchCableMs / (double)benchCableTicks);
  printf("mb machines: %ld machine-ticks in %.2f ms (avg %.4g "
         "ms/machine-tick)\n",
         benchMbMachineTicks, benchMbMachineMs,
         benchMbMachineMs / (double)benchMbMachineTicks);
  printf("integrated storage: %ld ticks in %.2f ms (avg %.4g ms/tick)\n",
         benchIsTicks, benchIsMs,
         benchIsTicks > 0 ? benchIsMs / (double)benchIsTicks : 0.0);
  printf("timed sections total: %.2f ms\n", benchMachineMs + benchMbMs +
                                                benchConduitMs + benchCableMs +
                                                benchMbMachineMs + benchIsMs);
  CloseWindow();
  printf("ok\n");
  return 0;
}
