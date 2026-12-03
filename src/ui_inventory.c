#include "ui_inventory.h"
#include "gui.h"
#include "recipes.h"
#include "fluids.h"
#include <string.h>
#include <ctype.h>

static int ItemMaxStack(ItemId id) { return Item_Get(id)->maxStack; }

static bool CanAddToInventory(const ItemStack *inv, int n, ItemId id,
                              int count) {
  int room = 0, maxs = ItemMaxStack(id);
  for (int i = 0; i < n; i++) {
    if (inv[i].count == 0)
      room += maxs;
    else if (inv[i].id == id && inv[i].count < maxs)
      room += maxs - inv[i].count;
    if (room >= count)
      return true;
  }
  return room >= count;
}

static bool AddToInventory(ItemStack *inv, int n, ItemId id, int count) {
  int maxs = ItemMaxStack(id);
  for (int i = 0; i < n; i++) {
    if (inv[i].id == id && inv[i].count < maxs) {
      int move = maxs - inv[i].count < count ? maxs - inv[i].count : count;
      inv[i].count = (uint8_t)(inv[i].count + move);
      count -= move;
      if (count == 0)
        return true;
    }
  }
  for (int i = 0; i < n && count > 0; i++) {
    if (inv[i].count == 0) {
      int place = maxs < count ? maxs : count;
      inv[i].id = id;
      inv[i].count = (uint8_t)place;
      count -= place;
    }
  }
  return count == 0;
}

static void MoveRaw(ItemStack *src, ItemStack *dst, int n) {
  if (src == NULL || src->count == 0)
    return;
  int maxs = ItemMaxStack(src->id);
  for (int i = 0; i < n; i++) {
    if (&dst[i] == src || dst[i].count == 0 || dst[i].id != src->id ||
        dst[i].count >= maxs)
      continue;
    int move =
        maxs - dst[i].count < src->count ? maxs - dst[i].count : src->count;
    dst[i].count = (uint8_t)(dst[i].count + move);
    src->count = (uint8_t)(src->count - move);
    if (src->count == 0) {
      src->id = 0;
      return;
    }
  }
  for (int i = 0; i < n; i++) {
    if (&dst[i] == src || dst[i].count != 0)
      continue;
    dst[i].id = src->id;
    dst[i].count = src->count;
    src->id = 0;
    src->count = 0;
    return;
  }
}

static void QuickMove(GameState *game, GuiSlot *sl, GuiScreen *screen) {
  ItemStack *ss = sl->stack;
  if (ss == NULL || ss->count == 0)
    return;
  if (sl->index >= 0 && sl->index < 36 &&
      sl->stack == &game->mainInv[sl->index]) {
    if (game->guiOpen) {
      Gui_MoveStackInto(ss, screen->slots, screen->slotCount, sl);
      if (ss->count == 0)
        return;
    }
    if (sl->index >= 27)
      MoveRaw(ss, game->mainInv, 27);
    else
      MoveRaw(ss, game->mainInv + 27, 9);
    return;
  }
  Gui_MoveStackInto(ss, screen->slots, screen->slotCount, sl);
}

static void BuildInventoryScreen(GameState *game, GuiScreen *screen) {
  const int slotSize = 64, pad = 4;
  int mainW = 9 * (slotSize + pad) + pad;
  int panelW = mainW + pad * 2;
  int panelX = (game->w - panelW) / 2;
  int panelY = (game->h - panelW) / 2;
  int panelH = 4 * (slotSize + pad) + 3 * (slotSize + pad) + pad * 2 + 60;
  int craftGroupW = 3 * (slotSize + pad) + slotSize;
  int craftX = panelX + (panelW - craftGroupW) / 2 + 30;
  int craftY = panelY + pad + 20;
  int mainX = panelX + pad;
  int mainY = craftY + 3 * (slotSize + pad) + 32;
  GuiScreen_Init(screen, panelX, panelY, panelW, panelH, "Crafting");
  screen->showItemList = true;
  Gui_AddSlotGrid(screen, craftX, craftY, 3, 3, slotSize, pad, game->craftInv,
                  GUI_SLOT_FLAG_NONE, 0);
  int outX = craftX + 3 * (slotSize + pad) + 30;
  int outY = craftY + (3 * slotSize + 2 * pad) / 2 - slotSize / 2;
  Gui_AddSlotEx(
      screen,
      (Rectangle){(float)outX, (float)outY, (float)slotSize, (float)slotSize},
      NULL,
      GUI_SLOT_FLAG_TAKE_ONLY | GUI_SLOT_FLAG_OUTPUT | GUI_SLOT_FLAG_GHOST |
          GUI_SLOT_FLAG_NO_QUICK,
      0, NULL);
  Gui_AppendInventory(screen, game->mainInv, 36, mainX, mainY, slotSize, pad);
}

static void BuildItemListScreen(GameState *game, GuiScreen *screen) {
  const int slotSize = 64, pad = 4;
  int width = ITEM_LIST_COLS * (slotSize + pad) + pad;
  int x = game->w - width, y = 0, gridY = pad + 28;
  int height = gridY + ITEM_LIST_ROWS * (slotSize + pad) + pad + 42 + pad + 16;
  GuiScreen_Init(screen, x, y, width, height, "Items");
  screen->itemListScroll = game->gui.itemListScroll;
  strncpy(screen->search, game->guiSearch, sizeof(screen->search) - 1);
  screen->search[sizeof(screen->search) - 1] = 0;
  screen->searchActive = game->guiSearchActive;
  screen->showSearch = true;
  screen->searchRect =
      (Rectangle){(float)(x + pad),
                  (float)(y + gridY + ITEM_LIST_ROWS * (slotSize + pad) + pad),
                  (float)(width - 2 * pad), 22.0f};
  char needle[64];
  int slen = 0;
  for (const char *p = screen->search; *p && slen < (int)sizeof(needle) - 1;
       p++)
    needle[slen++] = (char)tolower((unsigned char)*p);
  needle[slen] = 0;
  screen->itemListCount = 0;
  int n = Item_Count();
  for (int i = 1; i < n; i++) {
    Item *it = Item_Get((ItemId)i);
    if (it->type == ITEM_TYPE_NONE || it->name == NULL || it->name[0] == 0)
      continue;
    if (needle[0]) {
      char hay[64];
      int hl = 0;
      for (const char *p = it->name; *p && hl < (int)sizeof(hay) - 1; p++)
        hay[hl++] = (char)tolower((unsigned char)*p);
      hay[hl] = 0;
      if (strstr(hay, needle) == NULL)
        continue;
    }
    if (screen->itemListCount >= ITEM_LIST_MAX)
      break;
    screen->itemListKind[screen->itemListCount] = ITEM_LIST_ENTRY_ITEM;
    screen->itemList[screen->itemListCount++] = (ItemStack){(ItemId)i, 1};
  }
  int fn = Fluid_Count();
  for (int i = 1; i < fn; i++) {
    Fluid *fl = Fluid_Get((FluidId)i);
    if (fl == NULL || fl->name == NULL || fl->name[0] == 0)
      continue;
    if (needle[0]) {
      char hay[64];
      int hl = 0;
      for (const char *p = fl->name; *p && hl < (int)sizeof(hay) - 1; p++)
        hay[hl++] = (char)tolower((unsigned char)*p);
      hay[hl] = 0;
      if (strstr(hay, needle) == NULL)
        continue;
    }
    if (screen->itemListCount >= ITEM_LIST_MAX)
      break;
    screen->itemListKind[screen->itemListCount] = ITEM_LIST_ENTRY_FLUID;
    screen->itemList[screen->itemListCount++] = (ItemStack){(ItemId)i, 1};
  }
  int visible = ITEM_LIST_COLS * ITEM_LIST_ROWS;
  int maxPage = screen->itemListCount > 0 ? (screen->itemListCount - 1) / visible : 0;
  int page = screen->itemListScroll;
  if (page < 0) page = 0;
  if (page > maxPage) page = maxPage;
  screen->itemListScroll = page;
  game->gui.itemListScroll = page;
  int start = page * visible;
  for (int v = 0; v < visible; v++) {
    int idx = start + v, r = v / ITEM_LIST_COLS, c = v % ITEM_LIST_COLS;
    ItemStack *st =
        (idx < screen->itemListCount) ? &screen->itemList[idx] : NULL;
    unsigned flags = GUI_SLOT_FLAG_ITEM_LIST | GUI_SLOT_FLAG_NO_QUICK;
    if (idx < screen->itemListCount &&
        screen->itemListKind[idx] == ITEM_LIST_ENTRY_FLUID)
      flags |= GUI_SLOT_FLAG_FLUID_LIST;
    Gui_AddSlot(screen,
                (Rectangle){(float)(x + pad + c * (slotSize + pad)),
                            (float)(y + gridY + r * (slotSize + pad)),
                            (float)slotSize, (float)slotSize},
                st, flags, idx);
  }
}


#define RECIPE_VIEW_MAX 128
static int RecipeView_Indices(GameState *game, int *out, int max) {
  if (game->recipeItem == ITEM_NONE) return 0;
  return game->recipeMode == 0 ? Recipes_FindByOutput(game->recipeItem, out, max)
                               : Recipes_FindByInput(game->recipeItem, out, max);
}

static void RecipeView_Open(GameState *game, ItemId id, int mode) {
  int indices[RECIPE_VIEW_MAX];
  int count = mode == 0 ? Recipes_FindByOutput(id, indices, RECIPE_VIEW_MAX)
                        : Recipes_FindByInput(id, indices, RECIPE_VIEW_MAX);
  if (count <= 0) return;
  game->recipeOpen = true;
  game->recipeItem = id;
  game->recipeMode = mode;
  game->recipeIndex = 0;
}

static void RecipeView_Draw(GameState *game, int w, int h) {
  if (!game->recipeOpen || game->recipeItem == ITEM_NONE) return;
  int indices[RECIPE_VIEW_MAX];
  int count = RecipeView_Indices(game, indices, RECIPE_VIEW_MAX);
  if (count <= 0) { game->recipeOpen = false; return; }
  if (game->recipeIndex < 0) game->recipeIndex = 0;
  if (game->recipeIndex >= count) game->recipeIndex = count - 1;
  const Recipe *r = Recipes_Get(indices[game->recipeIndex]);
  if (!r) return;

  DrawRectangle(0,0,w,h,(Color){0,0,0,120});
  const MachineDef *m = Machine_Find(r->machine);
  GuiScreen preview={0};
  ItemStack slots[MAX_MACHINE_SLOTS] = {0};
  bool built=false;
  if (m && m->buildRecipeGui) { m->buildRecipeGui(&preview, game, r, slots, m->slotCount > 0 ? m->slotCount : MAX_MACHINE_SLOTS); built=true; }
  if (!built && strcasecmp(r->machine, RECIPE_MACHINE_CRAFTING_TABLE)==0) {
    const int slotSize=64,pad=4;
    int mainW=9*(slotSize+pad)+pad, panelW=mainW+pad*2;
    int panelX=(w-panelW)/2, panelY=(h-panelW)/2;
    int panelH=4*(slotSize+pad)+3*(slotSize+pad)+pad*2+60;
    int craftGroupW=3*(slotSize+pad)+slotSize;
    int craftX=panelX+(panelW-craftGroupW)/2+30, craftY=panelY+pad+20;
    int mainX=panelX+pad, mainY=craftY+3*(slotSize+pad)+32;
    GuiScreen_Init(&preview,panelX,panelY,panelW,panelH,"Crafting");
    for(int i=0;i<9;i++) slots[i]=r->inputs[i];
    slots[9]=*Recipe_Output(r);
    for(int yy=0;yy<3;yy++) for(int xx=0;xx<3;xx++){ int i=yy*3+xx; Gui_AddSlotEx(&preview,(Rectangle){(float)(craftX+xx*(slotSize+pad)),(float)(craftY+yy*(slotSize+pad)),(float)slotSize,(float)slotSize}, &slots[i], GUI_SLOT_FLAG_TAKE_ONLY|GUI_SLOT_FLAG_NO_QUICK, i, NULL); }
    int outX=craftX+3*(slotSize+pad)+30, outY=craftY+(3*slotSize+2*pad)/2-slotSize/2;
    Gui_AddSlotEx(&preview,(Rectangle){(float)outX,(float)outY,(float)slotSize,(float)slotSize}, &slots[9], GUI_SLOT_FLAG_TAKE_ONLY|GUI_SLOT_FLAG_OUTPUT|GUI_SLOT_FLAG_NO_QUICK, 9, NULL);
    Gui_AppendInventory(&preview, game->mainInv, 36, mainX, mainY, slotSize, pad);
    built=true;
  }
  if (!built) {
    int pw=760,ph=420,px=(w-pw)/2,py=(h-ph)/2;
    GuiScreen_Init(&preview,px,py,pw,ph,r->machine);
  }

  
  int tabY = preview.panelY - 36;
  int tabX = preview.panelX + 12;
  for (int i=0;i<count;i++) {
    const Recipe *rr = Recipes_Get(indices[i]);
    const char *mn = rr ? rr->machine : "?";
    int tw = MeasureTextEx(Ui_Font(), mn, Ui_Scale(16), 0).x + 16;
    Rectangle tr = {(float)tabX, (float)tabY, (float)tw, 28};
    bool sel = i == game->recipeIndex;
    DrawRectangleRec(tr, sel ? (Color){90,90,90,255} : (Color){45,45,45,255});
    DrawRectangleLinesEx(tr, 1, sel ? YELLOW : GRAY);
    DrawTextEx(Ui_Font(), mn, (Vector2){tr.x+8, tr.y+5}, Ui_Scale(16), 0, WHITE);
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && CheckCollisionPointRec(GetMousePosition(), tr)) game->recipeIndex = i;
    tabX += tw + 6;
  }
  const char *mname = (m && m->name[0]) ? m->name : r->machine;
  ItemId machineItem = Item_FromName(mname);
  DrawTextEx(Ui_Font(), mname, (Vector2){(float)preview.panelX+12,(float)tabY-24}, Ui_Scale(18),0,WHITE);
  Rectangle mrect = {(float)preview.panelX+12,(float)tabY-2,48,48};
  DrawRectangleRec(mrect,(Color){40,40,40,220}); DrawRectangleLinesEx(mrect,2,YELLOW);
  if (machineItem != ITEM_NONE) { ItemStack mst={machineItem,1}; DrawStackIcon(&mst,mrect.x+4,mrect.y+4,40); }

  GuiScreen_Draw(&preview, NULL);
  GuiScreen_Free(&preview);
  DrawTextEx(Ui_Font(),"R: recipe  U: uses  ESC: close",(Vector2){12,(float)(h-28)},Ui_Scale(14),0,GRAY);
}
void UiInventory_Update(GameState *game) {
  if (!game->invOpen)
    return;
  Vector2 m = GetMousePosition();
  GuiScreen tmp;
  GuiScreen *screen;
  if (game->guiOpen)
    screen = &game->gui;
  else {
    BuildInventoryScreen(game, &tmp);
    screen = &tmp;
  }

  GuiScreen right;
  bool hasRight = screen->showItemList;
  if (hasRight)
    BuildItemListScreen(game, &right);
  int hovered = -1;
  GuiScreen *slScreen = screen;
  GuiSlot *sl = Gui_HitTest(screen, m, &hovered);
  if (sl == NULL && hasRight) {
    sl = Gui_HitTest(&right, m, &hovered);
    slScreen = &right;
  }

  if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && hasRight) {
    int visible = ITEM_LIST_COLS * ITEM_LIST_ROWS;
    int maxPage = right.itemListCount > 0 ? (right.itemListCount - 1) / visible : 0;
    Rectangle leftArrow = {(float)(right.panelX + 8), (float)(right.panelY + 4), 24, 20};
    Rectangle rightArrow = {(float)(right.panelX + right.panelW - 32), (float)(right.panelY + 4), 24, 20};
    if (CheckCollisionPointRec(m, leftArrow)) game->gui.itemListScroll--;
    else if (CheckCollisionPointRec(m, rightArrow)) game->gui.itemListScroll++;
    if (game->gui.itemListScroll < 0) game->gui.itemListScroll = 0;
    if (game->gui.itemListScroll > maxPage) game->gui.itemListScroll = maxPage;
  }
  if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
    game->guiSearchActive =
        hasRight && CheckCollisionPointRec(m, right.searchRect);
  bool shift = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
  bool leftHeld = IsMouseButtonDown(MOUSE_BUTTON_LEFT);
  bool rightHeld = IsMouseButtonDown(MOUSE_BUTTON_RIGHT);
  bool leftPressed = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
  bool rightPressed = IsMouseButtonPressed(MOUSE_BUTTON_RIGHT);
  if (game->dragBtn == 2 && !rightHeld) {
    game->dragBtn = 0;
    game->dragCount = 0;
    game->dragOrigin = NULL;
  }
  if (game->dragBtn == 3 && !leftHeld) {
    game->dragBtn = 0;
    game->dragCount = 0;
    game->dragOrigin = NULL;
  }

  if (!game->guiOpen) {
    for (int i = 0; i < screen->slotCount; i++) {
      GuiSlot *cs = &screen->slots[i];
      if ((cs->flags & GUI_SLOT_FLAG_GHOST) &&
          (cs->flags & GUI_SLOT_FLAG_OUTPUT)) {
        const Recipe *r =
            Recipes_Match(RECIPE_MACHINE_CRAFTING_TABLE, game->craftInv, 9);
        const ItemStack *res = Recipe_Output(r);
        cs->ghost = (r != NULL && res != NULL) ? *res : (ItemStack){0, 0};
        cs->stack = (cs->ghost.count > 0) ? &cs->ghost : NULL;
      }
    }
  }

  if (sl != NULL) {
    bool isCraftOut = (!game->guiOpen) && (sl->flags & GUI_SLOT_FLAG_GHOST) &&
                      (sl->flags & GUI_SLOT_FLAG_OUTPUT);
    if (isCraftOut) {
      const Recipe *r =
          Recipes_Match(RECIPE_MACHINE_CRAFTING_TABLE, game->craftInv, 9);
      if (r != NULL && leftPressed) {
        const ItemStack *res = Recipe_Output(r);
        if (shift) {
          while ((r = Recipes_Match(RECIPE_MACHINE_CRAFTING_TABLE,
                                    game->craftInv, 9)) != NULL) {
            res = Recipe_Output(r);
            if (!CanAddToInventory(game->mainInv, 36, res->id, res->count))
              break;
            Recipes_Consume(r, game->craftInv, 9);
            AddToInventory(game->mainInv, 36, res->id, res->count);
          }
        } else {
          bool canTake = (game->cursorStack.count == 0) ||
                         (game->cursorStack.id == res->id &&
                          game->cursorStack.count + res->count <=
                              Item_Get(res->id)->maxStack);
          if (canTake) {
            Recipes_Consume(r, game->craftInv, 9);
            if (game->cursorStack.id == 0)
              game->cursorStack.id = res->id;
            game->cursorStack.count += res->count;
          }
        }
      }
    } else if (shift && leftHeld && !(sl->flags & GUI_SLOT_FLAG_ITEM_LIST) &&
               sl->stack != NULL && sl->stack->count > 0) {
      bool seen = false;
      for (int di = 0; di < game->dragCount; di++)
        if (game->dragStacks[di] == sl->stack) {
          seen = true;
          break;
        }
      if (!seen && game->dragCount < 128) {
        game->dragStacks[game->dragCount++] = sl->stack;
        game->dragBtn = 3;
        QuickMove(game, sl, screen);
      }
    } else if (game->dragBtn == 2 && rightHeld && !rightPressed) {
      if (sl->stack != NULL && !(sl->flags & GUI_SLOT_FLAG_TAKE_ONLY) &&
          !(sl->flags & GUI_SLOT_FLAG_ITEM_LIST) &&
          game->cursorStack.count > 0) {
        int _maxs = Item_Get(game->cursorStack.id)->maxStack;
        if ((sl->stack->count == 0 || sl->stack->id == game->cursorStack.id) &&
            sl->stack->count < _maxs) {
          bool _seen = false;
          for (int _di = 0; _di < game->dragCount; _di++)
            if (game->dragStacks[_di] == sl->stack) {
              _seen = true;
              break;
            }
          if (!_seen && game->dragCount < 128) {
            if (sl->stack->count == 0)
              sl->stack->id = game->cursorStack.id;
            sl->stack->count++;
            game->cursorStack.count--;
            if (game->cursorStack.count == 0)
              game->cursorStack.id = ITEM_NONE;
            game->dragStacks[game->dragCount++] = sl->stack;
          }
        }
      }
    } else if (sl->stack != NULL || (sl->flags & GUI_SLOT_FLAG_ITEM_LIST)) {
      if (leftPressed) {
        GuiSlot_Click(sl, &game->cursorStack, GUI_MOUSE_LEFT, slScreen);
        game->dragBtn = 0;
        game->dragCount = 0;
        game->dragOrigin = NULL;
      } else if (rightPressed && !(sl->flags & GUI_SLOT_FLAG_TAKE_ONLY)) {
        GuiSlot_Click(sl, &game->cursorStack, GUI_MOUSE_RIGHT, slScreen);
        if (game->cursorStack.count > 0) {
          game->dragBtn = 2;
          game->dragCount = 0;
          game->dragOrigin = NULL;
        } else {
          game->dragBtn = 0;
          game->dragCount = 0;
          game->dragOrigin = NULL;
        }
      }
    }
  }

  if (!game->guiOpen)
    GuiScreen_Free(&tmp);
  if (hasRight)
    GuiScreen_Free(&right);

  if (game->guiSearchActive) {
    int ch;
    while ((ch = GetCharPressed()) != 0) {
      if (ch >= 32 && ch < 127) {
        int len = (int)strlen(game->guiSearch);
        if (len < (int)sizeof(game->guiSearch) - 1) {
          game->guiSearch[len] = (char)ch;
          game->guiSearch[len + 1] = 0;
        }
      }
    }
    if (IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE)) {
      int len = (int)strlen(game->guiSearch);
      if (len > 0)
        game->guiSearch[len - 1] = 0;
    }
  }
  if (IsKeyPressed(KEY_TAB))
    game->guiSearchActive = !game->guiSearchActive;
  if (IsKeyPressed(KEY_R) || IsKeyPressed(KEY_U)) {
    int mode = IsKeyPressed(KEY_U) ? 1 : 0;
    ItemId rid = ITEM_NONE;
    if (game->recipeOpen && game->recipeItem != ITEM_NONE) rid = game->recipeItem;
    if (sl != NULL) {
      if (sl->flags & GUI_SLOT_FLAG_ITEM_LIST) {
        if (sl->index >= 0 && sl->index < slScreen->itemListCount) rid = slScreen->itemList[sl->index].id;
      } else {
        ItemStack st = Gui_GetSlotStack(sl);
        if (st.count > 0) rid = st.id;
      }
    }
    if (rid != ITEM_NONE) RecipeView_Open(game, rid, mode);
  }
  if (IsKeyPressed(KEY_ESCAPE)) {
    if (game->recipeOpen) game->recipeOpen = false;
    else { game->invOpen = false; DisableCursor(); }
  }
}

void UiInventory_Draw(GameState *game) {
  if (!game->invOpen)
    return;
  DrawRectangle(0, 0, game->w, game->h, (Color){0, 0, 0, 150});
  GuiScreen tmp;
  GuiScreen *screen;
  if (game->guiOpen)
    screen = &game->gui;
  else {
    BuildInventoryScreen(game, &tmp);
    screen = &tmp;
  }
  GuiScreen right;
  bool hasRight = screen->showItemList;
  if (hasRight)
    BuildItemListScreen(game, &right);
  if (!game->recipeOpen)
    GuiScreen_Draw(screen, &game->cursorStack);
  if (hasRight) {
    GuiScreen_Draw(&right, NULL);
    int visible = ITEM_LIST_COLS * ITEM_LIST_ROWS;
    int maxPage = right.itemListCount > 0 ? (right.itemListCount - 1) / visible : 0;
    int page = right.itemListScroll;
    Rectangle leftArrow = {(float)(right.panelX + 8), (float)(right.panelY + 4), 24, 20};
    Rectangle rightArrow = {(float)(right.panelX + right.panelW - 32), (float)(right.panelY + 4), 24, 20};
    Color lc = CheckCollisionPointRec(GetMousePosition(), leftArrow) ? YELLOW : WHITE;
    Color rc = CheckCollisionPointRec(GetMousePosition(), rightArrow) ? YELLOW : WHITE;
    DrawTextEx(Ui_Font(), "<", (Vector2){leftArrow.x+4, leftArrow.y}, Ui_Scale(20), 0, page>0?lc:GRAY);
    DrawTextEx(Ui_Font(), ">", (Vector2){rightArrow.x+4, rightArrow.y}, Ui_Scale(20), 0, page<maxPage?rc:GRAY);
    const char *pt = TextFormat("%d/%d", page+1, maxPage+1);
    Vector2 ts = MeasureTextEx(Ui_Font(), pt, Ui_Scale(18), 0);
    DrawTextEx(Ui_Font(), pt, (Vector2){right.panelX + (right.panelW-ts.x)/2, right.panelY + 5}, Ui_Scale(18), 0, WHITE);
  }
  if (!game->recipeOpen && screen->slotCount > 0 && !game->guiOpen) {
    for (int i = 0; i < screen->slotCount; i++) {
      GuiSlot *cs = &screen->slots[i];
      if ((cs->flags & GUI_SLOT_FLAG_GHOST) &&
          (cs->flags & GUI_SLOT_FLAG_OUTPUT))
        DrawTextEx(
            Ui_Font(), ">",
            (Vector2){cs->rect.x - 24, cs->rect.y + cs->rect.height / 2 - 10},
            Ui_Scale(22), 0, WHITE);
    }
  }
  if (game->recipeOpen)
    RecipeView_Draw(game, game->w, game->h);
  if (!game->guiOpen)
    GuiScreen_Free(&tmp);
  if (hasRight)
    GuiScreen_Free(&right);
  DrawTextEx(Ui_Font(), "E or ESC to close",
             (Vector2){(float)(24), (float)(game->h - 30)}, Ui_Scale(16), 0,
             WHITE);
}
