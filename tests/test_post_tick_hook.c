#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdio.h>
#include "world.h"
#include "module_init.h"
#include "items.h"
#include "block.h"
#include "recipes.h"
static int g = 0;

static void Hook(World *w, uint64_t t, void *ud) {
  (void)w;
  (void)t;
  (*(int *)ud)++;
}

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
  World_SetPostTickHook(&w, Hook, &g);
  World_Tick(&w);
  World_Tick(&w);
  assert(g == 2);
  World_Unload(&w);
  CloseWindow();
  printf("ok\n");
  return 0;
}
