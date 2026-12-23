#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "world.h"
#include "module_init.h"
#include "items.h"
#include "block.h"
#include "recipes.h"
#include "input.h"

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
  w.depositScale = 12345;
  Input_ResetDefaults();
  InputAction dynamic =
      Input_RegisterAction("test.dynamic", "Dynamic Test", "Test",
                           INPUT_CTX_WORLD, Input_KeyFromName("Z"), 0);
  assert(dynamic != INPUT_ACTION_INVALID);
  int reboundPrimary = Input_ActionPrimaryKey(INPUT_PRODUCTION);
  int reboundSecondary = Input_ActionPrimaryKey(INPUT_INVENTORY);
  Input_SetBindingKeys(dynamic, reboundPrimary, reboundSecondary);
  ItemStack mainInv[36];
  memset(mainInv, 0, sizeof(mainInv));
  ItemStack craftInv[9];
  memset(craftInv, 0, sizeof(craftInv));
  ItemStack cursor = {0, 0};
  mainInv[0] = (ItemStack){Item_FromName("Furnace"), 3};
  World_SetBlock(&w, 5, -30, 7, Block_FromName("Stone"));
  bool ok = World_Save(&w, (Vector3){1, 2, 3}, 0.1f, 0.2f, "/tmp/pv.save",
                       mainInv, 36, craftInv, 9, &cursor, 4);
  assert(ok);
  ItemStack m2[36];
  memset(m2, 0, sizeof(m2));
  ItemStack c2[9];
  memset(c2, 0, sizeof(c2));
  ItemStack cur2 = {0, 0};
  int hs = 0;
  Vector3 pos;
  float yaw, pitch;
  ok = World_Load(&w, &pos, &yaw, &pitch, "/tmp/pv.save", m2, 36, c2, 9, &cur2,
                  &hs);
  assert(ok);
  assert(w.worldgenVersion == WORLDGEN_VERSION);
  assert(w.depositScale == 12345);
  assert(m2[0].id == Item_FromName("Furnace") && m2[0].count == 3);
  assert(World_GetBlock(&w, 5, -30, 7) == Block_FromName("Stone"));
  Input_ResetDefaults();
  assert(Input_ActionPrimaryKey(dynamic) != reboundPrimary);
  ok = World_Load(&w, &pos, &yaw, &pitch, "/tmp/pv.save", m2, 36, c2, 9, &cur2,
                  &hs);
  assert(ok);
  assert(Input_ActionPrimaryKey(dynamic) == reboundPrimary);
  assert(Input_ActionSecondaryKey(dynamic) == reboundSecondary);
  unlink("/tmp/pv.save");
  World_Unload(&w);
  CloseWindow();
  printf("ok\n");
  return 0;
}
