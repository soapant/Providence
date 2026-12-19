#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game.h"
#include "gui.h"
#include "items.h"
#include "recipes.h"
#include "world.h"
#include "registry_cook.h"
#include "../src/ui/inv_internal.h"

static GameState game;

static void QueueItem(const char *name) {
  ItemDef def = {0};
  def.name = name;
  def.displayName = name;
  def.icon = "";
  def.maxStack = 64;
  def.type = ITEM_TYPE_MATERIAL;
  Item_Register(def);
}

static void GiveMain(ItemId id, uint64_t count) {
  for (int i = 0; i < INV_SLOTS && count > 0; i++) {
    if (game.mainInv[i].count != 0)
      continue;
    uint64_t take = count < 64 ? count : 64;
    game.mainInv[i] = (ItemStack){id, take, {0, 0}};
    count -= take;
  }
}

static void AddCraftRecipe(ItemId in, uint64_t inCount, ItemId out) {
  Recipe r = {0};
  snprintf(r.machine, sizeof(r.machine), "%s", RECIPE_MACHINE_CRAFTING_TABLE);
  r.inputs = malloc(sizeof(Ingredient));
  assert(r.inputs != NULL);
  r.inputs[0] =
      (Ingredient){.kind = INGREDIENT_ITEM, .item = in, .amount = inCount};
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

int main(void) {
  SetTraceLogLevel(LOG_NONE);
  SetConfigFlags(FLAG_WINDOW_HIDDEN);
  QueueItem("UiTest Input");
  QueueItem("UiTest Output");
  memset(&game, 0, sizeof(game));
  RegistryCook_Disable();
  Game_Init(&game);
  memset(game.mainInv, 0, sizeof(game.mainInv));
  memset(game.craftInv, 0, sizeof(game.craftInv));
  game.cursorStack = (ItemStack){0};

  ItemId in = Item_FromName("UiTest Input");
  ItemId out = Item_FromName("UiTest Output");
  assert(in != ITEM_NONE && out != ITEM_NONE);
  AddCraftRecipe(in, 2, out);

  {
    ItemStack inv[4] = {0};
    uint64_t maxs = (uint64_t)ItemStack_Max(in);
    assert(maxs > 1);
    assert(CanAddToInventory(inv, 4, (ItemStack){in, maxs, {0, 0}}));
    assert(!CanAddToInventory(inv, 1, (ItemStack){in, maxs + 1, {0, 0}}));
    assert(StacksMatch((ItemStack){in, 1, {0, 0}}, (ItemStack){in, 5, {0, 0}}));
    assert(
        !StacksMatch((ItemStack){in, 1, {0, 0}}, (ItemStack){out, 1, {0, 0}}));
    assert(AddToInventory(inv, 4, (ItemStack){in, maxs + 36, {0, 0}}));
    assert(inv[0].count == maxs && inv[1].count == 36);
    assert(AddToInventory(inv, 4, (ItemStack){in, maxs - 36 + 2, {0, 0}}));
    assert(inv[1].count == maxs && inv[2].count == 2);
    ItemStack rest = (ItemStack){in, maxs + 3, {0, 0}};
    InvTransferInto(inv, 4, &rest);
    assert(rest.count == 0);
    assert(inv[2].count == maxs && inv[3].count == 5);
  }

  {
    GuiScreen screen;
    GuiScreen_Init(&screen, 10, 10, 800, 600, "Test");
    BuildInventoryScreen(&game, &screen);
    assert(screen.slotCount >= 9 + INV_SLOTS);
    int idx = -1;
    Vector2 inside = {screen.slots[0].rect.x + 1.0f,
                      screen.slots[0].rect.y + 1.0f};
    GuiSlot *sl = Gui_HitTest(&screen, inside, &idx);
    assert(sl == &screen.slots[0] && idx == 0);
    assert(Gui_HitTest(&screen, (Vector2){-100, -100}, NULL) == NULL);
    for (int i = 0; i < screen.slotCount; i++)
      assert(screen.slots[i].rect.width > 0 && screen.slots[i].rect.height > 0);
    GuiScreen_Free(&screen);

    GuiScreen_Init(&screen, 10, 10, 800, 600, "Bookmarks");
    BuildBookmarkListScreen(&game, &screen);
    assert(screen.slotCount >= 0);
    GuiScreen_Free(&screen);
  }

  {
    const Recipe *r = Recipes_Get(Recipes_Count() - 1);
    assert(r != NULL);
    char missing[256];
    assert(!RecipeView_CanFill(&game, r, missing, sizeof(missing)));
    assert(strstr(missing, "Missing:") != NULL);
    GiveMain(in, 2);
    assert(RecipeView_CanFill(&game, r, missing, sizeof(missing)));
    assert(missing[0] == '\0');
    assert(RecipeView_FillBack(&game, r, false, missing, sizeof(missing)));
  }

  printf("ok\n");
  return 0;
}
