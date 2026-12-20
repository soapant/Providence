#include "gui.h"
#include "block.h"
#include "world.h"
#include "machines.h"
#include "fluids.h"
#include "game.h"
#include "capability.h"
#include <string.h>
#include <stdlib.h>
#include <math.h>

void GuiScreen_Init(GuiScreen *screen, int panelX, int panelY, int panelW,
                    int panelH, const char *title) {
  memset(screen, 0, sizeof(*screen));
  screen->machineIndex = -1;
  screen->panelX = panelX;
  screen->panelY = panelY;
  screen->panelW = panelW;
  screen->panelH = panelH;
  if (title != NULL) {
    strncpy(screen->title, title, GUI_TITLE_MAX - 1);
    screen->title[GUI_TITLE_MAX - 1] = 0;
  }
}

void GuiScreen_BindWorld(GuiScreen *screen, struct World *world, int x, int y,
                         int z) {
  if (!screen)
    return;
  screen->boundWorld = world;
  screen->boundX = x;
  screen->boundY = y;
  screen->boundZ = z;
  screen->bound = world != NULL;
}

void GuiScreen_Clear(GuiScreen *screen) { screen->slotCount = 0; }

void GuiScreen_Free(GuiScreen *screen) {
  free(screen->slots);
  if (!screen->itemListBorrowed) {
    free(screen->itemList);
    free(screen->itemListKind);
  }
  screen->slots = NULL;
  screen->itemList = NULL;
  screen->itemListKind = NULL;
  screen->itemListBorrowed = false;
  screen->itemListCap = 0;
  screen->slotCount = 0;
  screen->slotCap = 0;
}

int Gui_AddSlot(GuiScreen *screen, Rectangle rect, ItemStack *stack,
                unsigned flags, int index) {
  return Gui_AddSlotEx(screen, rect, stack, flags, index, NULL);
}

int Gui_AddSlotEx(GuiScreen *screen, Rectangle rect, ItemStack *stack,
                  unsigned flags, int index, const char *acceptTag) {
  if (screen->slotCount == screen->slotCap) {
    int nc = screen->slotCap == 0 ? 32 : screen->slotCap * 2;
    GuiSlot *ns = realloc(screen->slots, (size_t)nc * sizeof(GuiSlot));
    if (ns == NULL)
      return -1;
    screen->slots = ns;
    screen->slotCap = nc;
  }
  GuiSlot *s = &screen->slots[screen->slotCount];
  memset(s, 0, sizeof(*s));
  s->rect = rect;
  s->stack = stack;
  s->flags = flags;
  s->index = index;
  s->listEntry = -1;
  s->acceptTag = acceptTag;
  if (screen->scrollBuilding) {
    s->scrolled = true;
    int bottom = (int)(rect.y + rect.height - screen->scrollRect.y);
    if (bottom > screen->scrollContentH)
      screen->scrollContentH = bottom;
  }
  return screen->slotCount++;
}

void Gui_BeginScrollArea(GuiScreen *screen, Rectangle viewport) {
  if (screen == NULL)
    return;
  screen->hasScrollArea = true;
  screen->scrollBuilding = true;
  screen->scrollRect = viewport;
  screen->scrollY = 0;
  screen->scrollMax = 0;
  screen->scrollContentH = 0;
}

void Gui_EndScrollArea(GuiScreen *screen) {
  if (screen == NULL)
    return;
  screen->scrollBuilding = false;
  int visibleH = (int)screen->scrollRect.height;
  screen->scrollMax =
      screen->scrollContentH > visibleH ? screen->scrollContentH - visibleH : 0;
  if (screen->scrollY > screen->scrollMax)
    screen->scrollY = screen->scrollMax;
}

void Gui_UpdateScroll(GuiScreen *screen, Vector2 mouse) {
  if (screen == NULL || !screen->hasScrollArea)
    return;
  if (screen->scrollMax <= 0) {
    screen->scrollY = 0;
    return;
  }
  if (!CheckCollisionPointRec(mouse, screen->scrollRect))
    return;
  if (IsKeyDown(KEY_LEFT_ALT) || IsKeyDown(KEY_RIGHT_ALT))
    return;
  float wheel = GetMouseWheelMove();
  if (wheel == 0.0f)
    return;
  int step = GUI_SLOT_SIZE + GUI_SLOT_PAD;
  screen->scrollY -= (int)(wheel * (float)step);
  if (screen->scrollY < 0)
    screen->scrollY = 0;
  if (screen->scrollY > screen->scrollMax)
    screen->scrollY = screen->scrollMax;
}

ItemStack Gui_GetSlotStack(GuiSlot *slot) {
  if (slot == NULL)
    return (ItemStack){0, 0};
  if (slot->worldBound && slot->world != NULL) {
    ItemStack out = {0, 0};
    ItemCapability ic = {0};
    if (World_GetItemCapability(slot->world, slot->wx, slot->wy, slot->wz, &ic))
      ItemCap_Get(&ic, slot->wslot, &out);
    slot->worldCache = out;
    return out;
  }
  if (slot->stack != NULL)
    return *slot->stack;
  return (ItemStack){0, 0};
}

static void GuiSlotWrite(GuiSlot *slot, ItemStack st) {
  if (slot == NULL)
    return;
  if (slot->worldBound && slot->world != NULL) {
    ItemCapability ic = {0};
    if (World_GetItemCapability(slot->world, slot->wx, slot->wy, slot->wz, &ic))
      ItemCap_Set(&ic, slot->wslot, st);
    slot->worldCache = st;
    slot->stack = &slot->worldCache;
    return;
  }
  if (slot->stack != NULL)
    *slot->stack = st;
}

int Gui_AddFluidStorage(GuiScreen *screen, Rectangle rect, int tank,
                        uint32_t capacity) {
  int idx = Gui_AddSlotEx(screen, rect, NULL,
                          GUI_SLOT_FLAG_FLUID_TANK | GUI_SLOT_FLAG_NO_QUICK,
                          tank, NULL);
  if (idx >= 0 && screen->bound) {
    GuiSlot *sl = &screen->slots[idx];
    sl->world = screen->boundWorld;
    sl->wx = screen->boundX;
    sl->wy = screen->boundY;
    sl->wz = screen->boundZ;
    sl->fluidTank = tank;
    sl->fluidCapacity = capacity;
  } else if (idx >= 0) {
    screen->slots[idx].fluidTank = tank;
    screen->slots[idx].fluidCapacity = capacity;
  }
  return idx;
}

int Gui_AddSlotGrid(GuiScreen *screen, int x, int y, int cols, int rows,
                    int slotSize, int pad, ItemStack *base, unsigned flags,
                    int startIndex) {
  int first = -1;
  for (int r = 0; r < rows; r++) {
    for (int c = 0; c < cols; c++) {
      int i = r * cols + c;
      ItemStack *st = base != NULL ? &base[i] : NULL;
      int idx = Gui_AddSlot(screen,
                            (Rectangle){(float)(x + c * (slotSize + pad)),
                                        (float)(y + r * (slotSize + pad)),
                                        (float)slotSize, (float)slotSize},
                            st, flags, startIndex + i);
      if (first < 0)
        first = idx;
    }
  }
  return first;
}

int Gui_AppendInventory(GuiScreen *screen, ItemStack *mainInv, int count, int x,
                        int y, int slotSize, int pad) {
  int first = -1;
  int cols = 9;
  int rows = count / cols;
  int baseRows = rows > 3 ? rows - 1 : rows;
  for (int i = 0; i < count; i++) {
    int r = i / cols;
    int c = i % cols;
    float sy =
        (float)(y + r * (slotSize + pad) + (r >= baseRows ? slotSize / 2 : 0));
    int idx = Gui_AddSlot(screen,
                          (Rectangle){(float)(x + c * (slotSize + pad)), sy,
                                      (float)slotSize, (float)slotSize},
                          &mainInv[i], GUI_SLOT_FLAG_NONE, i);
    if (first < 0)
      first = idx;
  }
  return first;
}

GuiLayout Gui_MakeLayout(int screenW, int screenH) {
  GuiLayout l;
  l.slotSize = 64;
  l.pad = 4;
  int mainW = 9 * (l.slotSize + l.pad) + l.pad;
  l.panelW = mainW + l.pad * 2;
  l.panelH = 4 * (l.slotSize + l.pad) +
             (MAIN_INV_SLOTS / 9 + 1) * (l.slotSize + l.pad) + l.pad * 2 + 70;
  l.panelX = (screenW - l.panelW) / 2;
  l.panelY = (screenH - l.panelH) / 2 + 15;
  if (l.panelY < 4)
    l.panelY = 4;
  l.contentX = l.panelX + l.pad;
  l.contentY = l.panelY + l.pad + 20;
  l.mainX = l.panelX + l.pad;
  l.mainY = l.contentY + 3 * (l.slotSize + l.pad) + 32;
  return l;
}

Rectangle GuiSlotViewRect(const GuiScreen *screen, const GuiSlot *slot) {
  Rectangle r = slot->rect;
  if (slot->scrolled)
    r.y -= (float)screen->scrollY;
  return r;
}

bool GuiSlotHoverable(const GuiScreen *screen, const GuiSlot *slot,
                      Vector2 mouse) {
  if (!CheckCollisionPointRec(mouse, GuiSlotViewRect(screen, slot)))
    return false;
  if (slot->scrolled && !CheckCollisionPointRec(mouse, screen->scrollRect))
    return false;
  return true;
}

GuiSlot *Gui_HitTest(GuiScreen *screen, Vector2 mouse, int *outIndex) {
  for (int i = 0; i < screen->slotCount; i++) {
    if (GuiSlotHoverable(screen, &screen->slots[i], mouse)) {
      if (outIndex)
        *outIndex = i;
      return &screen->slots[i];
    }
  }
  return NULL;
}

static uint64_t MaxStack(ItemId id) { return (uint64_t)ItemStack_Max(id); }

static bool GuiSlotAccepts(const GuiSlot *slot, ItemId id, U128 count) {
  if (slot->worldBound && slot->world != NULL) {
    BlockId bid =
        (BlockId)World_GetBlock(slot->world, slot->wx, slot->wy, slot->wz);
    const MachineDef *m = Block_GetMachineDef(bid);
    if (m != NULL)
      return Machine_SlotAccept(m, slot->wslot, id, count);
  }
  return slot->acceptTag == NULL || Item_HasTag(id, slot->acceptTag);
}

void GuiSlot_Click(GuiSlot *slot, ItemStack *cursor, int button,
                   GuiScreen *screen) {
  if (slot == NULL)
    return;
  if (slot->onClick != NULL) {
    slot->onClick(slot, cursor, button, screen, slot->user);
    return;
  }

  ItemStack slotStackVal = Gui_GetSlotStack(slot);
  ItemStack *slotStack = &slotStackVal;
  if (slot->flags & GUI_SLOT_FLAG_GHOST)
    slotStack = (slot->ghost.count > 0) ? &slot->ghost : &slotStackVal;
  if ((slot->flags & GUI_SLOT_FLAG_GHOST) == 0 && !slot->worldBound &&
      slot->stack == NULL)
    return;

  if (slot->flags & GUI_SLOT_FLAG_FLUID_TANK)
    return;
  if (slot->flags & GUI_SLOT_FLAG_ITEM_LIST) {
    if (slot->flags & GUI_SLOT_FLAG_FLUID_LIST)
      return;
    if (slotStack->count == 0)
      return;
    uint64_t maxs = MaxStack(slotStack->id);
    if (button == GUI_MOUSE_RIGHT) {
      if (cursor->count == 0 ||
          (cursor->id == slotStack->id &&
           cursor->fluid.id == slotStack->fluid.id &&
           cursor->fluid.amount == slotStack->fluid.amount)) {
        if (cursor->id == 0) {
          *cursor = (ItemStack){
              slotStack->id, 0, {slotStack->fluid.id, slotStack->fluid.amount}};
          cursor->durability = slotStack->durability;
        }
        if (cursor->count < maxs)
          cursor->count++;
      }
    } else {
      bool shift = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
      uint64_t amount = shift ? maxs : 1;
      if (cursor->id == slotStack->id &&
          cursor->fluid.id == slotStack->fluid.id &&
          cursor->fluid.amount == slotStack->fluid.amount &&
          cursor->count < maxs) {
        cursor->count += amount;
        if (cursor->count > maxs)
          cursor->count = maxs;
      } else {
        *cursor = (ItemStack){
            slotStack->id, amount, {slotStack->fluid.id, slotStack->fluid.amount}};
        cursor->durability = slotStack->durability;
      }
    }
    return;
  }

  if (slot->flags & GUI_SLOT_FLAG_TAKE_ONLY) {
    if (slotStackVal.count == 0)
      return;
    bool changed = false;
    if (cursor->count == 0) {
      *cursor = slotStackVal;
      slotStackVal = (ItemStack){0, 0};
      changed = true;
    } else if (cursor->id == slotStackVal.id &&
               cursor->fluid.id == slotStackVal.fluid.id &&
               cursor->fluid.amount == slotStackVal.fluid.amount &&
               cursor->count + slotStackVal.count <=
                   MaxStack(slotStackVal.id)) {
      cursor->count += slotStackVal.count;
      slotStackVal = (ItemStack){0, 0, {0, 0}};
      changed = true;
    }
    if (changed)
      GuiSlotWrite(slot, slotStackVal);
    return;
  }

  ItemStack st = slotStackVal;
  ItemStack cur = *cursor;
  bool changed = false;
  if (button == GUI_MOUSE_RIGHT) {
    if (cur.count == 0 && st.count > 0) {
      U128 half = (st.count + 1) / 2;
      cur = st;
      cur.count = half;
      st.count -= half;
      if (st.count > 0 && cur.count > 0) {
        Item *splitIt = Item_Get(cur.id);
        if (splitIt != NULL && splitIt->instanceKind != NULL)
          cur.instanceId = 0;
      }
      if (st.count == 0)
        st = (ItemStack){0, 0, {0, 0}};
      changed = true;
    } else if (cur.count > 0 &&
               (st.count == 0 ||
                (st.id == cur.id && st.fluid.id == cur.fluid.id &&
                 st.fluid.amount == cur.fluid.amount)) &&
               (st.count > 0 || GuiSlotAccepts(slot, cur.id, 1))) {
      uint64_t maxs = MaxStack(cur.id);
      if (st.count == 0) {
        st = (ItemStack){cur.id, 0, {cur.fluid.id, cur.fluid.amount}};
      }
      if (st.count < maxs) {
        st.count++;
        cur.count--;
        if (cur.count == 0)
          cur = (ItemStack){0, 0, {0, 0}};
        changed = true;
      }
    }
  } else {
    if (cur.count == 0) {
      cur = st;
      st = (ItemStack){0, 0};
      changed = true;
    } else if (st.count == 0) {
      if (GuiSlotAccepts(slot, cur.id, cur.count)) {
        st = cur;
        cur = (ItemStack){0};
        changed = true;
      }
    } else if (st.id == cur.id && st.fluid.id == cur.fluid.id &&
               st.fluid.amount == cur.fluid.amount) {
      uint64_t maxs = MaxStack(st.id);
      U128 space = st.count < maxs ? (U128)maxs - st.count : 0;
      U128 move = cur.count < space ? cur.count : space;
      if (move > 0) {
        st.count += move;
        cur.count -= move;
        if (cur.count == 0)
          cur = (ItemStack){0, 0, {0, 0}};
        changed = true;
      }
    } else if (GuiSlotAccepts(slot, cur.id, cur.count)) {
      ItemStack tmp = st;
      st = cur;
      cur = tmp;
      changed = true;
    }
  }
  if (changed) {
    GuiSlotWrite(slot, st);
    *cursor = cur;
  }
}

void Gui_MoveStackInto(GuiSlot *srcSlot, GuiSlot *slots, int n, GuiSlot *skip) {
  if (srcSlot == NULL || slots == NULL)
    return;
  ItemStack src = Gui_GetSlotStack(srcSlot);
  if (src.count == 0)
    return;
  uint64_t maxs = MaxStack(src.id);
  bool srcIsInv = !srcSlot->worldBound &&
                  (srcSlot->flags & GUI_SLOT_FLAG_ITEM_LIST) == 0 &&
                  (srcSlot->flags & GUI_SLOT_FLAG_TAKE_ONLY) == 0 &&
                  (srcSlot->flags & GUI_SLOT_FLAG_CONTAINER) == 0;
  for (int pass = 0; pass < 2; pass++) {
    for (int rank = 0; rank < 2; rank++) {
      for (int i = 0; i < n; i++) {
        GuiSlot *d = &slots[i];
        if (d == skip || (d->flags & GUI_SLOT_FLAG_TAKE_ONLY) ||
            (d->flags & GUI_SLOT_FLAG_NO_QUICK) ||
            (d->flags & GUI_SLOT_FLAG_ITEM_LIST))
          continue;
        bool dIsInv = !d->worldBound &&
                      (d->flags & GUI_SLOT_FLAG_TAKE_ONLY) == 0 &&
                      (d->flags & GUI_SLOT_FLAG_CONTAINER) == 0;
        if (srcIsInv && dIsInv)
          continue;
        if (!srcIsInv && !dIsInv)
          continue;
        bool tagged = d->acceptTag != NULL;
        if (!GuiSlotAccepts(d, src.id, src.count))
          continue;
        if ((rank == 0) != tagged)
          continue;
        ItemStack dst = Gui_GetSlotStack(d);
        if (pass == 0) {
          if (dst.count > 0 && dst.id == src.id &&
              dst.fluid.id == src.fluid.id &&
              dst.fluid.amount == src.fluid.amount && dst.count < maxs) {
            U128 move =
                maxs - dst.count < src.count ? maxs - dst.count : src.count;
            dst.count += move;
            src.count -= move;
            GuiSlotWrite(d, dst);
            if (src.count == 0) {
              src = (ItemStack){0, 0, {0, 0}};
              GuiSlotWrite(srcSlot, src);
              return;
            }
          }
        } else if (dst.count == 0) {
          dst = src;
          src = (ItemStack){0, 0, {0, 0}};
          GuiSlotWrite(d, dst);
          GuiSlotWrite(srcSlot, src);
          return;
        }
      }
    }
  }
  GuiSlotWrite(srcSlot, src);
}
