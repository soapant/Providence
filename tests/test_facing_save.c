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
  World w;
  World_Init(&w, 0);
  int x = 10, y = -20, z = 11;
  World_SetBlock(&w, x, y, z, Block_FromName("Furnace"));
  BlockState *st = World_EnsureBlockState(&w, x, y, z);
  BlockState_SetInt(st, "facing", 3);
  ItemStack mainInv[36];
  memset(mainInv, 0, sizeof(mainInv));
  ItemStack craftInv[9];
  memset(craftInv, 0, sizeof(craftInv));
  ItemStack cursor = {0, 0};
  assert(World_Save(&w, (Vector3){0, 1, 0}, 0, 0, "/tmp/pvf.save", mainInv, 36,
                    craftInv, 9, &cursor, 0));
  World w2;
  World_Init(&w2, 0);
  ItemStack m2[36];
  memset(m2, 0, sizeof(m2));
  ItemStack c2[9];
  memset(c2, 0, sizeof(c2));
  ItemStack cur2 = {0, 0};
  int hs = 0;
  Vector3 pos;
  float yaw, pitch;
  assert(World_Load(&w2, &pos, &yaw, &pitch, "/tmp/pvf.save", m2, 36, c2, 9,
                    &cur2, &hs));
  BlockState *st2 = World_GetBlockState(&w2, x, y, z);
  assert(st2 && BlockState_GetInt(st2, "facing", -1) == 3);
  unlink("/tmp/pvf.save");
  World_Unload(&w2);
  World_Unload(&w);
  CloseWindow();
  printf("ok\n");
  return 0;
}
