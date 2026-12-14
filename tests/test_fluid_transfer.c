#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdio.h>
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
  World w;
  World_Init(&w, 0);
  World_SetBlock(&w, 0, -20, 0, Block_FromName("Dirt"));
  World_SetBlock(&w, 1, -20, 0, Block_FromName("Dirt"));
  World_BlockStateEnsureFluids(&w, 0, -20, 0, 1);
  World_BlockStateSetFluid(&w, 0, -20, 0, 0, water, 500, 1000);
  World_BlockStateEnsureFluids(&w, 1, -20, 0, 1);
  World_BlockStateSetFluid(&w, 1, -20, 0, 0, FLUID_NONE, 0, 1000);
  uint32_t moved =
      World_BlockStateTransferFluid(&w, 0, -20, 0, 0, 1, -20, 0, 0, 300);
  assert(moved == 300);
  FluidStack a, b;
  uint32_t ca, cb;
  World_BlockStateGetFluid(&w, 0, -20, 0, 0, &a, &ca);
  World_BlockStateGetFluid(&w, 1, -20, 0, 0, &b, &cb);
  assert(a.amount == 200 && b.amount == 300 && b.id == water);
  World_Unload(&w);
  CloseWindow();
  printf("ok\n");
  return 0;
}
