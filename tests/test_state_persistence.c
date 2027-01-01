#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "world.h"
#include "world_internal.h"
#include "module_init.h"
#include "items.h"
#include "block.h"
#include "recipes.h"
#include "fluids.h"
#include "capability.h"

static void InitGame(void) {
  SetTraceLogLevel(LOG_NONE);
  SetConfigFlags(FLAG_WINDOW_HIDDEN);
  InitWindow(1, 1, "t");

  Block_LoadCoreData("core/blocks_data.json");
  Module_InitPriority(MODULE_PRIO_MACHINE_CONTENT);
  Block_InitRegistry();
  Item_LoadOres("assets/item/ores");
  Item_LoadManifest("core/items_data.json");
  Item_InitRegistry();
  Recipes_Init();
  Fluid_InitRegistry();
  Fluid_LoadCoreData("core/fluid_data.json", "core/material_data.json");
}

static void Pump(World *w, Vector3 pos, int n) {
  for (int i = 0; i < n; i++) {
    World_Update(w, pos);
    WaitTime(0.002);
  }
}

static bool WaitChunk(World *w, Vector3 pos, int x, int y, int z, int max) {
  for (int i = 0; i < max; i++) {
    if (World_GetBlock(w, x, y, z) != 0)
      return true;
    World_Update(w, pos);
    WaitTime(0.002);
  }
  return World_GetBlock(w, x, y, z) != 0;
}

static bool WaitState(World *w, Vector3 pos, int x, int y, int z, int max) {
  for (int i = 0; i < max; i++) {
    if (World_GetBlockState(w, x, y, z) != NULL)
      return true;
    World_Update(w, pos);
    WaitTime(0.002);
  }
  return World_GetBlockState(w, x, y, z) != NULL;
}

static bool WaitProgress(World *w, Vector3 pos, int x, int y, int z,
                         int progress, int max) {
  for (int i = 0; i < max; i++) {
    if (World_BlockStateGetProgress(w, x, y, z) == progress)
      return true;
    World_Update(w, pos);
    WaitTime(0.002);
  }
  return World_BlockStateGetProgress(w, x, y, z) == progress;
}

static bool WaitGone(World *w, Vector3 pos, int x, int y, int z, int max) {
  for (int i = 0; i < max; i++) {
    if (World_GetBlockState(w, x, y, z) == NULL)
      return true;
    World_Update(w, pos);
    WaitTime(0.002);
  }
  return World_GetBlockState(w, x, y, z) == NULL;
}

static BlockId SetupPlacedMachine(World *w, int bx, int by, int bz) {
  BlockId gen = Block_FromName("Burner Generator");
  assert(gen != BLOCK_AIR);
  World_SetBlock(w, bx, by, bz, gen);
  assert(World_GetBlock(w, bx, by, bz) == (int)gen);
  World_SetBlockFacing(w, bx, by, bz, 3);
  BlockState *st = World_GetBlockState(w, bx, by, bz);
  assert(st);
  BlockState_EnsureSlots(st, 1);
  *BlockState_Slot(st, 0) = (ItemStack){Item_FromName("Stick"), 7, {0, 0}};
  BlockState_SetProgress(st, 42);

  EnergyCapability ec = {0};
  assert(World_GetEnergyCapability(w, bx, by, bz, &ec));
  assert(EnergyCap_Ensure(&ec, 1));
  assert(EnergyCap_SetEx(&ec, 0, 123, 2000, 0, 8));

  assert(World_BlockStateEnsureFluids(w, bx, by, bz, 1));
  assert(World_BlockStateSetFluid(w, bx, by, bz, 0, Fluid_FromName("water"),
                                  321, 1000));
  return gen;
}

static void AssertPlacedMachine(World *w, int bx, int by, int bz, BlockId gen) {
  assert(World_GetBlock(w, bx, by, bz) == (int)gen);
  assert(World_GetBlockFacing(w, bx, by, bz) == 3);
  BlockState *st = World_GetBlockState(w, bx, by, bz);
  assert(st);
  assert(BlockState_GetProgress(st) == 42);
  assert(BlockState_Slot(st, 0)->id == Item_FromName("Stick"));
  assert(BlockState_Slot(st, 0)->count == 7);

  U128 amount = 0, cap = 0;
  assert(World_BlockStateGetEnergy(w, bx, by, bz, 0, &amount, &cap));
  assert(amount == 123);
  assert(cap == 2000);

  FluidStack fs = {0};
  U128 fcap = 0;
  assert(World_BlockStateGetFluid(w, bx, by, bz, 0, &fs, &fcap));
  assert(fs.id == Fluid_FromName("water"));
  assert(fs.amount == 321);
  assert(fcap == 1000);
}

static void SaveWorldNow(World *w, const char *path) {
  ItemStack mainInv[36];
  memset(mainInv, 0, sizeof(mainInv));
  ItemStack craftInv[9];
  memset(craftInv, 0, sizeof(craftInv));
  ItemStack cursor = {0};
  assert(World_Save(w, (Vector3){0, 0, 0}, 0, 0, path, mainInv, 36, craftInv, 9,
                    &cursor, 0));
}

static bool LoadWorldNow(World *w, const char *path) {
  ItemStack mainInv[36];
  memset(mainInv, 0, sizeof(mainInv));
  ItemStack craftInv[9];
  memset(craftInv, 0, sizeof(craftInv));
  ItemStack cursor = {0};
  Vector3 pos;
  float yaw, pitch;
  int hs = 0;
  return World_Load(w, &pos, &yaw, &pitch, path, mainInv, 36, craftInv, 9,
                    &cursor, &hs);
}

static void RemoveSaveWithBackups(const char *path) {
  remove(path);
  for (int i = 1; i <= 3; i++) {
    char bak[512];
    snprintf(bak, sizeof(bak), "%s.bak%d", path, i);
    remove(bak);
  }
}

static void PendingSaveRoundTrip(int bx, int bz, const char *path) {
  const int by = -20;
  Vector3 far = {(float)bx, 0, (float)bz};
  Vector3 home = {0, 0, 0};
  World w;
  World_Init(&w, 0);
  w.render_distance = 1;
  assert(WaitChunk(&w, far, bx, -40, bz, 600));
  Pump(&w, far, 30);
  BlockId gen = SetupPlacedMachine(&w, bx, by, bz);
  SaveWorldNow(&w, path);
  World_Unload(&w);

  World_InitDeferred(&w, 0);
  w.render_distance = 1;
  assert(LoadWorldNow(&w, path));
  Pump(&w, home, 5);
  SaveWorldNow(&w, path);
  World_Unload(&w);

  World_InitDeferred(&w, 0);
  w.render_distance = 1;
  assert(LoadWorldNow(&w, path));
  assert(WaitChunk(&w, far, bx, -40, bz, 600));
  assert(WaitState(&w, far, bx, by, bz, 600));
  assert(WaitProgress(&w, far, bx, by, bz, 42, 600));
  AssertPlacedMachine(&w, bx, by, bz, gen);
  RemoveSaveWithBackups(path);
  World_Unload(&w);
}

static void QueuedSaveRoundTrip(int bx, int bz, const char *path) {
  const int by = -20;
  Vector3 far = {(float)bx, 0, (float)bz};
  Vector3 home = {0, 0, 0};
  World w;
  World_Init(&w, 0);
  w.render_distance = 1;
  assert(WaitChunk(&w, far, bx, -40, bz, 600));
  Pump(&w, far, 30);
  BlockId gen = SetupPlacedMachine(&w, bx, by, bz);
  assert(WaitGone(&w, home, bx, by, bz, 600));

  WORLD_LOCK(&w);
  w.stream->stop = true;
  PlatformCondSignal(&w.stream->cond);
  WORLD_UNLOCK(&w);

  World_Update(&w, far);
  Chunk *c = ChunkMap_Find(&w, ChunkCoord(bx), ChunkCoord(bz));
  assert(c != NULL && c->state == CHUNK_QUEUED);
  SaveWorldNow(&w, path);
  World_Unload(&w);

  World_InitDeferred(&w, 0);
  w.render_distance = 1;
  assert(LoadWorldNow(&w, path));
  assert(WaitChunk(&w, far, bx, -40, bz, 600));
  assert(WaitState(&w, far, bx, by, bz, 600));
  assert(WaitProgress(&w, far, bx, by, bz, 42, 600));
  AssertPlacedMachine(&w, bx, by, bz, gen);
  RemoveSaveWithBackups(path);
  World_Unload(&w);
}

int main(void) {
  InitGame();
  World w;
  World_Init(&w, 0);
  w.render_distance = 1;

  Vector3 far = {64, 0, 64};
  Vector3 home = {0, 0, 0};
  int bx = 64, by = -20, bz = 64;
  assert(WaitChunk(&w, far, bx, -40, bz, 600));
  Pump(&w, far, 60);

  BlockId gen = Block_FromName("Burner Generator");
  assert(gen != BLOCK_AIR);
  World_SetBlock(&w, bx, by, bz, gen);
  assert(World_GetBlock(&w, bx, by, bz) == (int)gen);
  BlockState *st = World_GetBlockState(&w, bx, by, bz);
  assert(st);
  BlockState_EnsureSlots(st, 1);
  *BlockState_Slot(st, 0) = (ItemStack){Item_FromName("Stick"), 7, {0, 0}};
  BlockState_SetProgress(st, 42);

  EnergyCapability ec = {0};
  assert(World_GetEnergyCapability(&w, bx, by, bz, &ec));
  assert(EnergyCap_Ensure(&ec, 1));
  assert(EnergyCap_SetEx(&ec, 0, 123, 2000, 0, 8));

  assert(World_BlockStateEnsureFluids(&w, bx, by, bz, 1));
  assert(World_BlockStateSetFluid(&w, bx, by, bz, 0, Fluid_FromName("water"),
                                  321, 1000));

  for (int t = 1; t < 10; t++)
    assert(World_BlockStateSetFluid(&w, bx, by, bz, t, Fluid_FromName("water"),
                                    100 + t, 1000 + t));
  for (int e = 1; e < 10; e++)
    assert(
        World_BlockStateSetEnergyEx(&w, bx, by, bz, e, 10 + e, 100 + e, 5, 5));
  for (int k = 0; k < 40; k++) {
    char key[32];
    snprintf(key, sizeof(key), "testKv%d", k);
    assert(BlockState_SetInt(st, key, k * 3));
  }

  assert(WaitGone(&w, home, bx, by, bz, 600));

  assert(WaitState(&w, far, bx, by, bz, 600));
  assert(WaitProgress(&w, far, bx, by, bz, 42, 600));
  BlockState *reattached = World_GetBlockState(&w, bx, by, bz);
  assert(BlockState_GetProgress(reattached) == 42);
  assert(BlockState_Slot(reattached, 0)->id == Item_FromName("Stick"));
  assert(BlockState_Slot(reattached, 0)->count == 7);

  assert(WaitGone(&w, home, bx, by, bz, 600));

  ItemStack mainInv[36];
  memset(mainInv, 0, sizeof(mainInv));
  ItemStack craftInv[9];
  memset(craftInv, 0, sizeof(craftInv));
  ItemStack cursor = {0};
  assert(World_SetTechTier(&w, VOLT_IV));
  const char *path = "test_state_persistence.save";
  assert(
      World_Save(&w, home, 0, 0, path, mainInv, 36, craftInv, 9, &cursor, 0));

  World_Unload(&w);

  World_Init(&w, 0);
  w.render_distance = 1;
  Pump(&w, home, 5);
  ItemStack m2[36];
  memset(m2, 0, sizeof(m2));
  ItemStack c2[9];
  memset(c2, 0, sizeof(c2));
  ItemStack cur2 = {0};
  int hs = 0;
  Vector3 pos;
  float yaw, pitch;
  if (!World_Load(&w, &pos, &yaw, &pitch, path, m2, 36, c2, 9, &cur2, &hs))
    return 2;
  assert(WaitChunk(&w, far, bx, -40, bz, 600));
  assert(WaitState(&w, far, bx, by, bz, 600));
  assert(WaitProgress(&w, far, bx, by, bz, 42, 600));
  assert(World_GetTechTier(&w) == VOLT_IV);

  BlockState *st2 = World_GetBlockState(&w, bx, by, bz);
  assert(st2);
  assert(World_GetBlock(&w, bx, by, bz) == (int)gen);
  assert(BlockState_GetProgress(st2) == 42);
  assert(BlockState_Slot(st2, 0)->id == Item_FromName("Stick"));
  assert(BlockState_Slot(st2, 0)->count == 7);

  U128 amount = 0, cap = 0;
  assert(World_BlockStateGetEnergy(&w, bx, by, bz, 0, &amount, &cap));
  assert(amount == 123);
  assert(cap == 2000);

  FluidStack fs = {0};
  U128 fcap = 0;
  assert(World_BlockStateGetFluid(&w, bx, by, bz, 0, &fs, &fcap));
  assert(fs.id == Fluid_FromName("water"));
  assert(fs.amount == 321);
  assert(fcap == 1000);

  assert(st2->fluidCount == 10);
  assert(st2->energyCount == 10);
  assert(st2->kvCount >= 40);
  for (int t = 1; t < 10; t++) {
    FluidStack fs2 = {0};
    U128 fc2 = 0;
    assert(World_BlockStateGetFluid(&w, bx, by, bz, t, &fs2, &fc2));
    assert(fs2.id == Fluid_FromName("water"));
    assert(fs2.amount == (uint32_t)(100 + t));
    assert(fc2 == (uint32_t)(1000 + t));
  }
  for (int e = 1; e < 10; e++) {
    U128 a2 = 0, c2 = 0;
    assert(World_BlockStateGetEnergy(&w, bx, by, bz, e, &a2, &c2));
    assert(a2 == (uint64_t)(10 + e));
    assert(c2 == (uint64_t)(100 + e));
  }
  for (int k = 0; k < 40; k++) {
    char key[32];
    snprintf(key, sizeof(key), "testKv%d", k);
    assert(BlockState_GetInt(st2, key, -1) == k * 3);
  }

  PendingSaveRoundTrip(64, 64, "test_pending_save.save");
  PendingSaveRoundTrip(-64, -64, "test_pending_save.save");
  QueuedSaveRoundTrip(64, 64, "test_queued_save.save");

  remove(path);
  World_Unload(&w);
  CloseWindow();
  printf("ok\n");
  return 0;
}
