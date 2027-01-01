#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "recipes.h"
#include "module_init.h"
#include "machines.h"
#include "items.h"
#include "block.h"
#include "fluids.h"
#include "world.h"
#include "world_internal.h"

static void InitGame(void) {
  SetTraceLogLevel(LOG_NONE);
  SetConfigFlags(FLAG_WINDOW_HIDDEN);
  InitWindow(1, 1, "t");

  Block_LoadCoreData("core/blocks_data.json");
  Module_InitPriority(MODULE_PRIO_MACHINE_CONTENT);
  Block_InitRegistry();
  Item_LoadOres("assets/item/ores");
  Item_LoadManifest("core/items_data.json");
  Item_InitRegistry();
  Recipes_Init();
  Fluid_InitRegistry();
  Fluid_LoadCoreData("core/fluid_data.json", "core/material_data.json");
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

static const char *INDEX_JSON =
    "{\"recipes\":["
    "{\"machine\":\"test_machine\","
    "\"inputs\":[{\"tag\":[\"fuel\"],\"count\":1},{\"item\":\"Sand\",\"count\":"
    "1}],"
    "\"outputs\":[{\"item\":\"Glass\",\"count\":1}]},"
    "{\"machine\":\"test_machine\","
    "\"inputs\":[{\"item\":\"Sand\",\"count\":1},{\"item\":\"Stick\",\"count\":"
    "1}],"
    "\"outputs\":[{\"item\":\"Cobblestone\",\"count\":1}]},"
    "{\"machine\":\"test_machine\","
    "\"inputs\":[{\"tag\":[\"fuel\"],\"count\":1}],"
    "\"outputs\":[{\"item\":\"Stone\",\"count\":1}]},"
    "{\"machine\":\"test_machine\",\"mode\":0,"
    "\"inputs\":[{\"item\":\"Cobblestone\",\"count\":1}],"
    "\"outputs\":[{\"item\":\"Sand\",\"count\":1}]},"
    "{\"machine\":\"test_machine\",\"mode\":1,"
    "\"inputs\":[{\"item\":\"Cobblestone\",\"count\":1}],"
    "\"outputs\":[{\"item\":\"Stone\",\"count\":1}]},"
    "{\"machine\":\"test_machine\",\"mode\":1,"
    "\"inputs\":[{\"item\":\"Glass\",\"count\":1}],"
    "\"outputs\":[{\"item\":\"Stick\",\"count\":5}]}"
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
  MachineSlot testSlots[2] = {{.role = MACHINE_SLOT_INPUT},
                              {.role = MACHINE_SLOT_OUTPUT}};
  def.slots = testSlots;
  def.fluidTankCount = 3;
  def.fluidTanks[0] = (MachineFluidTankDef){.capacity = 1000, .input = true};
  def.fluidTanks[1] = (MachineFluidTankDef){.capacity = 1000, .output = true};
  def.fluidTanks[2] = (MachineFluidTankDef){.capacity = 1000, .output = true};
  assert(Machine_Register(def));

  const char *path = "test_recipe_v2.json";
  assert(WriteRecipes(path));
  Recipes_LoadFile(path);
  assert(Recipes_Count() == 2);

  ItemStack grid[9] = {0};
  grid[0] = (ItemStack){log, 1, {0, 0}};
  const Recipe *tm = Recipes_Match(RECIPE_MACHINE_CRAFTING_TABLE, grid, 9);
  assert(tm != NULL);
  Recipes_Consume(tm, grid, 9);
  assert(grid[0].count == 0);

  ItemStack wrong[9] = {0};
  wrong[0] = (ItemStack){stone, 1, {0, 0}};
  assert(Recipes_Match(RECIPE_MACHINE_CRAFTING_TABLE, wrong, 9) == NULL);

  BlockState st = {0};
  assert(BlockState_EnsureSlots(&st, 2));
  st.slots[0] = (ItemStack){log, 2, {0, 0}};
  assert(BlockStateEnsureFluids(&st, 3));
  st.fluids[0] = (BlockFluidTank){.id = water, .amount = 500, .capacity = 1000};
  st.fluids[1] =
      (BlockFluidTank){.id = FLUID_NONE, .amount = 0, .capacity = 1000};
  st.fluids[2] =
      (BlockFluidTank){.id = FLUID_NONE, .amount = 0, .capacity = 1000};

  MachineContext ctx = {NULL, 0, 0, 0, &st, &def};
  for (int i = 0; i < 5; i++)
    assert(Machine_ProcessRecipe(&ctx, -1, NULL, 100));

  assert(st.slots[0].count == 0);
  assert(st.slots[1].id == plank && st.slots[1].count == 3);
  assert(st.fluids[0].amount == 0);
  assert(st.fluids[1].id == lava && st.fluids[1].amount == 250);
  assert(st.fluids[2].amount == 0);

  st.slots[0] = (ItemStack){log, 2, {0, 0}};
  st.fluids[0] = (BlockFluidTank){.id = water, .amount = 500, .capacity = 1000};
  st.fluids[1] = (BlockFluidTank){.id = lava, .amount = 900, .capacity = 1000};
  assert(!Machine_ProcessRecipe(&ctx, -1, NULL, 100));
  assert(st.fluids[1].amount == 900);
  assert(st.fluids[2].amount == 0);

  st.fluids[1] =
      (BlockFluidTank){.id = FLUID_NONE, .amount = 0, .capacity = 1000};
  for (int i = 0; i < 5; i++)
    assert(Machine_ProcessRecipe(&ctx, -1, NULL, 100));
  assert(st.fluids[1].id == lava && st.fluids[1].amount == 250);
  assert(st.fluids[2].amount == 0);

  const char *indexPath = "test_recipe_v2_index.json";
  FILE *indexFile = fopen(indexPath, "wb");
  assert(indexFile != NULL);
  assert(fwrite(INDEX_JSON, 1, strlen(INDEX_JSON), indexFile) ==
         strlen(INDEX_JSON));
  fclose(indexFile);
  Recipes_LoadFileAppend(indexPath);

  ItemId sand = Item_FromName("Sand");
  ItemId glass = Item_FromName("Glass");
  ItemId cobble = Item_FromName("Cobblestone");
  assert(sand != ITEM_NONE && glass != ITEM_NONE && cobble != ITEM_NONE);
  ItemStack both[2] = {{sand, 1, 0, 0}, {stick, 1, 0, 0}};
  const Recipe *m1 = Recipes_MatchExtended("test_machine", both, 2, NULL, 0);
  assert(m1 != NULL);
  assert(Recipe_Output(m1)->item == glass);
  ItemStack fuelOnly[1] = {{stick, 1, 0, 0}};
  const Recipe *m2 =
      Recipes_MatchExtended("test_machine", fuelOnly, 1, NULL, 0);
  assert(m2 != NULL);
  assert(Recipe_Output(m2)->item == stone);
  ItemStack wrongOnly[1] = {{stone, 1, 0, 0}};
  assert(Recipes_MatchExtended("test_machine", wrongOnly, 1, NULL, 0) == NULL);

  ItemStack cobbleIn[1] = {{cobble, 1, 0, 0}};
  const Recipe *mode0 =
      Recipes_MatchExtendedMode("test_machine", cobbleIn, 1, NULL, 0, 0);
  assert(mode0 != NULL && Recipe_Output(mode0)->item == sand);
  const Recipe *mode1 =
      Recipes_MatchExtendedMode("test_machine", cobbleIn, 1, NULL, 0, 1);
  assert(mode1 != NULL && Recipe_Output(mode1)->item == stone);
  ItemStack glassIn[1] = {{glass, 1, 0, 0}};
  assert(Recipes_MatchExtendedMode("test_machine", glassIn, 1, NULL, 0, 0) ==
         NULL);
  const Recipe *gm =
      Recipes_MatchExtendedMode("test_machine", glassIn, 1, NULL, 0, 1);
  assert(gm != NULL && Recipe_Output(gm)->amount == 5);
  remove(indexPath);

  free(st.slots);
  free(st.fluids);
  remove(path);
  CloseWindow();
  Recipes_Shutdown();
  Machines_Shutdown();
  printf("ok\n");
  return 0;
}
