#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdio.h>
#include "recipes.h"
#include "module_init.h"
#include "machines.h"
#include "items.h"
#include "block.h"
#include "fluids.h"
#include "energy_tier.h"
#include "game.h"

static bool HasGuaranteedItemProducer(ItemId id) {
  for (int i = 0; i < Recipes_Count(); i++) {
    const Recipe *r = Recipes_Get(i);
    for (int k = 0; k < r->outputCount; k++)
      if (r->outputs[k].kind == INGREDIENT_ITEM && r->outputs[k].item == id &&
          r->outputs[k].amount > 0 &&
          (r->outputChance == NULL || r->outputChance[k] >= 100))
        return true;
  }
  return false;
}

static void RegisterMachineRecipe(const char *machine, ItemId in, ItemId out) {
  Recipe r = {0};
  snprintf(r.machine, sizeof(r.machine), "%s", machine);
  r.inputs = malloc(sizeof(Ingredient));
  assert(r.inputs != NULL);
  r.inputs[0] = (Ingredient){.kind = INGREDIENT_ITEM, .item = in, .amount = 1};
  r.inputCount = 1;
  r.outputs = calloc(1, sizeof(Ingredient));
  assert(r.outputs != NULL);
  r.outputs[0] =
      (Ingredient){.kind = INGREDIENT_ITEM, .item = out, .amount = 1};
  r.outputCount = 1;
  r.outputChance = calloc(1, 1);
  assert(r.outputChance != NULL);
  r.outputChance[0] = 100;
  Recipes_Register(r);
}

static bool CheckOutputContains(const char *needle) {
  FILE *f = tmpfile();
  assert(f != NULL);
  Game_CheckSelfInput(f);
  rewind(f);
  char buf[8192];
  size_t n = fread(buf, 1, sizeof(buf) - 1, f);
  buf[n] = '\0';
  fclose(f);
  return strstr(buf, needle) != NULL;
}

int main(void) {
  SetTraceLogLevel(LOG_NONE);
  SetConfigFlags(FLAG_WINDOW_HIDDEN);
  InitWindow(1, 1, "t");

  VoltageTier_LoadData("core/voltage_data.json");
  Block_LoadCoreData("core/blocks_data.json");
  Module_InitPriority(MODULE_PRIO_MATERIAL_DATA);
  Module_InitPriority(MODULE_PRIO_MACHINE_CONTENT);
  Block_InitRegistry();
  Item_LoadOres("assets/item/ores");
  Item_LoadMisc("assets/item/misc");
  Item_LoadVoltageMaterials("assets/item/voltage_materials");
  Item_LoadManifest("core/items_data.json");
  Item_LoadVoltageParts("core/voltage_data.json");
  Item_LoadProvidence();
  Item_LoadDusts("core/dust_data.json");
  Item_InitRegistry();
  Fluid_InitRegistry();
  Fluid_LoadCoreData("core/fluid_data.json", "core/material_data.json");
  Module_InitPriority(MODULE_PRIO_RECIPE_CONTENT);
  Recipes_Init();
  assert(Recipes_Count() > 0);
  MachineDef m = {0};
  snprintf(m.id, sizeof(m.id), "crafting_table");
  MachineSlot testSlot = {.role = MACHINE_SLOT_INPUT};
  m.slots = &testSlot;
  m.slotCount = 1;
  assert(!Machine_Register(m));

  ItemId selfA = ITEM_NONE;
  ItemId selfB = ITEM_NONE;
  for (ItemId i = 1; i < (ItemId)Item_Count() && selfB == ITEM_NONE; i++) {
    if (Item_IsWorldObtainable(i) || HasGuaranteedItemProducer(i))
      continue;
    if (selfA == ITEM_NONE)
      selfA = i;
    else
      selfB = i;
  }
  assert(selfA != ITEM_NONE && selfB != ITEM_NONE);
  MachineDef selfMachine = {0};
  snprintf(selfMachine.id, sizeof(selfMachine.id), "self_test_machine");
  snprintf(selfMachine.name, sizeof(selfMachine.name), "Self Test Machine");
  selfMachine.recipeId = "self_test_machine";
  assert(Machine_Register(selfMachine));
  RegisterMachineRecipe("self_test_machine", selfA, selfB);
  RegisterMachineRecipe("self_test_machine", selfB, selfA);
  assert(CheckOutputContains("self_test_machine"));

  MachineDef otherMachine = {0};
  snprintf(otherMachine.id, sizeof(otherMachine.id), "self_test_other");
  snprintf(otherMachine.name, sizeof(otherMachine.name), "Self Test Other");
  otherMachine.recipeId = "self_test_other";
  assert(Machine_Register(otherMachine));
  RegisterMachineRecipe("self_test_other",
                        Block_FromName("Stone") != BLOCK_AIR
                            ? Item_ForBlock(Block_FromName("Stone"))
                            : selfA,
                        selfA);
  assert(!CheckOutputContains("self_test_machine"));

  CloseWindow();
  printf("ok\n");
  return 0;
}
