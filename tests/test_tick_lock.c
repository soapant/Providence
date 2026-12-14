#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "world.h"
#include "module_init.h"
#include "items.h"
#include "block.h"
#include "recipes.h"
#include "machines.h"

static void LockTestTick(MachineContext *ctx) {
  int b = World_GetBlock(ctx->world, ctx->x, ctx->y, ctx->z);
  int v = BlockState_GetInt(ctx->state, "ticks", 0);
  BlockState_SetInt(ctx->state, "ticks", v + (b != 0 ? 1 : 0));
}

REGISTER_MACHINE(lock_test, "Lock Test",
                 (.id = "lock_test", .name = "Lock Test", .slotCount = 1,
                  .slots = MACHINE_SLOTS({.role = MACHINE_SLOT_INPUT}),
                  .tickFn = LockTestTick),
                 (.name = "Lock Test",
                  .tex = BLOCK_TEX_ALL("assets/block/stone.png"), .solid = true,
                  .drop = "Lock Test", .tickInterval = 1, .tickOnPlace = true));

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
  int x = 0, y = -20, z = 0;
  BlockId id = Block_FromName("Lock Test");
  assert(id != BLOCK_AIR);
  World_SetBlock(&w, x, y, z, id);
  for (int i = 0; i < 10; i++)
    World_Tick(&w);
  assert(World_BlockStateGetInt(&w, x, y, z, "ticks", 0) > 0);

  World_Unload(&w);
  CloseWindow();
  printf("ok\n");
  return 0;
}
