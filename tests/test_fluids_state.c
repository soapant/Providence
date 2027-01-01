#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdio.h>
#include <unistd.h>
#include "world.h"
#include "module_init.h"
#include "items.h"
#include "block.h"
#include "recipes.h"
#include "fluids.h"

int main(void) {
  SetTraceLogLevel(LOG_NONE);
  SetConfigFlags(FLAG_WINDOW_HIDDEN);
  InitWindow(1, 1, "t");

  Block_LoadCoreData("core/blocks_data.json");
  Module_InitPriority(MODULE_PRIO_MACHINE_CONTENT);
  Block_InitRegistry();
  Item_LoadManifest("core/items_data.json");
  Item_InitRegistry();
  Recipes_Init();
  Fluid_InitRegistry();
  FluidId water = Fluid_Register((FluidDef){"water"});
  assert(water != FLUID_NONE);
  World w;
  World_Init(&w, 0);
  int x = 1, y = -20, z = 2;
  World_SetBlock(&w, x, y, z, Block_FromName("Stone"));
  assert(World_BlockStateEnsureFluids(&w, x, y, z, 1));
  assert(World_BlockStateSetFluid(&w, x, y, z, 0, FLUID_NONE, 0, 1000));
  assert(World_BlockStateAddFluid(&w, x, y, z, 0, water, 400) == 400);
  FluidStack fs;
  U128 cap = 0;
  assert(World_BlockStateGetFluid(&w, x, y, z, 0, &fs, &cap));
  assert(fs.id == water && fs.amount == 400 && cap == 1000);
  assert(World_BlockStateRemoveFluid(&w, x, y, z, 0, water, 150) == 150);
  assert(World_BlockStateGetFluid(&w, x, y, z, 0, &fs, &cap) &&
         fs.amount == 250);
  const char *path = "/tmp/providence_fluid_test.sav";
  assert(World_Save(&w, (Vector3){0, 0, 0}, 0, 0, path, NULL, 0, NULL, 0, NULL,
                    0));
  World_Unload(&w);
  World w2;
  World_Init(&w2, 0);
  Vector3 pos;
  float yaw, pitch;
  int hs;
  assert(
      World_Load(&w2, &pos, &yaw, &pitch, path, NULL, 0, NULL, 0, NULL, &hs));
  assert(World_BlockStateGetFluid(&w2, x, y, z, 0, &fs, &cap));
  assert(fs.id == water && fs.amount == 250 && cap == 1000);
  World_Unload(&w2);
  unlink(path);
  CloseWindow();
  printf("ok\n");
  return 0;
}
