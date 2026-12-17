#include "gui.h"
#include "block.h"
#include "world.h"
#include "recipes.h"
#include "machines.h"
#include "fluids.h"
#include "game.h"
#include "capability.h"
#include "providence.h"
#include "deps/raymath.h"
#include "deps/stb_ds.h"
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <math.h>
#include <ctype.h>

static Font uiFont;
static Texture2D uiSlotTex;
static Texture2D uiMainPanelTex;
static Texture2D uiTargetInfoPanelTex;
static Texture2D uiSearchBoxTex;
static Texture2D uiTooltipTex;
static bool uiTexLoaded = false;

Font Ui_Font(void) { return uiFont; }

Texture2D Ui_TexTooltip(void) { return uiTooltipTex; }

float Ui_Scale(int size) { return (float)size; }

static Texture2D UiLoadTex(const char *path) {
  Texture2D t = LoadTexture(path);
  if (t.id != 0)
    SetTextureFilter(t, TEXTURE_FILTER_POINT);
  return t;
}

void Ui_InitFont(void) {
  static int uiCodepoints[96];
  for (int i = 0; i < 95; i++)
    uiCodepoints[i] = 32 + i;
  uiCodepoints[95] = 0xF063;
  uiFont = LoadFontEx("assets/fonts/0xProtoNerdFont-Regular.ttf", 96,
                      uiCodepoints, 96);
  GenTextureMipmaps(&uiFont.texture);
  SetTextureFilter(uiFont.texture, TEXTURE_FILTER_TRILINEAR);
  if (!uiTexLoaded) {
    uiSlotTex = UiLoadTex("assets/ui/slot.png");
    uiMainPanelTex = UiLoadTex("assets/ui/main_panel.png");
    uiTargetInfoPanelTex = UiLoadTex("assets/ui/target_info_panel.png");
    uiSearchBoxTex = UiLoadTex("assets/ui/item_panel_search_box.png");
    uiTooltipTex = UiLoadTex("assets/ui/tooltip.png");
    uiTexLoaded = true;
  }
}

void Ui_UnloadFont(void) {
  UnloadFont(uiFont);
  if (uiTexLoaded) {
    if (uiSlotTex.id)
      UnloadTexture(uiSlotTex);
    if (uiMainPanelTex.id)
      UnloadTexture(uiMainPanelTex);
    if (uiTargetInfoPanelTex.id)
      UnloadTexture(uiTargetInfoPanelTex);
    if (uiSearchBoxTex.id)
      UnloadTexture(uiSearchBoxTex);
    if (uiTooltipTex.id)
      UnloadTexture(uiTooltipTex);
    uiSlotTex = (Texture2D){0};
    uiMainPanelTex = (Texture2D){0};
    uiTargetInfoPanelTex = (Texture2D){0};
    uiSearchBoxTex = (Texture2D){0};
    uiTooltipTex = (Texture2D){0};
    uiTexLoaded = false;
  }
}

Texture2D Ui_TexSlot(void) { return uiSlotTex; }

Texture2D Ui_TexMainPanel(void) { return uiMainPanelTex; }

Texture2D Ui_TexTargetInfoPanel(void) { return uiTargetInfoPanelTex; }

void Ui_DrawPanelTex(Texture2D tex, Rectangle dst, Color tint) {
  if (tex.id == 0) {
    DrawRectangleRec(dst, (Color){0, 0, 0, 150});
    return;
  }
  Rectangle src = {0, 0, (float)tex.width, (float)tex.height};
  DrawTexturePro(tex, src, dst, (Vector2){0, 0}, 0, tint);
}

Color Ui_Tint(bool highlighted) {
  return highlighted ? (Color){105, 105, 105, 255} : WHITE;
}

static int Ui_HexNibble(char c) {
  if (c >= '0' && c <= '9')
    return c - '0';
  if (c >= 'a' && c <= 'f')
    return 10 + c - 'a';
  if (c >= 'A' && c <= 'F')
    return 10 + c - 'A';
  return -1;
}

static bool Ui_ParseColorMarkup(const char *p, Color *out, size_t *adv) {
  if (p[0] != '^' || p[1] == '\0')
    return false;
  if ((p[1] == 'r' || p[1] == 'R') &&
      (p[2] == '\0' || p[2] == ' ' || !isxdigit((unsigned char)p[2]) ||
       !isxdigit((unsigned char)p[3]) || !isxdigit((unsigned char)p[4]) ||
       !isxdigit((unsigned char)p[5]) || !isxdigit((unsigned char)p[6]) ||
       !isxdigit((unsigned char)p[7]))) {
  }
  if (p[1] == 'r' || p[1] == 'R') {

    int n1 = Ui_HexNibble(p[2]), n2 = Ui_HexNibble(p[3]),
        n3 = Ui_HexNibble(p[4]), n4 = Ui_HexNibble(p[5]),
        n5 = Ui_HexNibble(p[6]), n6 = Ui_HexNibble(p[7]);
    if (!(n1 >= 0 && n2 >= 0 && n3 >= 0 && n4 >= 0 && n5 >= 0 && n6 >= 0)) {
      *adv = 2;
      return true;
    }
  }
  int r1 = Ui_HexNibble(p[1]), r2 = Ui_HexNibble(p[2]), g1 = Ui_HexNibble(p[3]),
      g2 = Ui_HexNibble(p[4]), b1 = Ui_HexNibble(p[5]), b2 = Ui_HexNibble(p[6]);
  if (r1 < 0 || r2 < 0 || g1 < 0 || g2 < 0 || b1 < 0 || b2 < 0)
    return false;
  out->r = (unsigned char)(r1 * 16 + r2);
  out->g = (unsigned char)(g1 * 16 + g2);
  out->b = (unsigned char)(b1 * 16 + b2);
  out->a = 255;
  *adv = 7;
  return true;
}

float Ui_MeasureTextMarkup(const char *text, float fontSize) {
  if (!text)
    return 0.0f;
  float w = 0.0f;
  char buf[512];
  int bi = 0;
  for (const char *p = text; *p;) {
    if (*p == '^' && (p[1] == 'r' || p[1] == 'R')) {
      int n1 = Ui_HexNibble(p[2]), n2 = Ui_HexNibble(p[3]),
          n3 = Ui_HexNibble(p[4]), n4 = Ui_HexNibble(p[5]),
          n5 = Ui_HexNibble(p[6]), n6 = Ui_HexNibble(p[7]);
      bool isColor =
          (n1 >= 0 && n2 >= 0 && n3 >= 0 && n4 >= 0 && n5 >= 0 && n6 >= 0);
      if (!isColor) {
        if (bi > 0) {
          buf[bi] = 0;
          w += MeasureTextEx(Ui_Font(), buf, fontSize, 0).x;
          bi = 0;
        }
        p += 2;
        continue;
      }
    }
    if (*p == '^') {
      size_t adv = 0;
      Color dummy;
      if (Ui_ParseColorMarkup(p, &dummy, &adv)) {
        if (bi > 0) {
          buf[bi] = 0;
          w += MeasureTextEx(Ui_Font(), buf, fontSize, 0).x;
          bi = 0;
        }
        p += adv;
        continue;
      }
    }
    if (bi < (int)sizeof(buf) - 1)
      buf[bi++] = *p;
    p++;
  }
  if (bi > 0) {
    buf[bi] = 0;
    w += MeasureTextEx(Ui_Font(), buf, fontSize, 0).x;
  }
  return w;
}

void Ui_DrawTextMarkup(const char *text, Vector2 pos, float fontSize,
                       Color base) {
  if (!text)
    return;
  Color cur = base;
  char buf[512];
  int bi = 0;
  float x = pos.x;
  for (const char *p = text; *p;) {
    if (*p == '^' && (p[1] == 'r' || p[1] == 'R')) {
      int n1 = Ui_HexNibble(p[2]), n2 = Ui_HexNibble(p[3]),
          n3 = Ui_HexNibble(p[4]), n4 = Ui_HexNibble(p[5]),
          n5 = Ui_HexNibble(p[6]), n6 = Ui_HexNibble(p[7]);
      bool isColor =
          (n1 >= 0 && n2 >= 0 && n3 >= 0 && n4 >= 0 && n5 >= 0 && n6 >= 0);
      if (!isColor) {
        if (bi > 0) {
          buf[bi] = 0;
          DrawTextEx(Ui_Font(), buf, (Vector2){x, pos.y}, fontSize, 0, cur);
          x += MeasureTextEx(Ui_Font(), buf, fontSize, 0).x;
          bi = 0;
        }
        cur = base;
        p += 2;
        continue;
      }
    }
    if (*p == '^') {
      size_t adv = 0;
      Color next = cur;
      if (Ui_ParseColorMarkup(p, &next, &adv)) {
        if (bi > 0) {
          buf[bi] = 0;
          DrawTextEx(Ui_Font(), buf, (Vector2){x, pos.y}, fontSize, 0, cur);
          x += MeasureTextEx(Ui_Font(), buf, fontSize, 0).x;
          bi = 0;
        }
        cur = next;
        p += adv;
        continue;
      }
    }
    if (bi < (int)sizeof(buf) - 1)
      buf[bi++] = *p;
    p++;
  }
  if (bi > 0) {
    buf[bi] = 0;
    DrawTextEx(Ui_Font(), buf, (Vector2){x, pos.y}, fontSize, 0, cur);
  }
}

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
    ItemCapability ic = {slot->world, slot->wx, slot->wy, slot->wz, 0};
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
    ItemCapability ic = {slot->world, slot->wx, slot->wy, slot->wz, 0};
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

static Rectangle GuiSlotViewRect(const GuiScreen *screen, const GuiSlot *slot) {
  Rectangle r = slot->rect;
  if (slot->scrolled)
    r.y -= (float)screen->scrollY;
  return r;
}

static bool GuiSlotHoverable(const GuiScreen *screen, const GuiSlot *slot,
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

static bool GuiSlotAccepts(const GuiSlot *slot, ItemId id, uint64_t count) {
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
    slot->onClick(slot, button, screen, slot->user);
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
    if (slotStack->count <= 0)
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
      if (cursor->id == slotStack->id &&
          cursor->fluid.id == slotStack->fluid.id &&
          cursor->fluid.amount == slotStack->fluid.amount &&
          cursor->count < maxs)
        cursor->count += 1;
      else {
        *cursor = (ItemStack){
            slotStack->id, 1, {slotStack->fluid.id, slotStack->fluid.amount}};
        cursor->durability = slotStack->durability;
      }
    }
    return;
  }

  if (slot->flags & GUI_SLOT_FLAG_TAKE_ONLY) {
    if (slotStackVal.count <= 0)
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
      uint64_t half = (st.count + 1) / 2;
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
      uint64_t space = maxs - st.count;
      uint64_t move = cur.count < space ? cur.count : space;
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
            uint64_t move =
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

Model Drop_GetCubeModel(uint16_t bid) {
  static Model *models;
  static bool *loaded;
  if (bid >= Block_Count())
    bid = 0;
  if ((size_t)arrlen(models) <= (size_t)bid) {
    size_t old = arrlenu(models);
    arrsetlen(models, (size_t)bid + 1);
    arrsetlen(loaded, (size_t)bid + 1);
    memset(&models[old], 0, sizeof(Model) * ((size_t)bid + 1 - old));
    memset(&loaded[old], 0, sizeof(bool) * ((size_t)bid + 1 - old));
  }
  if (loaded[bid])
    return models[bid];

  const float h = 0.15f;

  static const Vector3 corners[8] = {
      {-h, -h, -h}, {h, -h, -h}, {h, h, -h}, {-h, h, -h},
      {-h, -h, h},  {h, -h, h},  {h, h, h},  {-h, h, h},
  };
  static const int faces[6][4] = {
      {4, 5, 6, 7}, {1, 0, 3, 2}, {0, 1, 5, 4},
      {3, 7, 6, 2}, {4, 7, 3, 0}, {5, 1, 2, 6},
  };
  static const Vector3 normals[6] = {
      {0, 0, 1}, {0, 0, -1}, {0, -1, 0}, {0, 1, 0}, {-1, 0, 0}, {1, 0, 0},
  };

  bool hasOverlay = Block_HasOverlayTex(bid);
  int vertCount = hasOverlay ? 28 : 24;
  int triCount = hasOverlay ? 14 : 12;

  Mesh mesh = {0};
  mesh.vertexCount = vertCount;
  mesh.triangleCount = triCount;
  mesh.vertices = malloc((size_t)vertCount * 3 * sizeof(float));
  mesh.normals = malloc((size_t)vertCount * 3 * sizeof(float));
  mesh.texcoords = malloc((size_t)vertCount * 2 * sizeof(float));
  mesh.indices = malloc((size_t)triCount * 3 * sizeof(unsigned short));

  int vi = 0, ti = 0;
  for (int f = 0; f < 6; f++) {
    int uvFace = f;
    if (f == 0)
      uvFace = 3;
    else if (f == 3)
      uvFace = 2;
    FaceUV fuv2 = Block_GetFaceUV(bid, uvFace);
    float uvs[4][2] = {{fuv2.u0, fuv2.v1},
                       {fuv2.u1, fuv2.v1},
                       {fuv2.u1, fuv2.v0},
                       {fuv2.u0, fuv2.v0}};
    for (int c = 0; c < 4; c++) {
      Vector3 p = corners[faces[f][c]];
      mesh.vertices[vi * 3 + 0] = p.x;
      mesh.vertices[vi * 3 + 1] = p.y;
      mesh.vertices[vi * 3 + 2] = p.z;
      mesh.normals[vi * 3 + 0] = normals[f].x;
      mesh.normals[vi * 3 + 1] = normals[f].y;
      mesh.normals[vi * 3 + 2] = normals[f].z;
      mesh.texcoords[vi * 2 + 0] = uvs[c][0];
      mesh.texcoords[vi * 2 + 1] = uvs[c][1];
      vi++;
    }
    mesh.indices[ti++] = (unsigned short)(f * 4 + 0);
    mesh.indices[ti++] = (unsigned short)(f * 4 + 1);
    mesh.indices[ti++] = (unsigned short)(f * 4 + 2);
    mesh.indices[ti++] = (unsigned short)(f * 4 + 0);
    mesh.indices[ti++] = (unsigned short)(f * 4 + 2);
    mesh.indices[ti++] = (unsigned short)(f * 4 + 3);
  }
  if (hasOverlay) {
    FaceUV ouv = Block_GetOverlayUV(bid);
    float uvs[4][2] = {
        {ouv.u0, ouv.v1}, {ouv.u1, ouv.v1}, {ouv.u1, ouv.v0}, {ouv.u0, ouv.v0}};
    int base = vi;
    for (int c = 0; c < 4; c++) {
      Vector3 p = corners[faces[0][c]];
      mesh.vertices[vi * 3 + 0] = p.x;
      mesh.vertices[vi * 3 + 1] = p.y;
      mesh.vertices[vi * 3 + 2] = p.z + 0.001f;
      mesh.normals[vi * 3 + 0] = 0.0f;
      mesh.normals[vi * 3 + 1] = 0.0f;
      mesh.normals[vi * 3 + 2] = 1.0f;
      mesh.texcoords[vi * 2 + 0] = uvs[c][0];
      mesh.texcoords[vi * 2 + 1] = uvs[c][1];
      vi++;
    }
    mesh.indices[ti++] = (unsigned short)(base + 0);
    mesh.indices[ti++] = (unsigned short)(base + 1);
    mesh.indices[ti++] = (unsigned short)(base + 2);
    mesh.indices[ti++] = (unsigned short)(base + 0);
    mesh.indices[ti++] = (unsigned short)(base + 2);
    mesh.indices[ti++] = (unsigned short)(base + 3);
  }

  UploadMesh(&mesh, false);
  Model model = LoadModelFromMesh(mesh);
  model.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture =
      Block_GetAtlasTexture();
  models[bid] = model;
  loaded[bid] = true;
  return model;
}

static Rectangle guiClipRect;
static bool guiClipActive;

static RenderTexture2D ItemPreview(BlockId bid) {
  static RenderTexture2D *cache;
  static bool *loaded;
  if (bid >= Block_Count())
    bid = 0;
  if ((size_t)arrlen(cache) <= (size_t)bid) {
    size_t old = arrlenu(cache);
    arrsetlen(cache, (size_t)bid + 1);
    arrsetlen(loaded, (size_t)bid + 1);
    memset(&cache[old], 0, sizeof(RenderTexture2D) * ((size_t)bid + 1 - old));
    memset(&loaded[old], 0, sizeof(bool) * ((size_t)bid + 1 - old));
  }
  if (loaded[bid])
    return cache[bid];
  if (guiClipActive)
    EndScissorMode();
  RenderTexture2D rt = LoadRenderTexture(64, 64);
  BeginTextureMode(rt);
  ClearBackground((Color){0, 0, 0, 0});
  Camera3D cam = {0};
  cam.position = (Vector3){0.58f, 0.62f, 0.58f};
  cam.target = (Vector3){0, 0, 0};
  cam.up = (Vector3){0, 1, 0};
  cam.fovy = 35.0f;
  cam.projection = CAMERA_PERSPECTIVE;
  BeginMode3D(cam);

  DrawModelEx(Drop_GetCubeModel(bid), (Vector3){0, 0, 0}, (Vector3){0, 1, 0},
              45.0f, (Vector3){1, 1, 1}, WHITE);
  EndMode3D();
  EndTextureMode();
  if (guiClipActive)
    BeginScissorMode((int)guiClipRect.x, (int)guiClipRect.y,
                     (int)guiClipRect.width, (int)guiClipRect.height);
  cache[bid] = rt;
  loaded[bid] = true;
  return rt;
}

static int ItemAtlasSize(void) {
  Texture2D atlas = Item_GetAtlasTexture();
  return atlas.width > 0 ? atlas.width : ITEM_ATLAS_SIZE;
}

static ItemUV ItemUV_FromTile(int tile) {
  int size = ItemAtlasSize();
  int perRow = size / ITEM_ICON_SIZE;
  int col = tile % perRow;
  int row = tile / perRow;
  float s = (float)ITEM_ICON_SIZE / (float)size;
  return (ItemUV){col * s, row * s, (col + 1) * s, (row + 1) * s};
}

static Rectangle ItemUV_ToSrcRect(ItemUV uv) {
  int size = ItemAtlasSize();
  return (Rectangle){uv.u0 * size, uv.v0 * size, (uv.u1 - uv.u0) * size,
                     (uv.v1 - uv.v0) * size};
}

void DrawStackIcon(const ItemStack *st, float x, float y, float size,
                   bool allowFullDurabilityBar) {
  if (st == NULL || st->id == ITEM_NONE)
    return;
  Item *it = Item_Get(st->id);
  float snapped =
      size >= (float)ITEM_ICON_SIZE
          ? floorf(size / (float)ITEM_ICON_SIZE) * (float)ITEM_ICON_SIZE
          : size;
  float inset = (size - snapped) / 2.0f;
  Rectangle dst = {x + inset, y + inset, snapped, snapped};
  if (it->hasSlotIcon) {
    Rectangle src = ItemUV_ToSrcRect(ItemUV_FromTile(it->slotIconTile));
    DrawTexturePro(Item_GetAtlasTexture(), src, dst, (Vector2){0, 0}, 0, WHITE);
  } else if (it->blockId != 0 && Block_HasSlotTex(it->blockId)) {
    Texture2D atlas = Block_GetAtlasTexture();
    FaceUV uv = Block_GetSlotUV(it->blockId);
    Rectangle src = {uv.u0 * (float)atlas.width, uv.v0 * (float)atlas.height,
                     (uv.u1 - uv.u0) * (float)atlas.width,
                     (uv.v1 - uv.v0) * (float)atlas.height};
    DrawTexturePro(atlas, src, dst, (Vector2){0, 0}, 0, WHITE);
  } else if (it->blockId != 0) {
    RenderTexture2D rt = ItemPreview(it->blockId);
    Rectangle src = {0, 0, (float)rt.texture.width, -(float)rt.texture.height};
    DrawTexturePro(rt.texture, src, dst, (Vector2){0, 0}, 0, WHITE);
  } else {
    Rectangle src = ItemUV_ToSrcRect(Item_GetIconUV(st->id));
    DrawTexturePro(Item_GetAtlasTexture(), src, dst, (Vector2){0, 0}, 0, WHITE);
  }
  if (it->hasOverlay && st->fluid.id != 0 && st->fluid.amount > 0) {
    Fluid *fl = Fluid_Get(st->fluid.id);
    Rectangle src = ItemUV_ToSrcRect(ItemUV_FromTile(it->overlayTile));
    Color c = fl ? fl->color : WHITE;
    DrawTexturePro(Item_GetAtlasTexture(), src, dst, (Vector2){0, 0}, 0, c);
  }
  if (it->durability > 0 && st->durability > 0 &&
      st->durability <= it->durability &&
      (allowFullDurabilityBar || st->durability < it->durability)) {
    float frac = (float)st->durability / (float)it->durability;
    float by = dst.y + dst.height + 5.0f;
    DrawRectangle((int)dst.x, (int)by, (int)dst.width, 3,
                  (Color){30, 30, 30, 200});
    DrawRectangle((int)dst.x, (int)by, (int)(dst.width * frac), 3,
                  (Color){(unsigned char)(255 * (1.0f - frac)),
                          (unsigned char)(220 * frac), 40, 255});
  }
}

static Model Drop_GetItemModel(ItemId id) {
  static Model *models;
  static bool *loaded;
  if (id >= Item_Count())
    id = ITEM_NONE;
  if ((size_t)arrlen(models) <= (size_t)id) {
    size_t old = arrlenu(models);
    arrsetlen(models, (size_t)id + 1);
    arrsetlen(loaded, (size_t)id + 1);
    memset(&models[old], 0, sizeof(Model) * ((size_t)id + 1 - old));
    memset(&loaded[old], 0, sizeof(bool) * ((size_t)id + 1 - old));
  }
  if (loaded[id])
    return models[id];

  const float h = 0.15f;
  ItemUV uv = Item_GetIconUV(id);
  static const Vector3 corners[8] = {
      {-h, -h, 0}, {h, -h, 0},  {h, h, 0},  {-h, h, 0},
      {h, -h, 0},  {-h, -h, 0}, {-h, h, 0}, {h, h, 0},
  };
  const float uvs[8][2] = {{uv.u0, uv.v1}, {uv.u1, uv.v1}, {uv.u1, uv.v0},
                           {uv.u0, uv.v0}, {uv.u0, uv.v1}, {uv.u1, uv.v1},
                           {uv.u1, uv.v0}, {uv.u0, uv.v0}};
  static const Vector3 normals[8] = {
      {0, 0, 1},  {0, 0, 1},  {0, 0, 1},  {0, 0, 1},
      {0, 0, -1}, {0, 0, -1}, {0, 0, -1}, {0, 0, -1},
  };

  Mesh mesh = {0};
  mesh.vertexCount = 8;
  mesh.triangleCount = 4;
  mesh.vertices = malloc(8 * 3 * sizeof(float));
  mesh.normals = malloc(8 * 3 * sizeof(float));
  mesh.texcoords = malloc(8 * 2 * sizeof(float));
  mesh.indices = malloc(4 * 3 * sizeof(unsigned short));
  for (int i = 0; i < 8; i++) {
    mesh.vertices[i * 3 + 0] = corners[i].x;
    mesh.vertices[i * 3 + 1] = corners[i].y;
    mesh.vertices[i * 3 + 2] = corners[i].z;
    mesh.normals[i * 3 + 0] = normals[i].x;
    mesh.normals[i * 3 + 1] = normals[i].y;
    mesh.normals[i * 3 + 2] = normals[i].z;
    mesh.texcoords[i * 2 + 0] = uvs[i][0];
    mesh.texcoords[i * 2 + 1] = uvs[i][1];
  }
  mesh.indices[0] = 0;
  mesh.indices[1] = 1;
  mesh.indices[2] = 2;
  mesh.indices[3] = 0;
  mesh.indices[4] = 2;
  mesh.indices[5] = 3;
  mesh.indices[6] = 4;
  mesh.indices[7] = 5;
  mesh.indices[8] = 6;
  mesh.indices[9] = 4;
  mesh.indices[10] = 6;
  mesh.indices[11] = 7;

  UploadMesh(&mesh, false);
  Model model = LoadModelFromMesh(mesh);
  model.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture =
      Item_GetAtlasTexture();
  models[id] = model;
  loaded[id] = true;
  return model;
}

void DrawItemWorld(const ItemStack *st, Camera3D camera, Vector3 pos,
                   float rot) {
  (void)camera;
  if (st == NULL || st->id == ITEM_NONE)
    return;
  Item *it = Item_Get(st->id);
  if (it->blockId != 0) {
    DrawModelEx(Drop_GetCubeModel(it->blockId), pos, (Vector3){0, 1, 0}, rot,
                (Vector3){1, 1, 1}, WHITE);
  } else {
    DrawModelEx(Drop_GetItemModel(st->id), pos, (Vector3){0, 1, 0}, rot,
                (Vector3){1, 1, 1}, WHITE);
  }
}

bool GuiSlot_Fluid(GuiSlot *slot, FluidStack *out, uint32_t *capacity) {
  if (slot == NULL)
    return false;
  FluidStack fs = {0, 0};
  uint32_t cap = slot->fluidCapacity;
  if (slot->flags & GUI_SLOT_FLAG_FLUID_LIST) {
    if (slot->fluidEntry == FLUID_NONE) {
      if (out)
        *out = fs;
      if (capacity)
        *capacity = cap;
      return false;
    }
    fs.id = slot->fluidEntry;
    fs.amount = 1;
  } else if (slot->flags & GUI_SLOT_FLAG_FLUID_TANK) {
    if (slot->world) {
      FluidCapability fc = {slot->world, slot->wx, slot->wy, slot->wz, 0};
      FluidCap_Get(&fc, slot->fluidTank, &fs, &cap);
    } else if (slot->ghostFluid.amount > 0) {
      fs = slot->ghostFluid;
    }
    if (cap == 0)
      cap = slot->fluidCapacity;
  } else {
    return false;
  }
  if (out)
    *out = fs;
  if (capacity)
    *capacity = cap;
  return fs.id != FLUID_NONE && fs.amount > 0;
}

static void DrawFluidTexture(Fluid *fl, Rectangle dst) {
  if (fl == NULL || !fl->hasTexture)
    return;
  int frameH = 16;
  int frames = fl->texture.height / frameH;
  if (frames <= 0)
    frames = 1;
  int frame = 0;
  if (frames > 1) {
    int cycle = frames * 2 - 2;
    int t = ((int)(GetTime() * 8.0)) % cycle;
    frame = t < frames ? t : cycle - t;
  }
  Rectangle src = {0, (float)(frame * frameH), (float)fl->texture.width,
                   (float)frameH};
  DrawTexturePro(fl->texture, src, dst, (Vector2){0, 0}, 0, WHITE);
}

static bool SearchContainsCI(const char *hay, const char *needle) {
  if (needle == NULL || needle[0] == '\0')
    return true;
  if (hay == NULL)
    return false;
  size_t nl = strlen(needle);
  for (const char *p = hay; *p; p++) {
    size_t i = 0;
    while (i < nl && p[i] != '\0' &&
           tolower((unsigned char)p[i]) == tolower((unsigned char)needle[i]))
      i++;
    if (i == nl)
      return true;
  }
  return false;
}

static bool GuiSlotMatchesSearch(GuiSlot *s, const char *needle) {
  if (s == NULL)
    return false;
  if (s->flags & GUI_SLOT_FLAG_FLUID_TANK) {
    FluidStack fs = {0, 0};
    uint32_t cap = 0;
    GuiSlot_Fluid(s, &fs, &cap);
    if (fs.id == FLUID_NONE || fs.amount == 0)
      return false;
    Fluid *fl = Fluid_Get(fs.id);
    const char *name = fl != NULL ? (fl->displayName != NULL ? fl->displayName
                                                             : fl->name)
                                  : NULL;
    return SearchContainsCI(name, needle);
  }
  ItemStack st = Gui_GetSlotStack(s);
  if (st.count == 0 || st.id == ITEM_NONE)
    return false;
  Item *it = Item_Get(st.id);
  return it != NULL && SearchContainsCI(it->name, needle);
}

void Gui_AddSearchBox(GuiScreen *screen, const GuiLayout *l) {
  if (screen == NULL || l == NULL)
    return;
  screen->showSearch = true;
  float w = 150.0f, h = 20.0f;
  screen->searchRect =
      (Rectangle){(float)(l->panelX + l->panelW) - w - (float)l->pad,
                  (float)l->panelY + (float)l->pad, w, h};
}

void GuiScreen_Draw(GuiScreen *screen, ItemStack *cursor) {
  Rectangle panel = {(float)screen->panelX, (float)screen->panelY,
                     (float)screen->panelW, (float)screen->panelH};
  bool rightItemList =
      (screen->title[0] && (strcmp(screen->title, "Items") == 0 ||
                            strcmp(screen->title, "Bookmarks") == 0));
  if (!rightItemList)
    Ui_DrawPanelTex(Ui_TexMainPanel(), panel, WHITE);
  Vector2 mouse = GetMousePosition();

  for (int i = 0; i < screen->slotCount; i++) {
    GuiSlot *s = &screen->slots[i];
    Rectangle view = GuiSlotViewRect(screen, s);
    bool clip = s->scrolled && screen->hasScrollArea;
    if (clip && (view.y + view.height <= screen->scrollRect.y ||
                 view.y >= screen->scrollRect.y + screen->scrollRect.height ||
                 view.x + view.width <= screen->scrollRect.x ||
                 view.x >= screen->scrollRect.x + screen->scrollRect.width))
      continue;
    int x = (int)view.x, y = (int)view.y, w = (int)view.width,
        h = (int)view.height;
    bool hot = GuiSlotHoverable(screen, s, mouse);
    if (clip) {
      guiClipRect = screen->scrollRect;
      guiClipActive = true;
      BeginScissorMode((int)screen->scrollRect.x, (int)screen->scrollRect.y,
                       (int)screen->scrollRect.width,
                       (int)screen->scrollRect.height);
    }
    Texture2D slotTex = Ui_TexSlot();
    Color tint =
        (s->flags & GUI_SLOT_FLAG_INFO)
            ? (hot ? (Color){150, 150, 160, 255} : (Color){55, 55, 70, 255})
            : Ui_Tint(hot);
    if (slotTex.id != 0) {
      Ui_DrawPanelTex(slotTex, view, tint);
    } else {
      Color bg = (s->flags & GUI_SLOT_FLAG_OUTPUT) ? (Color){60, 70, 60, 220}
                                                   : (Color){40, 40, 40, 200};
      DrawRectangle(x, y, w, h, bg);
      DrawRectangleLines(x, y, w, h, hot ? YELLOW : LIGHTGRAY);
    }
    ItemStack drawStack = Gui_GetSlotStack(s);
    ItemStack *draw = &drawStack;
    bool ghostDraw = false;
    if ((draw == NULL || draw->count == 0) &&
        (s->flags & GUI_SLOT_FLAG_GHOST) && s->ghost.count > 0) {
      draw = &s->ghost;
      ghostDraw = true;
    }
    if (s->flags & GUI_SLOT_FLAG_FLUID_TANK) {
      FluidStack fs = {0, 0};
      uint32_t cap = 0;
      GuiSlot_Fluid(s, &fs, &cap);
      if (fs.amount > 0) {
        Fluid *fl = Fluid_Get(fs.id);
        Rectangle dst = {(float)x + 4, (float)y + 4, (float)(w - 8),
                         (float)(h - 8)};
        if (fl && fl->hasTexture)
          DrawFluidTexture(fl, dst);
        else
          DrawRectangleRec(dst, (Color){60, 120, 200, 220});
        char amt[24];
        if (fs.amount % 1000 == 0)
          snprintf(amt, sizeof(amt), "%ub", (unsigned)(fs.amount / 1000));
        else
          snprintf(amt, sizeof(amt), "%umb", (unsigned)fs.amount);
        float fsiz = Ui_Scale(20);
        Vector2 ts = MeasureTextEx(Ui_Font(), amt, fsiz, 0);
        DrawTextEx(Ui_Font(), amt,
                   (Vector2){(float)x + ((float)w - ts.x) * 0.5f,
                             (float)(y + h - 2) - ts.y},
                   fsiz, 0, WHITE);
      }
      DrawRectangleLines(x + 4, y + 4, w - 8, h - 8, (Color){80, 80, 80, 180});
    } else if (draw != NULL && draw->count > 0) {
      if (s->flags & GUI_SLOT_FLAG_FLUID_LIST) {
        Fluid *fl = Fluid_Get(s->fluidEntry);
        DrawFluidTexture(fl, (Rectangle){(float)x + 4, (float)y + 4,
                                         (float)(w - 8), (float)(h - 8)});
      } else {
        DrawStackIcon(
            draw, (float)x + 4, (float)y + 4, (float)(w - 8),
            (s->flags & GUI_SLOT_FLAG_ITEM_LIST) == 0 &&
                (s->worldBound || (s->flags & GUI_SLOT_FLAG_TAKE_ONLY) == 0));
        if (ghostDraw)
          DrawRectangle(x + 2, y + 2, w - 4, h - 4, (Color){255, 255, 255, 40});
        if (draw->count > 1) {
          const char *countText =
              TextFormat("%llu", (unsigned long long)draw->count);
          float tw = MeasureTextEx(Ui_Font(), countText, Ui_Scale(20), 0).x;
          DrawTextEx(Ui_Font(), countText,
                     (Vector2){(float)(x + w - 4) - tw, (float)(y + h - 16)},
                     Ui_Scale(20), 0, WHITE);
        }
      }
    }
    if (s->cornerText != NULL && s->cornerText[0] != '\0')
      DrawTextEx(Ui_Font(), s->cornerText,
                 (Vector2){(float)(x + w - 22), (float)(y + h - 15)},
                 Ui_Scale(14), 0, (Color){255, 200, 80, 255});
    if (screen->showSearch && screen->search[0] != '\0' && s->worldBound &&
        (s->flags & GUI_SLOT_FLAG_INFO) == 0) {
      if (GuiSlotMatchesSearch(s, screen->search))
        DrawRectangleLinesEx((Rectangle){(float)x, (float)y, (float)w,
                                         (float)h},
                             2, (Color){255, 200, 60, 255});
      else
        DrawRectangle(x, y, w, h, (Color){0, 0, 0, 150});
    }
    if (clip) {
      guiClipActive = false;
      EndScissorMode();
    }
    if (hot && s->onHover != NULL)
      s->onHover(s, screen, s->user);
  }

  if (screen->hasScrollArea && screen->scrollMax > 0) {
    float trackH = screen->scrollRect.height;
    float thumbH = trackH * trackH / (trackH + (float)screen->scrollMax);
    if (thumbH < 16.0f)
      thumbH = 16.0f;
    float t = (float)screen->scrollY / (float)screen->scrollMax;
    float thumbY = screen->scrollRect.y + t * (trackH - thumbH);
    DrawRectangle((int)(screen->scrollRect.x + screen->scrollRect.width - 6),
                  (int)thumbY, 4, (int)thumbH, (Color){180, 180, 180, 220});
  }

  if (screen->onDraw != NULL)
    screen->onDraw(screen, screen->ctx);

  GuiSlot *hotSlot = NULL;
  for (int i = 0; i < screen->slotCount; i++) {
    if (GuiSlotHoverable(screen, &screen->slots[i], mouse)) {
      hotSlot = &screen->slots[i];
      break;
    }
  }
  ItemStack hotStack =
      hotSlot != NULL ? Gui_GetSlotStack(hotSlot) : (ItemStack){0};

  if (hotSlot != NULL && (hotSlot->flags & GUI_SLOT_FLAG_FLUID_TANK)) {
    FluidStack fs = {0, 0};
    uint32_t cap = 0;
    GuiSlot_Fluid(hotSlot, &fs, &cap);
    const char *name = "Empty";
    char amtBuf[64];
    if (fs.id != FLUID_NONE && fs.amount > 0) {
      Fluid *fl = Fluid_Get(fs.id);
      name = (fl && fl->displayName) ? fl->displayName
             : (fl && fl->name)      ? fl->name
                                     : "Fluid";
    }
    snprintf(amtBuf, sizeof(amtBuf), "%u / %u mB", (unsigned)fs.amount,
             (unsigned)cap);
    int nameW = (int)Ui_MeasureTextMarkup(name, Ui_Scale(20));
    int tagsW = (int)Ui_MeasureTextMarkup(amtBuf, Ui_Scale(20));
    int boxW = (nameW > tagsW ? nameW : tagsW) + 8;
    int boxH = 44;
    int tx = (int)mouse.x + 12;
    int ty = (int)mouse.y - 16;
    Ui_DrawPanelTex(uiTooltipTex,
                    (Rectangle){(float)tx, (float)ty, (float)boxW, (float)boxH},
                    WHITE);
    Ui_DrawTextMarkup(name, (Vector2){(float)tx + 4, (float)ty + 2},
                      Ui_Scale(20), WHITE);
    Ui_DrawTextMarkup(amtBuf, (Vector2){(float)tx + 4, (float)ty + 22},
                      Ui_Scale(20), LIGHTGRAY);
  } else if (hotSlot != NULL && hotStack.count > 0 && hotStack.id != 0) {
    const char *name = "?";
    const char *lines[5];
    int lineCount = 0;
    char extra[96];
    extra[0] = 0;
    char durBuf[48];
    durBuf[0] = 0;
    char tagLine[192];
    tagLine[0] = 0;
    bool showTags = IsKeyDown(KEY_TAB);
    if (hotSlot->flags & GUI_SLOT_FLAG_FLUID_LIST) {
      Fluid *fl = Fluid_Get(hotSlot->fluidEntry);
      name = (fl && fl->displayName) ? fl->displayName
             : (fl && fl->name)      ? fl->name
                                     : "?";
      if (fl && fl->tooltip && fl->tooltip[0])
        lines[lineCount++] = fl->tooltip;
    } else {
      Item *it = Item_Get(hotStack.id);
      name = (it != NULL && it->displayName) ? it->displayName
             : (it && it->name)              ? it->name
                                             : "?";
      if (it && it->fluidCapacity > 0) {
        if (hotStack.fluid.id && hotStack.fluid.amount > 0) {
          Fluid *fl = Fluid_Get(hotStack.fluid.id);
          const char *fn = (fl && fl->displayName) ? fl->displayName
                           : (fl && fl->name)      ? fl->name
                                                   : "Fluid";
          snprintf(extra, sizeof(extra), "%s %u/%u mB", fn,
                   (unsigned)hotStack.fluid.amount,
                   (unsigned)it->fluidCapacity);
        } else {
          snprintf(extra, sizeof(extra), "Empty 0/%u mB",
                   (unsigned)it->fluidCapacity);
        }
        lines[lineCount++] = extra;
      }
      if (it && it->durability > 0) {
        snprintf(durBuf, sizeof(durBuf), "Durability: %u/%u",
                 (unsigned)(hotStack.durability != 0 ? hotStack.durability
                                                     : it->durability),
                 it->durability);
        lines[lineCount++] = durBuf;
      }
      if (showTags && it && it->tags && it->tags[0]) {
        snprintf(tagLine, sizeof(tagLine), "tags: %s", it->tags);
        lines[lineCount++] = tagLine;
      }
      if (it && it->tooltip && it->tooltip[0])
        lines[lineCount++] = it->tooltip;
    }
    int boxW = (int)Ui_MeasureTextMarkup(name, Ui_Scale(20));
    for (int i = 0; i < lineCount; i++) {
      int lw = (int)Ui_MeasureTextMarkup(lines[i], Ui_Scale(20));
      if (lw > boxW)
        boxW = lw;
    }
    boxW += 8;
    int boxH = 22 + lineCount * 18 + 4;
    int bx = (int)mouse.x + 30;
    int by = (int)mouse.y - 10;
    Ui_DrawPanelTex(uiTooltipTex,
                    (Rectangle){(float)bx, (float)by, (float)boxW, (float)boxH},
                    WHITE);
    Ui_DrawTextMarkup(name, (Vector2){(float)(bx + 4), (float)(by + 4)},
                      Ui_Scale(20), WHITE);
    for (int i = 0; i < lineCount; i++)
      Ui_DrawTextMarkup(lines[i],
                        (Vector2){(float)(bx + 4), (float)(by + 22 + i * 18)},
                        Ui_Scale(20), LIGHTGRAY);
  }

  if (screen->showSearch) {
    Rectangle sr = screen->searchRect;
    int boxX = (int)sr.x, boxY = (int)sr.y, boxW = (int)sr.width,
        boxH = (int)sr.height;
    Color tint = Ui_Tint(screen->searchActive);
    if (uiSearchBoxTex.id != 0)
      Ui_DrawPanelTex(uiSearchBoxTex, sr, tint);
    else {
      DrawRectangle(boxX, boxY, boxW, boxH, (Color){20, 20, 20, 220});
      DrawRectangleLines(boxX, boxY, boxW, boxH,
                         screen->searchActive ? YELLOW : LIGHTGRAY);
    }
    const char *placeholder =
        screen->searchPlaceholder != NULL ? screen->searchPlaceholder : "";
    const char *txt = screen->search[0] ? screen->search : placeholder;
    Vector2 tpos = {(float)(boxX + 4), (float)(boxY)-1};
    float tsize = Ui_Scale(boxH);
    if (screen->searchActive && screen->searchSelectAll && screen->search[0]) {
      float selW = MeasureTextEx(Ui_Font(), screen->search, tsize, 0).x;
      DrawRectangle((int)tpos.x, (int)tpos.y + 4, (int)selW,
                    (int)(tsize * 0.8f), (Color){60, 120, 200, 180});
    }
    if (txt[0] != '\0')
      DrawTextEx(Ui_Font(), txt, tpos, tsize, 0,
                 screen->search[0] ? WHITE : GRAY);
    if (screen->searchActive && !screen->searchSelectAll) {
      float tw = screen->search[0]
                     ? MeasureTextEx(Ui_Font(), screen->search, tsize, 0).x
                     : 0.0f;
      DrawRectangle((int)(tpos.x + tw + 2), (int)(tpos.y + tsize * 0.23f), 2,
                    (int)tsize / 1.5, WHITE);
    }
  }

  if (cursor != NULL && cursor->count > 0) {
    Vector2 m = mouse;
    DrawStackIcon(cursor, m.x - 16, m.y - 16, (float)(GUI_SLOT_SIZE - 8),
                  false);
    if (cursor->count > 1) {
      const char *countText =
          TextFormat("%llu", (unsigned long long)cursor->count);
      float tw = MeasureTextEx(Ui_Font(), countText, Ui_Scale(20), 0).x;
      DrawTextEx(Ui_Font(), countText,
                 (Vector2){(float)((int)m.x + GUI_SLOT_SIZE - 21) - tw,
                           (float)((int)m.y + GUI_SLOT_SIZE) - 25},
                 Ui_Scale(20), 0, WHITE);
    }
  }
}
