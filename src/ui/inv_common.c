#include "inv_internal.h"

uint64_t ItemMaxStack(ItemId id) { return (uint64_t)ItemStack_Max(id); }

FluidId SlotFluid(GuiSlot *sl) {
  FluidStack fs = {0, 0};
  return GuiSlot_Fluid(sl, &fs, NULL) ? fs.id : FLUID_NONE;
}

bool StacksMatch(ItemStack a, ItemStack b) {
  return a.id == b.id && a.fluid.id == b.fluid.id &&
         a.fluid.amount == b.fluid.amount && a.instanceId == b.instanceId;
}

bool CanAddToInventory(const ItemStack *inv, int n, ItemStack item) {
  uint64_t room = 0, maxs = ItemMaxStack(item.id), count = item.count;
  for (int i = 0; i < n; i++) {
    if (inv[i].count == 0)
      room += maxs;
    else if (StacksMatch(inv[i], item) && inv[i].count < maxs)
      room += maxs - inv[i].count;
    if (room >= count)
      return true;
  }
  return room >= count;
}

void InvTransferInto(ItemStack *inv, int n, ItemStack *item) {
  if (item == NULL || item->count == 0 || item->id == ITEM_NONE)
    return;
  uint64_t maxs = ItemMaxStack(item->id);
  for (int i = 0; i < n && item->count > 0; i++) {
    ItemStack *dst = &inv[i];
    if (ItemStack_IsEmpty(dst) || !StacksMatch(*dst, *item) ||
        dst->count >= maxs)
      continue;
    uint64_t take =
        maxs - dst->count < item->count ? maxs - dst->count : item->count;
    if (!ItemStack_CanMerge(dst, item->id, take))
      continue;
    dst->count += take;
    item->count -= take;
  }
  for (int i = 0; i < n && item->count > 0; i++) {
    ItemStack *dst = &inv[i];
    if (!ItemStack_IsEmpty(dst))
      continue;
    uint64_t place = maxs < item->count ? maxs : item->count;
    *dst = *item;
    dst->count = place;
    item->count -= place;
  }
}

bool AddToInventory(ItemStack *inv, int n, ItemStack item) {
  uint64_t maxs = ItemMaxStack(item.id), count = item.count;
  for (int i = 0; i < n; i++) {
    if (StacksMatch(inv[i], item) && inv[i].count < maxs) {
      uint64_t move = maxs - inv[i].count < count ? maxs - inv[i].count : count;
      inv[i].count += move;
      count -= move;
      if (count == 0)
        return true;
    }
  }
  for (int i = 0; i < n && count > 0; i++) {
    if (inv[i].count == 0) {
      uint64_t place = maxs < count ? maxs : count;
      inv[i] = item;
      inv[i].count = place;
      count -= place;
    }
  }
  return count == 0;
}

static void MoveRaw(ItemStack *src, ItemStack *dst, int n) {
  if (src == NULL || src->count == 0)
    return;
  uint64_t maxs = ItemMaxStack(src->id);
  for (int i = 0; i < n; i++) {
    if (&dst[i] == src || dst[i].count == 0 || !StacksMatch(dst[i], *src) ||
        dst[i].count >= maxs)
      continue;
    uint64_t move =
        maxs - dst[i].count < src->count ? maxs - dst[i].count : src->count;
    dst[i].count += move;
    src->count -= move;
    if (src->count == 0) {
      *src = (ItemStack){0, 0, {0, 0}};
      return;
    }
  }
  for (int i = 0; i < n; i++) {
    if (&dst[i] == src || dst[i].count != 0)
      continue;
    dst[i] = *src;
    *src = (ItemStack){0, 0, {0, 0}};
    return;
  }
}

void QuickMove(GameState *game, GuiSlot *sl, GuiScreen *screen) {
  ItemStack ss = Gui_GetSlotStack(sl);
  if (ss.count == 0)
    return;
  if (!game->guiOpen && sl->stack >= game->craftInv &&
      sl->stack < game->craftInv + 9) {
    MoveRaw(sl->stack, game->mainInv, INV_SLOTS);
    return;
  }
  if (sl->index >= 0 && sl->index < INV_SLOTS &&
      sl->stack == &game->mainInv[sl->index]) {
    if (game->guiOpen) {
      Gui_MoveStackInto(sl, screen->slots, screen->slotCount, sl);
      ss = Gui_GetSlotStack(sl);
      if (ss.count == 0)
        return;
    }
    ItemStack *raw = sl->stack;
    if (sl->index >= MAIN_INV_SLOTS)
      MoveRaw(raw, game->mainInv, MAIN_INV_SLOTS);
    else
      MoveRaw(raw, game->mainInv + MAIN_INV_SLOTS, HOTBAR_SLOTS);
    return;
  }
  Gui_MoveStackInto(sl, screen->slots, screen->slotCount, sl);
}

void UpdateCraftingOutput(GuiScreen *screen, GameState *game) {
  if (game->guiOpen)
    return;
  for (int i = 0; i < screen->slotCount; i++) {
    GuiSlot *cs = &screen->slots[i];
    if ((cs->flags & GUI_SLOT_FLAG_GHOST) &&
        (cs->flags & GUI_SLOT_FLAG_OUTPUT)) {
      const Recipe *r =
          Recipes_Match(RECIPE_MACHINE_CRAFTING_TABLE, game->craftInv, 9);
      cs->ghost = (ItemStack){0};
      if (r != NULL)
        Ingredient_ToStack(Recipe_Output(r), &cs->ghost);
      cs->stack = (cs->ghost.count > 0) ? &cs->ghost : NULL;
    }
  }
}

