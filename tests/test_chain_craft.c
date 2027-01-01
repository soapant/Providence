#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game.h"
#include "registry_cook.h"
#include "gui.h"
#include "items.h"
#include "recipes.h"
#include "world.h"
#include "block.h"
#include "platform.h"

static void QueueItem(const char *name, const char *tags) {
  ItemDef def = {0};
  def.name = name;
  def.displayName = name;
  def.icon = "";
  def.maxStack = 64;
  def.type = ITEM_TYPE_MATERIAL;
  def.tags = tags;
  Item_Register(def);
}

static void QueueTool(const char *name, const char *tags, uint16_t durability) {
  ItemDef def = {0};
  def.name = name;
  def.displayName = name;
  def.icon = "";
  def.maxStack = 1;
  def.type = ITEM_TYPE_TOOL;
  def.tags = tags;
  def.durability = durability;
  Item_Register(def);
}

static Ingredient Ing(ItemId id, uint64_t n) {
  return (Ingredient){.kind = INGREDIENT_ITEM, .item = id, .amount = n};
}

static void AddRecipe(ItemId out, uint64_t outN, const Ingredient *ins, int n,
                      bool lastNonconsumable) {
  Recipe r = {0};
  snprintf(r.machine, sizeof(r.machine), "%s", RECIPE_MACHINE_CRAFTING_TABLE);
  r.inputs = malloc(sizeof(Ingredient) * (size_t)n);
  memcpy(r.inputs, ins, sizeof(Ingredient) * (size_t)n);
  r.inputCount = n;
  r.inputNonconsumable = calloc((size_t)n, 1);
  if (lastNonconsumable)
    r.inputNonconsumable[n - 1] = 1;
  r.outputs = calloc(1, sizeof(Ingredient));
  r.outputs[0] = Ing(out, outN);
  r.outputCount = 1;
  r.outputChance = calloc(1, 1);
  r.outputChance[0] = 100;
  r.energyType = RECIPE_ENERGY_NONE;
  Recipes_Register(r);
}

static uint64_t InvCount(GameState *game, ItemId id) {
  uint64_t n = 0;
  for (int i = 0; i < INV_SLOTS; i++)
    if (game->mainInv[i].id == id)
      n += game->mainInv[i].count;
  return n;
}

int main(void) {
  SetTraceLogLevel(LOG_NONE);
  SetConfigFlags(FLAG_WINDOW_HIDDEN);
  QueueItem("chain_test_a", NULL);
  QueueItem("chain_test_b", NULL);
  QueueItem("chain_test_c", NULL);
  QueueItem("chain_test_d", NULL);
  QueueTool("chain_test_tool", "tool:chain_test", 5);
  GameState game = {0};
  RegistryCook_Disable();
  Game_Init(&game);
  memset(game.mainInv, 0, sizeof(game.mainInv));
  memset(game.craftInv, 0, sizeof(game.craftInv));
  game.cursorStack = (ItemStack){0};
  ItemId a = Item_FromName("chain_test_a");
  ItemId b = Item_FromName("chain_test_b");
  ItemId c = Item_FromName("chain_test_c");
  ItemId d = Item_FromName("chain_test_d");
  ItemId tool = Item_FromName("chain_test_tool");
  assert(a != ITEM_NONE && b != ITEM_NONE && c != ITEM_NONE && d != ITEM_NONE &&
         tool != ITEM_NONE);
  AddRecipe(b, 1, (Ingredient[]){Ing(c, 2)}, 1, false);
  AddRecipe(a, 1, (Ingredient[]){Ing(b, 1), Ing(c, 1)}, 2, false);
  Ingredient tagTool = {.kind = INGREDIENT_TAG, .amount = 1, .tagCount = 1};
  tagTool.tags = malloc(sizeof(*tagTool.tags));
  snprintf(tagTool.tags[0], RECIPE_TAG_LEN, "tool:chain_test");
  AddRecipe(d, 1, (Ingredient[]){Ing(a, 1), tagTool}, 2, true);

  assert(!ChainCraft(&game, a, 1));
  for (int i = 0; i < INV_SLOTS; i++)
    assert(game.mainInv[i].count == 0);

  game.mainInv[0] = (ItemStack){c, 3, {0, 0}};
  assert(ChainCraft(&game, a, 1));
  assert(InvCount(&game, a) == 1);
  assert(InvCount(&game, c) == 0);

  game.craftInv[0] = (ItemStack){c, 2, {0, 0}};
  game.mainInv[3] = (ItemStack){c, 1, {0, 0}};
  assert(ChainCraft(&game, a, 1));
  assert(InvCount(&game, a) == 2);
  assert(InvCount(&game, c) == 0);
  assert(game.craftInv[0].count == 0);

  memset(game.mainInv, 0, sizeof(game.mainInv));
  memset(game.craftInv, 0, sizeof(game.craftInv));
  game.mainInv[0] = (ItemStack){c, 3, {0, 0}};
  game.mainInv[5] = (ItemStack){a, 1, {0, 0}};
  assert(ChainCraft(&game, a, 1));
  assert(game.mainInv[5].id == a && game.mainInv[5].count == 2);
  assert(game.mainInv[0].count == 0);

  ChainRawEntry raw[8];
  int n = ChainRawCost(a, 1, raw, 8);
  assert(n == 1 && raw[0].id == c && raw[0].need == 3);

  {
    ItemStack have[1] = {(ItemStack){b, 1, {0, 0}}};
    ChainRawEntry cov[16];
    int cn = ChainRawCostEx(a, 2, have, 1, NULL, 0, cov, 16);
    uint64_t bNeed = 0, cNeed = 0;
    for (int i = 0; i < cn; i++) {
      if (cov[i].tag != NULL || cov[i].tool)
        continue;
      if (cov[i].id == b)
        bNeed += cov[i].need;
      if (cov[i].id == c)
        cNeed += cov[i].need;
    }
    assert(bNeed == 1 && cNeed == 4);
  }
  {
    ItemStack have[1] = {(ItemStack){a, 1, {0, 0}}};
    ChainRawEntry cov[16];
    int cn = ChainRawCostEx(a, 1, have, 1, NULL, 0, cov, 16);
    bool sawSelf = false, sawC = false;
    for (int i = 0; i < cn; i++) {
      if (cov[i].tag != NULL || cov[i].tool)
        continue;
      if (cov[i].id == a)
        sawSelf = true;
      if (cov[i].id == c)
        sawC = true;
    }
    assert(!sawSelf && sawC);
  }
  {
    ItemStack pref[1] = {(ItemStack){a, 1, {0, 0}}};
    ChainRawEntry cov[16];
    int cn = ChainRawCostEx(d, 1, NULL, 0, pref, 1, cov, 16);
    bool sawA = false;
    for (int i = 0; i < cn; i++)
      if (cov[i].tag == NULL && !cov[i].tool && cov[i].id == a &&
          cov[i].need == 1)
        sawA = true;
    assert(sawA);
  }

  int freeSlot = -1;
  for (int i = 0; i < INV_SLOTS && freeSlot < 0; i++)
    if (game.mainInv[i].count == 0)
      freeSlot = i;
  assert(freeSlot >= 0);
  game.mainInv[freeSlot] = (ItemStack){tool, 1, {0, 0}};
  assert(ChainCraft(&game, d, 1));
  assert(InvCount(&game, d) == 1);
  assert(InvCount(&game, tool) == 1);
  assert(InvCount(&game, a) == 1);
  assert(game.mainInv[freeSlot].durability == 4);

  game.mainInv[freeSlot].durability = 1;
  assert(ChainCraft(&game, d, 1));
  assert(InvCount(&game, d) == 2);
  assert(InvCount(&game, tool) == 0);

  assert(!ChainCraft(&game, d, 1));
  assert(InvCount(&game, d) == 2);

  memset(game.mainInv, 0, sizeof(game.mainInv));
  Vector3 pp = game.player.camera.position;
  int cx = (int)pp.x + 2, cy = (int)pp.y, cz = (int)pp.z;
  BlockId crateId = Block_FromName("Crate");
  World_SetBlock(&game.world, cx, cy, cz, crateId);
  for (int spin = 0; spin < 5000; spin++) {
    if (World_EnsureBlockState(&game.world, cx, cy, cz) != NULL)
      break;
    World_Update(&game.world, pp);
    Platform_Sleep(2);
  }
  assert(World_BlockStateSetSlot(&game.world, cx, cy, cz, 0,
                                 (ItemStack){c, 5, {0, 0}}));
  assert(World_BlockStateSetSlot(&game.world, cx, cy, cz, 1,
                                 (ItemStack){tool, 1, {0, 0}}));
  PullChainFromNearby(&game, d, 1);
  assert(InvCount(&game, c) >= 3);
  assert(InvCount(&game, tool) == 1);

  memset(game.mainInv, 0, sizeof(game.mainInv));
  game.mainInv[0] = (ItemStack){d, 1, {0, 0}};
  assert(World_BlockStateSetSlot(&game.world, cx, cy, cz, 0,
                                 (ItemStack){c, 5, {0, 0}}));
  assert(World_BlockStateSetSlot(&game.world, cx, cy, cz, 1, (ItemStack){0}));
  PullChainFromNearby(&game, d, 1);
  assert(InvCount(&game, c) >= 3);
  assert(InvCount(&game, d) == 1);

  memset(game.mainInv, 0, sizeof(game.mainInv));
  game.hotbarSlot = 0;
  game.mainInv[MAIN_INV_SLOTS + game.hotbarSlot] = (ItemStack){d, 1, {0, 0}};
  assert(World_BlockStateSetSlot(&game.world, cx, cy, cz, 0,
                                 (ItemStack){c, 5, {0, 0}}));
  assert(PullItemFromNearbyToHotbar(&game, c) > 0);
  assert(game.mainInv[MAIN_INV_SLOTS + game.hotbarSlot].id == c);
  assert(InvCount(&game, d) == 1);

  {
    memset(game.mainInv, 0, sizeof(game.mainInv));
    game.mainInv[0] = (ItemStack){c, 7, {0, 0}};
    assert(World_BlockStateSetSlot(&game.world, cx, cy, cz, 0, (ItemStack){0}));
    assert(World_BlockStateSetSlot(&game.world, cx, cy, cz, 1, (ItemStack){0}));
    uint64_t pushed = PushItemToNearby(&game, c, 7);
    assert(pushed == 7);
    uint64_t inCrate = 0;
    for (int sl = 0; sl < 27; sl++) {
      ItemStack got = {0};
      if (World_BlockStateGetSlot(&game.world, cx, cy, cz, sl, &got) &&
          got.id == c)
        inCrate += got.count;
    }
    assert(inCrate == 7);
  }

  {
    ItemId cell = Item_FromName("Fluid Cell");
    FluidId water = Fluid_FromName("water");
    assert(cell != ITEM_NONE && water != FLUID_NONE);
    assert(World_BlockStateSetSlot(&game.world, cx, cy, cz, 0,
                                   (ItemStack){cell, 1, {water, 500}}));
    memset(game.mainInv, 0, sizeof(game.mainInv));
    assert(PullFluidCellsFromNearby(&game, water) == 1);
    bool found = false;
    for (int i = 0; i < INV_SLOTS; i++) {
      if (game.mainInv[i].id != cell)
        continue;
      found = true;
      assert(game.mainInv[i].fluid.id == water &&
             game.mainInv[i].fluid.amount == 500);
    }
    assert(found);
  }

  ChainRawEntry draw[8];
  int dn = ChainRawCost(d, 1, draw, 8);
  bool sawTag = false;
  for (int i = 0; i < dn; i++)
    if (draw[i].tag != NULL && strcmp(draw[i].tag, "tool:chain_test") == 0)
      sawTag = true;
  assert(sawTag);

  printf("ok\n");
  return 0;
}
