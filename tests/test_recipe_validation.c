#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdio.h>
#include "recipes.h"
#include "module_init.h"
#include "machines.h"
#include "items.h"
#include "block.h"

int main(void) {
  SetTraceLogLevel(LOG_WARNING);
  SetConfigFlags(FLAG_WINDOW_HIDDEN);
  InitWindow(1, 1, "t");

  Block_LoadManifest("assets/blocks.json");
  Module_InitPriority(MODULE_PRIO_MACHINE_CONTENT);
  Block_InitRegistry();
  Item_LoadManifest("assets/items.json");
  Item_InitRegistry();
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
