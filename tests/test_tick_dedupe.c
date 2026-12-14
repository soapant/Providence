#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdio.h>
#include "world.h"
#include "module_init.h"
#include "items.h"
#include "block.h"
#include "recipes.h"

static int gTicks = 0;

static void TickFn(World *w, int x, int y, int z, BlockId id, uint64_t t) {
  (void)w;
  (void)x;
  (void)y;
  (void)z;
  (void)id;
  (void)t;
  gTicks++;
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
  BlockDef def = {0};
  def.name = "TickTest";
  def.solid = true;
  def.tick = TickFn;
  def.tickInterval = 0;
  BlockId id = Block_Register(def);
  Block_InitRegistry();
  World w;
  World_Init(&w, 0);
  World_SetBlock(&w, 1, -30, 1, id);
  World_ScheduleTickFor(&w, 1, -30, 1, id, 1);
  World_ScheduleTickFor(&w, 1, -30, 1, id, 1);
  World_Tick(&w);
  World_Tick(&w);
  assert(gTicks == 1);
  World_Unload(&w);
  CloseWindow();
  printf("ok\n");
  return 0;
}
