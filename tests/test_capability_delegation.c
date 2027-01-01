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
#include "multiblock.h"

static void InitGame(void) {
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
  Fluid_LoadCoreData("core/fluid_data.json", "core/material_data.json");
}

int main(void) {
  InitGame();
  World w;
  World_Init(&w, 0);
  w.render_distance = 2;
  for (int i = 0; i < 300; i++)
    World_Update(&w, (Vector3){0, 0, 0});

  int y = -20, z = 0;
  BlockId burner = Block_FromName("Burner Generator");
  BlockId eFurnace = Block_FromName("Electric Furnace");
  BlockId furnace = Block_FromName("Furnace");
  BlockId drum = Block_FromName("Drum");
  BlockId stone = Block_FromName("Stone");
  assert(burner != BLOCK_AIR && eFurnace != BLOCK_AIR);
  assert(furnace != BLOCK_AIR && drum != BLOCK_AIR && stone != BLOCK_AIR);

  World_SetBlock(&w, 0, y, z, burner);
  World_SetBlock(&w, 1, y, z, eFurnace);
  World_SetBlock(&w, 2, y, z, stone);
  World_SetBlock(&w, 4, y, z, furnace);
  World_SetBlock(&w, 5, y, z, stone);
  World_SetBlock(&w, 7, y, z, drum);
  World_SetBlock(&w, 8, y, z, stone);
  World_SetBlock(&w, 9, y, z, stone);
  World_SetBlock(&w, 10, y, z, furnace);
  World_EnsureBlockRuntimeState(&w, 0, y, z, burner);
  World_EnsureBlockRuntimeState(&w, 1, y, z, eFurnace);
  World_EnsureBlockRuntimeState(&w, 4, y, z, furnace);
  World_EnsureBlockRuntimeState(&w, 7, y, z, drum);
  World_EnsureBlockRuntimeState(&w, 10, y, z, furnace);

  assert(World_SetBlockController(&w, 2, y, z, 1, y, z));
  assert(World_SetBlockController(&w, 5, y, z, 4, y, z));
  assert(World_SetBlockController(&w, 8, y, z, 7, y, z));
  assert(World_BlockStateSetInt(&w, 1, y, z, BLOCK_MB_FORMED_KEY, 1));
  assert(World_BlockStateSetInt(&w, 4, y, z, BLOCK_MB_FORMED_KEY, 1));
  assert(World_BlockStateSetInt(&w, 7, y, z, BLOCK_MB_FORMED_KEY, 1));

  int rx, ry, rz;
  assert(World_GetBlockController(&w, 2, y, z, &rx, &ry, &rz));
  assert(rx == 1 && ry == y && rz == z);
  assert(World_ResolveBlockController(&w, 2, y, z, &rx, &ry, &rz));
  assert(rx == 1 && ry == y && rz == z);
  assert(!World_ResolveBlockController(&w, 1, y, z, &rx, &ry, &rz));
  assert(rx == 1 && ry == y && rz == z);

  assert(World_BlockStateEnsureEnergy(&w, 0, y, z, 1));
  assert(World_BlockStateEnsureEnergy(&w, 1, y, z, 1));
  assert(World_BlockStateSetEnergyEx(&w, 0, y, z, 0, 500, 1000, 100, 100));
  assert(World_BlockStateSetEnergyEx(&w, 1, y, z, 0, 0, 1000, 40, 40));

  EnergyCapability srcCap = {0}, partCap = {0};
  assert(World_GetEnergyCapability(&w, 0, y, z, &srcCap));
  assert(
      World_GetEnergyCapabilityOnSide(&w, 2, y, z, BLOCK_DIR_NEG_X, &partCap));
  assert(partCap.x == 1 && partCap.y == y && partCap.z == z);
  assert(EnergyCap_TransferOnSide(&srcCap, 0, &partCap, 0, 100, BLOCK_DIR_POS_X,
                                  BLOCK_DIR_NEG_X) == 40);
  U128 amt = 0, capv = 0;
  assert(World_BlockStateGetEnergy(&w, 1, y, z, 0, &amt, &capv) && amt == 40);
  U128 pamt = 999;
  bool pok = World_BlockStateGetEnergy(&w, 2, y, z, 0, &pamt, &capv);
  assert(!pok || pamt == 0);

  ItemCapability itemSrc = {0};
  assert(World_GetItemCapability(&w, 10, y, z, &itemSrc));
  assert(
      ItemCap_Set(&itemSrc, 0, (ItemStack){Item_FromName("Stick"), 5, {0, 0}}));
  ItemCapability itemPart = {0};
  assert(
      World_GetItemCapabilityOnSide(&w, 5, y, z, BLOCK_DIR_NEG_X, &itemPart));
  assert(itemPart.x == 4 && itemPart.y == y && itemPart.z == z);
  assert(ItemCap_TransferOnSide(&itemSrc, 0, &itemPart, 1, 5, BLOCK_DIR_POS_X,
                                BLOCK_DIR_NEG_X) == 5);
  ItemStack slot = {0};
  assert(World_BlockStateGetSlot(&w, 4, y, z, 1, &slot));
  assert(slot.count == 5 && slot.id == Item_FromName("Stick"));
  ItemStack pslot = {0};
  assert(!World_BlockStateGetSlot(&w, 5, y, z, 1, &pslot) || pslot.count == 0);

  FluidCapability fluidPart = {0};
  assert(World_GetFluidCapability(&w, 8, y, z, &fluidPart));
  assert(fluidPart.x == 7 && fluidPart.y == y && fluidPart.z == z);
  assert(FluidCap_Ensure(&fluidPart, 1));
  FluidId water = Fluid_FromName("water");
  assert(water != FLUID_NONE);
  assert(FluidCap_Add(&fluidPart, 0, water, 300) == 300);
  FluidStack fs = {0, 0};
  U128 fcap = 0;
  assert(World_BlockStateGetFluid(&w, 7, y, z, 0, &fs, &fcap));
  assert(fs.id == water && fs.amount == 300);

  assert(World_SetBlockController(&w, 9, y, z, 8, y, z));
  assert(!World_ResolveBlockController(&w, 9, y, z, &rx, &ry, &rz));
  assert(rx == 9 && ry == y && rz == z);

  assert(World_ClearBlockController(&w, 9, y, z));
  assert(!World_GetBlockController(&w, 9, y, z, &rx, &ry, &rz));
  assert(World_ClearBlockController(&w, 2, y, z));
  assert(!World_ResolveBlockController(&w, 2, y, z, &rx, &ry, &rz));
  EnergyCapability selfCap = {0};
  assert(!World_GetEnergyCapability(&w, 2, y, z, &selfCap));
  assert(World_SetBlockController(&w, 2, y, z, 1, y, z));

  const char *path = "/tmp/pv_ctrl.save";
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
  assert(World_ResolveBlockController(&w2, 5, y, z, &rx, &ry, &rz));
  assert(rx == 4 && ry == y && rz == z);
  ItemCapability loadedPart = {0};
  assert(World_GetItemCapability(&w2, 5, y, z, &loadedPart));
  assert(loadedPart.x == 4 && loadedPart.y == y && loadedPart.z == z);
  ItemStack lslot = {0};
  assert(ItemCap_Get(&loadedPart, 1, &lslot));
  assert(lslot.count == 5 && lslot.id == Item_FromName("Stick"));

  World_SetBlock(&w2, 4, y, z, BLOCK_AIR);
  assert(!World_ResolveBlockController(&w2, 5, y, z, &rx, &ry, &rz));
  assert(rx == 5 && ry == y && rz == z);
  ItemCapability stalePart = {0};
  assert(!World_GetItemCapability(&w2, 5, y, z, &stalePart));

  unlink(path);
  World_Unload(&w2);
  CloseWindow();
  printf("ok\n");
  return 0;
}
