#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "world.h"
#include "items.h"
#include "block.h"
#include "recipes.h"

int main(void) {
  SetConfigFlags(FLAG_WINDOW_HIDDEN);
  InitWindow(1, 1, "t");
  SetTraceLogLevel(LOG_NONE);
  Block_LoadManifest("assets/blocks.json");
  Block_InitRegistry();
  Item_LoadManifest("assets/items.json");
  Item_InitRegistry();
  Recipes_Init();

  World w;
  World_Init(&w);
  int x = 0, y = -30, z = 0;
  World_SetBlock(&w, x, y, z, Block_FromName("Furnace"));
  BlockState *st = World_EnsureBlockState(&w, x, y, z);
  assert(st != NULL);
  BlockState_EnsureSlots(st, 3);
  st->slots[0] = (ItemStack){Item_FromName("Cobblestone"), 1};
  st->slots[1] = (ItemStack){Item_FromName("Coal"), 1};
  st->slots[2] = (ItemStack){0, 0};

  for (int i = 0; i < 120; i++)
    World_Tick(&w);
  st = World_GetBlockState(&w, x, y, z);
  assert(st != NULL);
  assert(st->slots[2].id == Item_FromName("Stone"));
  assert(st->slots[2].count >= 1);

  World_Unload(&w);
  CloseWindow();
  printf("ok\n");
  return 0;
}
