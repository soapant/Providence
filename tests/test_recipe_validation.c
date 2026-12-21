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
  CloseWindow();
  printf("ok\n");
  return 0;
}
