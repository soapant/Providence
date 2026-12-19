#include "items.h"
#include "game.h"
#include "gui.h"
#include "module_init.h"
#include "recipes.h"
#include <stddef.h>
#include <string.h>

#define BACKPACK_SLOT_COUNT 54
#define BACKPACK_COLS 9
#define BACKPACK_SCREEN_KIND 100

static const ItemInstanceKind backpackKind = {
    .name = "backpack",
    .payloadSize = sizeof(ItemStack) * BACKPACK_SLOT_COUNT,
    .stackCount = BACKPACK_SLOT_COUNT,
};

static ItemId BackpackId(void) {
  static ItemId id = ITEM_NONE;
  if (id == ITEM_NONE)
    id = Item_FromName("Backpack");
  return id;
}

static bool Backpack_TryOpen(GameState *game, ItemStack *stack) {
  if (game == NULL || stack == NULL || stack->id == ITEM_NONE ||
      stack->id != BackpackId())
    return false;
  ItemStack *slots = ItemInstance_Get("backpack", stack);
  if (slots == NULL)
    return false;
  GuiLayout l = Gui_MakeLayout(game->w, game->h);
  int step = l.slotSize + l.pad;
  int rows = BACKPACK_SLOT_COUNT / BACKPACK_COLS;
  l.panelH =
      l.pad + 20 + rows * step + 8 + (MAIN_INV_SLOTS / 9 + 1) * step + l.pad;
  l.panelY = (game->h - l.panelH) / 2;
  if (l.panelY < 4)
    l.panelY = 4;
  l.contentY = l.panelY + l.pad + 20;
  l.mainY = l.contentY + rows * step + 8;
  GuiScreen_Clear(&game->gui);
  GuiScreen_Init(&game->gui, l.panelX, l.panelY, l.panelW, l.panelH,
                 "Backpack");
  game->gui.screenKind = BACKPACK_SCREEN_KIND;
  game->gui.detached = true;
  game->gui.contentY = l.contentY;
  game->gui.mainY = l.mainY;
  game->gui.showItemList = true;
  Rectangle viewport = {(float)l.contentX, (float)l.contentY,
                        (float)(l.panelW - l.pad * 2),
                        (float)(l.mainY - l.contentY)};
  Gui_BeginScrollArea(&game->gui, viewport);
  for (int i = 0; i < BACKPACK_SLOT_COUNT; i++) {
    Rectangle rect = {(float)(viewport.x + (i % BACKPACK_COLS) * step),
                      (float)(viewport.y + (i / BACKPACK_COLS) * step),
                      (float)l.slotSize, (float)l.slotSize};
    Gui_AddSlotEx(&game->gui, rect, &slots[i], GUI_SLOT_FLAG_CONTAINER, i,
                  NULL);
  }
  Gui_EndScrollArea(&game->gui);
  Gui_AppendInventory(&game->gui, game->mainInv, INV_SLOTS, l.mainX, l.mainY,
                      l.slotSize, l.pad);
  game->guiOpen = true;
  game->invOpen = true;
  Game_EnterGuiMode(game);
  return true;
}

static bool BackpackIsOpen(GameState *game) {
  return game->guiOpen && game->gui.detached &&
         game->gui.screenKind == BACKPACK_SCREEN_KIND;
}

static bool BackpackKeybind(GameState *game, void *user) {
  (void)user;
  if (BackpackIsOpen(game)) {
    GuiScreen_Clear(&game->gui);
    game->guiOpen = false;
    game->invOpen = false;
    Game_LeaveGuiMode(game);
    return true;
  }
  ItemId bid = BackpackId();
  ItemStack *stack = Game_FindInventoryStack(game, bid);
  if (stack == NULL && game->cursorStack.id == bid)
    stack = &game->cursorStack;
  if (stack == NULL) {
    for (int i = 0; i < 9; i++)
      if (game->craftInv[i].id == bid) {
        stack = &game->craftInv[i];
        break;
      }
  }
  return stack != NULL && Backpack_TryOpen(game, stack);
}

static bool BackpackUse(Item *item, ItemStack *stack, GameState *game,
                        int button, bool holding) {
  (void)item;
  (void)holding;
  return button == ITEM_USE_RIGHT && Backpack_TryOpen(game, stack);
}

static bool BackpackUseRule(const Item *item) {
  return item != NULL && item->instanceKind != NULL &&
         strcmp(item->instanceKind, "backpack") == 0;
}

static void BackpackInit(void) {
  Input_RegisterKeybind(KEY_B, KEYBIND_CTX_WORLD | KEYBIND_CTX_INVENTORY,
                        BackpackKeybind, NULL);
  ItemInstance_RegisterKind(&backpackKind);
  Item_RegisterUseRule(BackpackUseRule, BackpackUse);
  static ItemDef def = {
      .name = "Backpack",
      .displayName = "Backpack",
      .icon = "assets/item/backpack.png",
      .maxStack = 1,
      .type = ITEM_TYPE_MATERIAL,
      .instanceKind = "backpack",
      .onUse = BackpackUse,
  };
  Item_Register(def);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, BackpackInit);

RECIPE_MODULE(BackpackRecipes, "crafting_table", VOLT_ULV) {
  recipe("8 Resin + 2 O Ring + 1 Steel Ring -> 1 Backpack");
}
