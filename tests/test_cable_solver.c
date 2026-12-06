#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "world.h"
#include "items.h"
#include "block.h"
#include "recipes.h"
#include "fluids.h"
#include "capability.h"
#include "cable.h"

static void InitGame(void) {
  SetConfigFlags(FLAG_WINDOW_HIDDEN);
  InitWindow(1, 1, "t");
  SetTraceLogLevel(LOG_NONE);
  Block_LoadManifest("assets/blocks.json");
  Cable_RegisterMaterials("core/material_data.csv");
  Block_InitRegistry();
  Item_LoadManifest("assets/ores.json");
  Item_LoadManifest("assets/misc.json");
  Item_LoadManifest("assets/items.json");
  Item_InitRegistry();
  Recipes_Init();
  Fluid_InitRegistry();
  Fluid_LoadManifest("assets/fluids.json");
}

int main(void) {
  InitGame();
  World w;
  World_Init(&w);
  w.render_distance = 2;
  for (int i = 0; i < 300; i++)
    World_Update(&w, (Vector3){0, 0, 0});

  BlockId burner = Block_FromName("Burner Generator");
  BlockId furnace = Block_FromName("Electric Furnace");
  BlockId cable8 = Block_FromName("Antimony Cable 8A");
  BlockId annealed8 = Block_FromName("Annealed Copper Cable 8A");
  BlockId tin1 = Block_FromName("Antimony Cable 1A");
  assert(Block_GetEnergyStorageTier(annealed8, 0) == VOLT_EV);
  assert(Block_GetEnergyStorageTier(cable8, 0) == VOLT_ULV);
  assert(Block_GetEnergyStorageTier(furnace, 0) == VOLT_ULV);
  assert(Block_GetEnergyStorageTier(burner, 0) == VOLT_ULV);
  assert((int)Block_GetEnergyStorageTier(BLOCK_AIR, 0) < 0);
  assert(burner != BLOCK_AIR && furnace != BLOCK_AIR);
  assert(cable8 != BLOCK_AIR && annealed8 != BLOCK_AIR && tin1 != BLOCK_AIR);

  int y = -20, z = 0;
  World_SetBlock(&w, 0, y, z, burner);
  World_SetBlock(&w, 1, y, z, cable8);
  World_SetBlock(&w, 2, y, z, furnace);

  BlockState *gs = World_EnsureBlockState(&w, 0, y, z);
  assert(gs);
  BlockState_EnsureSlots(gs, 1);
  gs->slots[0] = (ItemStack){Item_FromName("Stick"), 10, 0, 0};
  BlockState *fs = World_EnsureBlockState(&w, 2, y, z);
  assert(fs);
  BlockState_EnsureSlots(fs, 2);
  fs->slots[0] = (ItemStack){Item_FromName("Sand"), 1, 0, 0};

  for (int i = 0; i < 600; i++)
    World_Tick(&w);

  assert(World_GetBlock(&w, 1, y, z) == (int)cable8);
  assert(World_GetBlock(&w, 2, y, z) == (int)furnace);
  fs = World_GetBlockState(&w, 2, y, z);
  assert(fs);
  assert(fs->slots[1].id == Item_FromName("Glass"));
  assert(fs->slots[1].count >= 1);

  World_SetBlock(&w, 10, y, z, annealed8);
  World_SetBlock(&w, 11, y, z, furnace);
  assert(World_BlockStateSetEnergyEx(&w, 10, y, z, 0, 20, 32, 32, 32));
  for (int i = 0; i < 5; i++)
    World_Tick(&w);
  assert(World_GetBlock(&w, 11, y, z) == BLOCK_AIR);
  assert(World_GetBlock(&w, 10, y, z) == (int)annealed8);

  World_SetBlock(&w, 20, y, z, tin1);
  World_SetBlock(&w, 21, y, z, furnace);
  assert(World_BlockStateSetEnergyEx(&w, 20, y, z, 0, 50, 64, 64, 64));
  for (int i = 0; i < 50; i++)
    World_Tick(&w);
  assert(World_GetBlock(&w, 20, y, z) == (int)tin1);
  assert(World_GetBlock(&w, 21, y, z) == (int)furnace);

  World_Unload(&w);
  CloseWindow();
  printf("ok\n");
  return 0;
}
