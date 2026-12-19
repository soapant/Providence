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
  int x = 3, y = -20, z = 4;
  World_SetBlock(&w, x, y, z, Block_FromName("Furnace"));
  BlockState *st = World_EnsureBlockState(&w, x, y, z);
  BlockState_EnsureSlots(st, 3);
  *BlockState_Slot(st, 0) = (ItemStack){Item_FromName("Cobblestone"), 5};
  *BlockState_Slot(st, 1) = (ItemStack){Item_FromName("Stick"), 2};
  BlockState_SetProgress(st, 7);
  BlockState_SetInt(st, "facing", 2);
  BlockState_SetItem(st, "filter0", Item_FromName("Cobblestone"));

  ItemStack mainInv[36];
  memset(mainInv, 0, sizeof(mainInv));
  ItemStack craftInv[9];
  memset(craftInv, 0, sizeof(craftInv));
  ItemStack cursor = {0, 0};
  assert(World_Save(&w, (Vector3){0, 1, 0}, 0, 0, "/tmp/pvbs.save", mainInv, 36,
                    craftInv, 9, &cursor, 0));

  World w2;
  World_Init(&w2, 0);
  ItemStack m2[36];
  memset(m2, 0, sizeof(m2));
  ItemStack c2[9];
  memset(c2, 0, sizeof(c2));
  ItemStack cur2 = {0, 0};
  int hs = 0;
  Vector3 pos;
  float yaw, pitch;
  assert(World_Load(&w2, &pos, &yaw, &pitch, "/tmp/pvbs.save", m2, 36, c2, 9,
                    &cur2, &hs));
  BlockState *st2 = World_GetBlockState(&w2, x, y, z);
  assert(st2 && BlockState_SlotCount(st2) >= 3);
  assert(BlockState_Slot(st2, 0)->id == Item_FromName("Cobblestone") &&
         BlockState_Slot(st2, 0)->count == 5);
  assert(BlockState_Slot(st2, 1)->id == Item_FromName("Stick") &&
         BlockState_Slot(st2, 1)->count == 2);
  assert(BlockState_GetProgress(st2) == 7);
  assert(BlockState_GetInt(st2, "facing", -1) == 2);
  assert(BlockState_GetItem(st2, "filter0", ITEM_NONE) ==
         Item_FromName("Cobblestone"));
  {
    ItemStack src = {Item_FromName("Cobblestone"), 42, {0, 0}};
    SaveBuf b;
    SaveBuf_Init(&b);
    ItemStack_SaveToBuf(&b, &src);
    assert(b.ok);
    SaveCursor c = SaveCursor_Init(b.data, (uint32_t)b.len);
    ItemStack dst = {0};
    assert(ItemStack_LoadFromBuf(&c, &dst));
    assert(dst.id == src.id && dst.count == 42);
    SaveBuf_Free(&b);
  }
  unlink("/tmp/pvbs.save");
  World_Unload(&w2);
  World_Unload(&w);
  CloseWindow();
  printf("ok\n");
  return 0;
}
