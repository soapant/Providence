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
  World_SetBlock(&w, 0, -20, 0, Block_FromName("Stone"));
  World_SetBlock(&w, 1, -20, 0, Block_FromName("Stone"));
  World_BlockStateEnsureFluids(&w, 0, -20, 0, 1);
  World_BlockStateSetFluid(&w, 0, -20, 0, 0, water, 500, 1000);
  World_BlockStateEnsureFluids(&w, 1, -20, 0, 1);
  World_BlockStateSetFluid(&w, 1, -20, 0, 0, FLUID_NONE, 0, 1000);
  U128 tankMoved =
      World_BlockStateTransferFluid(&w, 0, -20, 0, 0, 1, -20, 0, 0, 300);
  assert(tankMoved == 300);
  FluidStack a, b;
  U128 ca, cb;
  World_BlockStateGetFluid(&w, 0, -20, 0, 0, &a, &ca);
  World_BlockStateGetFluid(&w, 1, -20, 0, 0, &b, &cb);
  assert(a.amount == 200 && b.amount == 300 && b.id == water);

  ItemId cell = Item_FromName("Fluid Cell");
  assert(cell != ITEM_NONE);
  assert(ItemStack_Max(cell) == 64);
  World_SetBlock(&w, 2, -20, 0, Block_FromName("Stone"));
  World_BlockStateEnsureFluids(&w, 2, -20, 0, 1);
  World_BlockStateSetFluid(&w, 2, -20, 0, 0, FLUID_NONE, 0, 2000);
  BlockState *cellState = World_GetBlockState(&w, 2, -20, 0);
  assert(cellState != NULL);
  ItemStack cells = {cell, 2, {water, 1000}};
  ItemStack out = {0};
  uint64_t moved = FluidCell_MoveStack(&cellState->fluids[0], &cells, &out);
  assert(moved == 2000);
  assert(cells.count == 0);
  assert(out.id == cell && out.count == 2 && out.fluid.id == FLUID_NONE);
  FluidStack tank = {0};
  U128 tankCap = 0;
  assert(World_BlockStateGetFluid(&w, 2, -20, 0, 0, &tank, &tankCap));
  assert(tank.id == water && tank.amount == 2000);

  out = (ItemStack){0};
  cells = (ItemStack){cell, 3, {FLUID_NONE, 0}};
  moved = FluidCell_MoveStack(&cellState->fluids[0], &cells, &out);
  assert(moved == 2000);
  assert(cells.id == cell && cells.count == 1 && cells.fluid.id == FLUID_NONE);
  assert(out.id == cell && out.count == 2 && out.fluid.id == water &&
         out.fluid.amount == 1000);

  World_BlockStateSetFluid(&w, 2, -20, 0, 0, water, 500, 2000);
  out = (ItemStack){0};
  cells = (ItemStack){cell, 1, {FLUID_NONE, 0}};
  moved = FluidCell_MoveStack(&cellState->fluids[0], &cells, &out);
  assert(moved == 500);
  assert(cells.count == 0);
  assert(out.id == cell && out.count == 1 && out.fluid.id == water &&
         out.fluid.amount == 500);

  World_BlockStateSetFluid(&w, 2, -20, 0, 0, water, 1500, 2000);
  out = (ItemStack){0};
  cells = (ItemStack){cell, 1, {water, 1000}};
  moved = FluidCell_MoveStack(&cellState->fluids[0], &cells, &out);
  assert(moved == 500);
  assert(cells.count == 1 && cells.fluid.amount == 500);
  assert(out.count == 0);

  ItemStack mergeA = {cell, 3, {water, 1000}};
  ItemStack mergeB = {cell, 4, {water, 1000}};
  assert(ItemStack_MergeStack(&mergeA, &mergeB, U128_MAX) == 4);
  assert(mergeA.count == 7 && mergeB.count == 0);
  ItemStack mergeC = {cell, 1, {water, 500}};
  assert(!ItemStack_CanMergeStack(&mergeA, &mergeC));

  World_Unload(&w);
  CloseWindow();
  printf("ok\n");
  return 0;
}
