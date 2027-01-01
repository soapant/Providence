#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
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
  int x = 0, y = -20, z = 0;
  BlockId drum = Block_FromName("Drum");
  assert(drum != BLOCK_AIR);
  World_SetBlock(&w, x, y, z, drum);

  FluidCapability fc = {0};
  assert(World_GetFluidCapability(&w, x, y, z, &fc));
  assert(FluidCap_TankCount(&fc) >= 1);
  FluidId water = Fluid_FromName("water");
  assert(water != FLUID_NONE);
  assert(FluidCap_Ensure(&fc, 1));
  assert(FluidCap_Add(&fc, 0, water, 500) == 500);
  FluidStack fs = {0, 0};
  U128 cap = 0;
  assert(FluidCap_Get(&fc, 0, &fs, &cap));
  assert(fs.id == water && fs.amount == 500 && cap > 0);
  assert(FluidCap_Remove(&fc, 0, water, 200) == 200);
  assert(FluidCap_Get(&fc, 0, &fs, &cap) && fs.amount == 300);

  EnergyCapability ec = {0};
  assert(!World_GetEnergyCapability(&w, x, y, z, &ec));
  int ex = 1, ey = -20, ez = 0;
  BlockId gen = Block_FromName("Burner Generator");
  BlockId ef = Block_FromName("Electric Furnace");
  assert(gen != BLOCK_AIR && ef != BLOCK_AIR);
  World_SetBlock(&w, ex, ey, ez, gen);
  World_SetBlock(&w, ex + 1, ey, ez, ef);
  World_EnsureBlockRuntimeState(&w, ex, ey, ez, gen);
  World_EnsureBlockRuntimeState(&w, ex + 1, ey, ez, ef);
  assert(World_BlockStateEnsureEnergy(&w, ex, ey, ez, 1));
  assert(World_BlockStateEnsureEnergy(&w, ex + 1, ey, ez, 1));
  assert(World_BlockStateSetEnergyEx(&w, ex, ey, ez, 0, 100, 1000, 30, 50));
  assert(World_BlockStateSetEnergyEx(&w, ex + 1, ey, ez, 0, 0, 1000, 40, 60));
  assert(World_BlockStateAddEnergy(&w, ex, ey, ez, 0, 200) == 0);
  assert(World_BlockStateAddEnergy(&w, ex + 1, ey, ez, 0, 200) == 40);
  U128 ea = 0, ecap = 0;
  assert(World_BlockStateGetEnergy(&w, ex + 1, ey, ez, 0, &ea, &ecap) &&
         ea == 40 && ecap == 1000);
  assert(World_BlockStateRemoveEnergy(&w, ex + 1, ey, ez, 0, 100) == 0);
  assert(World_BlockStateRemoveEnergy(&w, ex, ey, ez, 0, 100) == 50);
  assert(World_BlockStateGetEnergy(&w, ex, ey, ez, 0, &ea, &ecap) && ea == 50);
  assert(World_BlockStateTransferEnergy(&w, ex + 1, ey, ez, 0, ex, ey, ez, 0,
                                        100) == 0);
  assert(World_BlockStateTransferEnergy(&w, ex, ey, ez, 0, ex + 1, ey, ez, 0,
                                        100) == 40);
  assert(World_BlockStateGetEnergy(&w, ex, ey, ez, 0, &ea, &ecap) && ea == 10);
  assert(World_BlockStateGetEnergy(&w, ex + 1, ey, ez, 0, &ea, &ecap) &&
         ea == 80);

  const char *path = "/tmp/pv_cap.save";
  assert(World_BlockStateEnsureEnergy(&w, x, y, z, 1));
  assert(World_BlockStateSetEnergyEx(&w, x, y, z, 0, 77, 500, 10, 20));
  assert(World_Save(&w, (Vector3){0, 0, 0}, 0, 0, path, NULL, 0, NULL, 0, NULL,
                    0));
  World_Unload(&w);
  World w2;
  World_Init(&w2, 0);
  w2.render_distance = 2;
  Vector3 pos;
  float yaw, pitch;
  int hs;
  assert(
      World_Load(&w2, &pos, &yaw, &pitch, path, NULL, 0, NULL, 0, NULL, &hs));
  for (int i = 0; i < 300; i++)
    World_Update(&w2, (Vector3){0, 0, 0});
  FluidCapability fc2 = {0};
  assert(World_GetFluidCapability(&w2, x, y, z, &fc2));
  assert(FluidCap_Get(&fc2, 0, &fs, &cap));
  assert(fs.id == water && fs.amount == 300 && cap > 0);
  assert(World_BlockStateGetEnergy(&w2, x, y, z, 0, &ea, &ecap) && ea == 77 &&
         ecap == 500);

  unlink(path);
  World_Unload(&w2);
  CloseWindow();
  printf("ok\n");
  return 0;
}
