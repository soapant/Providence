#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdio.h>
#include "world.h"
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
  Block_LoadCoreData("core/blocks_data.json");
  Block_InitRegistry();
  Item_LoadManifest("core/items_data.json");
  Item_InitRegistry();
  Recipes_Init();
  Fluid_InitRegistry();
  Fluid_LoadCoreData("core/fluid_data.json", "core/material_data.json");
}

int main(void) {
  InitGame();
  World w;
  World_Init(&w, 0);
  w.render_distance = 2;
  for (int i = 0; i < 300; i++)
    World_Update(&w, (Vector3){0, 0, 0});

  int gx = 0, gy = -20, gz = 0;
  int fx = 1, fy = -20, fz = 0;
  BlockId gen = Block_FromName("Burner Generator");
  BlockId ef = Block_FromName("ULV Electric Furnace");
  assert(gen != BLOCK_AIR && ef != BLOCK_AIR);
  World_SetBlock(&w, gx, gy, gz, gen);
  World_SetBlock(&w, fx, fy, fz, ef);

  assert(World_BlockStateEnsureEnergy(&w, gx, gy, gz, 1));
  assert(World_BlockStateEnsureEnergy(&w, fx, fy, fz, 1));
  assert(World_BlockStateSetEnergyEx(&w, gx, gy, gz, 0, 100, 2000, 0, 100));
  assert(World_BlockStateSetEnergyEx(&w, fx, fy, fz, 0, 0, 2048, 100, 0));

  EnergyCapability src = {0}, dst = {0};
  assert(World_GetEnergyCapability(&w, gx, gy, gz, &src));
  assert(World_GetEnergyCapability(&w, fx, fy, fz, &dst));

  U128 moved = EnergyCap_TransferOnSide(&src, 0, &dst, 0, 30, BLOCK_DIR_POS_X,
                                        BLOCK_DIR_NEG_X);
  assert(moved == 30);
  U128 ga = 0, gc = 0, fa = 0, fc = 0;
  assert(World_BlockStateGetEnergy(&w, gx, gy, gz, 0, &ga, &gc));
  assert(World_BlockStateGetEnergy(&w, fx, fy, fz, 0, &fa, &fc));
  assert(ga == 70 && fa == 30);

  assert(EnergyCap_TransferOnSide(&src, 0, &dst, 0, 10, (BlockDir)-1,
                                  BLOCK_DIR_NEG_X) == 0);

  assert(EnergyCap_Remove(&dst, 0, 10) == 0);
  assert(EnergyCap_Add(&src, 0, 10) == 0);
  assert(EnergyCap_TransferOnSide(&dst, 0, &src, 0, 10, BLOCK_DIR_NEG_X,
                                  BLOCK_DIR_POS_X) == 0);

  World_Unload(&w);
  CloseWindow();
  printf("ok\n");
  return 0;
}
