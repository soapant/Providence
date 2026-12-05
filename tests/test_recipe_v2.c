#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "recipes.h"
#include "items.h"
#include "block.h"
#include "fluids.h"
#include "world.h"

static void InitGame(void) {
  SetConfigFlags(FLAG_WINDOW_HIDDEN);
  InitWindow(1, 1, "t");
  SetTraceLogLevel(LOG_NONE);
  Block_LoadManifest("assets/blocks.json");
  Block_InitRegistry();
  Item_LoadManifest("assets/ores.json");
  Item_LoadManifest("assets/items.json");
  Item_InitRegistry();
  Recipes_Init();
  Fluid_InitRegistry();
  Fluid_LoadManifest("assets/fluids.json");
}

static const char *RECIPES_JSON =
    "{\"recipes\":["
    "{\"machine\":\"crafting_table\","
    "\"inputs\":[{\"tag\":[\"fuel\",\"nonexistent\"],\"count\":1}],"
    "\"outputs\":[{\"item\":\"Stick\",\"count\":2}],\"time\":1},"
    "{\"machine\":\"test_machine\","
    "\"inputs\":[{\"item\":\"Oak Log\",\"count\":2},"
    "{\"fluid\":\"water\",\"amount\":500}],"
    "\"outputs\":[{\"item\":\"Oak Planks\",\"count\":3},"
    "{\"item\":\"Stick\",\"count\":1,\"chance\":0},"
    "{\"fluid\":\"lava\",\"amount\":250}],\"time\":5}"
    "]}";

static bool WriteRecipes(const char *path) {
  FILE *f = fopen(path, "wb");
  if (!f)
    return false;
  size_t n = strlen(RECIPES_JSON);
  bool ok = fwrite(RECIPES_JSON, 1, n, f) == n;
  fclose(f);
  return ok;
}

int main(void) {
  InitGame();

  ItemId log = Item_FromName("Oak Log");
  ItemId plank = Item_FromName("Oak Planks");
  ItemId stick = Item_FromName("Stick");
  ItemId stone = Item_FromName("Stone");
  FluidId water = Fluid_FromName("water");
  FluidId lava = Fluid_FromName("lava");
  assert(log != ITEM_NONE && plank != ITEM_NONE && stick != ITEM_NONE);
  assert(water != FLUID_NONE && lava != FLUID_NONE);
  assert(Item_HasTag(log, "fuel"));

  MachineDef def = {0};
  strcpy(def.id, "test_machine");
  strcpy(def.name, "Test Machine");
  def.slotCount = 2;
  def.slots[0].role = MACHINE_SLOT_INPUT;
  def.slots[1].role = MACHINE_SLOT_OUTPUT;
  def.fluidTankCount = 2;
  def.fluidTanks[0] = (MachineFluidTankDef){.capacity = 1000, .input = true};
  def.fluidTanks[1] = (MachineFluidTankDef){.capacity = 1000, .output = true};
  assert(Machine_Register(def));

  const char *path = "test_recipe_v2.json";
  assert(WriteRecipes(path));
  Recipes_LoadFile(path);
  assert(Recipes_Count() == 2);

  ItemStack grid[9] = {0};
  grid[0] = (ItemStack){log, 1, 0, 0};
  const Recipe *tm = Recipes_Match(RECIPE_MACHINE_CRAFTING_TABLE, grid, 9);
  assert(tm != NULL);
  Recipes_Consume(tm, grid, 9);
  assert(grid[0].count == 0);

  ItemStack wrong[9] = {0};
  wrong[0] = (ItemStack){stone, 1, 0, 0};
  assert(Recipes_Match(RECIPE_MACHINE_CRAFTING_TABLE, wrong, 9) == NULL);

  BlockState st = {0};
  assert(BlockState_EnsureSlots(&st, 2));
  st.slots[0] = (ItemStack){log, 2, 0, 0};
  st.fluidCount = 2;
  st.fluids[0] = (BlockFluidTank){.id = water, .amount = 500, .capacity = 1000};
  st.fluids[1] = (BlockFluidTank){.id = FLUID_NONE, .amount = 0, .capacity = 1000};

  MachineContext ctx = {NULL, 0, 0, 0, &st, &def};
  for (int i = 0; i < 5; i++)
    assert(Machine_ProcessRecipe(&ctx, -1, NULL, 100));

  assert(st.slots[0].count == 0);
  assert(st.slots[1].id == plank && st.slots[1].count == 3);
  assert(st.fluids[0].amount == 0);
  assert(st.fluids[1].id == lava && st.fluids[1].amount == 250);

  free(st.slots);
  remove(path);
  CloseWindow();
  Recipes_Shutdown();
  Machines_Shutdown();
  printf("ok\n");
  return 0;
}
