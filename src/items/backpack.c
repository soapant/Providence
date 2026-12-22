#include "items.h"
#include "game.h"
#include "input.h"
#include "gui.h"
#include "module_init.h"
#include "recipes.h"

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
  return Gui_OpenItemContainer(game, "Backpack", slots, BACKPACK_SLOT_COUNT,
                               BACKPACK_COLS, BACKPACK_SCREEN_KIND);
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

static void BackpackInit(void) {
  InputAction action =
      Input_RegisterAction("world.backpack", "Backpack", "World",
                           INPUT_CTX_WORLD | INPUT_CTX_INVENTORY,
                           Input_KeyFromName("B"), 0);
  if (action != INPUT_ACTION_INVALID)
    Input_RegisterKeybind(action, KEYBIND_CTX_WORLD | KEYBIND_CTX_INVENTORY,
                          BackpackKeybind, NULL);
  ItemInstance_RegisterKind(&backpackKind);
  Item_RegisterUseRuleKind("backpack", BackpackUse);
  static ItemDef def = {
      .name = "Backpack",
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
