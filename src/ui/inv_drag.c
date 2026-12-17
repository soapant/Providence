#include "inv_internal.h"

bool LmbDragSlotReal(GuiSlot *sl) {
  if (sl == NULL || sl->onClick != NULL)
    return false;
  unsigned bad = GUI_SLOT_FLAG_GHOST | GUI_SLOT_FLAG_ITEM_LIST |
                 GUI_SLOT_FLAG_FLUID_LIST | GUI_SLOT_FLAG_FLUID_TANK |
                 GUI_SLOT_FLAG_TAKE_ONLY | GUI_SLOT_FLAG_INFO;
  if (sl->flags & bad)
    return false;
  if (sl->worldBound)
    return sl->world != NULL;
  return sl->stack != NULL;
}

static bool LmbDragAccepts(GuiSlot *sl, ItemId id) {
  if (sl->worldBound && sl->world != NULL) {
    BlockId bid =
        (BlockId)World_GetBlock(sl->world, sl->wx, sl->wy, sl->wz);
    const MachineDef *md = Block_GetMachineDef(bid);
    if (md != NULL)
      return Machine_SlotAccept(md, sl->wslot, id, 1);
    return true;
  }
  return sl->acceptTag == NULL || Item_HasTag(id, sl->acceptTag);
}

bool LmbDragSlotEligible(GuiSlot *sl, ItemStack cursor) {
  if (!LmbDragSlotReal(sl) || cursor.count == 0)
    return false;
  ItemStack cur = Gui_GetSlotStack(sl);
  if (cur.count == 0)
    return LmbDragAccepts(sl, cursor.id);
  return StacksMatch(cur, cursor) && cur.count < ItemMaxStack(cursor.id);
}

void LmbDragClear(void) {
  lmbDragCount = 0;
  lmbDragPendingClick = false;
}

void LmbDragCapture(GuiSlot *sl) {
  if (sl == NULL || lmbDragCount >= 128)
    return;
  LmbDragRef ref = {0};
  ref.worldBound = sl->worldBound && sl->world != NULL;
  if (ref.worldBound) {
    ref.world = sl->world;
    ref.wx = sl->wx;
    ref.wy = sl->wy;
    ref.wz = sl->wz;
    ref.wslot = sl->wslot;
  } else {
    ref.stack = sl->stack;
  }
  for (int i = 0; i < lmbDragCount; i++) {
    LmbDragRef *o = &lmbDragRefs[i];
    if (o->worldBound == ref.worldBound &&
        (ref.worldBound
             ? (o->world == ref.world && o->wx == ref.wx && o->wy == ref.wy &&
                o->wz == ref.wz && o->wslot == ref.wslot)
             : (o->stack != NULL && o->stack == ref.stack)))
      return;
  }
  lmbDragRefs[lmbDragCount++] = ref;
}

void LmbDragStart(GameState *game, GuiSlot *sl, bool pendingClick) {
  LmbDragClear();
  LmbDragCapture(sl);
  lmbDragPendingClick = pendingClick;
  game->dragBtn = 1;
  game->dragCount = 0;
  game->dragOrigin = NULL;
}

static GuiSlot *LmbDragFindSlot(GuiScreen **screens, int nScreens,
                                LmbDragRef *ref, GuiScreen **outScreen) {
  for (int s = 0; s < nScreens; s++) {
    GuiScreen *sc = screens[s];
    if (sc == NULL)
      continue;
    for (int i = 0; i < sc->slotCount; i++) {
      GuiSlot *sl = &sc->slots[i];
      if (ref->worldBound) {
        if (sl->worldBound && sl->world == ref->world && sl->wx == ref->wx &&
            sl->wy == ref->wy && sl->wz == ref->wz &&
            sl->wslot == ref->wslot) {
          if (outScreen)
            *outScreen = sc;
          return sl;
        }
      } else if (!sl->worldBound && sl->stack != NULL &&
                 sl->stack == ref->stack) {
        if (outScreen)
          *outScreen = sc;
        return sl;
      }
    }
  }
  return NULL;
}

static ItemStack LmbDragReadRef(LmbDragRef *ref, GuiSlot *sl) {
  if (sl != NULL)
    return Gui_GetSlotStack(sl);
  if (ref->worldBound) {
    ItemStack out = {0, 0};
    World_BlockStateGetSlot(ref->world, ref->wx, ref->wy, ref->wz, ref->wslot,
                            &out);
    return out;
  }
  return ref->stack != NULL ? *ref->stack : (ItemStack){0, 0};
}

static void LmbDragWriteRef(LmbDragRef *ref, GuiSlot *sl, ItemStack st) {
  if (ref->worldBound) {
    if (sl != NULL && sl->world != NULL)
      World_BlockStateSetSlot(sl->world, sl->wx, sl->wy, sl->wz, sl->wslot,
                              st);
    else if (ref->world != NULL)
      World_BlockStateSetSlot(ref->world, ref->wx, ref->wy, ref->wz,
                              ref->wslot, st);
    return;
  }
  if (sl != NULL && sl->stack != NULL)
    *sl->stack = st;
  else if (ref->stack != NULL)
    *ref->stack = st;
}

void LmbDragFinish(GameState *game, GuiScreen **screens, int nScreens) {
  bool pending = lmbDragPendingClick;
  int count = lmbDragCount;
  LmbDragRef refs[128];
  memcpy(refs, lmbDragRefs, sizeof(refs));
  LmbDragClear();
  game->dragBtn = 0;
  game->dragCount = 0;
  game->dragOrigin = NULL;
  if (count == 0 || game->cursorStack.count == 0)
    return;
  if (pending && count == 1) {
    GuiScreen *scr = NULL;
    GuiSlot *slot = LmbDragFindSlot(screens, nScreens, &refs[0], &scr);
    if (slot != NULL)
      GuiSlot_Click(slot, &game->cursorStack, GUI_MOUSE_LEFT, scr);
    return;
  }
  if (!pending && count < 2)
    return;
  GuiSlot *slots[128];
  int m = 0;
  for (int i = 0; i < count; i++) {
    GuiSlot *slot = LmbDragFindSlot(screens, nScreens, &refs[i], NULL);
    if (slot != NULL && !LmbDragSlotEligible(slot, game->cursorStack))
      continue;
    if (slot == NULL) {
      ItemStack cur = LmbDragReadRef(&refs[i], NULL);
      bool ok = cur.count == 0 ||
                (StacksMatch(cur, game->cursorStack) &&
                 cur.count < ItemMaxStack(game->cursorStack.id));
      if (!ok)
        continue;
    }
    slots[m++] = slot;
    /* keep refs aligned: compact refs in place */
    if (m - 1 != i)
      refs[m - 1] = refs[i];
  }
  count = m;
  uint64_t maxs = ItemMaxStack(game->cursorStack.id);
  uint64_t remaining = game->cursorStack.count;
  while (remaining > 0) {
    uint64_t rooms[128];
    int roomCount = 0;
    for (int j = 0; j < count; j++) {
      ItemStack cur = LmbDragReadRef(&refs[j], slots[j]);
      uint64_t room = 0;
      if (cur.count == 0)
        room = maxs;
      else if (StacksMatch(cur, game->cursorStack) && cur.count < maxs)
        room = maxs - cur.count;
      rooms[j] = room;
      if (room > 0)
        roomCount++;
    }
    if (roomCount == 0)
      break;
    uint64_t base = remaining / (uint64_t)roomCount;
    uint64_t rem = remaining % (uint64_t)roomCount;
    uint64_t seenRoom = 0, placed = 0;
    for (int j = 0; j < count && remaining > 0; j++) {
      if (rooms[j] == 0)
        continue;
      uint64_t want = base + (seenRoom < rem ? 1 : 0);
      seenRoom++;
      uint64_t give = want < rooms[j] ? want : rooms[j];
      if (give > remaining)
        give = remaining;
      if (give == 0)
        continue;
      ItemStack cur = LmbDragReadRef(&refs[j], slots[j]);
      ItemStack ns = cur.count == 0 ? game->cursorStack : cur;
      ns.count = cur.count + give;
      LmbDragWriteRef(&refs[j], slots[j], ns);
      remaining -= give;
      placed += give;
    }
    if (placed == 0)
      break;
  }
  if (remaining == 0)
    ItemStack_Clear(&game->cursorStack);
  else
    game->cursorStack.count = remaining;
}

