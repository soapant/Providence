#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdio.h>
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
  int x = 3, y = -20, z = 4;
  World_SetBlock(&w, x, y, z, Block_FromName("Stone"));
  World_SetAux(&w, x, y, z, 0xABCD);
  assert(World_GetAux(&w, x, y, z) == 0xABCD);
  const char *path = "/tmp/providence_aux_test.sav";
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
  assert(World_GetAux(&w2, x, y, z) == 0xABCD);
  World_Unload(&w2);
  unlink(path);
  CloseWindow();
  printf("ok\n");
  return 0;
}
