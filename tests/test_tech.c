#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "world.h"
#include "module_init.h"
#include "items.h"
#include "block.h"
#include "recipes.h"
#include "machines.h"
#include "energy_tier.h"
#include "tech.h"
#include "science.h"

static void InitGame(void) {
  SetTraceLogLevel(LOG_NONE);
  SetConfigFlags(FLAG_WINDOW_HIDDEN);
  InitWindow(1, 1, "t");

  Block_LoadCoreData("core/blocks_data.json");
  VoltageTier_LoadData("core/voltage_data.json");
  Science_Init();
  Module_InitPriority(MODULE_PRIO_MACHINE_CONTENT);
  Block_InitRegistry();
  Item_LoadManifest("core/items_data.json");
  Item_InitRegistry();
  Recipes_Init();
  Fluid_InitRegistry();
  Fluid_LoadCoreData("core/fluid_data.json", "core/material_data.json");
}

int main(void) {
  InitGame();
  Tech_Init();

  ItemId lvScience = Item_FromName("LV Science");
  assert(lvScience != ITEM_NONE);
  assert(Item_Get(lvScience)->scienceTier == VOLT_LV);
  assert(Item_Get(lvScience)->onUse != NULL);

  BlockId ivHull = Block_FromName("IV Machine Hull");
  assert(ivHull != BLOCK_AIR);
  assert(Block_GetType(ivHull)->minTier == VOLT_IV);

  ItemDef widgetDef = {0};
  widgetDef.name = "Tech Test Widget";
  widgetDef.displayName = "Tech Test Widget";
  widgetDef.icon = "assets/item/sciences/lv_science.png";
  widgetDef.maxStack = 64;
  widgetDef.type = ITEM_TYPE_MATERIAL;
  Item_Register(widgetDef);
  Item_InitRegistry();
  ItemId widget = Item_FromName("Tech Test Widget");
  assert(widget != ITEM_NONE);

  MachineSlot gateSlot = {.role = MACHINE_SLOT_INPUT};
  MachineDef gateMachine = {0};
  strcpy(gateMachine.id, "tech_gate_machine");
  strcpy(gateMachine.name, "Tech Gate Machine");
  gateMachine.voltageTier = VOLT_LV;
  gateMachine.slotCount = 1;
  gateMachine.slots = &gateSlot;
  assert(Machine_Register(gateMachine));

  Recipe r = {0};
  strcpy(r.machine, "tech_gate_machine");
  r.inputCount = 1;
  r.inputs = calloc(1, sizeof(Ingredient));
  r.inputs[0] =
      (Ingredient){.kind = INGREDIENT_ITEM, .item = lvScience, .amount = 1};
  r.outputCount = 1;
  r.outputs = calloc(1, sizeof(Ingredient));
  r.outputs[0] =
      (Ingredient){.kind = INGREDIENT_ITEM, .item = widget, .amount = 1};
  r.outputChance = calloc(1, sizeof(uint8_t));
  r.outputChance[0] = 100;
  Recipes_Register(r);

  Tech_Init();
  assert(Item_Get(widget)->scienceTier == VOLT_LV);

  World w;
  World_Init(&w, 1);
  assert(World_GetTechTier(&w) == VOLT_ULV);
  assert(!World_TechUnlocked(&w, VOLT_LV));

  BlockState st = {0};
  MachineContext ctx = {0};
  ctx.world = &w;
  ctx.state = &st;
  ctx.def = Machine_Find("tech_gate_machine");
  assert(ctx.def != NULL);
  ItemStack inputs[1] = {{lvScience, 1, 0, 0}};
  const Recipe *gated =
      Recipes_MatchExtendedMode(ctx.def->id, inputs, 1, NULL, 0, 0);
  assert(gated != NULL);
  assert(!World_TechUnlocked(&w, gated->scienceTier));

  assert(World_RaiseTechTier(&w, VOLT_LV));
  assert(World_TechUnlocked(&w, gated->scienceTier));
  assert(!World_RaiseTechTier(&w, VOLT_LV));

  World_Unload(&w);
  CloseWindow();
  printf("ok\n");
  return 0;
}
