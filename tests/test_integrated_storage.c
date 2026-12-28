#include "game.h"
#include "block.h"
#include "fluids.h"
#include "items.h"
#include "registry_cook.h"
#include "world.h"
#include "capability.h"
#include "gui.h"
#include "input.h"
#include "save_io.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

bool IS_Open(void *ctx, World *w, int x, int y, int z);
void IS_Close(void *ctx);
U128 IS_AddItem(void *ctx, ItemId id, uint32_t instanceId, U128 amount);
U128 IS_RemoveItem(void *ctx, ItemId id, uint32_t instanceId, U128 max);
U128 IS_AddFluid(void *ctx, FluidId id, U128 amount);
U128 IS_RemoveFluid(void *ctx, FluidId id, U128 max);

static World w;

static BlockId Place(int x, int y, int z, const char *name) {
  BlockId id = Block_FromName(name);
  assert(id != BLOCK_AIR);
  World_SetBlock(&w, x, y, z, id);
  World_EnsureBlockRuntimeState(&w, x, y, z, id);
  return id;
}

static void InitWorld(void) {
  World_Init(&w, 0);
  w.render_distance = 2;
  for (int i = 0; i < 300; i++)
    World_Update(&w, (Vector3){0, 0, 0});
}

int main(void) {
  SetTraceLogLevel(LOG_NONE);
  SetConfigFlags(FLAG_WINDOW_HIDDEN);
  GameState game = {0};
  RegistryCook_Disable();
  Game_Init(&game);
  InitWorld();

  ItemId iron = Item_FromName("Iron Ingot");
  ItemId copper = Item_FromName("Copper Ingot");
  FluidId water = Fluid_FromName("water");
  assert(iron != ITEM_NONE && copper != ITEM_NONE && water != FLUID_NONE);

  Place(0, -20, 0, "Integrated Storage Controller");
  Place(1, -20, 0, "Integrated Storage Cable");
  Place(2, -20, 0, "Integrated Storage Terminal");
  Place(1, -19, 0, "Integrated Storage Item Bus");
  Place(1, -21, 0, "Integrated Storage Fluid Bus");
  Place(2, -19, 0, "Chest");
  Place(2, -21, 0, "Drum");

  EnergyCapability ecap = {0};
  assert(World_GetEnergyCapability(&w, 0, -20, 0, &ecap));
  assert(EnergyCap_Add(&ecap, 0, 1000) > 0);

  struct { unsigned char pad[256]; } ctx;
  memset(&ctx, 0, sizeof(ctx));
  assert(IS_Open(&ctx, &w, 2, -20, 0));
  assert(IS_AddItem(&ctx, iron, 0, 1000) == 1000);
  assert(IS_RemoveItem(&ctx, iron, 0, 250) == 250);
  assert(IS_AddFluid(&ctx, water, 5000) == 5000);
  assert(IS_RemoveFluid(&ctx, water, 1000) == 1000);
  IS_Close(&ctx);

  assert(World_FilterSet(&w, 1, -19, 0, true, 0, (uint32_t)iron));
  assert(World_FilterSet(&w, 1, -21, 0, true, 0, (uint32_t)water));
  assert(World_BlockStateSetInt(&w, 1, -19, 0, "is_bus_mode", 0));
  assert(World_BlockStateSetInt(&w, 1, -21, 0, "is_bus_mode", 0));
  ItemStack chest = {iron, 16, {FLUID_NONE, 0}};
  assert(World_BlockStateSetSlot(&w, 2, -19, 0, 0, chest));
  assert(World_BlockStateSetFluid(&w, 2, -21, 0, 0, water, 2000, 8000));
  for (int i = 0; i < 80; i++)
    World_Tick(&w);

  assert(IS_Open(&ctx, &w, 1, -20, 0));
  assert(IS_RemoveItem(&ctx, iron, 0, 10000) == 750 + 16);
  assert(IS_RemoveFluid(&ctx, water, 10000) == 4000 + 2000);
  assert(IS_AddItem(&ctx, copper, 0, 10) == 10);
  IS_Close(&ctx);

  World_SetBlock(&w, 1, -20, 0, BLOCK_AIR);
  assert(!IS_Open(&ctx, &w, 2, -20, 0));

  const char *path = "/tmp/opencode/is_save_test";
  Vector3 ppos = {0};
  float yaw = 0, pitch = 0;
  ItemStack main[INV_SLOTS] = {0};
  ItemStack craft[9] = {0};
  ItemStack cursor = {0};
  int hotbar = 0;
  assert(World_Save(&w, ppos, yaw, pitch, path, main, INV_SLOTS, craft, 9, &cursor, hotbar));
  World_Unload(&w);
  InitWorld();
  assert(World_Load(&w, &ppos, &yaw, &pitch, path, main, INV_SLOTS, craft, 9, &cursor, &hotbar));

  Place(1, -20, 0, "Integrated Storage Cable");
  EnergyCapability e2 = {0};
  if (World_GetEnergyCapability(&w, 0, -20, 0, &e2))
    EnergyCap_Add(&e2, 0, 1000);
  assert(IS_Open(&ctx, &w, 2, -20, 0));
  assert(IS_RemoveItem(&ctx, copper, 0, 100) == 10);
  IS_Close(&ctx);

  unlink(path);
  unlink("/tmp/opencode/is_save_test.meta");

  World_Unload(&w);
  printf("ok\n");
  return 0;
}
