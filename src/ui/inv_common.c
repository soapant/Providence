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
  U128 room = 0;
  uint64_t maxs = ItemMaxStack(item.id);
  U128 count = item.count;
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
    U128 take =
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
    U128 place = maxs < item->count ? maxs : item->count;
    *dst = *item;
    dst->count = place;
    item->count -= place;
  }
}

static void ReturnFluidCellItems(GameState *game, ItemId id, uint64_t count) {
  if (game == NULL || id == ITEM_NONE || count == 0)
    return;
  ItemStack back = {id, (U128)count, {FLUID_NONE, 0}};
  Inv_Add(game->mainInv, INV_SLOTS, back);
  if (back.count > 0)
    World_SpawnDrop(&game->world, game->player.camera.position, id,
                    U128_ToInt(back.count));
}

bool InvFluidCellClick(GameState *game, GuiSlot *sl, bool leftPressed,
                       bool rightPressed) {
  bool result = false;
  ItemStack *held = NULL;
  FluidStack fs = {0};
  if (game == NULL || sl == NULL)
    goto done;
  if ((sl->flags & (GUI_SLOT_FLAG_FLUID_LIST | GUI_SLOT_FLAG_FLUID_TANK)) == 0)
    goto done;
  held = &game->cursorStack;
  if (ItemStack_IsEmpty(held)) {
    held = Game_HeldStack(game);
    if (held == NULL || ItemStack_IsEmpty(held))
      goto done;
  }
  Item *cellItem = Item_Get(held->id);
  if (cellItem == NULL || cellItem->fluidCapacity == 0)
    goto done;
  GuiSlot_Fluid(sl, &fs, NULL);
  if (rightPressed && fs.id != FLUID_NONE &&
      (held->fluid.id == FLUID_NONE || held->fluid.id == fs.id)) {
    if (held->count > 1 && held->fluid.amount != 0)
      goto done;
    uint32_t space = cellItem->fluidCapacity > held->fluid.amount
                         ? cellItem->fluidCapacity - held->fluid.amount
                         : 0;
    uint32_t move = space;
    FluidCapability fc = {0};
    bool boundTank =
        (sl->flags & GUI_SLOT_FLAG_FLUID_TANK) && sl->world != NULL;
    if (boundTank) {
      if (!World_GetFluidCapability(sl->world, sl->wx, sl->wy, sl->wz, &fc))
        goto done;
      move = FluidCap_Remove(&fc, sl->fluidTank, fs.id, move);
    } else if (((sl->flags & GUI_SLOT_FLAG_FLUID_TANK) != 0) &&
               fs.amount < move) {
      move = fs.amount;
    }
    if (move == 0)
      goto done;
    if (held->count > 1) {
      ItemStack one = *held;
      one.count = 1;
      one.fluid.id = fs.id;
      one.fluid.amount = move;
      if (!CanAddToInventory(game->mainInv, INV_SLOTS, one)) {
        if (boundTank)
          FluidCap_Add(&fc, sl->fluidTank, fs.id, move);
        goto done;
      }
      Inv_Add(game->mainInv, INV_SLOTS, one);
      held->count--;
    } else {
      held->fluid.id = fs.id;
      held->fluid.amount += move;
    }
    result = true;
    goto done;
  }
  if (leftPressed && (sl->flags & GUI_SLOT_FLAG_FLUID_TANK) &&
      sl->world != NULL &&
      (fs.id == FLUID_NONE || fs.id == held->fluid.id) &&
      held->fluid.id != FLUID_NONE && held->fluid.amount > 0) {
    FluidCapability fc = {0};
    if (World_GetFluidCapability(sl->world, sl->wx, sl->wy, sl->wz, &fc)) {
      uint64_t cells = U128_ToU64(held->count);
      uint32_t perCell = held->fluid.amount;
      uint64_t requested = (uint64_t)perCell * cells;
      if (cells != 0 && requested / cells != perCell)
        requested = UINT32_MAX;
      if (requested > UINT32_MAX)
        requested = UINT32_MAX;
      uint32_t moved =
          FluidCap_Add(&fc, sl->fluidTank, held->fluid.id, (uint32_t)requested);
      if (moved > 0 && perCell > 0) {
        uint64_t fullMoved = moved / perCell;
        uint32_t partialMoved = moved % perCell;
        ReturnFluidCellItems(game, held->id, fullMoved);
        if (partialMoved == 0) {
          uint64_t left = cells - fullMoved;
          if (left == 0) {
            held->count = 0;
            held->fluid = (FluidStack){FLUID_NONE, 0};
          } else {
            held->count = (U128)left;
            held->fluid.amount = perCell;
          }
        } else {
          uint64_t leftFull = cells - fullMoved - 1;
          if (leftFull > 0) {
            ItemStack full = {held->id, (U128)leftFull,
                              {held->fluid.id, perCell}};
            Inv_Add(game->mainInv, INV_SLOTS, full);
            if (full.count > 0) {
              uint64_t remainTotal =
                  (uint64_t)(perCell - partialMoved) +
                  U128_ToU64(full.count) * (uint64_t)perCell;
              uint64_t remainCells = 1 + U128_ToU64(full.count);
              held->count = (U128)remainCells;
              held->fluid.amount = (uint32_t)(remainTotal / remainCells);
              result = true;
              goto done;
            }
          }
          held->count = 1;
          held->fluid.amount = perCell - partialMoved;
        }
        result = true;
      }
    }
  }
done:
  return result;
}

static void MoveRaw(ItemStack *src, ItemStack *dst, int n) {
  if (src == NULL || src->count == 0)
    return;
  uint64_t maxs = ItemMaxStack(src->id);
  for (int i = 0; i < n; i++) {
    if (&dst[i] == src || dst[i].count == 0 || !StacksMatch(dst[i], *src) ||
        dst[i].count >= maxs)
      continue;
    U128 move =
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
