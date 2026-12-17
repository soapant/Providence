#include "inv_internal.h"

static int UiSortCompare(const ItemStack *a, const ItemStack *b) {
  bool ea = ItemStack_IsEmpty(a);
  bool eb = ItemStack_IsEmpty(b);
  if (ea != eb)
    return ea ? 1 : -1;
  if (ea)
    return 0;
  const Item *ia = Item_Get(a->id);
  const Item *ib = Item_Get(b->id);
  const char *na = ia != NULL && ia->displayName != NULL ? ia->displayName
                                                         : (ia ? ia->name : "");
  const char *nb = ib != NULL && ib->displayName != NULL ? ib->displayName
                                                         : (ib ? ib->name : "");
  int c = strcasecmp(na, nb);
  if (c != 0)
    return c;
  if (a->id != b->id)
    return a->id < b->id ? -1 : 1;
  if (a->fluid.id != b->fluid.id)
    return a->fluid.id < b->fluid.id ? -1 : 1;
  if (a->fluid.amount != b->fluid.amount)
    return a->fluid.amount > b->fluid.amount ? -1 : 1;
  return 0;
}

static void UiMergeStacks(ItemStack *stacks, int n) {
  for (int i = 0; i < n; i++) {
    if (stacks[i].count == 0 || stacks[i].id == ITEM_NONE)
      continue;
    uint64_t maxs = ItemMaxStack(stacks[i].id);
    for (int j = i + 1; j < n && stacks[i].count < maxs; j++) {
      if (stacks[j].count == 0 || stacks[j].id != stacks[i].id)
        continue;
      uint64_t space = maxs - stacks[i].count;
      uint64_t take = stacks[j].count < space ? stacks[j].count : space;
      if (take == 0 || !ItemStack_CanMerge(&stacks[i], stacks[j].id, take))
        continue;
      stacks[i].count += take;
      stacks[j].count -= take;
      if (stacks[j].count == 0)
        stacks[j] = (ItemStack){0};
    }
  }
}

static void UiSortStacks(ItemStack *stacks, int n) {
  UiMergeStacks(stacks, n);
  for (int i = 1; i < n; i++) {
    ItemStack key = stacks[i];
    int j = i - 1;
    while (j >= 0 && UiSortCompare(&stacks[j], &key) > 0) {
      stacks[j + 1] = stacks[j];
      j--;
    }
    stacks[j + 1] = key;
  }
}

static void UiSortBoundContainer(GameState *game) {
  if (!game->guiOpen || game->gui.boundWorld == NULL)
    return;
  World *world = game->gui.boundWorld;
  int bx = game->gui.boundX, by = game->gui.boundY, bz = game->gui.boundZ;
  int mi = game->gui.machineIndex;
  if (mi < 0) {
    BlockType *bt = Block_GetType((BlockId)World_GetBlock(world, bx, by, bz));
    if (bt == NULL || bt->machineIndex < 0)
      return;
    mi = bt->machineIndex;
  }
  const MachineDef *def = Machine_Get(mi);
  if (def == NULL || def->slots == NULL)
    return;
  const MachineSlotRole roles[2] = {MACHINE_SLOT_INPUT, MACHINE_SLOT_OUTPUT};
  for (int r = 0; r < 2; r++) {
    int idxs[128];
    ItemStack stacks[128];
    int n = 0;
    for (int i = 0; i < def->slotCount && n < 128; i++)
      if (def->slots[i].role == roles[r])
        idxs[n++] = i;
    if (n < 2)
      continue;
    for (int k = 0; k < n; k++)
      if (!World_BlockStateGetSlot(world, bx, by, bz, idxs[k], &stacks[k]))
        stacks[k] = (ItemStack){0};
    UiSortStacks(stacks, n);
    for (int k = 0; k < n; k++)
      World_BlockStateSetSlot(world, bx, by, bz, idxs[k], stacks[k]);
  }
}

static void UiSortScreenContainer(GameState *game) {
  if (!game->guiOpen || game->gui.boundWorld != NULL)
    return;
  GuiScreen *scr = &game->gui;
  ItemStack *ptrs[128];
  int n = 0;
  for (int i = 0; i < scr->slotCount && n < 128; i++) {
    GuiSlot *s = &scr->slots[i];
    if ((s->flags & GUI_SLOT_FLAG_CONTAINER) == 0 || s->worldBound ||
        s->stack == NULL ||
        (s->flags & (GUI_SLOT_FLAG_GHOST | GUI_SLOT_FLAG_TAKE_ONLY |
                     GUI_SLOT_FLAG_ITEM_LIST | GUI_SLOT_FLAG_FLUID_TANK)))
      continue;
    ptrs[n++] = s->stack;
  }
  if (n < 2)
    return;
  ItemStack vals[128];
  for (int k = 0; k < n; k++)
    vals[k] = *ptrs[k];
  UiSortStacks(vals, n);
  for (int k = 0; k < n; k++)
    *ptrs[k] = vals[k];
}

void Ui_SortInventories(GameState *game) {
  if (game == NULL)
    return;
  if (game->guiOpen && game->gui.boundWorld != NULL)
    UiSortBoundContainer(game);
  else if (game->guiOpen && game->gui.detached)
    UiSortScreenContainer(game);
  else
    UiSortStacks(game->mainInv, MAIN_INV_SLOTS);
}

void UiSortForSlot(GameState *game, GuiSlot *slot) {
  if (slot != NULL && slot->stack != NULL && !slot->worldBound &&
      slot->stack >= &game->mainInv[0] &&
      slot->stack < &game->mainInv[INV_SLOTS]) {
    UiSortStacks(game->mainInv, MAIN_INV_SLOTS);
    return;
  }
  if (slot != NULL && slot->worldBound) {
    UiSortBoundContainer(game);
    return;
  }
  if (slot != NULL && !slot->worldBound && slot->stack != NULL &&
      (slot->flags & GUI_SLOT_FLAG_CONTAINER) != 0) {
    UiSortScreenContainer(game);
    return;
  }
  Ui_SortInventories(game);
}
