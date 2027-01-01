#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "world.h"
#include "items.h"
#include "block.h"
#include "recipes.h"
#include "fluids.h"
#include "capability.h"
#include "item_history.h"
#include "module_init.h"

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

int main(void) {
  InitGame();
  World w;
  World_Init(&w, 0);
  Module_InitPriority(MODULE_PRIO_ITEM_HISTORY);
  w.render_distance = 2;
  for (int i = 0; i < 120; i++)
    World_Update(&w, (Vector3){0, 0, 0});

  int bx = 2, by = -20, bz = 3;
  BlockId gen = Block_FromName("Burner Generator");
  assert(gen != BLOCK_AIR);
  World_SetBlock(&w, bx, by, bz, gen);

  ItemStack mainInv[36];
  memset(mainInv, 0, sizeof(mainInv));
  ItemStack craftInv[9];
  memset(craftInv, 0, sizeof(craftInv));
  ItemStack cursor = {0};
  BlockState *st = World_GetBlockState(&w, bx, by, bz);
  assert(st);
  BlockState_EnsureSlots(st, 1);
  *BlockState_Slot(st, 0) = (ItemStack){Item_FromName("Stick"), 7, {0, 0}};
  BlockState_SetProgress(st, 42);

  EnergyCapability ec = {0};
  assert(World_GetEnergyCapability(&w, bx, by, bz, &ec));
  assert(EnergyCap_Ensure(&ec, 1));
  assert(EnergyCap_SetEx(&ec, 0, 123, 2000, 0, 8));

  assert(World_BlockStateEnsureFluids(&w, bx, by, bz, 1));
  assert(World_BlockStateSetFluid(&w, bx, by, bz, 0, Fluid_FromName("water"),
                                  321, 1000));

  ItemHistory_Push(&w, Item_FromName("Stick"));
  ItemHistory_Push(&w, Item_FromName("Glass"));

  assert(ItemBookmark_Toggle(&w, ITEM_BOOKMARK_ENTRY_ITEM,
                             (uint16_t)Item_FromName("Stick")));
  assert(ItemBookmark_Toggle(&w, ITEM_BOOKMARK_ENTRY_FLUID,
                             (uint16_t)Fluid_FromName("water")));
  assert(ItemBookmark_Toggle(&w, ITEM_BOOKMARK_ENTRY_ITEM,
                             (uint16_t)Item_FromName("Glass")));
  assert(!ItemBookmark_Toggle(&w, ITEM_BOOKMARK_ENTRY_ITEM,
                              (uint16_t)Item_FromName("Glass")));
  assert(w.itemBookmarkCount == 2);

  assert(World_SetHome(&w, "base", (Vector3){1.5f, 64.0f, -3.25f}));
  assert(World_SetHome(&w, "mine", (Vector3){10.0f, 20.0f, 30.0f}));
  assert(World_SetHome(&w, "BASE", (Vector3){2.5f, 65.0f, -3.25f}));
  assert(w.homeCount == 2);

  bool ok =
      World_Save(&w, (Vector3){1, 2, 3}, 0.1f, 0.2f, "test_runtime_state.save",
                 mainInv, 36, craftInv, 9, &cursor, 0);
  assert(ok);

  World_Unload(&w);
  World_Init(&w, 0);
  w.render_distance = 2;
  for (int i = 0; i < 120; i++)
    World_Update(&w, (Vector3){0, 0, 0});

  ItemStack m2[36];
  memset(m2, 0, sizeof(m2));
  ItemStack c2[9];
  memset(c2, 0, sizeof(c2));
  ItemStack cur2 = {0};
  int hs = 0;
  Vector3 pos;
  float yaw, pitch;
  ok = World_Load(&w, &pos, &yaw, &pitch, "test_runtime_state.save", m2, 36, c2,
                  9, &cur2, &hs);
  assert(ok);

  assert(w.itemHistoryCount == 2);
  assert(w.itemHistory[0] == Item_FromName("Glass"));
  assert(w.itemHistory[1] == Item_FromName("Stick"));

  assert(w.itemBookmarkCount == 2);
  assert(ItemBookmark_Contains(&w, ITEM_BOOKMARK_ENTRY_ITEM,
                               (uint16_t)Item_FromName("Stick")));
  assert(ItemBookmark_Contains(&w, ITEM_BOOKMARK_ENTRY_FLUID,
                               (uint16_t)Fluid_FromName("water")));
  assert(!ItemBookmark_Contains(&w, ITEM_BOOKMARK_ENTRY_ITEM,
                                (uint16_t)Item_FromName("Glass")));

  Vector3 homePos;
  assert(w.homeCount == 2);
  assert(World_GetHome(&w, "base", &homePos));
  assert(homePos.x == 2.5f && homePos.y == 65.0f && homePos.z == -3.25f);
  assert(World_GetHome(&w, "MINE", &homePos));
  assert(homePos.x == 10.0f && homePos.y == 20.0f && homePos.z == 30.0f);
  assert(!World_GetHome(&w, "nowhere", &homePos));

  BlockState *st2 = World_GetBlockState(&w, bx, by, bz);
  assert(st2);
  assert(BlockState_GetProgress(st2) == 42);
  assert(BlockState_SlotCount(st2) >= 1);
  assert(BlockState_Slot(st2, 0)->id == Item_FromName("Stick"));
  assert(BlockState_Slot(st2, 0)->count == 7);

  U128 amount = 0, cap = 0;
  assert(World_BlockStateGetEnergy(&w, bx, by, bz, 0, &amount, &cap));
  assert(amount == 123);
  assert(cap == 2000);

  FluidStack fs = {0};
  U128 fcap = 0;
  assert(World_BlockStateGetFluid(&w, bx, by, bz, 0, &fs, &fcap));
  assert(fs.id == Fluid_FromName("water"));
  assert(fs.amount == 321);
  assert(fcap == 1000);

  remove("test_runtime_state.save");
  World_Unload(&w);
  CloseWindow();
  printf("ok\n");
  return 0;
}
