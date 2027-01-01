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
  Fluid_InitRegistry();
  Fluid_LoadCoreData("core/fluid_data.json", "core/material_data.json");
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
  w.playTicks = 123456;
  w.playSeconds = 789.5;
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
  assert(w2.playTicks == 123456);
  assert(w2.playSeconds >= 789.5 && w2.playSeconds < 790.5);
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
  {
    const char *path = "/tmp/pvbs_bak.save";
    char bak[4][64];
    for (int i = 0; i < 4; i++)
      snprintf(bak[i], sizeof(bak[i]), i == 0 ? "%s" : "%s.bak%d", path, i);
    for (int i = 0; i < 4; i++)
      unlink(bak[i]);
    for (int pass = 1; pass <= 4; pass++) {
      *BlockState_Slot(st, 0) =
          (ItemStack){Item_FromName("Cobblestone"), pass, {0, 0}};
      assert(World_Save(&w, (Vector3){0, 1, 0}, 0, 0, path, mainInv, 36,
                        craftInv, 9, &cursor, 0));
    }
    for (int i = 0; i < 4; i++) {
      World lw;
      World_Init(&lw, 0);
      ItemStack mi[36];
      memset(mi, 0, sizeof(mi));
      ItemStack ci[9];
      memset(ci, 0, sizeof(ci));
      ItemStack cur = {0, 0};
      int hs = 0;
      Vector3 lpos;
      float lyaw, lpitch;
      assert(World_Load(&lw, &lpos, &lyaw, &lpitch, bak[i], mi, 36, ci, 9, &cur,
                        &hs));
      BlockState *lst = World_GetBlockState(&lw, x, y, z);
      assert(lst != NULL);
      assert(U128_ToU64(BlockState_Slot(lst, 0)->count) == (uint64_t)(4 - i));
      World_Unload(&lw);
    }
    for (int i = 0; i < 4; i++)
      unlink(bak[i]);
  }

  {
    const char *path = "/tmp/pvbs_mig.save";
    unlink(path);
    FluidId water = Fluid_FromName("water");
    assert(water != FLUID_NONE);
    U128 bigCount = ((U128)5 << 64) | 7;
    U128 bigEnergy = U128_FromU64(123456789012ull);
    World_BlockStateEnsureFluids(&w, x, y, z, 1);
    assert(World_BlockStateSetFluid(&w, x, y, z, 0, water, 1234, 4000));
    assert(World_BlockStateSetEnergyEx(&w, x, y, z, 0, bigEnergy, U128_MAX,
                                       1000, 1000));
    static const uint32_t versions[] = {19, 20, 21, 22};
    for (size_t vi = 0; vi < sizeof(versions) / sizeof(versions[0]); vi++) {
      uint32_t v = versions[vi];
      *BlockState_Slot(st, 0) =
          (ItemStack){Item_FromName("Cobblestone"), bigCount, {0, 0}};
      World_SaveSetWriteVersion(v);
      assert(World_Save(&w, (Vector3){0, 1, 0}, 0, 0, path, mainInv, 36,
                        craftInv, 9, &cursor, 0));
      World_SaveSetWriteVersion(0);
      World lw;
      World_Init(&lw, 0);
      ItemStack mi[36];
      memset(mi, 0, sizeof(mi));
      ItemStack ci[9];
      memset(ci, 0, sizeof(ci));
      ItemStack cur = {0, 0};
      int hs = 0;
      Vector3 lpos;
      float lyaw, lpitch;
      assert(World_Load(&lw, &lpos, &lyaw, &lpitch, path, mi, 36, ci, 9, &cur,
                        &hs));
      BlockState *lst = World_GetBlockState(&lw, x, y, z);
      assert(lst != NULL && BlockState_SlotCount(lst) >= 2);
      U128 expected = v >= 21 ? bigCount : U128_FromU64(UINT64_MAX);
      assert(BlockState_Slot(lst, 0)->id == Item_FromName("Cobblestone"));
      assert(BlockState_Slot(lst, 0)->count == expected);
      assert(BlockState_Slot(lst, 1)->id == Item_FromName("Stick") &&
             BlockState_Slot(lst, 1)->count == 2);
      assert(BlockState_GetProgress(lst) == 7);
      assert(BlockState_GetItem(lst, "filter0", ITEM_NONE) ==
             Item_FromName("Cobblestone"));
      FluidStack fs = {0};
      U128 fcap = 0;
      assert(World_BlockStateGetFluid(&lw, x, y, z, 0, &fs, &fcap));
      assert(fs.id == water && fs.amount == 1234);
      U128 ea = 0, ec = 0;
      assert(World_BlockStateGetEnergy(&lw, x, y, z, 0, &ea, &ec));
      assert(ea == bigEnergy);
      World_Unload(&lw);
    }
    unlink(path);
  }

  unlink("/tmp/pvbs.save");
  World_Unload(&w2);
  World_Unload(&w);
  CloseWindow();
  printf("ok\n");
  return 0;
}
