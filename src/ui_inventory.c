#include "ui_inventory.h"
#include "gui.h"
#include "capability.h"
#include "recipes.h"
#include "recipe_info.h"
#include "machines.h"
#include "fluids.h"
#include "game.h"
#include <string.h>
#include <strings.h>
#include <ctype.h>
#include <stdlib.h>
#include <stdio.h>

static uint64_t ItemMaxStack(ItemId id) { return (uint64_t)ItemStack_Max(id); }

static FluidId SlotFluid(GuiSlot *sl) {
  FluidStack fs = {0, 0};
  return GuiSlot_Fluid(sl, &fs, NULL) ? fs.id : FLUID_NONE;
}

static bool StacksMatch(ItemStack a, ItemStack b) {
  return a.id == b.id && a.fluid.id == b.fluid.id &&
         a.fluid.amount == b.fluid.amount && a.instanceId == b.instanceId;
}

static bool CanAddToInventory(const ItemStack *inv, int n, ItemStack item) {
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

static void InvTransferInto(ItemStack *inv, int n, ItemStack *item) {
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

static bool AddToInventory(ItemStack *inv, int n, ItemStack item) {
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

static void QuickMove(GameState *game, GuiSlot *sl, GuiScreen *screen) {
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

static void UpdateCraftingOutput(GuiScreen *screen, GameState *game) {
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

static void BuildInventoryScreen(GameState *game, GuiScreen *screen) {
  GuiLayout l = Gui_MakeLayout(game->w, game->h);
  GuiScreen_Init(screen, l.panelX, l.panelY, l.panelW, l.panelH, "Crafting");
  screen->showItemList = true;
  int craftGroupW = 3 * (l.slotSize + l.pad) + l.slotSize;
  int craftX = l.panelX + (l.panelW - craftGroupW) / 2 + 30;
  int craftY = l.contentY;
  Gui_AddSlotGrid(screen, craftX, craftY, 3, 3, l.slotSize, l.pad,
                  game->craftInv, GUI_SLOT_FLAG_NONE, 0);
  int outX = craftX + 3 * (l.slotSize + l.pad) + 30;
  int outY = craftY + (3 * l.slotSize + 2 * l.pad) / 2 - l.slotSize / 2;
  Gui_AddSlotEx(screen,
                (Rectangle){(float)outX, (float)outY, (float)l.slotSize,
                            (float)l.slotSize},
                NULL,
                GUI_SLOT_FLAG_TAKE_ONLY | GUI_SLOT_FLAG_OUTPUT |
                    GUI_SLOT_FLAG_GHOST | GUI_SLOT_FLAG_NO_QUICK,
                0, NULL);
  Gui_AppendInventory(screen, game->mainInv, INV_SLOTS, l.mainX, l.mainY, l.slotSize,
                      l.pad);
  UpdateCraftingOutput(screen, game);
}

static ItemStack *cachedItemList;
static unsigned char *cachedItemKind;
static unsigned char *cachedItemRank;
static int cachedItemCount;
static int cachedItemCap;
static char cachedItemSearch[64];
static uint8_t cachedTechTier;
static bool cachedItemValid;

static int SearchMatchRank(const char *hay, const char *needle) {
  if (strcmp(hay, needle) == 0)
    return 0;
  if (strncmp(hay, needle, strlen(needle)) == 0)
    return 1;
  return 2;
}

typedef struct {
  ItemStack stack;
  unsigned char kind;
  unsigned char rank;
  int seq;
} ItemListSortEntry;

static int ItemListSortCmp(const void *a, const void *b) {
  const ItemListSortEntry *ea = a;
  const ItemListSortEntry *eb = b;
  if (ea->rank != eb->rank)
    return (int)ea->rank - (int)eb->rank;
  return ea->seq - eb->seq;
}

static void RebuildItemListCache(const char *search, uint8_t techTier) {
  int needed = Item_Count() + Fluid_Count();
  if (needed > cachedItemCap) {
    free(cachedItemList);
    free(cachedItemKind);
    free(cachedItemRank);
    cachedItemList =
        malloc(sizeof(ItemStack) * (size_t)(needed > 0 ? needed : 1));
    cachedItemKind =
        malloc(sizeof(unsigned char) * (size_t)(needed > 0 ? needed : 1));
    cachedItemRank =
        malloc(sizeof(unsigned char) * (size_t)(needed > 0 ? needed : 1));
    cachedItemCap = needed;
    cachedItemValid = false;
  }
  if (cachedItemValid && cachedTechTier == techTier &&
      strcmp(cachedItemSearch, search) == 0)
    return;
  char needle[64];
  int slen = 0;
  for (const char *p = search; *p && slen < (int)sizeof(needle) - 1; p++)
    needle[slen++] = (char)tolower((unsigned char)*p);
  while (slen > 0 && (needle[slen - 1] == ' ' || needle[slen - 1] == '\t'))
    needle[--slen] = 0;
  needle[slen] = 0;
  cachedItemCount = 0;
  int n = Item_Count();
  for (int i = 1; i < n; i++) {
    Item *it = Item_Get((ItemId)i);
    if (it->type == ITEM_TYPE_NONE || it->name == NULL || it->name[0] == 0)
      continue;
    if (it->scienceTier > techTier) {
      bool nextScience = it->scienceTier == (uint8_t)(techTier + 1) &&
                         Item_HasTag((ItemId)i, "science");
      if (!nextScience)
        continue;
    }
    int rank = 2;
    if (needle[0]) {
      char hay[64];
      int hl = 0;
      for (const char *p = it->name; *p && hl < (int)sizeof(hay) - 1; p++)
        hay[hl++] = (char)tolower((unsigned char)*p);
      hay[hl] = 0;
      if (strstr(hay, needle) == NULL)
        continue;
      rank = SearchMatchRank(hay, needle);
    }
    cachedItemKind[cachedItemCount] = ITEM_LIST_ENTRY_ITEM;
    cachedItemRank[cachedItemCount] = (unsigned char)rank;
    cachedItemList[cachedItemCount] = (ItemStack){(ItemId)i, 1};
    cachedItemList[cachedItemCount].durability = it->durability;
    cachedItemCount++;
  }
  int fn = Fluid_Count();
  for (int i = 1; i < fn; i++) {
    Fluid *fl = Fluid_Get((FluidId)i);
    if (fl == NULL || fl->name == NULL || fl->name[0] == 0)
      continue;
    if (fl->scienceTier > techTier)
      continue;
    int rank = 2;
    if (needle[0]) {
      const char *candidates[2] = {fl->displayName, fl->name};
      rank = 3;
      for (int ci = 0; ci < 2; ci++) {
        const char *cand = candidates[ci];
        if (cand == NULL || cand[0] == 0)
          continue;
        char hay[64];
        int hl = 0;
        for (const char *p = cand; *p && hl < (int)sizeof(hay) - 1; p++)
          hay[hl++] = (char)tolower((unsigned char)*p);
        hay[hl] = 0;
        if (strstr(hay, needle) != NULL) {
          int r = SearchMatchRank(hay, needle);
          if (r < rank)
            rank = r;
        }
      }
      if (rank > 2)
        continue;
    }
    cachedItemKind[cachedItemCount] = ITEM_LIST_ENTRY_FLUID;
    cachedItemRank[cachedItemCount] = (unsigned char)rank;
    cachedItemList[cachedItemCount++] = (ItemStack){(ItemId)i, 1};
  }
  if (needle[0] && cachedItemCount > 1) {
    ItemListSortEntry *entries =
        malloc(sizeof(ItemListSortEntry) * (size_t)cachedItemCount);
    if (entries != NULL) {
      for (int i = 0; i < cachedItemCount; i++) {
        entries[i].stack = cachedItemList[i];
        entries[i].kind = cachedItemKind[i];
        entries[i].rank = cachedItemRank[i];
        entries[i].seq = i;
      }
      qsort(entries, (size_t)cachedItemCount, sizeof(ItemListSortEntry),
            ItemListSortCmp);
      for (int i = 0; i < cachedItemCount; i++) {
        cachedItemList[i] = entries[i].stack;
        cachedItemKind[i] = entries[i].kind;
        cachedItemRank[i] = entries[i].rank;
      }
      free(entries);
    }
  }
  strncpy(cachedItemSearch, search, sizeof(cachedItemSearch) - 1);
  cachedItemSearch[sizeof(cachedItemSearch) - 1] = 0;
  cachedTechTier = techTier;
  cachedItemValid = true;
}

static ItemId ResolveItemPullTarget(const char *query) {
  ItemId only = ITEM_NONE;
  int itemMatches = 0;
  for (int i = 0; i < cachedItemCount; i++) {
    if (cachedItemKind[i] != ITEM_LIST_ENTRY_ITEM)
      continue;
    itemMatches++;
    only = cachedItemList[i].id;
  }
  if (itemMatches == 1)
    return only;
  if (query == NULL || query[0] == '\0')
    return ITEM_NONE;
  for (int pass = 0; pass < 2; pass++) {
    ItemId found = ITEM_NONE;
    int foundCount = 0;
    for (ItemId id = 1; id < Item_Count(); id++) {
      Item *it = Item_Get(id);
      const char *name = it != NULL ? (pass == 0 ? it->displayName : it->name)
                                    : NULL;
      if (name != NULL && strcasecmp(name, query) == 0) {
        found = id;
        foundCount++;
      }
    }
    if (foundCount == 1)
      return found;
  }
  return ITEM_NONE;
}

static Rectangle itemPullBtnRect;

#define ITEM_HISTORY_ROWS (ITEM_HISTORY_SLOTS / ITEM_LIST_COLS)

static ItemStack itemHistoryStacks[ITEM_HISTORY_SLOTS];

static int ItemListHistoryY(int panelY) {
  int step = GUI_SLOT_SIZE + GUI_SLOT_PAD;
  int gridY = GUI_SLOT_PAD + 28;
  return panelY + gridY + ITEM_LIST_ROWS * step + GUI_SLOT_PAD + 12;
}

static void BuildItemListScreen(GameState *game, GuiScreen *screen) {
  const int slotSize = GUI_SLOT_SIZE, pad = GUI_SLOT_PAD;
  int width = ITEM_LIST_COLS * (slotSize + pad) + pad;
  int x = game->w - width, y = 0, gridY = pad + 28;
  int step = slotSize + pad;
  int historyY = ItemListHistoryY(y);
  int searchY = historyY + ITEM_HISTORY_ROWS * step + pad;
  int height = searchY + 22 + pad + 16 - y;
  GuiScreen_Init(screen, x, y, width, height, "Items");
  screen->itemListScroll = game->gui.itemListScroll;
  strncpy(screen->search, game->guiSearch, sizeof(screen->search) - 1);
  screen->search[sizeof(screen->search) - 1] = 0;
  screen->searchActive =
      game->guiSearchActive && !game->guiSearchTargetSlots;
  screen->searchSelectAll = game->guiSearchActive && game->guiSearchSelectAll;
  screen->showSearch = true;
  screen->searchPlaceholder = "search...";
  itemPullBtnRect = (Rectangle){(float)(x + pad), (float)searchY, 52.0f, 52.0f};
  screen->searchRect = (Rectangle){(float)(x + pad + 56), (float)searchY,
                                   (float)(width - 2 * pad - 56), 52.0f};
  RebuildItemListCache(game->guiSearch, World_GetTechTier(&game->world));
  screen->itemList = cachedItemList;
  screen->itemListKind = cachedItemKind;
  screen->itemListBorrowed = true;
  screen->itemListCap = cachedItemCap;
  screen->itemListCount = cachedItemList != NULL ? cachedItemCount : 0;
  int visible = ITEM_LIST_COLS * ITEM_LIST_ROWS;
  int maxPage =
      screen->itemListCount > 0 ? (screen->itemListCount - 1) / visible : 0;
  int page = screen->itemListScroll;
  if (page < 0)
    page = 0;
  if (page > maxPage)
    page = maxPage;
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
    int slotIdx =
        Gui_AddSlot(screen,
                    (Rectangle){(float)(x + pad + c * (slotSize + pad)),
                                (float)(y + gridY + r * (slotSize + pad)),
                                (float)slotSize, (float)slotSize},
                    st, flags, idx);
    if (slotIdx >= 0 && (flags & GUI_SLOT_FLAG_FLUID_LIST))
      screen->slots[slotIdx].fluidEntry = (FluidId)screen->itemList[idx].id;
  }
  uint8_t techTier = World_GetTechTier(&game->world);
  for (int i = 0; i < ITEM_HISTORY_SLOTS; i++) {
    itemHistoryStacks[i] = (ItemStack){0};
    unsigned histFlags = GUI_SLOT_FLAG_ITEM_LIST | GUI_SLOT_FLAG_HISTORY |
                         GUI_SLOT_FLAG_NO_QUICK;
    FluidId histFluid = FLUID_NONE;
    if (i < game->world.itemHistoryCount &&
        game->world.itemHistory[i] != ITEM_NONE) {
      ItemId stored = game->world.itemHistory[i];
      if (ItemHistory_IsFluid(stored)) {
        FluidId hf = ItemHistory_FluidOf(stored);
        const Fluid *hfl = Fluid_Get(hf);
        if (hfl == NULL || hfl->scienceTier <= techTier) {
          histFluid = hf;
          itemHistoryStacks[i] = (ItemStack){(ItemId)histFluid, 1, {0, 0}};
          histFlags |= GUI_SLOT_FLAG_FLUID_LIST;
        }
      } else {
        Item *histItem = Item_Get(stored);
        bool nextScience = histItem != NULL &&
                           histItem->scienceTier == (uint8_t)(techTier + 1) &&
                           Item_HasTag(stored, "science");
        if (histItem == NULL || histItem->scienceTier <= techTier ||
            nextScience) {
          itemHistoryStacks[i] = (ItemStack){stored, 1, {0, 0}};
          itemHistoryStacks[i].durability =
              histItem != NULL ? histItem->durability : 0;
        }
      }
    }
    int r = i / ITEM_LIST_COLS, c = i % ITEM_LIST_COLS;
    int histSlotIdx = Gui_AddSlot(
        screen,
        (Rectangle){(float)(x + pad + c * step), (float)(historyY + r * step),
                    (float)slotSize, (float)slotSize},
        itemHistoryStacks[i].count > 0 ? &itemHistoryStacks[i] : NULL,
        histFlags, i);
    if (histSlotIdx >= 0 && histFluid != FLUID_NONE)
      screen->slots[histSlotIdx].fluidEntry = histFluid;
  }
}

static void BuildBookmarkListScreen(GameState *game, GuiScreen *screen) {
  const int slotSize = GUI_SLOT_SIZE, pad = GUI_SLOT_PAD;
  int width = ITEM_LIST_COLS * (slotSize + pad) + pad;
  int x = 0, y = 0, gridY = pad + 28;
  int step = slotSize + pad;
  int height = gridY + ITEM_LIST_ROWS * step + pad + 16 - y;
  GuiScreen_Init(screen, x, y, width, height, "Bookmarks");
  uint8_t techTier = World_GetTechTier(&game->world);
  int cap = game->world.itemBookmarkCount;
  if (cap < 1)
    cap = 1;
  screen->itemList = malloc(sizeof(ItemStack) * (size_t)cap);
  screen->itemListKind = malloc(sizeof(unsigned char) * (size_t)cap);
  screen->itemListBorrowed = false;
  screen->itemListCap = cap;
  screen->itemListCount = 0;
  if (screen->itemList != NULL && screen->itemListKind != NULL) {
    int n = game->world.itemBookmarkCount;
    if (n > ITEM_BOOKMARK_SLOTS)
      n = ITEM_BOOKMARK_SLOTS;
    for (int i = 0; i < n; i++) {
      ItemBookmarkEntry *bm = &game->world.itemBookmarks[i];
      if (bm->kind == ITEM_BOOKMARK_ENTRY_FLUID) {
        Fluid *fl = Fluid_Get((FluidId)bm->id);
        if (fl == NULL || fl->name == NULL || fl->name[0] == 0)
          continue;
        if (fl->scienceTier > techTier)
          continue;
        screen->itemListKind[screen->itemListCount] = ITEM_LIST_ENTRY_FLUID;
        screen->itemList[screen->itemListCount++] =
            (ItemStack){(ItemId)bm->id, 1};
      } else if (bm->kind == ITEM_BOOKMARK_ENTRY_ITEM) {
        Item *it = Item_Get((ItemId)bm->id);
        if (it == NULL || it->type == ITEM_TYPE_NONE || it->name == NULL ||
            it->name[0] == 0)
          continue;
        if (it->scienceTier > techTier) {
          bool nextScience = it->scienceTier == (uint8_t)(techTier + 1) &&
                             Item_HasTag((ItemId)bm->id, "science");
          if (!nextScience)
            continue;
        }
        screen->itemListKind[screen->itemListCount] = ITEM_LIST_ENTRY_ITEM;
        screen->itemList[screen->itemListCount++] =
            (ItemStack){(ItemId)bm->id, 1};
      }
    }
  }
  int visible = ITEM_LIST_COLS * ITEM_LIST_ROWS;
  int maxPage =
      screen->itemListCount > 0 ? (screen->itemListCount - 1) / visible : 0;
  int page = game->guiBookmarkScroll;
  if (page < 0)
    page = 0;
  if (page > maxPage)
    page = maxPage;
  screen->itemListScroll = page;
  game->guiBookmarkScroll = page;
  int start = page * visible;
  for (int v = 0; v < visible; v++) {
    int idx = start + v, r = v / ITEM_LIST_COLS, c = v % ITEM_LIST_COLS;
    if (idx >= screen->itemListCount)
      break;
    unsigned flags = GUI_SLOT_FLAG_ITEM_LIST | GUI_SLOT_FLAG_NO_QUICK;
    if (screen->itemListKind[idx] == ITEM_LIST_ENTRY_FLUID)
      flags |= GUI_SLOT_FLAG_FLUID_LIST;
    int slotIdx =
        Gui_AddSlot(screen,
                    (Rectangle){(float)(x + pad + c * (slotSize + pad)),
                                (float)(y + gridY + r * (slotSize + pad)),
                                (float)slotSize, (float)slotSize},
                    &screen->itemList[idx], flags, idx);
    if (slotIdx >= 0 && (flags & GUI_SLOT_FLAG_FLUID_LIST))
      screen->slots[slotIdx].fluidEntry = (FluidId)screen->itemList[idx].id;
  }
}

static bool RecipeHasFluidIngredient(const Recipe *r, FluidId fid, bool input) {
  int n = input ? r->inputCount : r->outputCount;
  const Ingredient *ings = input ? r->inputs : r->outputs;
  for (int i = 0; i < n; i++)
    if (ings[i].kind == INGREDIENT_FLUID && ings[i].fluid == fid &&
        ings[i].amount > 0)
      return true;
  return false;
}

static int RecipeView_Indices(GameState *game, int *out, int max) {
  uint8_t tech = World_GetTechTier(&game->world);
  int n = 0;
  if (game->recipeView.fluid != FLUID_NONE) {
    int total = Recipes_Count();
    for (int i = 0; i < total && n < max; i++) {
      const Recipe *r = Recipes_Get(i);
      if (r == NULL || r->scienceTier > tech)
        continue;
      if (RecipeHasFluidIngredient(r, game->recipeView.fluid,
                                   game->recipeView.mode == 1))
        out[n++] = i;
    }
    return n;
  }
  if (game->recipeView.machine[0] != '\0') {
    int total = Recipes_Count();
    for (int i = 0; i < total && n < max; i++) {
      const Recipe *r = Recipes_Get(i);
      if (r == NULL || r->scienceTier > tech)
        continue;
      if (strcmp(r->machine, game->recipeView.machine) != 0)
        continue;
      out[n++] = i;
    }
    return n;
  }
  if (game->recipeView.item == ITEM_NONE)
    return 0;
  int count = game->recipeView.mode == 0
                  ? Recipes_FindByOutput(game->recipeView.item, out, max)
                  : Recipes_FindByInput(game->recipeView.item, out, max);
  for (int i = 0; i < count; i++) {
    const Recipe *r = Recipes_Get(out[i]);
    if (r == NULL || r->scienceTier > tech)
      continue;
    out[n++] = out[i];
  }
  return n;
}

static int RecipeView_PickInitialIndex(const int *indices, int count) {
  for (int i = 0; i < count; i++) {
    const Recipe *r = Recipes_Get(indices[i]);
    if (r != NULL && strcmp(r->machine, RECIPE_MACHINE_CRAFTING_TABLE) == 0)
      return i;
  }
  return 0;
}

static void RecipeView_HistoryPush(GameState *game) {
  RecipeViewState *v = &game->recipeView;
  if (v->historyCount == 0)
    v->historyPos = -1;
  RecipeViewEntry e;
  e.item = v->item;
  e.fluid = v->fluid;
  e.mode = v->mode;
  e.index = v->index;
  snprintf(e.machine, sizeof(e.machine), "%s", v->machine);
  if (v->historyPos >= 0 && v->historyPos < v->historyCount) {
    RecipeViewEntry *cur = &v->history[v->historyPos];
    if (cur->item == e.item && cur->fluid == e.fluid && cur->mode == e.mode &&
        cur->index == e.index && strcmp(cur->machine, e.machine) == 0)
      return;
  }
  v->historyCount = v->historyPos + 1;
  if (v->historyCount >= RECIPE_VIEW_HISTORY_MAX) {
    memmove(&v->history[0], &v->history[1],
            sizeof(v->history[0]) * (RECIPE_VIEW_HISTORY_MAX - 1));
    v->historyCount = RECIPE_VIEW_HISTORY_MAX - 1;
  }
  v->history[v->historyCount++] = e;
  v->historyPos = v->historyCount - 1;
}

static bool RecipeView_HistoryGo(GameState *game, int delta) {
  RecipeViewState *v = &game->recipeView;
  int pos = v->historyPos + delta;
  if (pos < 0 || pos >= v->historyCount)
    return false;
  v->historyPos = pos;
  RecipeViewEntry *e = &v->history[pos];
  v->item = e->item;
  v->fluid = e->fluid;
  v->mode = e->mode;
  v->index = e->index;
  snprintf(v->machine, sizeof(v->machine), "%s", e->machine);
  v->open = true;
  return true;
}

static bool RecipeView_Open(GameState *game, ItemId id, int mode) {
  RecipeViewState prev = game->recipeView;
  game->recipeView.machine[0] = '\0';
  game->recipeView.fluid = FLUID_NONE;
  game->recipeView.item = id;
  game->recipeView.mode = mode;
  int max = Recipes_Count();
  int *indices = max > 0 ? malloc((size_t)max * sizeof(int)) : NULL;
  int count = indices != NULL ? RecipeView_Indices(game, indices, max) : 0;
  int pick = count > 0 ? RecipeView_PickInitialIndex(indices, count) : 0;
  free(indices);
  if (count <= 0) {
    RecipeInfoPage info;
    if (!RecipeInfo_Build(game, &info)) {
      game->recipeView = prev;
      return false;
    }
  }
  game->recipeView.open = true;
  game->recipeView.index = pick;
  RecipeView_HistoryPush(game);
  return true;
}

static bool RecipeView_OpenFluid(GameState *game, FluidId id, int mode) {
  RecipeViewState prev = game->recipeView;
  game->recipeView.fluid = id;
  game->recipeView.mode = mode;
  game->recipeView.item = ITEM_NONE;
  game->recipeView.machine[0] = '\0';
  int max = Recipes_Count();
  int *indices = max > 0 ? malloc((size_t)max * sizeof(int)) : NULL;
  int count = indices != NULL ? RecipeView_Indices(game, indices, max) : 0;
  int pick = count > 0 ? RecipeView_PickInitialIndex(indices, count) : 0;
  free(indices);
  if (count <= 0) {
    RecipeInfoPage info;
    if (!RecipeInfo_Build(game, &info)) {
      game->recipeView = prev;
      return false;
    }
  }
  game->recipeView.open = true;
  game->recipeView.index = pick;
  RecipeView_HistoryPush(game);
  return true;
}

static bool RecipeView_OpenMachine(GameState *game, const MachineDef *m) {
  if (m == NULL)
    return false;
  RecipeViewState prev = game->recipeView;
  const char *mid =
      (m->recipeId != NULL && m->recipeId[0] != '\0') ? m->recipeId : m->id;
  snprintf(game->recipeView.machine, sizeof(game->recipeView.machine), "%s",
           mid);
  game->recipeView.fluid = FLUID_NONE;
  game->recipeView.item = ITEM_NONE;
  game->recipeView.mode = 0;
  int max = Recipes_Count();
  int *indices = max > 0 ? malloc((size_t)max * sizeof(int)) : NULL;
  int count = indices != NULL ? RecipeView_Indices(game, indices, max) : 0;
  free(indices);
  if (count <= 0) {
    game->recipeView = prev;
    return false;
  }
  game->recipeView.open = true;
  game->recipeView.index = 0;
  RecipeView_HistoryPush(game);
  return true;
}

static void RecipeView_Activate(GameState *game, ItemId id, int mode,
                                bool pushHistory) {
  const MachineDef *machine = NULL;
  if (mode == 1) {
    Item *it = Item_Get(id);
    if (it != NULL && it->type == ITEM_TYPE_BLOCK && it->blockId != 0)
      machine = Block_GetMachineDef((BlockId)it->blockId);
  }
  bool ok = false;
  if (machine != NULL)
    ok = RecipeView_OpenMachine(game, machine);
  if (!ok)
    ok = RecipeView_Open(game, id, mode);
  if (pushHistory)
    ItemHistory_Push(&game->world, id);
}

static void RecipeView_OpenTarget(GameState *game, ItemId item, FluidId fluid,
                                  int mode) {
  if (fluid != FLUID_NONE) {
    RecipeView_OpenFluid(game, fluid, mode);
    ItemHistory_PushFluid(&game->world, fluid);
  } else if (item != ITEM_NONE)
    RecipeView_Activate(game, item, mode, true);
}

static void RecipeView_BookmarkTarget(GameState *game, ItemId item,
                                      FluidId fluid) {
  if (fluid != FLUID_NONE)
    ItemBookmark_Toggle(&game->world, ITEM_BOOKMARK_ENTRY_FLUID,
                        (uint16_t)fluid);
  else if (item != ITEM_NONE)
    ItemBookmark_Toggle(&game->world, ITEM_BOOKMARK_ENTRY_ITEM, (uint16_t)item);
}

static ItemId bookmarkSweepItem = ITEM_NONE;
static FluidId bookmarkSweepFluid = FLUID_NONE;
static bool bookmarkSweepActive = false;
static double bookmarkSweepStart = 0.0;

#define BOOKMARK_SWEEP_BUFFER_SECS 0.20

static void BookmarkSweepReset(void) {
  bookmarkSweepActive = false;
  bookmarkSweepItem = ITEM_NONE;
  bookmarkSweepFluid = FLUID_NONE;
  bookmarkSweepStart = 0.0;
}

static bool BookmarkSweepConsume(ItemId item, FluidId fluid) {
  if (item == ITEM_NONE && fluid == FLUID_NONE)
    return false;
  double now = GetTime();
  if (!bookmarkSweepActive) {
    bookmarkSweepActive = true;
    bookmarkSweepStart = now;
    bookmarkSweepItem = item;
    bookmarkSweepFluid = fluid;
    return true;
  }
  if (item == bookmarkSweepItem && fluid == bookmarkSweepFluid)
    return false;
  if (now - bookmarkSweepStart < BOOKMARK_SWEEP_BUFFER_SECS)
    return false;
  bookmarkSweepItem = item;
  bookmarkSweepFluid = fluid;
  return true;
}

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

static void UiSortForSlot(GameState *game, GuiSlot *slot) {
  if (slot != NULL && slot->stack != NULL && !slot->worldBound &&
      slot->stack >= &game->mainInv[0] && slot->stack < &game->mainInv[INV_SLOTS]) {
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

static bool RecipeView_SlotTarget(GuiSlot *sl, GuiScreen *slScreen,
                                  ItemId *item, FluidId *fluid) {
  if (sl == NULL)
    return false;
  FluidId fid = SlotFluid(sl);
  if (fid != FLUID_NONE) {
    *fluid = fid;
    return true;
  }
  ItemId id = ITEM_NONE;
  if (sl->flags & GUI_SLOT_FLAG_HISTORY) {
    ItemStack st = Gui_GetSlotStack(sl);
    if (st.count > 0)
      id = st.id;
  } else if (sl->flags & GUI_SLOT_FLAG_ITEM_LIST) {
    if (slScreen != NULL && slScreen->itemList != NULL && sl->index >= 0 &&
        sl->index < slScreen->itemListCount)
      id = slScreen->itemList[sl->index].id;
  } else {
    ItemStack st = Gui_GetSlotStack(sl);
    if (st.count > 0)
      id = st.id;
  }
  if (id == ITEM_NONE)
    return false;
  *item = id;
  return true;
}

#define TAG_MATCH_CACHE_MAX 256
typedef struct {
  char key[192];
  ItemId *ids;
  int count;
} TagMatchCacheEntry;

static TagMatchCacheEntry tagMatchCache[TAG_MATCH_CACHE_MAX];
static int tagMatchCacheCount;
static uint8_t tagMatchCacheTier;
static bool tagMatchCacheTierSet;

static void TagMatchCacheFree(void) {
  for (int i = 0; i < tagMatchCacheCount; i++)
    free(tagMatchCache[i].ids);
  tagMatchCacheCount = 0;
}

typedef bool (*TagMatchPred)(ItemId id, const void *ud);

static bool TagMatchPredAccept(ItemId id, const void *ud) {
  return Item_HasTag(id, (const char *)ud);
}

static bool TagMatchPredIngredient(ItemId id, const void *ud) {
  return Ingredient_MatchesItem((const Ingredient *)ud, id);
}

static TagMatchCacheEntry TagMatchGet(const char *key, uint8_t techTier,
                                      TagMatchPred pred, const void *ud) {
  if (!tagMatchCacheTierSet || tagMatchCacheTier != techTier) {
    TagMatchCacheFree();
    tagMatchCacheTier = techTier;
    tagMatchCacheTierSet = true;
  }
  for (int i = 0; i < tagMatchCacheCount; i++)
    if (strcmp(tagMatchCache[i].key, key) == 0)
      return tagMatchCache[i];
  if (tagMatchCacheCount == TAG_MATCH_CACHE_MAX)
    TagMatchCacheFree();
  int count = 0;
  for (int id = 1; id < (int)Item_Count(); id++) {
    const Item *cand = Item_Get((ItemId)id);
    if (cand != NULL && cand->scienceTier <= techTier && pred((ItemId)id, ud))
      count++;
  }
  ItemId *ids = count > 0 ? malloc((size_t)count * sizeof(ItemId)) : NULL;
  TagMatchCacheEntry e = {0};
  if (ids != NULL) {
    int n = 0;
    for (int id = 1; id < (int)Item_Count() && n < count; id++) {
      const Item *cand = Item_Get((ItemId)id);
      if (cand != NULL && cand->scienceTier <= techTier &&
          pred((ItemId)id, ud))
        ids[n++] = (ItemId)id;
    }
    e.ids = ids;
    e.count = n;
  }
  snprintf(e.key, sizeof(e.key), "%s", key);
  tagMatchCache[tagMatchCacheCount++] = e;
  return e;
}

static void IngredientMatchKey(const Ingredient *ing, char *out, size_t cap) {
  size_t o = 0;
  out[0] = '\0';
  for (int i = 0; i < ing->tagCount && o + 1 < cap; i++) {
    int n = snprintf(out + o, cap - o, "%s%s", i > 0 ? "|" : "", ing->tags[i]);
    if (n > 0)
      o += (size_t)n;
  }
}

static void RecipeViewFillSlots(const Recipe *r, const MachineDef *m,
                                ItemStack *slots, uint8_t techTier) {
  int sc = m->slotCount;
  int slotIng[sc > 0 ? sc : 1];
  for (int si = 0; si < sc; si++)
    slotIng[si] = -1;
  for (int si = 0, ii = 0; si < sc && ii < r->inputCount; si++) {
    if (m->slots[si].role == MACHINE_SLOT_OUTPUT ||
        m->slots[si].role == MACHINE_SLOT_AUX)
      continue;
    while (ii < r->inputCount &&
           (r->inputs[ii].amount == 0 ||
            (r->inputs[ii].kind == INGREDIENT_FLUID && m->fluidTankCount > 0)))
      ii++;
    if (ii < r->inputCount) {
      slotIng[si] = ii;
      Ingredient_ToStack(&r->inputs[ii++], &slots[si]);
    }
  }
  for (int si = 0, oi = 0; si < sc && oi < r->outputCount; si++) {
    if (m->slots[si].role != MACHINE_SLOT_OUTPUT)
      continue;
    while (oi < r->outputCount &&
           (r->outputs[oi].amount == 0 ||
            (r->outputs[oi].kind == INGREDIENT_FLUID && m->fluidTankCount > 0)))
      oi++;
    if (oi < r->outputCount)
      Ingredient_ToStack(&r->outputs[oi++], &slots[si]);
  }
  for (int si = 0; si < sc; si++) {
    if (slots[si].count != 0 || !m->slots[si].acceptTag)
      continue;
    char key[192];
    snprintf(key, sizeof(key), "slot|%s", m->slots[si].acceptTag);
    TagMatchCacheEntry tm =
        TagMatchGet(key, techTier, TagMatchPredAccept, m->slots[si].acceptTag);
    if (tm.count > 0) {
      int pick = (int)(GetTime() * 1.0) % tm.count;
      slots[si] = (ItemStack){tm.ids[pick], 1, {0, 0}};
      Item *pickItem = Item_Get(tm.ids[pick]);
      slots[si].durability = pickItem != NULL ? pickItem->durability : 0;
    }
  }
  for (int si = 0; si < sc; si++) {
    int ii = slotIng[si];
    if (ii < 0 || r->inputs[ii].kind != INGREDIENT_TAG)
      continue;
    const Ingredient *ing = &r->inputs[ii];
    char key[192];
    IngredientMatchKey(ing, key, sizeof(key));
    TagMatchCacheEntry tm =
        TagMatchGet(key, techTier, TagMatchPredIngredient, ing);
    if (tm.count <= 0) {
      slots[si] = (ItemStack){0};
      continue;
    }
    int pick = (int)(GetTime() * 1.0) % tm.count;
    slots[si] = (ItemStack){tm.ids[pick], ing->amount, {0, 0}};
    Item *pickItem = Item_Get(tm.ids[pick]);
    slots[si].durability = pickItem != NULL ? pickItem->durability : 0;
  }
}

static void RecipeViewMarkChances(const Recipe *r, const MachineDef *m,
                                  GuiScreen *preview) {
  static char chanceText[16][8];
  int textCount = 0;
  int oi = 0;
  for (int i = 0; i < preview->slotCount && oi < r->outputCount; i++) {
    GuiSlot *sl = &preview->slots[i];
    if ((sl->flags & GUI_SLOT_FLAG_OUTPUT) == 0)
      continue;
    while (oi < r->outputCount && (r->outputs[oi].amount == 0 ||
                                   (r->outputs[oi].kind == INGREDIENT_FLUID &&
                                    m != NULL && m->fluidTankCount > 0)))
      oi++;
    if (oi >= r->outputCount)
      break;
    if (r->outputChance != NULL && r->outputChance[oi] < 100 &&
        textCount < 16) {
      snprintf(chanceText[textCount], sizeof(chanceText[0]), "%u%%",
               (unsigned)r->outputChance[oi]);
      sl->cornerText = chanceText[textCount++];
    }
    oi++;
  }
}

static void RecipeViewFillTanks(const Recipe *r, const MachineDef *m,
                                GuiScreen *preview) {
  if (m == NULL || m->fluidTankCount <= 0)
    return;
  int inIdx = 0, outIdx = 0;
  for (int i = 0; i < preview->slotCount; i++) {
    GuiSlot *sl = &preview->slots[i];
    if ((sl->flags & GUI_SLOT_FLAG_FLUID_TANK) == 0)
      continue;
    int t = sl->fluidTank;
    if (t < 0 || t >= m->fluidTankCount)
      continue;
    if (m->fluidTanks[t].input) {
      while (inIdx < r->inputCount &&
             (r->inputs[inIdx].kind != INGREDIENT_FLUID ||
              r->inputs[inIdx].amount == 0))
        inIdx++;
      if (inIdx < r->inputCount) {
        sl->ghostFluid = (FluidStack){r->inputs[inIdx].fluid,
                                      (uint32_t)r->inputs[inIdx].amount};
        inIdx++;
      }
    } else if (m->fluidTanks[t].output) {
      while (outIdx < r->outputCount &&
             (r->outputs[outIdx].kind != INGREDIENT_FLUID ||
              r->outputs[outIdx].amount == 0))
        outIdx++;
      if (outIdx < r->outputCount) {
        sl->ghostFluid = (FluidStack){r->outputs[outIdx].fluid,
                                      (uint32_t)r->outputs[outIdx].amount};
        outIdx++;
      }
    }
  }
}

static ItemId RecipeView_MachineBlockItem(const char *machineId) {
  if (machineId == NULL || machineId[0] == '\0')
    return ITEM_NONE;
  for (BlockId b = 1; b < Block_Count(); b++) {
    const MachineDef *md = Block_GetMachineDef(b);
    if (md == NULL)
      continue;
    if (strcmp(md->id, machineId) != 0 &&
        !(md->recipeId != NULL && strcmp(md->recipeId, machineId) == 0))
      continue;
    ItemId item = Item_ForBlock(b);
    if (item == ITEM_NONE) {
      BlockType *bt = Block_GetType(b);
      if (bt != NULL && bt->drop != BLOCK_AIR)
        item = Item_ForBlock(bt->drop);
    }
    if (item != ITEM_NONE)
      return item;
  }
  const MachineDef *m = Machine_Find(machineId);
  if (m != NULL && m->name[0] != '\0')
    return Item_FromName(m->name);
  return Item_FromName(machineId);
}

static bool RecipeViewBuildFilteredDef(const Recipe *r, const MachineDef *m,
                                       const ItemStack *slots,
                                       MachineDef *outDef,
                                       MachineSlot *outSlots,
                                       MachineFluidTankDef *outTanks,
                                       ItemStack *outStacks) {
  if (m == NULL || m->slotCount <= 0)
    return false;
  int fn = 0;
  for (int i = 0; i < m->slotCount; i++) {
    if (slots[i].id == ITEM_NONE || slots[i].count == 0)
      continue;
    outSlots[fn] = m->slots[i];
    outStacks[fn] = slots[i];
    fn++;
  }
  int tn = 0, inIdx = 0, outIdx = 0;
  for (int t = 0; t < m->fluidTankCount; t++) {
    bool filled = false;
    if (m->fluidTanks[t].input) {
      while (inIdx < r->inputCount &&
             (r->inputs[inIdx].kind != INGREDIENT_FLUID ||
              r->inputs[inIdx].amount == 0))
        inIdx++;
      if (inIdx < r->inputCount) {
        filled = true;
        inIdx++;
      }
    } else if (m->fluidTanks[t].output) {
      while (outIdx < r->outputCount &&
             (r->outputs[outIdx].kind != INGREDIENT_FLUID ||
              r->outputs[outIdx].amount == 0))
        outIdx++;
      if (outIdx < r->outputCount) {
        filled = true;
        outIdx++;
      }
    }
    if (filled)
      outTanks[tn++] = m->fluidTanks[t];
  }
  *outDef = *m;
  outDef->slots = outSlots;
  outDef->slotCount = fn;
  if (tn > 0)
    memcpy(outDef->fluidTanks, outTanks, (size_t)tn * sizeof(*outTanks));
  outDef->fluidTankCount = tn;
  outDef->providenceSlot = MACHINE_PROVIDENCE_SLOT_NEVER;
  return true;
}

static uint64_t RecipeView_InvCountIngredient(GameState *game,
                                              const Ingredient *ing) {
  uint64_t total = 0;
  bool cursorMatches = Ingredient_MatchesItem(ing, game->cursorStack.id);
  for (int i = 0; i < INV_SLOTS; i++)
    if (!cursorMatches && game->mainInv[i].count > 0 &&
        Ingredient_MatchesItem(ing, game->mainInv[i].id))
      total += game->mainInv[i].count;
  if (cursorMatches)
    total += game->cursorStack.count;
  for (int i = 0; i < 9; i++)
    if (game->craftInv[i].count > 0 &&
        Ingredient_MatchesItem(ing, game->craftInv[i].id))
      total += game->craftInv[i].count;
  return total;
}

static ItemId RecipeView_FirstInvMatch(GameState *game, const Ingredient *ing,
                                       int excludeCraftSlot) {
  for (int i = 0; i < INV_SLOTS; i++)
    if (game->mainInv[i].count > 0 &&
        Ingredient_MatchesItem(ing, game->mainInv[i].id))
      return game->mainInv[i].id;
  if (game->cursorStack.count > 0 &&
      Ingredient_MatchesItem(ing, game->cursorStack.id))
    return game->cursorStack.id;
  for (int i = 0; i < 9; i++)
    if (i != excludeCraftSlot && game->craftInv[i].count > 0 &&
        Ingredient_MatchesItem(ing, game->craftInv[i].id))
      return game->craftInv[i].id;
  return ITEM_NONE;
}

static bool RecipeView_SameIngredient(const Ingredient *a,
                                      const Ingredient *b) {
  if (a->kind != b->kind)
    return false;
  if (a->kind == INGREDIENT_ITEM)
    return a->item == b->item && a->item != ITEM_NONE;
  if (a->kind == INGREDIENT_TAG) {
    if (a->tagCount != b->tagCount)
      return false;
    for (int t = 0; t < a->tagCount; t++)
      if (strcmp(a->tags[t], b->tags[t]) != 0)
        return false;
    return true;
  }
  return a->fluid == b->fluid;
}

#define PULL_RADIUS 16
#define PULL_MAX_SOURCES 1024
#define PULL_MAX_GROUPS 64

typedef struct {
  int x, y, z;
  int dist2;
} PullSource;

typedef struct {
  const Ingredient *ing;
  uint64_t need;
  uint64_t have;
} PullGroup;

static void DrawPullButton(Rectangle r, bool hot) {
  Texture2D slotTex = Ui_TexSlot();
  if (slotTex.id != 0)
    Ui_DrawPanelTex(slotTex, r, Ui_Tint(hot));
  else {
    DrawRectangleRec(r, hot ? (Color){90, 90, 60, 230} : (Color){40, 40, 50, 230});
    DrawRectangleLinesEx(r, 2, hot ? YELLOW : GRAY);
  }
  float fs = Ui_Scale(28);
  Vector2 ts = MeasureTextEx(Ui_Font(), "\xEF\x81\xA3", fs, 0);
  DrawTextEx(Ui_Font(), "\xEF\x81\xA3",
             (Vector2){r.x + (r.width - ts.x) / 2.0f,
                       r.y + (r.height - ts.y) / 2.0f},
             fs, 0, hot ? YELLOW : WHITE);
}

static int PullSourceCmp(const void *a, const void *b) {
  const PullSource *sa = (const PullSource *)a;
  const PullSource *sb = (const PullSource *)b;
  return (sa->dist2 > sb->dist2) - (sa->dist2 < sb->dist2);
}

static bool PullSlotAllowed(BlockType *bt, const MachineDef *m, int slot) {
  if (bt != NULL && bt->busKind != BUS_NONE)
    return bt->busKind == BUS_ITEM_OUTPUT;
  if (m == NULL)
    return true;
  if (m->tickFn == NULL)
    return true;
  return slot >= 0 && slot < m->slotCount &&
         m->slots[slot].role == MACHINE_SLOT_OUTPUT;
}

static int PullBlockSlots(BlockType *bt, const MachineDef *m) {
  if (m != NULL && m->slotCount > 0)
    return m->slotCount;
  if (bt != NULL && (bt->connectKindMask & CONNECT_KIND_MASK(CAP_ITEM)) != 0)
    return 1;
  return 0;
}

static int CollectPullSources(GameState *game, PullSource *out, int max) {
  Vector3 p = game->player.camera.position;
  int px = (int)p.x, py = (int)p.y, pz = (int)p.z;
  int n = 0;
  for (int dx = -PULL_RADIUS; dx <= PULL_RADIUS; dx++)
    for (int dz = -PULL_RADIUS; dz <= PULL_RADIUS; dz++)
      for (int dy = -PULL_RADIUS; dy <= PULL_RADIUS; dy++) {
        int x = px + dx, y = py + dy, z = pz + dz;
        if (y < WORLD_HEIGHT_BASE || y >= WORLD_HEIGHT_BASE + WORLD_HEIGHT)
          continue;
        if (game->guiOpen && x == game->guiBlockX && y == game->guiBlockY &&
            z == game->guiBlockZ)
          continue;
        BlockId id = (BlockId)World_GetBlock(&game->world, x, y, z);
        if (id == BLOCK_AIR)
          continue;
        BlockType *bt = Block_GetType(id);
        const MachineDef *m = Block_GetMachineDef(id);
        if (PullBlockSlots(bt, m) <= 0)
          continue;
        if (n >= max)
          continue;
        out[n].x = x;
        out[n].y = y;
        out[n].z = z;
        out[n].dist2 = dx * dx + dy * dy + dz * dz;
        n++;
      }
  qsort(out, (size_t)n, sizeof(*out), PullSourceCmp);
  return n;
}

static uint64_t InvRoomFor(const ItemStack *inv, int n, ItemId id) {
  uint64_t maxs = ItemMaxStack(id), room = 0;
  ItemStack probe = {id, 0, {0, 0}};
  for (int i = 0; i < n; i++) {
    if (inv[i].count == 0)
      room += maxs;
    else if (StacksMatch(inv[i], probe) && inv[i].count < maxs)
      room += maxs - inv[i].count;
  }
  return room;
}

static void PullGroupFromSources(GameState *game, const PullSource *src,
                                 int srcCount, PullGroup *g, bool uncapped) {
  uint64_t want = uncapped ? UINT64_MAX : g->need - g->have;
  for (int s = 0; s < srcCount && want > 0; s++) {
    BlockId id =
        (BlockId)World_GetBlock(&game->world, src[s].x, src[s].y, src[s].z);
    if (id == BLOCK_AIR)
      continue;
    BlockType *bt = Block_GetType(id);
    const MachineDef *m = Block_GetMachineDef(id);
    int slots = PullBlockSlots(bt, m);
    for (int sl = 0; sl < slots && want > 0; sl++) {
      if (!PullSlotAllowed(bt, m, sl))
        continue;
      ItemStack cur = {0};
      if (!World_BlockStateGetSlot(&game->world, src[s].x, src[s].y, src[s].z,
                                   sl, &cur))
        continue;
      if (cur.count == 0 || cur.id == ITEM_NONE || cur.fluid.id != 0)
        continue;
      if (!Ingredient_MatchesItem(g->ing, cur.id))
        continue;
      uint64_t take = cur.count < want ? cur.count : want;
      uint64_t room = InvRoomFor(game->mainInv, INV_SLOTS, cur.id);
      if (take > room)
        take = room;
      if (take == 0)
        continue;
      ItemStack add = cur;
      add.count = take;
      AddToInventory(game->mainInv, INV_SLOTS, add);
      cur.count -= take;
      if (cur.count == 0)
        ItemStack_Clear(&cur);
      World_BlockStateSetSlot(&game->world, src[s].x, src[s].y, src[s].z, sl,
                              cur);
      g->have += take;
      want -= take;
    }
  }
}

static uint64_t PullFromNearby(GameState *game, const Recipe *r,
                               bool uncapped) {
  if (game == NULL || r == NULL)
    return 0;
  PullGroup groups[PULL_MAX_GROUPS];
  int groupCount = 0;
  for (int i = 0; i < r->inputCount && groupCount < PULL_MAX_GROUPS; i++) {
    const Ingredient *ing = &r->inputs[i];
    if (ing->amount == 0 || ing->kind == INGREDIENT_FLUID)
      continue;
    bool dup = false;
    for (int j = 0; j < groupCount; j++)
      if (RecipeView_SameIngredient(ing, groups[j].ing)) {
        groups[j].need += ing->amount;
        dup = true;
        break;
      }
    if (dup)
      continue;
    groups[groupCount].ing = ing;
    groups[groupCount].need = ing->amount;
    groups[groupCount].have = 0;
    groupCount++;
  }
  if (groupCount == 0)
    return 0;
  PullSource *sources = malloc(sizeof(*sources) * PULL_MAX_SOURCES);
  if (sources == NULL)
    return 0;
  int srcCount = CollectPullSources(game, sources, PULL_MAX_SOURCES);
  uint64_t total = 0;
  for (int g = 0; g < groupCount; g++) {
    PullGroupFromSources(game, sources, srcCount, &groups[g], uncapped);
    total += groups[g].have;
  }
  free(sources);
  return total;
}

static uint64_t PullItemFromNearby(GameState *game, ItemId id) {
  if (game == NULL || id == ITEM_NONE)
    return 0;
  PullSource *sources = malloc(sizeof(*sources) * PULL_MAX_SOURCES);
  if (sources == NULL)
    return 0;
  int srcCount = CollectPullSources(game, sources, PULL_MAX_SOURCES);
  uint64_t pulled = 0;
  for (int s = 0; s < srcCount; s++) {
    BlockId bid =
        (BlockId)World_GetBlock(&game->world, sources[s].x, sources[s].y,
                                sources[s].z);
    if (bid == BLOCK_AIR)
      continue;
    BlockType *bt = Block_GetType(bid);
    const MachineDef *m = Block_GetMachineDef(bid);
    int slots = PullBlockSlots(bt, m);
    for (int sl = 0; sl < slots; sl++) {
      if (!PullSlotAllowed(bt, m, sl))
        continue;
      ItemStack cur = {0};
      if (!World_BlockStateGetSlot(&game->world, sources[s].x, sources[s].y,
                                   sources[s].z, sl, &cur))
        continue;
      if (cur.count == 0 || cur.id != id)
        continue;
      uint64_t room = InvRoomFor(game->mainInv, INV_SLOTS, id);
      if (room == 0) {
        free(sources);
        return pulled;
      }
      uint64_t take = cur.count < room ? cur.count : room;
      ItemStack add = cur;
      add.count = take;
      AddToInventory(game->mainInv, INV_SLOTS, add);
      cur.count -= take;
      if (cur.count == 0)
        ItemStack_Clear(&cur);
      World_BlockStateSetSlot(&game->world, sources[s].x, sources[s].y,
                              sources[s].z, sl, cur);
      pulled += take;
    }
  }
  free(sources);
  return pulled;
}

static bool RecipeView_FillMachine(GameState *game, const Recipe *r, bool all,
                                   char *missing, size_t missingCap) {
  if (game == NULL || r == NULL)
    return false;
  if (missing != NULL && missingCap > 0)
    missing[0] = '\0';
  int bx = game->guiBlockX, by = game->guiBlockY, bz = game->guiBlockZ;
  BlockId bid = (BlockId)World_GetBlock(&game->world, bx, by, bz);
  const MachineDef *m = bid != BLOCK_AIR ? Block_GetMachineDef(bid) : NULL;
  bool isCrafting = strcasecmp(r->machine, RECIPE_MACHINE_CRAFTING_TABLE) == 0;
  bool useCraftGrid = isCrafting;
  if (!useCraftGrid && m == NULL)
    return false;
  if (!isCrafting) {
    const char *rid =
        m->recipeId != NULL && m->recipeId[0] != '\0' ? m->recipeId : m->id;
    if (strcmp(rid, r->machine) != 0)
      return false;
  }

  uint64_t craftRuns = 1;
  if (all) {
    craftRuns = UINT64_MAX;
    for (int i = 0; i < r->inputCount; i++) {
      const Ingredient *ing = &r->inputs[i];
      if (ing->amount == 0 || ing->kind == INGREDIENT_FLUID)
        continue;
      if (r->inputNonconsumable != NULL && r->inputNonconsumable[i])
        continue;
      bool duplicate = false;
      uint64_t perRun = 0;
      for (int j = 0; j < r->inputCount; j++) {
        const Ingredient *other = &r->inputs[j];
        if (other->amount == 0 || other->kind == INGREDIENT_FLUID)
          continue;
        if (r->inputNonconsumable != NULL && r->inputNonconsumable[j])
          continue;
        if (!RecipeView_SameIngredient(ing, other))
          continue;
        if (j < i)
          duplicate = true;
        perRun += other->amount;
      }
      if (duplicate || perRun == 0)
        continue;
      uint64_t have = RecipeView_InvCountIngredient(game, ing);
      uint64_t can = have / perRun;
      if (can < craftRuns)
        craftRuns = can;
    }
    if (craftRuns == UINT64_MAX)
      craftRuns = 1;
    if (craftRuns == 0)
      craftRuns = 1;
  }

  ItemCapability mic = {&game->world, bx, by, bz, m != NULL ? m->slotCount : 0};
  FluidCapability mfc = {&game->world, bx, by, bz,
                         m != NULL ? m->fluidTankCount : 0};
  if (!useCraftGrid && m->slotCount > 0)
    ItemCap_Ensure(&mic, m->slotCount);
  if (!useCraftGrid && m->fluidTankCount > 0)
    FluidCap_Ensure(&mfc, m->fluidTankCount);

  if (!useCraftGrid && m != NULL) {
    for (int si = 0; si < m->slotCount; si++) {
      if (m->slots[si].role == MACHINE_SLOT_OUTPUT ||
          m->slots[si].role == MACHINE_SLOT_AUX)
        continue;
      ItemStack cur = {0};
      ItemCap_Get(&mic, si, &cur);
      if (cur.count == 0 || cur.id == ITEM_NONE)
        continue;
      ItemStack rest = cur;
      InvTransferInto(game->mainInv, INV_SLOTS, &rest);
      ItemCap_Set(&mic, si, rest);
    }
  }

  if (useCraftGrid) {
    for (int i = 0; i < 9; i++) {
      ItemStack *cell = &game->craftInv[i];
      if (cell->count == 0 || cell->id == ITEM_NONE)
        continue;
      ItemStack rest = *cell;
      InvTransferInto(game->mainInv, INV_SLOTS, &rest);
      *cell = rest;
    }
  }

  char missBuf[512];
  size_t missLen = 0;
  missBuf[0] = '\0';
  bool anyMissing = false;
  int slotCursor = 0;
  int tankCursor = 0;
  for (int i = 0; i < r->inputCount; i++) {
    const Ingredient *ing = &r->inputs[i];
    if (ing->amount == 0)
      continue;
    if (ing->kind == INGREDIENT_FLUID) {
      if (useCraftGrid) {
        anyMissing = true;
        const char *fname =
            Fluid_Get(ing->fluid) != NULL ? Fluid_Get(ing->fluid)->name : "?";
        int n = snprintf(missBuf + missLen, sizeof(missBuf) - missLen,
                         "%s%s %llumB", missLen ? "\n" : "", fname,
                         (unsigned long long)(ing->amount * craftRuns));
        if (n > 0 && missLen + (size_t)n < sizeof(missBuf))
          missLen += (size_t)n;
        continue;
      }
      if (m->fluidTankCount <= 0)
        continue;
      int tank = -1;
      for (int t = 0; t < m->fluidTankCount; t++)
        if (m->fluidTanks[t].input) {
          tank = t;
          break;
        }
      if (tankCursor > 0)
        tank = tankCursor < m->fluidTankCount ? tankCursor : -1;
      if (tank < 0)
        continue;
      FluidStack cur = {0, 0};
      uint32_t cap = 0;
      FluidCap_Get(&mfc, tank, &cur, &cap);
      uint64_t need = ing->amount * craftRuns;
      uint64_t existing = cur.id == ing->fluid ? cur.amount : 0;
      if (existing > need)
        existing = need;
      uint64_t room = cap > cur.amount ? (uint64_t)(cap - cur.amount) : 0;
      uint64_t wantNeed = need - existing;
      uint64_t want = wantNeed < room ? wantNeed : room;
      if (cur.id != 0 && cur.id != ing->fluid)
        want = 0;
      uint64_t added = 0;
      if (want > 0) {
        uint64_t remaining = want;
        for (int k = 0; k < INV_SLOTS + 10 && remaining > 0; k++) {
          ItemStack *src =
              k < INV_SLOTS
                  ? &game->mainInv[k]
                  : (k < INV_SLOTS + 9 ? &game->craftInv[k - INV_SLOTS]
                                       : &game->cursorStack);
          if (src->count == 0 || src->fluid.id != ing->fluid ||
              src->fluid.amount == 0)
            continue;
          Item *srcItem = Item_Get(src->id);
          if (srcItem == NULL || srcItem->fluidCapacity == 0)
            continue;
          uint64_t take =
              src->fluid.amount < remaining ? src->fluid.amount : remaining;
          src->fluid.amount -= (uint32_t)take;
          if (src->fluid.amount == 0) {
            src->fluid.id = FLUID_NONE;
          }
          FluidCap_Add(&mfc, tank, ing->fluid, (uint32_t)take);
          added += take;
          remaining -= take;
        }
      }
      tankCursor++;
      if (added + existing < need) {
        anyMissing = true;
        const char *fname =
            Fluid_Get(ing->fluid) != NULL ? Fluid_Get(ing->fluid)->name : "?";
        int n = snprintf(missBuf + missLen, sizeof(missBuf) - missLen,
                         "%s%s %llumB", missLen ? "\n" : "", fname,
                         (unsigned long long)(need - existing - added));
        if (n > 0 && missLen + (size_t)n < sizeof(missBuf))
          missLen += (size_t)n;
      }
      continue;
    }
    ItemStack want = {0};
    Ingredient_ToStack(ing, &want);
    if (want.id == ITEM_NONE || want.count == 0)
      continue;
    bool isTag = ing->kind == INGREDIENT_TAG;
    int slot = -1;
    if (isCrafting) {
      slot = i < 9 ? i : -1;
    } else {
      for (int si = slotCursor; si < m->slotCount; si++) {
        if (m->slots[si].role == MACHINE_SLOT_OUTPUT ||
            m->slots[si].role == MACHINE_SLOT_AUX)
          continue;
        bool accepts = Machine_SlotAccept(m, si, want.id, want.count);
        if (!accepts && isTag && m->slots[si].acceptTag != NULL) {
          for (int t = 0; t < ing->tagCount && !accepts; t++)
            accepts = strcmp(ing->tags[t], m->slots[si].acceptTag) == 0;
        }
        if (accepts) {
          slot = si;
          slotCursor = si + 1;
          break;
        }
      }
    }
    if (slot < 0)
      continue;
    ItemId wantId = want.id;
    if (isTag) {
      ItemId found =
          RecipeView_FirstInvMatch(game, ing, useCraftGrid ? slot : -1);
      if (found != ITEM_NONE)
        wantId = found;
    }
    ItemStack dst = {0};
    if (useCraftGrid)
      dst = game->craftInv[slot];
    else
      ItemCap_Get(&mic, slot, &dst);
    uint64_t maxs = (uint64_t)ItemStack_Max(wantId);
    uint64_t room = 0;
    if (dst.count == 0)
      room = maxs;
    else if (Ingredient_MatchesItem(ing, dst.id) && dst.fluid.id == 0)
      room = dst.count < maxs ? maxs - dst.count : 0;
    bool noncons = r->inputNonconsumable != NULL && r->inputNonconsumable[i];
    uint64_t need = noncons ? want.count : want.count * craftRuns;
    uint64_t alreadyThere = 0;
    if (dst.count > 0 && Ingredient_MatchesItem(ing, dst.id) &&
        dst.fluid.id == 0)
      alreadyThere = dst.count < need ? dst.count : need;
    uint64_t move = need - alreadyThere;
    if (move > room)
      move = room;
    uint64_t have = RecipeView_InvCountIngredient(game, ing);
    if (useCraftGrid && Ingredient_MatchesItem(ing, dst.id) && dst.count > 0 &&
        have >= dst.count)
      have -= dst.count;
    if (have < move)
      move = have;
    uint64_t moveTarget = alreadyThere + move;
    uint64_t moved = alreadyThere;
    for (uint64_t done = 0; done < move && moved < moveTarget;) {
      bool progress = false;
      for (int k = 0; k < INV_SLOTS + 9 && moved < moveTarget; k++) {
        ItemStack *src = k < INV_SLOTS
                             ? &game->mainInv[k]
                             : &game->craftInv[k - INV_SLOTS];
        if (useCraftGrid && src == &game->craftInv[slot])
          continue;
        if (!Ingredient_MatchesItem(ing, src->id) || src->count == 0)
          continue;
        uint64_t take = src->count < (moveTarget - moved)
                            ? src->count
                            : (moveTarget - moved);
        src->count -= take;
        ItemStack ns = dst;
        if (ns.count == 0) {
          ns.id = src->id;
          ns.fluid.id = 0;
          ns.fluid.amount = 0;
          ns.durability = src->durability;
        }
        ns.count += take;
        if (useCraftGrid)
          game->craftInv[slot] = ns;
        else
          ItemCap_Set(&mic, slot, ns);
        dst = ns;
        moved += take;
        progress = true;
      }
      if (Ingredient_MatchesItem(ing, game->cursorStack.id) &&
          game->cursorStack.count > 0 && moved < moveTarget) {
        uint64_t take = game->cursorStack.count < (moveTarget - moved)
                            ? game->cursorStack.count
                            : (moveTarget - moved);
        game->cursorStack.count -= take;
        ItemStack ns = dst;
        if (ns.count == 0) {
          ns.id = game->cursorStack.id;
          ns.fluid.id = 0;
          ns.fluid.amount = 0;
          ns.durability = game->cursorStack.durability;
        }
        ns.count += take;
        if (useCraftGrid)
          game->craftInv[slot] = ns;
        else
          ItemCap_Set(&mic, slot, ns);
        dst = ns;
        moved += take;
        progress = true;
      }
      if (!progress)
        break;
    }
    if (moved < need) {
      anyMissing = true;
      const char *iname =
          isTag && ing->tagCount > 0
              ? ing->tags[0]
              : (Item_Get(want.id) != NULL ? Item_Get(want.id)->name : "?");
      int n = snprintf(missBuf + missLen, sizeof(missBuf) - missLen,
                       "%s%s x%llu", missLen ? ", " : "", iname,
                       (unsigned long long)(need - moved));
      if (n > 0 && missLen + (size_t)n < sizeof(missBuf))
        missLen += (size_t)n;
    }
  }

  if (anyMissing && missing != NULL) {
    if (missingCap > 0)
      snprintf(missing, missingCap, "Missing:\n%s", missBuf);
    return false;
  }
  return true;
}

static bool RecipeView_CanFill(GameState *game, const Recipe *r, bool all,
                               char *missing, size_t missingCap) {
  if (missing != NULL && missingCap > 0)
    missing[0] = '\0';
  if (game == NULL || r == NULL)
    return false;
  int bx = game->guiBlockX, by = game->guiBlockY, bz = game->guiBlockZ;
  BlockId bid = (BlockId)World_GetBlock(&game->world, bx, by, bz);
  const MachineDef *m = bid != BLOCK_AIR ? Block_GetMachineDef(bid) : NULL;
  bool isCrafting = strcasecmp(r->machine, RECIPE_MACHINE_CRAFTING_TABLE) == 0;
  if (!isCrafting && m == NULL)
    return false;
  if (!isCrafting) {
    const char *rid =
        m->recipeId != NULL && m->recipeId[0] != '\0' ? m->recipeId : m->id;
    if (strcmp(rid, r->machine) != 0)
      return false;
  }

  char missBuf[512];
  size_t missLen = 0;
  missBuf[0] = '\0';
  bool anyMissing = false;
  for (int i = 0; i < r->inputCount; i++) {
    const Ingredient *ing = &r->inputs[i];
    if (ing->amount == 0)
      continue;
    if (ing->kind == INGREDIENT_FLUID) {
      uint64_t have = 0;
      for (int k = 0; k < INV_SLOTS + 10; k++) {
        ItemStack *src =
            k < INV_SLOTS
                ? &game->mainInv[k]
                : (k < INV_SLOTS + 9 ? &game->craftInv[k - INV_SLOTS]
                                     : &game->cursorStack);
        if (src->count == 0 || src->fluid.id != ing->fluid ||
            src->fluid.amount == 0)
          continue;
        Item *srcItem = Item_Get(src->id);
        if (srcItem == NULL || srcItem->fluidCapacity == 0)
          continue;
        have += src->fluid.amount;
      }
      if (!isCrafting && m != NULL) {
        FluidCapability fc = {&game->world, bx, by, bz, m->fluidTankCount};
        for (int t = 0; t < m->fluidTankCount; t++) {
          if (!m->fluidTanks[t].input)
            continue;
          FluidStack cur = {0};
          uint32_t cap = 0;
          if (FluidCap_Get(&fc, t, &cur, &cap) && cur.id == ing->fluid)
            have += cur.amount;
        }
      }
      uint64_t need = ing->amount * (all ? 1 : 1);
      if (have < need) {
        anyMissing = true;
        const char *fname =
            Fluid_Get(ing->fluid) != NULL ? Fluid_Get(ing->fluid)->name : "?";
        int n = snprintf(missBuf + missLen, sizeof(missBuf) - missLen,
                         "%s%s %llumB", missLen ? "\n" : "", fname,
                         (unsigned long long)(need - have));
        if (n > 0 && missLen + (size_t)n < sizeof(missBuf))
          missLen += (size_t)n;
      }
      continue;
    }
    ItemStack want = {0};
    Ingredient_ToStack(ing, &want);
    if (want.id == ITEM_NONE || want.count == 0)
      continue;
    bool duplicate = false;
    uint64_t groupNeed = 0;
    for (int j = 0; j < r->inputCount; j++) {
      const Ingredient *other = &r->inputs[j];
      if (other->amount == 0 || other->kind == INGREDIENT_FLUID)
        continue;
      if (!RecipeView_SameIngredient(ing, other))
        continue;
      if (j < i)
        duplicate = true;
      groupNeed += other->amount;
    }
    if (duplicate || groupNeed == 0)
      continue;
    uint64_t have = RecipeView_InvCountIngredient(game, ing);
    if (!isCrafting && m != NULL) {
      for (int si = 0; si < m->slotCount; si++) {
        if (m->slots[si].role == MACHINE_SLOT_OUTPUT ||
            m->slots[si].role == MACHINE_SLOT_AUX)
          continue;
        ItemStack cur = {0};
        if (World_BlockStateGetSlot(&game->world, bx, by, bz, si, &cur) &&
            cur.count > 0 && cur.fluid.id == 0 &&
            Ingredient_MatchesItem(ing, cur.id))
          have += cur.count;
      }
    }
    if (have < groupNeed) {
      anyMissing = true;
      const char *iname =
          ing->kind == INGREDIENT_TAG && ing->tagCount > 0
              ? ing->tags[0]
              : (Item_Get(want.id) != NULL ? Item_Get(want.id)->name : "?");
      int n = snprintf(missBuf + missLen, sizeof(missBuf) - missLen,
                       "%s%s x%llu", missLen ? "\n" : "", iname,
                       (unsigned long long)(groupNeed - have));
      if (n > 0 && missLen + (size_t)n < sizeof(missBuf))
        missLen += (size_t)n;
    }
  }
  if (anyMissing && missing != NULL && missingCap > 0)
    snprintf(missing, missingCap, "Missing:\n%s", missBuf);
  return !anyMissing;
}

static bool RecipeView_FillBack(GameState *game, const Recipe *r, bool all,
                                char *missing, size_t missingCap) {
  if (game == NULL || r == NULL)
    return false;
  int bx = game->guiBlockX, by = game->guiBlockY, bz = game->guiBlockZ;
  BlockId bid = (BlockId)World_GetBlock(&game->world, bx, by, bz);
  const MachineDef *m = bid != BLOCK_AIR ? Block_GetMachineDef(bid) : NULL;
  bool isCrafting = strcasecmp(r->machine, RECIPE_MACHINE_CRAFTING_TABLE) == 0;
  if (!isCrafting && m == NULL)
    return false;
  if (!isCrafting && strcmp(r->machine, m->id) != 0 &&
      (m->recipeId == NULL || strcmp(m->recipeId, r->machine) != 0))
    return false;
  ItemStack saveInv[INV_SLOTS], saveCraft[9], saveCursor = game->cursorStack;
  memcpy(saveInv, game->mainInv, sizeof(saveInv));
  memcpy(saveCraft, game->craftInv, sizeof(saveCraft));
  ItemStack saveSlots[128];
  FluidStack saveTanks[BLOCK_FLUID_TANKS_MAX];
  uint32_t saveTankCaps[BLOCK_FLUID_TANKS_MAX];
  int saveSlotCount = 0;
  int saveTankCount = 0;
  memset(saveSlots, 0, sizeof(saveSlots));
  memset(saveTanks, 0, sizeof(saveTanks));
  memset(saveTankCaps, 0, sizeof(saveTankCaps));
  ItemCapability mic = {&game->world, bx, by, bz, m != NULL ? m->slotCount : 0};
  FluidCapability mfc = {&game->world, bx, by, bz,
                         m != NULL ? m->fluidTankCount : 0};
  if (m != NULL) {
    saveSlotCount = m->slotCount < 128 ? m->slotCount : 128;
    for (int si = 0; si < saveSlotCount; si++)
      ItemCap_Get(&mic, si, &saveSlots[si]);
    saveTankCount = m->fluidTankCount < BLOCK_FLUID_TANKS_MAX
                        ? m->fluidTankCount
                        : BLOCK_FLUID_TANKS_MAX;
    for (int t = 0; t < saveTankCount; t++)
      FluidCap_Get(&mfc, t, &saveTanks[t], &saveTankCaps[t]);
  }
  bool ok = RecipeView_FillMachine(game, r, all, missing, missingCap);
  if (!ok) {
    memcpy(game->mainInv, saveInv, sizeof(saveInv));
    memcpy(game->craftInv, saveCraft, sizeof(saveCraft));
    game->cursorStack = saveCursor;
    if (m != NULL) {
      for (int si = 0; si < saveSlotCount; si++)
        ItemCap_Set(&mic, si, saveSlots[si]);
      for (int t = 0; t < saveTankCount; t++)
        FluidCap_Set(&mfc, t, saveTanks[t].id, saveTanks[t].amount,
                     saveTankCaps[t]);
    }
    return false;
  }
  game->recipeView.open = false;
  if (m != NULL && game->guiOpen)
    Gui_OpenMachine(game, &game->world, bx, by, bz, m);
  return true;
}

static void RecipeView_DrawInfo(GameState *game, int w, int h,
                                const RecipeInfoPage *info) {
  GuiLayout l = Gui_MakeLayout(w, h);
  int headerH = 130;
  float cx = (float)l.panelX + (float)l.panelW * 0.5f;
  float machineY = (float)l.panelY - 88.0f;
  int drawPanelY = l.panelY - headerH;
  int drawPanelH = l.panelH + headerH;
  float stripSize = Gui_MachineStripBlockRect(&l, 0.0f, 0).height;
  float stripY = (float)drawPanelY - 4.0f - stripSize;

  DrawRectangle(0, 0, w, h, (Color){0, 0, 0, 120});
  Ui_DrawPanelTex(Ui_TexMainPanel(),
                  (Rectangle){(float)l.panelX, (float)drawPanelY,
                              (float)l.panelW, (float)drawPanelH},
                  WHITE);
  GuiScreen preview = {0};
  GuiScreen_Init(&preview, l.panelX, l.panelY, l.panelW, l.panelH, info->title);
  preview.contentY = l.contentY;
  preview.mainY = l.mainY;
  Gui_AppendInventory(&preview, game->mainInv, INV_SLOTS, l.mainX, l.mainY, l.slotSize,
                      l.pad);
  GuiScreen_Draw(&preview, NULL);

  Rectangle br = Gui_MachineStripBlockRect(&l, stripY, 0);
  if (info->iconItem != ITEM_NONE) {
    ItemStack st = {0};
    st.id = info->iconItem;
    st.count = 1;
    DrawStackIcon(&st, br.x, br.y, br.width, false);
  }
  DrawRectangleLinesEx(br, 3, YELLOW);
  Vector2 hts = MeasureTextEx(Ui_Font(), info->header, Ui_Scale(30), 0);
  DrawRectangleRec(
      (Rectangle){cx - hts.x * 0.5f - 8, machineY - 6, hts.x + 16, 30},
      (Color){39, 40, 59, 255});
  DrawTextEx(Ui_Font(), info->header,
             (Vector2){cx - hts.x * 0.5f, machineY - 6.0f}, Ui_Scale(30), 0,
             WHITE);

  float y = (float)l.contentY + 8.0f;
  for (int i = 0; i < info->lineCount; i++) {
    Vector2 ts = MeasureTextEx(Ui_Font(), info->lines[i], Ui_Scale(22), 0);
    DrawTextEx(Ui_Font(), info->lines[i], (Vector2){cx - ts.x * 0.5f, y},
               Ui_Scale(22), 0, WHITE);
    y += Ui_Scale(30);
  }

  if (!game->guiSearchActive && game->recipeView.open &&
      (IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT))) {
    if (IsKeyPressed(KEY_R))
      RecipeView_HistoryGo(game, 1);
    else if (IsKeyPressed(KEY_U))
      RecipeView_HistoryGo(game, -1);
  }
}

static void RecipeView_Draw(GameState *game, int w, int h) {
  if (!game->recipeView.open)
    return;
  bool machineMode = game->recipeView.machine[0] != '\0';
  if (!machineMode && game->recipeView.item == ITEM_NONE &&
      game->recipeView.fluid == FLUID_NONE)
    return;
  int max = Recipes_Count();
  int *indices = max > 0 ? malloc((size_t)max * sizeof(int)) : NULL;
  int count = indices != NULL ? RecipeView_Indices(game, indices, max) : 0;
  if (count <= 0) {
    RecipeInfoPage info;
    if (RecipeInfo_Build(game, &info)) {
      RecipeView_DrawInfo(game, w, h, &info);
      free(indices);
      return;
    }
    free(indices);
    game->recipeView.open = false;
    return;
  }

  const char *machines[count > 0 ? count : 1];
  int machineCount = 0;
  for (int i = 0; i < count; i++) {
    const Recipe *rr = Recipes_Get(indices[i]);
    if (rr == NULL)
      continue;
    bool dup = false;
    for (int k = 0; k < machineCount; k++)
      if (strcmp(machines[k], rr->machine) == 0) {
        dup = true;
        break;
      }
    if (!dup)
      machines[machineCount++] = rr->machine;
  }
  if (machineCount <= 0) {
    free(indices);
    game->recipeView.open = false;
    return;
  }
  for (int k = 1; k < machineCount; k++) {
    if (strcmp(machines[k], RECIPE_MACHINE_CRAFTING_TABLE) == 0) {
      const char *ct = machines[k];
      memmove(&machines[1], &machines[0], (size_t)k * sizeof(machines[0]));
      machines[0] = ct;
      break;
    }
  }

  if (game->recipeView.index < 0)
    game->recipeView.index = 0;
  if (game->recipeView.index >= count)
    game->recipeView.index = count - 1;
  int currentGlobal = indices[game->recipeView.index];
  const Recipe *cur = Recipes_Get(currentGlobal);
  const char *curMachine = (cur != NULL) ? cur->machine : machines[0];
  int machineIndex = 0;
  for (int k = 0; k < machineCount; k++)
    if (strcmp(machines[k], curMachine) == 0) {
      machineIndex = k;
      break;
    }

  int pageIndices[count > 0 ? count : 1];
  int pageCount = 0;
  for (int i = 0; i < count; i++) {
    const Recipe *rr = Recipes_Get(indices[i]);
    if (rr != NULL && strcmp(rr->machine, machines[machineIndex]) == 0)
      pageIndices[pageCount++] = indices[i];
  }
  if (pageCount <= 0) {
    free(indices);
    game->recipeView.open = false;
    return;
  }
  int page = 0;
  for (int i = 0; i < pageCount; i++)
    if (pageIndices[i] == currentGlobal) {
      page = i;
      break;
    }

  GuiLayout l = Gui_MakeLayout(w, h);
  GuiLayout lBase = l;
  const MachineDef *curM = Machine_Find(curMachine);
  if (curM != NULL)
    GuiLayout_FitMachine(&l, curM, h);
  int headerH = 130;
  float cx = (float)l.panelX + (float)l.panelW * 0.5f;
  float machineY = (float)l.panelY - 88.0f;
  float pageY = (float)l.panelY - 46.0f;
  int drawPanelY = l.panelY - headerH;
  int drawPanelH = l.panelH + headerH;
  Rectangle mLeft = {cx - 170.0f, machineY, 32.0f, 32.0f};
  Rectangle mRight = {cx + 138.0f, machineY, 32.0f, 32.0f};
  Rectangle pLeft = {cx - 96.0f, pageY, 32.0f, 32.0f};
  Rectangle pRight = {cx + 64.0f, pageY, 32.0f, 32.0f};
  float stripSize = Gui_MachineStripBlockRect(&l, 0.0f, 0).height;
  float stripY = (float)drawPanelY - 4.0f - stripSize;
  Rectangle sLeft = Gui_MachineStripLeftRect(&l, stripY);
  Rectangle sRight = Gui_MachineStripRightRect(&l, stripY);
  {
    Vector2 mouse = GetMousePosition();
    if (machineCount > 1 && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
      int newMachine = machineIndex;
      if (CheckCollisionPointRec(mouse, mLeft) ||
          CheckCollisionPointRec(mouse, sLeft))
        newMachine = (machineIndex - 1 + machineCount) % machineCount;
      else if (CheckCollisionPointRec(mouse, mRight) ||
               CheckCollisionPointRec(mouse, sRight))
        newMachine = (machineIndex + 1) % machineCount;
      if (newMachine == machineIndex) {
        int vis = Gui_MachineStripVisibleCount(&l, machineCount);
        for (int k = 0; k < vis; k++) {
          if (k != machineIndex &&
              CheckCollisionPointRec(
                  mouse, Gui_MachineStripBlockRect(&l, stripY, k))) {
            newMachine = k;
            break;
          }
        }
      }
      if (newMachine != machineIndex) {
        for (int i = 0; i < count; i++) {
          const Recipe *rr = Recipes_Get(indices[i]);
          if (rr != NULL && strcmp(rr->machine, machines[newMachine]) == 0) {
            game->recipeView.index = i;
            machineIndex = newMachine;
            break;
          }
        }
      }
    }
    pageCount = 0;
    for (int i = 0; i < count; i++) {
      const Recipe *rr = Recipes_Get(indices[i]);
      if (rr != NULL && strcmp(rr->machine, machines[machineIndex]) == 0)
        pageIndices[pageCount++] = indices[i];
    }
    if (pageCount <= 0) {
      free(indices);
      game->recipeView.open = false;
      return;
    }
    page = 0;
    for (int i = 0; i < pageCount; i++)
      if (pageIndices[i] == indices[game->recipeView.index]) {
        page = i;
        break;
      }
    if (pageCount > 1 && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
      if (CheckCollisionPointRec(mouse, pLeft))
        page = (page - 1 + pageCount) % pageCount;
      else if (CheckCollisionPointRec(mouse, pRight))
        page = (page + 1) % pageCount;
    }
    for (int i = 0; i < count; i++)
      if (indices[i] == pageIndices[page]) {
        game->recipeView.index = i;
        break;
      }
  }

  const Recipe *r = Recipes_Get(pageIndices[page]);
  if (!r) {
    free(indices);
    return;
  }

  const MachineDef *m = Machine_Find(r->machine);
  int genericCount = r->inputCount + r->outputCount;
  MachineSlot genericSlots[genericCount > 0 ? genericCount : 1];
  MachineDef generic = {0};
  generic.slotCount = genericCount;
  generic.slots = genericSlots;
  for (int i = 0; i < r->inputCount; i++)
    genericSlots[i].role = MACHINE_SLOT_INPUT;
  for (int i = 0; i < r->outputCount; i++) {
    genericSlots[r->inputCount + i].role = MACHINE_SLOT_OUTPUT;
    genericSlots[r->inputCount + i].takeOnly = true;
  }
  uint8_t techTier = World_GetTechTier(&game->world);
  const MachineDef *layoutM =
      (m != NULL && (m->slotCount > 0 || m->fluidTankCount > 0)) ? m : &generic;
  int slotTotal = layoutM->slotCount > 0 ? layoutM->slotCount : 1;
  if (strcasecmp(r->machine, RECIPE_MACHINE_CRAFTING_TABLE) == 0 &&
      slotTotal < 10)
    slotTotal = 10;
  ItemStack slots[slotTotal];
  memset(slots, 0, (size_t)slotTotal * sizeof(ItemStack));
  MachineSlot filteredSlots[slotTotal];
  MachineFluidTankDef
      filteredTanks[m != NULL && m->fluidTankCount > 0 ? m->fluidTankCount : 1];
  ItemStack filteredStacks[slotTotal];
  MachineDef filteredM;
  const MachineDef *drawM = layoutM;
  const MachineDef *tankM = m;
  ItemStack *drawSlots = slots;
  bool preFilled = false;
  if (m != NULL && m->slotCount > 0 && !m->buildGuiSlots) {
    RecipeViewFillSlots(r, m, slots, techTier);
    preFilled = true;
    if (RecipeViewBuildFilteredDef(r, m, slots, &filteredM, filteredSlots,
                                   filteredTanks, filteredStacks)) {
      drawM = &filteredM;
      drawSlots = filteredStacks;
      tankM = &filteredM;
      l = lBase;
      GuiLayout_FitMachine(&l, &filteredM, h);
      machineY = (float)l.panelY - 88.0f;
      pageY = (float)l.panelY - 46.0f;
      drawPanelY = l.panelY - headerH;
      drawPanelH = l.panelH + headerH;
      mLeft = (Rectangle){cx - 170.0f, machineY, 32.0f, 32.0f};
      mRight = (Rectangle){cx + 138.0f, machineY, 32.0f, 32.0f};
      pLeft = (Rectangle){cx - 96.0f, pageY, 32.0f, 32.0f};
      pRight = (Rectangle){cx + 64.0f, pageY, 32.0f, 32.0f};
      stripY = (float)drawPanelY - 4.0f - stripSize;
      sLeft = Gui_MachineStripLeftRect(&l, stripY);
      sRight = Gui_MachineStripRightRect(&l, stripY);
    }
  }
  DrawRectangle(0, 0, w, h, (Color){0, 0, 0, 120});
  Ui_DrawPanelTex(Ui_TexMainPanel(),
                  (Rectangle){(float)l.panelX, (float)drawPanelY,
                              (float)l.panelW, (float)drawPanelH},
                  WHITE);
  GuiScreen preview = {0};
  GuiScreen_Init(&preview, l.panelX, l.panelY, l.panelW, l.panelH,
                 (m && m->name[0]) ? m->name : r->machine);
  preview.contentY = l.contentY;
  preview.mainY = l.mainY;
  bool built = false;
  if (m && m->buildGuiSlots) {
    RecipeViewFillSlots(r, m, slots, techTier);
    if (RecipeViewBuildFilteredDef(r, m, slots, &filteredM, filteredSlots,
                                   filteredTanks, filteredStacks)) {
      drawM = &filteredM;
      drawSlots = filteredStacks;
      tankM = &filteredM;
    }
    m->buildGuiSlots(&preview, &l, game, drawM, drawSlots, false);
    Gui_AddProvidenceSlot(&preview, &l, m, slots, false);
    Gui_AppendInventory(&preview, game->mainInv, INV_SLOTS, l.mainX, l.mainY,
                        l.slotSize, l.pad);
    built = true;
  } else if (strcasecmp(r->machine, RECIPE_MACHINE_CRAFTING_TABLE) == 0) {
    int craftGroupW = 3 * (l.slotSize + l.pad) + l.slotSize;
    int craftX = l.panelX + (l.panelW - craftGroupW) / 2 + 30;
    int craftY = l.contentY;
    int craftInputs = r->inputCount < 9 ? r->inputCount : 9;
    for (int i = 0; i < craftInputs; i++) {
      Ingredient_ToStack(&r->inputs[i], &slots[i]);
      if (r->inputs[i].kind == INGREDIENT_TAG) {
        const Ingredient *ing = &r->inputs[i];
        char key[192];
        IngredientMatchKey(ing, key, sizeof(key));
        TagMatchCacheEntry tm =
            TagMatchGet(key, techTier, TagMatchPredIngredient, ing);
        if (tm.count <= 0) {
          slots[i] = (ItemStack){0};
        } else {
          int pick = (int)(GetTime() * 1.0) % tm.count;
          slots[i] = (ItemStack){tm.ids[pick], ing->amount, {0, 0}};
          Item *pickItem = Item_Get(tm.ids[pick]);
          slots[i].durability = pickItem != NULL ? pickItem->durability : 0;
        }
      }
    }
    Ingredient_ToStack(Recipe_Output(r), &slots[9]);
    for (int yy = 0; yy < 3; yy++)
      for (int xx = 0; xx < 3; xx++) {
        int i = yy * 3 + xx;
        Gui_AddSlotEx(&preview,
                      (Rectangle){(float)(craftX + xx * (l.slotSize + l.pad)),
                                  (float)(craftY + yy * (l.slotSize + l.pad)),
                                  (float)l.slotSize, (float)l.slotSize},
                      &slots[i],
                      GUI_SLOT_FLAG_TAKE_ONLY | GUI_SLOT_FLAG_NO_QUICK, i,
                      NULL);
      }
    int outX = craftX + 3 * (l.slotSize + l.pad) + 30,
        outY = craftY + (3 * l.slotSize + 2 * l.pad) / 2 - l.slotSize / 2;
    Gui_AddSlotEx(&preview,
                  (Rectangle){(float)outX, (float)outY, (float)l.slotSize,
                              (float)l.slotSize},
                  &slots[9],
                  GUI_SLOT_FLAG_TAKE_ONLY | GUI_SLOT_FLAG_OUTPUT |
                      GUI_SLOT_FLAG_NO_QUICK,
                  9, NULL);
    Gui_AppendInventory(&preview, game->mainInv, INV_SLOTS, l.mainX, l.mainY,
                        l.slotSize, l.pad);
    built = true;
  }
  if (!built) {
    if (!preFilled)
      RecipeViewFillSlots(r, layoutM, slots, techTier);
    Gui_AddMachineDefaultSlots(&preview, &l, drawM, drawSlots, false);
    if (m != NULL) {
      if (m->buildGuiExtras)
        m->buildGuiExtras(&preview, &l, game, m, slots, false);
      Gui_AddProvidenceSlot(&preview, &l, m, slots, false);
    }
    Gui_AppendInventory(&preview, game->mainInv, INV_SLOTS, l.mainX, l.mainY,
                        l.slotSize, l.pad);
  }

  {
    Vector2 mouse = GetMousePosition();
    bool canMachine = machineCount > 1;
    bool canPage = pageCount > 1;
    Color mlc = canMachine && CheckCollisionPointRec(mouse, mLeft)
                    ? YELLOW
                    : (canMachine ? WHITE : GRAY);
    Color mrc = canMachine && CheckCollisionPointRec(mouse, mRight)
                    ? YELLOW
                    : (canMachine ? WHITE : GRAY);
    Color plc = canPage && CheckCollisionPointRec(mouse, pLeft)
                    ? YELLOW
                    : (canPage ? WHITE : GRAY);
    Color prc = canPage && CheckCollisionPointRec(mouse, pRight)
                    ? YELLOW
                    : (canPage ? WHITE : GRAY);
    Color slc = canMachine && CheckCollisionPointRec(mouse, sLeft)
                    ? YELLOW
                    : (canMachine ? WHITE : GRAY);
    Color src2 = canMachine && CheckCollisionPointRec(mouse, sRight)
                     ? YELLOW
                     : (canMachine ? WHITE : GRAY);
    DrawTextEx(Ui_Font(), "<",
               (Vector2){sLeft.x + 6, sLeft.y + (sLeft.height - 34.0f) * 0.5f},
               Ui_Scale(34), 0, slc);
    DrawTextEx(
        Ui_Font(), ">",
        (Vector2){sRight.x + 4, sRight.y + (sRight.height - 34.0f) * 0.5f},
        Ui_Scale(34), 0, src2);
    int vis = Gui_MachineStripVisibleCount(&l, machineCount);
    for (int k = 0; k < vis; k++) {
      Rectangle br = Gui_MachineStripBlockRect(&l, stripY, k);
      ItemId iconId = RecipeView_MachineBlockItem(machines[k]);
      if (iconId != ITEM_NONE) {
        ItemStack st = {0};
        st.id = iconId;
        st.count = 1;
        DrawStackIcon(&st, br.x, br.y, br.width, false);
      }
      if (k == machineIndex)
        DrawRectangleLinesEx(br, 3, YELLOW);
      else if (CheckCollisionPointRec(mouse, br))
        DrawRectangleLinesEx(br, 2, WHITE);
    }
    DrawRectangleRec((Rectangle){mLeft.x - 4, machineY - 6,
                                 (mRight.x + mRight.width) - (mLeft.x - 4) + 4,
                                 30},
                     (Color){39, 40, 59, 255});
    DrawRectangleRec((Rectangle){pLeft.x - 4, pageY - 6,
                                 (pRight.x + pRight.width) - (pLeft.x - 4) + 4,
                                 30},
                     (Color){39, 40, 59, 255});
    DrawTextEx(Ui_Font(), "<", (Vector2){mLeft.x + 6, mLeft.y - 8},
               Ui_Scale(34), 0, mlc);
    DrawTextEx(Ui_Font(), ">", (Vector2){mRight.x + 4, mRight.y - 8},
               Ui_Scale(34), 0, mrc);
    const MachineDef *mnDef = Machine_Find(r->machine);
    const char *mn = (mnDef && mnDef->name[0])
                         ? mnDef->name
                         : ((m && m->name[0]) ? m->name : r->machine);
    Vector2 mts = MeasureTextEx(Ui_Font(), mn, Ui_Scale(30), 0);
    DrawTextEx(Ui_Font(), mn, (Vector2){cx - mts.x * 0.5f, machineY - 6.0f},
               Ui_Scale(30), 0, WHITE);
    DrawTextEx(Ui_Font(), "<", (Vector2){pLeft.x + 4, pLeft.y - 9},
               Ui_Scale(34), 0, plc);
    DrawTextEx(Ui_Font(), ">", (Vector2){pRight.x + 12, pRight.y - 9},
               Ui_Scale(34), 0, prc);
    const char *pt = TextFormat("Page %d of %d", page + 1, pageCount);
    Vector2 ts = MeasureTextEx(Ui_Font(), pt, Ui_Scale(28), 0);
    DrawTextEx(Ui_Font(), pt, (Vector2){cx - ts.x * 0.5f, pageY - 5.0f},
               Ui_Scale(28), 0, WHITE);
  }

  RecipeViewFillTanks(r, tankM, &preview);
  RecipeViewMarkChances(r, m, &preview);
  if (strcasecmp(r->machine, RECIPE_MACHINE_CRAFTING_TABLE) != 0)
    preview.onDraw = Gui_DrawRecipeArrow;
  GuiScreen_Draw(&preview, NULL);
  Gui_DrawMachineMode(&preview, (int)r->mode);
  ItemId hoverRecipeItem = ITEM_NONE;
  FluidId hoverRecipeFluid = FLUID_NONE;
  int hoverRecipeMode = 0;
  bool hoverRecipeAction = false;
  bool hoverRecipeBookmark = false;
  bool historyNav = false;
  if (!game->guiSearchActive && game->recipeView.open &&
      (IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT))) {
    if (IsKeyPressed(KEY_R)) {
      historyNav = RecipeView_HistoryGo(game, 1);
    } else if (IsKeyPressed(KEY_U)) {
      historyNav = RecipeView_HistoryGo(game, -1);
    }
  }
  if (!game->guiSearchActive && !historyNav) {
    if (IsKeyPressed(KEY_R) || IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
      hoverRecipeAction = true;
      hoverRecipeMode = 0;
    } else if (IsKeyPressed(KEY_U) ||
               IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) {
      hoverRecipeAction = true;
      hoverRecipeMode = 1;
    } else if (IsKeyDown(KEY_A)) {
      hoverRecipeAction = true;
      hoverRecipeBookmark = true;
    }
  }
  if (hoverRecipeAction) {
    Vector2 mouse = GetMousePosition();
    for (int i = 0; i < preview.slotCount; i++) {
      GuiSlot *gs = &preview.slots[i];
      if (!CheckCollisionPointRec(mouse, gs->rect))
        continue;
      if (RecipeView_SlotTarget(gs, &preview, &hoverRecipeItem,
                                &hoverRecipeFluid))
        break;
    }
    if (hoverRecipeItem == ITEM_NONE && hoverRecipeFluid == FLUID_NONE &&
        (IsKeyPressed(KEY_R) || IsKeyPressed(KEY_U) || IsKeyDown(KEY_A))) {
      int vis = Gui_MachineStripVisibleCount(&l, machineCount);
      for (int k = 0; k < vis; k++) {
        Rectangle br = Gui_MachineStripBlockRect(&l, stripY, k);
        if (!CheckCollisionPointRec(mouse, br))
          continue;
        hoverRecipeItem = RecipeView_MachineBlockItem(machines[k]);
        break;
      }
    }
  }
  GuiScreen_Free(&preview);
  if (hoverRecipeBookmark) {
    if (BookmarkSweepConsume(hoverRecipeItem, hoverRecipeFluid))
      RecipeView_BookmarkTarget(game, hoverRecipeItem, hoverRecipeFluid);
  } else
    RecipeView_OpenTarget(game, hoverRecipeItem, hoverRecipeFluid,
                          hoverRecipeMode);
  if (r->energyType == RECIPE_ENERGY_EU) {
    VoltageTier machineTier =
        m != NULL ? (VoltageTier)m->voltageTier : (VoltageTier)r->voltageFloor;
    int steps =
        VoltageTier_OverclockSteps(machineTier, (VoltageTier)r->voltageFloor);
    uint32_t baseTime =
        r->time > 0 ? r->time
                    : (m != NULL && m->defaultTime > 0 ? m->defaultTime
                                                       : (uint32_t)TICK_HZ);
    unsigned time = VoltageTier_OcMinTicks(baseTime, steps);
    uint64_t eu = VoltageTier_OcEuPerTick((VoltageTier)r->voltageFloor, steps);
    if (eu == 0)
      eu = r->euPerTick;
    if (eu > UINT32_MAX)
      eu = UINT32_MAX;
    VoltageTier volts = steps > 0 ? machineTier : (VoltageTier)r->voltageFloor;
    const char *tierName = VoltageTier_Name(volts);
    const char *tierColor = VoltageTier_Color(volts);
    if (tierName == NULL)
      tierName = "-";
    if (tierColor == NULL)
      tierColor = "FFFFFF";
    char line[256];
    float seconds = (float)time / (float)TICK_HZ;
    snprintf(line, sizeof(line),
             "Time: %.1f s   Total EU: %llu   Voltage: ^%s%s^r", seconds,
             (unsigned long long)eu * (unsigned long long)time, tierColor,
             tierName);
    float fontSize = Ui_Scale(20);
    float w = Ui_MeasureTextMarkup(line, fontSize);
    Ui_DrawTextMarkup(
        line,
        (Vector2){(float)preview.panelX + ((float)preview.panelW - w) * 0.5f,
                  (float)preview.panelY + 8.0f},
        fontSize, WHITE);
  }
  {
    float btnSize = 28.0f;
    Rectangle pullBtn = {(float)(l.panelX + l.panelW - btnSize - 14),
                         (float)(l.mainY - 2 * btnSize - 18), btnSize, btnSize};
    Vector2 mouse = GetMousePosition();
    bool hot = CheckCollisionPointRec(mouse, pullBtn);
    DrawPullButton(pullBtn, hot);
    if (hot) {
      bool shift = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
      const char *tip = shift
                            ? "Pull all matching items into inventory"
                            : "Pull one craft from nearby storage (Shift: "
                              "pull all)";
      float fs = Ui_Scale(20);
      float tw = MeasureTextEx(Ui_Font(), tip, fs, 0).x;
      float tx = pullBtn.x - tw - 8.0f;
      float ty = pullBtn.y + 2.0f;
      DrawRectangle((int)tx - 4, (int)ty - 2, (int)tw + 8, (int)fs + 8,
                    (Color){0, 0, 0, 200});
      DrawTextEx(Ui_Font(), tip, (Vector2){tx, ty}, fs, 0, WHITE);
      if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
        PullFromNearby(game, r, shift);
    }
  }
  {
    float btnSize = 28.0f;
    Rectangle fillBtn = {(float)(l.panelX + l.panelW - btnSize - 14),
                         (float)(l.mainY - btnSize - 12), btnSize, btnSize};
    Vector2 mouse = GetMousePosition();
    bool hot = CheckCollisionPointRec(mouse, fillBtn);
    bool fillMatches = false;
    if (strcasecmp(r->machine, RECIPE_MACHINE_CRAFTING_TABLE) == 0) {
      fillMatches = true;
    } else {
      BlockId bid = (BlockId)World_GetBlock(&game->world, game->guiBlockX,
                                            game->guiBlockY, game->guiBlockZ);
      const MachineDef *bm = bid != BLOCK_AIR ? Block_GetMachineDef(bid) : NULL;
      if (bm != NULL) {
        const char *rid = bm->recipeId != NULL && bm->recipeId[0] != '\0'
                              ? bm->recipeId
                              : bm->id;
        fillMatches = strcmp(rid, r->machine) == 0;
      }
    }
    if (fillMatches) {
      bool canFillNow = RecipeView_CanFill(game, r, false, NULL, 0);
      Texture2D slotTex = Ui_TexSlot();
      if (slotTex.id != 0)
        Ui_DrawPanelTex(slotTex, fillBtn,
                        canFillNow ? Ui_Tint(hot) : (Color){255, 90, 90, 255});
      else {
        DrawRectangleRec(fillBtn,
                         canFillNow ? (hot ? YELLOW : LIGHTGRAY) : RED);
        DrawRectangleLinesEx(fillBtn, 2,
                             canFillNow ? (hot ? YELLOW : LIGHTGRAY) : RED);
      }
      DrawTextEx(Ui_Font(), "+", (Vector2){fillBtn.x + 6, fillBtn.y - 6},
                 Ui_Scale(36), 0, hot ? YELLOW : WHITE);
      if (hot) {
        bool shift = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
        char missing[512];
        bool canFill =
            RecipeView_CanFill(game, r, shift, missing, sizeof(missing));
        if (missing[0] != '\0') {
          float fontSize = Ui_Scale(20);
          float lineH = fontSize * 1.35f;
          int lineCount = 1;
          for (const char *p = missing; *p; p++)
            if (*p == '\n')
              lineCount++;
          float maxW = 0.0f;
          {
            const char *lineStart = missing;
            for (const char *p = missing;; p++) {
              if (*p == '\n' || *p == '\0') {
                char tmp[256];
                size_t len = (size_t)(p - lineStart);
                if (len >= sizeof(tmp))
                  len = sizeof(tmp) - 1;
                memcpy(tmp, lineStart, len);
                tmp[len] = '\0';
                Vector2 ts = MeasureTextEx(Ui_Font(), tmp, fontSize, 0);
                if (ts.x > maxW)
                  maxW = ts.x;
                if (*p == '\0')
                  break;
                lineStart = p + 1;
              }
            }
          }
          float padX = 8.0f, padY = 6.0f;
          float boxW = maxW + padX * 2.0f;
          float boxH =
              (float)lineCount * lineH + padY * 2.0f - (lineH - fontSize);
          float tx = mouse.x + 14.0f;
          float ty = mouse.y + 18.0f;
          if (tx + boxW > (float)w - 4.0f)
            tx = (float)w - 4.0f - boxW;
          if (ty + boxH > (float)h - 4.0f)
            ty = (float)h - 4.0f - boxH;
          if (tx < 4.0f)
            tx = 4.0f;
          if (ty < 4.0f)
            ty = 4.0f;
          DrawRectangleRec((Rectangle){tx, ty, boxW, boxH},
                           (Color){20, 20, 28, 235});
          DrawRectangleLinesEx((Rectangle){tx, ty, boxW, boxH}, 1,
                               (Color){120, 40, 40, 255});
          for (int pass = 0; pass < 2; pass++) {
            const char *lineStart = missing;
            float ly = ty + padY + (float)pass;
            for (const char *p = missing;; p++) {
              if (*p == '\n' || *p == '\0') {
                char tmp[256];
                size_t len = (size_t)(p - lineStart);
                if (len >= sizeof(tmp))
                  len = sizeof(tmp) - 1;
                memcpy(tmp, lineStart, len);
                tmp[len] = '\0';
                float lx = tx + padX + (float)pass;
                DrawTextEx(Ui_Font(), tmp, (Vector2){lx, ly}, fontSize, 0,
                           pass == 0 ? BLACK : RED);
                ly += lineH;
                if (*p == '\0')
                  break;
                lineStart = p + 1;
              }
            }
          }
        }
        (void)canFill;
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
          char miss2[512];
          if (RecipeView_FillBack(game, r, shift, miss2, sizeof(miss2)))
            return;
        }
      }
    }
  }
  free(indices);
}

typedef struct {
  bool worldBound;
  ItemStack *stack;
  struct World *world;
  int wx, wy, wz, wslot;
} LmbDragRef;

static LmbDragRef lmbDragRefs[128];
static int lmbDragCount;
static bool lmbDragPendingClick;

static bool LmbDragSlotReal(GuiSlot *sl) {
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

static bool LmbDragSlotEligible(GuiSlot *sl, ItemStack cursor) {
  if (!LmbDragSlotReal(sl) || cursor.count == 0)
    return false;
  ItemStack cur = Gui_GetSlotStack(sl);
  if (cur.count == 0)
    return LmbDragAccepts(sl, cursor.id);
  return StacksMatch(cur, cursor) && cur.count < ItemMaxStack(cursor.id);
}

static void LmbDragClear(void) {
  lmbDragCount = 0;
  lmbDragPendingClick = false;
}

static void LmbDragCapture(GuiSlot *sl) {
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

static void LmbDragStart(GameState *game, GuiSlot *sl, bool pendingClick) {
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

static void LmbDragFinish(GameState *game, GuiScreen **screens, int nScreens) {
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

void UiInventory_Update(GameState *game) {
  if (!game->invOpen) {
    LmbDragClear();
    game->dragBtn = 0;
    game->dragCount = 0;
    game->dragOrigin = NULL;
    return;
  }
  if (!IsKeyDown(KEY_A))
    BookmarkSweepReset();
  Vector2 m = GetMousePosition();
  GuiScreen tmp;
  GuiScreen *screen;
  if (game->guiOpen)
    screen = &game->gui;
  else {
    BuildInventoryScreen(game, &tmp);
    screen = &tmp;
  }

  Gui_UpdateScroll(screen, m);
  GuiScreen right;
  GuiScreen left;
  bool hasRight = screen->showItemList;
  if (hasRight) {
    BuildItemListScreen(game, &right);
    BuildBookmarkListScreen(game, &left);
  }
  int hovered = -1;
  GuiScreen *slScreen = screen;
  GuiSlot *sl = Gui_HitTest(screen, m, &hovered);
  if (sl == NULL && hasRight) {
    sl = Gui_HitTest(&right, m, &hovered);
    slScreen = &right;
  }
  if (sl == NULL && hasRight) {
    sl = Gui_HitTest(&left, m, &hovered);
    slScreen = &left;
  }
  if (game->recipeView.open) {
    GuiLayout l = Gui_MakeLayout(game->w, game->h);
    const MachineDef *pm = Machine_Get(game->gui.machineIndex);
    if (pm != NULL)
      GuiLayout_FitMachine(&l, pm, game->h);
    Rectangle panel = {(float)l.panelX, (float)l.panelY, (float)l.panelW,
                       (float)l.panelH};
    if (CheckCollisionPointRec(m, panel)) {
      sl = NULL;
      hovered = -1;
    }
  }
  if (sl != NULL && !game->guiSearchActive && IsKeyPressed(KEY_C)) {
    ItemStack hov = Gui_GetSlotStack(sl);
    if (hov.id != ITEM_NONE && hov.count > 0)
      PullItemFromNearby(game, hov.id);
  }

  if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && hasRight) {
    int visible = ITEM_LIST_COLS * ITEM_LIST_ROWS;
    int maxPage =
        right.itemListCount > 0 ? (right.itemListCount - 1) / visible : 0;
    Rectangle leftArrow = {(float)(right.panelX + 8), (float)(right.panelY + 4),
                           24, 20};
    Rectangle rightArrow = {(float)(right.panelX + right.panelW - 32),
                            (float)(right.panelY + 4), 24, 20};
    if (CheckCollisionPointRec(m, leftArrow)) {
      game->gui.itemListScroll--;
      if (game->gui.itemListScroll < 0)
        game->gui.itemListScroll = maxPage;
    } else if (CheckCollisionPointRec(m, rightArrow)) {
      game->gui.itemListScroll++;
      if (game->gui.itemListScroll > maxPage)
        game->gui.itemListScroll = 0;
    }
    int bmMaxPage =
        left.itemListCount > 0 ? (left.itemListCount - 1) / visible : 0;
    Rectangle bmLeftArrow = {(float)(left.panelX + 8), (float)(left.panelY + 4),
                             24, 20};
    Rectangle bmRightArrow = {(float)(left.panelX + left.panelW - 32),
                              (float)(left.panelY + 4), 24, 20};
    if (CheckCollisionPointRec(m, bmLeftArrow)) {
      game->guiBookmarkScroll--;
      if (game->guiBookmarkScroll < 0)
        game->guiBookmarkScroll = bmMaxPage;
    } else if (CheckCollisionPointRec(m, bmRightArrow)) {
      game->guiBookmarkScroll++;
      if (game->guiBookmarkScroll > bmMaxPage)
        game->guiBookmarkScroll = 0;
    }
  }
  if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
    bool inPullBtn = hasRight && CheckCollisionPointRec(m, itemPullBtnRect);
    bool inItemSearch = hasRight && CheckCollisionPointRec(m, right.searchRect);
    bool inSlotSearch =
        game->guiOpen && game->gui.showSearch &&
        CheckCollisionPointRec(m, game->gui.searchRect);
    if (inPullBtn) {
      ItemId target = ResolveItemPullTarget(game->guiSearch);
      if (target != ITEM_NONE)
        PullItemFromNearby(game, target);
      game->guiSearchActive = false;
      game->guiSearchTargetSlots = false;
    } else {
      game->guiSearchActive = inItemSearch || inSlotSearch;
      game->guiSearchTargetSlots = inSlotSearch && !inItemSearch;
    }
    game->guiSearchSelectAll = false;
  }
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
  if (game->dragBtn == 1 && !leftHeld) {
    GuiScreen *dragScreens[2] = {screen, hasRight ? &right : NULL};
    LmbDragFinish(game, dragScreens, hasRight ? 2 : 1);
  }

  UpdateCraftingOutput(screen, game);

  if (!game->guiSearchActive && IsMouseButtonPressed(MOUSE_BUTTON_MIDDLE))
    UiSortForSlot(game, sl);

  if (!game->guiSearchActive && !game->recipeView.open && IsKeyDown(KEY_A)) {
    ItemId bid = ITEM_NONE;
    FluidId bfid = FLUID_NONE;
    if (RecipeView_SlotTarget(sl, slScreen, &bid, &bfid) &&
        BookmarkSweepConsume(bid, bfid))
      RecipeView_BookmarkTarget(game, bid, bfid);
  }

  if (!game->guiSearchActive && !game->recipeView.open &&
      (IsKeyPressed(KEY_R) || IsKeyPressed(KEY_U))) {
    int mode = IsKeyPressed(KEY_U) ? 1 : 0;
    ItemId rid = ITEM_NONE;
    FluidId rfid = FLUID_NONE;
    RecipeView_SlotTarget(sl, slScreen, &rid, &rfid);
    RecipeView_OpenTarget(game, rid, rfid, mode);
  }

  if (leftPressed && !game->recipeView.open && game->guiOpen &&
      game->gui.machineIndex >= 0 &&
      CheckCollisionPointRec(m, Gui_RecipeArrowRect(&game->gui))) {
    RecipeView_OpenMachine(game, Machine_Get(game->gui.machineIndex));
    sl = NULL;
  }

  if ((leftPressed || rightPressed) && !game->recipeView.open &&
      game->guiOpen) {
    BlockState *modeSt = World_GetBlockState(&game->world, game->guiBlockX,
                                             game->guiBlockY, game->guiBlockZ);
    int mode =
        modeSt != NULL ? BlockState_GetInt(modeSt, MACHINE_MODE_KEY, 0) : 0;
    if (modeSt != NULL &&
        CheckCollisionPointRec(m, Gui_MachineModeRect(&game->gui, mode))) {
      int delta = shift ? 5 : 1;
      mode += leftPressed ? delta : -delta;
      if (mode < 0)
        mode = 0;
      if (mode > MACHINE_MODE_MAX)
        mode = MACHINE_MODE_MAX;
      BlockState_SetInt(modeSt, MACHINE_MODE_KEY, mode);
      sl = NULL;
    }
  }

  if (sl != NULL && !game->guiSearchActive) {
    for (int n = 0; n < 9; n++) {
      if (!IsKeyPressed(KEY_ONE + n))
        continue;
      unsigned flags = sl->flags;
      if (flags & (GUI_SLOT_FLAG_ITEM_LIST | GUI_SLOT_FLAG_FLUID_LIST |
                   GUI_SLOT_FLAG_FLUID_TANK | GUI_SLOT_FLAG_GHOST))
        break;
      ItemStack *hot = &game->mainInv[MAIN_INV_SLOTS + n];
      if (sl->worldBound && sl->world != NULL) {
        BlockId slotBid =
            (BlockId)World_GetBlock(sl->world, sl->wx, sl->wy, sl->wz);
        const MachineDef *slotMachine = Block_GetMachineDef(slotBid);
        if (slotMachine != NULL &&
            !Machine_SlotAccept(slotMachine, sl->wslot, hot->id, hot->count))
          break;
        ItemStack hovered = Gui_GetSlotStack(sl);
        ItemCapability ic = {sl->world, sl->wx, sl->wy, sl->wz, 0};
        if (ItemCap_Set(&ic, sl->wslot, *hot))
          *hot = hovered;
      } else if (sl->stack != NULL) {
        ItemStack tmp = *sl->stack;
        *sl->stack = *hot;
        *hot = tmp;
      }
      break;
    }
  }

  if (sl != NULL && !game->guiSearchActive &&
      (sl->flags & (GUI_SLOT_FLAG_ITEM_LIST | GUI_SLOT_FLAG_FLUID_LIST |
                    GUI_SLOT_FLAG_FLUID_TANK | GUI_SLOT_FLAG_GHOST |
                    GUI_SLOT_FLAG_INFO)) == 0 &&
      IsKeyDown(KEY_Q)) {
    static double qNextDropAt = 0.0;
    double qNow = GetTime();
    bool qPressedEdge = IsKeyPressed(KEY_Q);
    bool shouldDrop = qPressedEdge || qNow >= qNextDropAt;
    if (qPressedEdge)
      qNextDropAt = qNow + 0.35;
    else if (shouldDrop)
      qNextDropAt = qNow + 0.09;
    bool ctrl = IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL);
    if (shouldDrop && sl->worldBound && sl->world != NULL) {
      ItemCapability ic = {sl->world, sl->wx, sl->wy, sl->wz, 0};
      ItemStack cur = {0};
      if (World_BlockStateGetSlot(sl->world, sl->wx, sl->wy, sl->wz, sl->wslot,
                                  &cur) &&
          cur.count > 0 && cur.id != ITEM_NONE) {
        ItemStack drop = cur;
        if (ctrl)
          drop.count = cur.count;
        else
          drop.count = 1;
        Game_DropGuiStack(game, &drop, ctrl);
        drop.count = cur.count - drop.count;
        if (drop.count == 0)
          drop.id = ITEM_NONE;
        ItemCap_Set(&ic, sl->wslot, drop);
      }
    } else if (shouldDrop && sl->stack != NULL && sl->stack->count > 0 &&
               sl->stack->id != ITEM_NONE) {
      Game_DropGuiStack(game, sl->stack, ctrl);
    }
    if (ctrl && IsKeyPressed(KEY_Q))
      sl = NULL;
  }

  bool fluidFill = sl != NULL && (sl->flags & GUI_SLOT_FLAG_FLUID_LIST) &&
                   leftPressed && !ItemStack_IsEmpty(&game->cursorStack) &&
                   Item_Get(game->cursorStack.id)->fluidCapacity > 0;
  if (sl != NULL && !fluidFill &&
      (sl->flags & (GUI_SLOT_FLAG_FLUID_LIST | GUI_SLOT_FLAG_FLUID_TANK)) &&
      (leftPressed || rightPressed)) {
    FluidId fid = SlotFluid(sl);
    if (fid != FLUID_NONE) {
      RecipeView_OpenTarget(game, ITEM_NONE, fid, rightPressed ? 1 : 0);
      sl = NULL;
    }
  }
  if (sl != NULL) {
    if ((sl->flags & GUI_SLOT_FLAG_FLUID_LIST) &&
        IsMouseButtonPressed(MOUSE_BUTTON_LEFT) &&
        !ItemStack_IsEmpty(&game->cursorStack)) {
      Item *cit = Item_Get(game->cursorStack.id);
      if (cit && cit->fluidCapacity > 0) {
        FluidStack fs = {0, 0};
        GuiSlot_Fluid(sl, &fs, NULL);
        FluidId fid = fs.id;
        if (fid != FLUID_NONE && (game->cursorStack.fluid.id == 0 ||
                                  game->cursorStack.fluid.id == fid)) {
          uint32_t space = cit->fluidCapacity - game->cursorStack.fluid.amount;
          uint32_t move =
              space > cit->fluidCapacity ? cit->fluidCapacity : space;
          if (move > 0) {
            game->cursorStack.fluid.id = fid;
            game->cursorStack.fluid.amount += move;
          }
        }
      }
    }
    bool isCraftOut = (!game->guiOpen) && (sl->flags & GUI_SLOT_FLAG_GHOST) &&
                      (sl->flags & GUI_SLOT_FLAG_OUTPUT);
    if (isCraftOut) {
      const Recipe *r =
          Recipes_Match(RECIPE_MACHINE_CRAFTING_TABLE, game->craftInv, 9);
      if (r != NULL && leftPressed) {
        ItemStack res = {0};
        Ingredient_ToStack(Recipe_Output(r), &res);
        if (shift) {
          while ((r = Recipes_Match(RECIPE_MACHINE_CRAFTING_TABLE,
                                    game->craftInv, 9)) != NULL) {
            if (!Ingredient_ToStack(Recipe_Output(r), &res))
              break;
            if (!CanAddToInventory(game->mainInv, INV_SLOTS, res))
              break;
            Recipes_Consume(r, game->craftInv, 9);
            AddToInventory(game->mainInv, INV_SLOTS, res);
          }
        } else {
          bool canTake =
              res.count > 0 && ((game->cursorStack.count == 0) ||
                                (StacksMatch(game->cursorStack, res) &&
                                 game->cursorStack.count + res.count <=
                                     (uint64_t)ItemStack_Max(res.id)));
          if (canTake) {
            Recipes_Consume(r, game->craftInv, 9);
            if (game->cursorStack.id == 0)
              game->cursorStack = res;
            else
              game->cursorStack.count += res.count;
          }
        }
      }
    } else if (shift && leftHeld && !(sl->flags & GUI_SLOT_FLAG_ITEM_LIST)) {
      ItemStack slStack = Gui_GetSlotStack(sl);
      ItemStack *seenPtr = sl->worldBound ? &sl->worldCache : sl->stack;
      if (slStack.count > 0 && seenPtr != NULL) {
        bool seen = false;
        for (int di = 0; di < game->dragCount; di++)
          if (game->dragStacks[di] == seenPtr) {
            seen = true;
            break;
          }
        if (!seen && game->dragCount < 128) {
          game->dragStacks[game->dragCount++] = seenPtr;
          game->dragBtn = 3;
          QuickMove(game, sl, screen);
        }
      }
    } else if (game->dragBtn == 2 && rightHeld && !rightPressed) {
      if (sl->stack != NULL && !(sl->flags & GUI_SLOT_FLAG_TAKE_ONLY) &&
          !(sl->flags & GUI_SLOT_FLAG_ITEM_LIST) &&
          game->cursorStack.count > 0) {
        uint64_t _maxs = (uint64_t)ItemStack_Max(game->cursorStack.id);
        if ((sl->stack->count == 0 ||
             StacksMatch(*sl->stack, game->cursorStack)) &&
            sl->stack->count < _maxs) {
          bool _seen = false;
          for (int _di = 0; _di < game->dragCount; _di++)
            if (game->dragStacks[_di] == sl->stack) {
              _seen = true;
              break;
            }
          if (!_seen && game->dragCount < 128) {
            if (sl->stack->count == 0)
              *sl->stack = (ItemStack){
                  game->cursorStack.id,
                  0,
                  {game->cursorStack.fluid.id, game->cursorStack.fluid.amount}};
            sl->stack->count++;
            game->cursorStack.count--;
            if (game->cursorStack.count == 0)
              game->cursorStack = (ItemStack){0, 0, {0, 0}};
            game->dragStacks[game->dragCount++] = sl->stack;
          }
        }
      }
    } else if (game->dragBtn == 1 && leftHeld && !leftPressed && !shift) {
      if (LmbDragSlotEligible(sl, game->cursorStack))
        LmbDragCapture(sl);
    } else if (sl->stack != NULL || (sl->flags & GUI_SLOT_FLAG_ITEM_LIST)) {
      if (leftPressed) {
        static double lastClickTime = 0.0;
        static GuiSlot *lastClickSlot = NULL;
        static ItemId lastClickId = ITEM_NONE;
        double now = GetTime();
        bool dbl = (now - lastClickTime) <= 0.35 && lastClickSlot == sl &&
                   game->cursorStack.count > 0 &&
                   game->cursorStack.id == lastClickId;
        if (dbl && !(sl->flags & GUI_SLOT_FLAG_ITEM_LIST) &&
            !(sl->flags & GUI_SLOT_FLAG_FLUID_TANK)) {
          uint64_t maxs = ItemMaxStack(game->cursorStack.id);
          for (int pass = 0; pass < 2 && game->cursorStack.count < maxs;
               pass++) {
            GuiScreen *screens[2] = {screen, hasRight ? &right : NULL};
            for (int si = 0; si < 2 && game->cursorStack.count < maxs; si++) {
              GuiScreen *sc = screens[si];
              if (!sc)
                continue;
              for (int i = 0;
                   i < sc->slotCount && game->cursorStack.count < maxs; i++) {
                GuiSlot *d = &sc->slots[i];
                if ((d->flags & GUI_SLOT_FLAG_ITEM_LIST) ||
                    (d->flags & GUI_SLOT_FLAG_FLUID_TANK) ||
                    (d->flags & GUI_SLOT_FLAG_GHOST))
                  continue;
                if (d == sl)
                  continue;
                ItemStack dv = Gui_GetSlotStack(d);
                if (dv.count <= 0 || !StacksMatch(dv, game->cursorStack))
                  continue;
                bool full = dv.count >= maxs;
                if ((pass == 0 && full) || (pass == 1 && !full))
                  continue;
                uint64_t move = maxs - game->cursorStack.count;
                if (move > dv.count)
                  move = dv.count;
                dv.count -= move;
                if (dv.count == 0)
                  ItemStack_Clear(&dv);
                if (d->worldBound && d->world)
                  World_BlockStateSetSlot(d->world, d->wx, d->wy, d->wz,
                                          d->wslot, dv);
                else if (d->stack)
                  *d->stack = dv;
                game->cursorStack.count += move;
              }
            }
          }
          if (game->cursorStack.count < maxs) {
            ItemStack dv = Gui_GetSlotStack(sl);
            if (dv.count > 0 && StacksMatch(dv, game->cursorStack)) {
              uint64_t move = maxs - game->cursorStack.count;
              if (move > dv.count)
                move = dv.count;
              dv.count -= move;
              if (dv.count == 0)
                ItemStack_Clear(&dv);
              if (sl->worldBound && sl->world)
                World_BlockStateSetSlot(sl->world, sl->wx, sl->wy, sl->wz,
                                        sl->wslot, dv);
              else if (sl->stack)
                *sl->stack = dv;
              game->cursorStack.count += move;
            }
          }
          lastClickTime = 0.0;
          lastClickSlot = NULL;
          lastClickId = ITEM_NONE;
          game->dragBtn = 0;
          game->dragCount = 0;
          game->dragOrigin = NULL;
        } else {
          bool cursorWasEmpty = game->cursorStack.count == 0;
          if (!cursorWasEmpty && LmbDragSlotReal(sl)) {
            LmbDragStart(game, sl, true);
          } else {
            GuiSlot_Click(sl, &game->cursorStack, GUI_MOUSE_LEFT, slScreen);
            lastClickTime = now;
            lastClickSlot = sl;
            lastClickId = game->cursorStack.id;
            if (cursorWasEmpty && game->cursorStack.count > 0 &&
                LmbDragSlotReal(sl))
              LmbDragStart(game, sl, false);
            else {
              game->dragBtn = 0;
              game->dragCount = 0;
              game->dragOrigin = NULL;
            }
          }
        }
      } else if (rightPressed && !(sl->flags & GUI_SLOT_FLAG_TAKE_ONLY)) {
        uint64_t cursorBefore = game->cursorStack.count;
        GuiSlot_Click(sl, &game->cursorStack, GUI_MOUSE_RIGHT, slScreen);
        if (game->cursorStack.count > 0) {
          game->dragBtn = 2;
          game->dragCount = 0;
          game->dragOrigin = NULL;
          if (cursorBefore > 0 && sl->stack != NULL &&
              !(sl->flags & GUI_SLOT_FLAG_ITEM_LIST))
            game->dragStacks[game->dragCount++] = sl->stack;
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
  if (hasRight) {
    GuiScreen_Free(&right);
    GuiScreen_Free(&left);
  }

  if (game->guiSearchActive) {
    char *buf =
        game->guiSearchTargetSlots ? game->guiSlotSearch : game->guiSearch;
    size_t cap = game->guiSearchTargetSlots ? sizeof(game->guiSlotSearch)
                                            : sizeof(game->guiSearch);
    if ((IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL)) &&
        IsKeyPressed(KEY_A))
      game->guiSearchSelectAll = true;
    int ch;
    while ((ch = GetCharPressed()) != 0) {
      if (ch >= 32 && ch < 127) {
        if (game->guiSearchSelectAll) {
          buf[0] = 0;
          game->guiSearchSelectAll = false;
        }
        int len = (int)strlen(buf);
        if (len < (int)cap - 1) {
          buf[len] = (char)ch;
          buf[len + 1] = 0;
        }
      }
    }
    if (IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE)) {
      if (game->guiSearchSelectAll) {
        buf[0] = 0;
        game->guiSearchSelectAll = false;
      } else {
        int len = (int)strlen(buf);
        if (len > 0)
          buf[len - 1] = 0;
      }
    }
    if (!game->guiSearchTargetSlots &&
        (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER))) {
      ItemId target = ResolveItemPullTarget(game->guiSearch);
      if (target != ITEM_NONE)
        PullItemFromNearby(game, target);
    }
  } else {
    game->guiSearchSelectAll = false;
  }
  if (IsKeyPressed(KEY_TAB)) {
    bool hasSlotBox = game->guiOpen && game->gui.showSearch;
    if (!game->guiSearchActive) {
      game->guiSearchActive = true;
      game->guiSearchTargetSlots = !hasRight && hasSlotBox;
    } else if (!game->guiSearchTargetSlots && hasSlotBox) {
      game->guiSearchTargetSlots = true;
    } else {
      game->guiSearchActive = false;
      game->guiSearchTargetSlots = false;
    }
    game->guiSearchSelectAll = false;
  }
  if (IsKeyPressed(KEY_ESCAPE)) {
    if (game->recipeView.open)
      game->recipeView.open = false;
    else {
      game->invOpen = false;
      game->guiSearchActive = false;
      game->guiSearchTargetSlots = false;
      game->guiSearchSelectAll = false;
      DisableCursor();
      GetMouseDelta();
      game->skipMouseDelta = true;
    }
  }
  if (game->guiOpen && game->gui.showSearch) {
    snprintf(game->gui.search, sizeof(game->gui.search), "%s",
             game->guiSlotSearch);
    game->gui.searchActive =
        game->guiSearchActive && game->guiSearchTargetSlots;
    game->gui.searchSelectAll =
        game->gui.searchActive && game->guiSearchSelectAll;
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
  GuiScreen left;
  bool hasRight = screen->showItemList;
  if (hasRight) {
    BuildItemListScreen(game, &right);
    BuildBookmarkListScreen(game, &left);
  }
  if (!game->recipeView.open)
    GuiScreen_Draw(screen, hasRight ? NULL : &game->cursorStack);
  if (hasRight) {
    GuiScreen_Draw(&left, NULL);
    GuiScreen_Draw(&right, &game->cursorStack);
    {
      Vector2 mpos = GetMousePosition();
      bool ph = CheckCollisionPointRec(mpos, itemPullBtnRect);
      DrawPullButton(itemPullBtnRect, ph);
      if (ph) {
        ItemId target = ResolveItemPullTarget(game->guiSearch);
        char tip[128];
        if (target != ITEM_NONE) {
          Item *ti = Item_Get(target);
          snprintf(tip, sizeof(tip), "Pull all %s from nearby storage",
                   ti != NULL && ti->displayName != NULL ? ti->displayName
                                                        : "item");
        } else {
          snprintf(tip, sizeof(tip), "Pull from nearby storage (Enter)");
        }
        float fs = Ui_Scale(20);
        float tw = MeasureTextEx(Ui_Font(), tip, fs, 0).x;
        float tx = itemPullBtnRect.x + itemPullBtnRect.width - tw;
        float ty = itemPullBtnRect.y - fs - 8.0f;
        DrawRectangle((int)tx - 4, (int)ty - 2, (int)tw + 8, (int)fs + 8,
                      (Color){0, 0, 0, 200});
        DrawTextEx(Ui_Font(), tip, (Vector2){tx, ty}, fs, 0, WHITE);
      }
    }
    int visible = ITEM_LIST_COLS * ITEM_LIST_ROWS;
    int maxPage =
        right.itemListCount > 0 ? (right.itemListCount - 1) / visible : 0;
    int page = right.itemListScroll;
    Rectangle leftArrow = {(float)(right.panelX + 8), (float)(right.panelY + 4),
                           24, 20};
    Rectangle rightArrow = {(float)(right.panelX + right.panelW - 32),
                            (float)(right.panelY + 4), 24, 20};
    Color lc =
        CheckCollisionPointRec(GetMousePosition(), leftArrow) ? YELLOW : WHITE;
    Color rc =
        CheckCollisionPointRec(GetMousePosition(), rightArrow) ? YELLOW : WHITE;
    DrawTextEx(Ui_Font(), "<", (Vector2){leftArrow.x + 4, leftArrow.y - 8},
               Ui_Scale(34), 0, maxPage > 0 ? lc : GRAY);
    DrawTextEx(Ui_Font(), ">", (Vector2){rightArrow.x + 4, rightArrow.y - 8},
               Ui_Scale(34), 0, maxPage > 0 ? rc : GRAY);
    {
      int bmVisible = ITEM_LIST_COLS * ITEM_LIST_ROWS;
      int bmMaxPage =
          left.itemListCount > 0 ? (left.itemListCount - 1) / bmVisible : 0;
      int bmPage = left.itemListScroll;
      Rectangle bmLeftArrow = {(float)(left.panelX + 8),
                               (float)(left.panelY + 4), 24, 20};
      Rectangle bmRightArrow = {(float)(left.panelX + left.panelW - 32),
                                (float)(left.panelY + 4), 24, 20};
      Color blc = CheckCollisionPointRec(GetMousePosition(), bmLeftArrow)
                      ? YELLOW
                      : WHITE;
      Color brc = CheckCollisionPointRec(GetMousePosition(), bmRightArrow)
                      ? YELLOW
                      : WHITE;
      DrawTextEx(Ui_Font(), "<",
                 (Vector2){bmLeftArrow.x + 4, bmLeftArrow.y - 8}, Ui_Scale(34),
                 0, bmMaxPage > 0 ? blc : GRAY);
      DrawTextEx(Ui_Font(), ">",
                 (Vector2){bmRightArrow.x + 4, bmRightArrow.y - 8},
                 Ui_Scale(34), 0, bmMaxPage > 0 ? brc : GRAY);
      const char *bpt = TextFormat("%d/%d", bmPage + 1, bmMaxPage + 1);
      Vector2 bts = MeasureTextEx(Ui_Font(), bpt, Ui_Scale(18), 0);
      DrawTextEx(
          Ui_Font(), bpt,
          (Vector2){left.panelX + (left.panelW - bts.x) / 2 - 6, left.panelY},
          Ui_Scale(26), 0, WHITE);
    }
    int sepY = ItemListHistoryY(right.panelY) - 9;
    DrawRectangle(right.panelX + 8, sepY, right.panelW - 16, 2,
                  (Color){160, 160, 160, 220});
    const char *pt = TextFormat("%d/%d", page + 1, maxPage + 1);
    Vector2 ts = MeasureTextEx(Ui_Font(), pt, Ui_Scale(18), 0);
    DrawTextEx(
        Ui_Font(), pt,
        (Vector2){right.panelX + (right.panelW - ts.x) / 2 - 6, right.panelY},
        Ui_Scale(26), 0, WHITE);
  }
  if (!game->recipeView.open && screen->slotCount > 0 && !game->guiOpen) {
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
  if (game->recipeView.open)
    RecipeView_Draw(game, game->w, game->h);
  if (!game->guiOpen)
    GuiScreen_Free(&tmp);
  if (hasRight) {
    GuiScreen_Free(&right);
    GuiScreen_Free(&left);
  }
}
