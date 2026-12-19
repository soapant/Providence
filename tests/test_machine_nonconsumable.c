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
#include "machine_tiers.h"
#include "energy_tier.h"

static void NonConsumableTick(MachineContext *ctx) {
  Machine_ProcessRecipe(ctx, -1, NULL, 5);
}

static void writeFile(const char *path, const char *text) {
  FILE *f = fopen(path, "w");
  assert(f != NULL);
  assert(fputs(text, f) >= 0);
  fclose(f);
}

static void InitGame(void) {
  SetTraceLogLevel(LOG_NONE);
  SetConfigFlags(FLAG_WINDOW_HIDDEN);
  InitWindow(1, 1, "t");

  VoltageTier_LoadData("core/voltage_data.json");
  Block_LoadCoreData("core/blocks_data.json");
  Module_InitPriority(MODULE_PRIO_MACHINE_CONTENT);
  static MachineSlot slots[] = {
      {.role = MACHINE_SLOT_INPUT},
      {.role = MACHINE_SLOT_NONCONSUMABLE},
      {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
  };
  VoltageTier tiers[] = {VOLT_ULV};
  MachineTierDef td = {0};
  td.baseName = "Nonconsumable Test Machine";
  td.idBase = "nonconsumable_test";
  td.tiers = tiers;
  td.tierCount = 1;
  td.machine.slotCount = 3;
  td.machine.slots = slots;
  td.machine.kind = MACHINE_KIND_PRIMITIVE;
  td.machine.recipeId = "nonconsumable_test";
  td.machine.tickFn = NonConsumableTick;
  assert(MachineTiers_Register(&td));

  Block_InitRegistry();
  Item_LoadManifest("core/items_data.json");
  Item_InitRegistry();
  Recipes_Init();

  const char *path = "/tmp/pv_nonconsumable_recipes.json";
  writeFile(path, "{\"recipes\":["
                  "{\"machine\":\"nonconsumable_test\",\"mode\":1,"
                  "\"inputs\":[{\"item\":\"Sand\",\"count\":1},"
                  "{\"item\":\"Stick\",\"count\":1}],"
                  "\"outputs\":[{\"item\":\"Glass\",\"count\":1}]},"
                  "{\"machine\":\"nonconsumable_test\",\"mode\":2,"
                  "\"inputs\":[{\"item\":\"Sand\",\"count\":1},"
                  "{\"item\":\"Stick\",\"count\":1}],"
                  "\"outputs\":[{\"item\":\"Oak Planks\",\"count\":1}]}"
                  "]}");
  Recipes_LoadFile(path);
}

int main(void) {
  InitGame();
  World w;
  World_Init(&w, 0);
  BlockId mb = Block_FromName("ULV Nonconsumable Test Machine");
  assert(mb != BLOCK_AIR);
  int x = 0, y = -30, z = 0;
  World_SetBlock(&w, x, y, z, mb);
  BlockState *st = World_EnsureBlockState(&w, x, y, z);
  assert(st != NULL);
  assert(BlockState_EnsureSlots(st, 3));
  *BlockState_Slot(st, 0) = (ItemStack){Item_FromName("Sand"), 1};
  *BlockState_Slot(st, 1) = (ItemStack){Item_FromName("Stick"), 1};
  assert(BlockState_SetInt(st, MACHINE_MODE_KEY, 1));

  for (int i = 0; i < 60; i++)
    World_Tick(&w);
  st = World_GetBlockState(&w, x, y, z);
  assert(st != NULL);
  assert(BlockState_Slot(st, 0)->count == 0);
  assert(BlockState_Slot(st, 1)->id == Item_FromName("Stick"));
  assert(BlockState_Slot(st, 1)->count == 1);
  assert(BlockState_Slot(st, 2)->id == Item_FromName("Glass"));

  assert(BlockState_SetInt(st, MACHINE_MODE_KEY, 2));
  *BlockState_Slot(st, 0) = (ItemStack){Item_FromName("Sand"), 1};
  *BlockState_Slot(st, 2) = (ItemStack){0};
  for (int i = 0; i < 60; i++)
    World_Tick(&w);
  st = World_GetBlockState(&w, x, y, z);
  assert(st != NULL);
  assert(BlockState_Slot(st, 2)->id == Item_FromName("Oak Planks"));

  World_Unload(&w);
  CloseWindow();
  printf("ok\n");
  return 0;
}
