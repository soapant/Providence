#include "inv_internal.h"
#include "gui_internal.h"

void BuildInventoryScreen(GameState *game, GuiScreen *screen) {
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
  Gui_AppendInventory(screen, game->mainInv, INV_SLOTS, l.mainX, l.mainY,
                      l.slotSize, l.pad);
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

ItemId ResolveItemPullTarget(const char *query) {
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
      const char *name =
          it != NULL ? (pass == 0 ? it->displayName : it->name) : NULL;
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

Rectangle itemPullBtnRect;

#define ITEM_HISTORY_ROWS (ITEM_HISTORY_SLOTS / ITEM_LIST_COLS)

static ItemStack itemHistoryStacks[ITEM_HISTORY_SLOTS];

int ItemListHistoryY(int panelY) {
  int step = GUI_SLOT_SIZE + GUI_SLOT_PAD;
  int gridY = GUI_SLOT_PAD + 28;
  return panelY + gridY + ITEM_LIST_ROWS * step + GUI_SLOT_PAD + 12;
}

void BuildItemListScreen(GameState *game, GuiScreen *screen) {
  const int slotSize = GUI_SLOT_SIZE, pad = GUI_SLOT_PAD;
  int width = ITEM_LIST_COLS * (slotSize + pad) + pad;
  int x = game->w - width, y = 0, gridY = pad + 28;
  int step = slotSize + pad;
  int historyY = ItemListHistoryY(y);
  int searchY = historyY + ITEM_HISTORY_ROWS * step + pad;
  int height = searchY + 22 + pad + 16 - y;
  GuiScreen_Init(screen, x, y, width, height, "Items");
  screen->screenKind = GUI_SCREEN_KIND_ITEMS;
  screen->itemListScroll = game->gui.itemListScroll;
  strncpy(screen->search, game->guiSearch, sizeof(screen->search) - 1);
  screen->search[sizeof(screen->search) - 1] = 0;
  screen->searchActive = game->guiSearchActive && !game->guiSearchTargetSlots;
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

#define CHAIN_TIP_MAX 60

static U128 TipHaveItem(GameState *game, const ItemStack *nearby,
                        int nearbyCount, ItemId id) {
  U128 have = 0;
  for (int s = 0; s < INV_SLOTS; s++)
    if (game->mainInv[s].id == id)
      have += game->mainInv[s].count;
  for (int s = 0; s < nearbyCount; s++)
    if (nearby[s].id == id)
      have += nearby[s].count;
  return have;
}

static U128 TipHaveTag(GameState *game, const ItemStack *nearby,
                       int nearbyCount, const char *tag) {
  U128 have = 0;
  for (int s = 0; s < INV_SLOTS; s++)
    if (game->mainInv[s].count > 0 && Item_HasTag(game->mainInv[s].id, tag))
      have += game->mainInv[s].count;
  for (int s = 0; s < nearbyCount; s++)
    if (nearby[s].count > 0 && Item_HasTag(nearby[s].id, tag))
      have += nearby[s].count;
  return have;
}

static uint64_t TipHaveTool(GameState *game, const ItemStack *nearby,
                            int nearbyCount, const char *tag, ItemId id) {
  uint64_t have = 0;
  const ItemStack *pools[2] = {game->mainInv, nearby};
  int counts[2] = {INV_SLOTS, nearbyCount};
  for (int p = 0; p < 2; p++) {
    for (int s = 0; s < counts[p]; s++) {
      const ItemStack *sl = &pools[p][s];
      if (sl->count == 0)
        continue;
      if (tag != NULL ? !Item_HasTag(sl->id, tag) : sl->id != id)
        continue;
      Item *it = Item_Get(sl->id);
      if (it == NULL || it->durability == 0)
        continue;
      have += sl->durability != 0 ? sl->durability : it->durability;
    }
  }
  return have;
}

static char *BookmarkChainTip(GameState *game, ItemId id, uint32_t amount) {
  static char bufs[2][GUI_TOOLTIP_EXTRA_BYTES];
  static int turn = 0;
  char *buf = bufs[turn];
  turn = (turn + 1) % 2;
  buf[0] = '\0';
  ChainRawEntry raw[CHAIN_TIP_MAX + 1];
  const ItemStack *nearby = NULL;
  int nearbyCount = NearbyItemsGet(game, &nearby);
  int n = ChainRawCostEx(id, amount > 0 ? amount : 1, game->mainInv, INV_SLOTS,
                         nearby, nearbyCount, raw, CHAIN_TIP_MAX + 1);
  if (n <= 0 || (n == 1 && raw[0].id == id && raw[0].need <= 1))
    return buf;
  bool truncated = n > CHAIN_TIP_MAX;
  int shown = truncated ? CHAIN_TIP_MAX : n;
  size_t len = 0;
  int wrote = snprintf(buf, sizeof(bufs[0]), "Craft cost:");
  if (wrote <= 0)
    return buf;
  len += (size_t)wrote;
  for (int i = 0; i < shown; i++) {
    const char *nm;
    U128 have = 0;
    if (raw[i].tool) {
      nm = raw[i].tag != NULL
               ? raw[i].tag
               : (Item_Get(raw[i].id) != NULL ? Item_Get(raw[i].id)->name
                                             : "?");
      have = TipHaveTool(game, nearby, nearbyCount, raw[i].tag, raw[i].id);
      uint64_t est = (raw[i].need + 199) / 200;
      if (have >= raw[i].need)
        wrote = snprintf(buf + len, sizeof(bufs[0]) - len,
                         "\n%s x%llu (%llu dur)", nm,
                         (unsigned long long)est,
                         (unsigned long long)raw[i].need);
      else {
        char haveText[48];
        U128_Format(haveText, sizeof(haveText), have);
        wrote = snprintf(buf + len, sizeof(bufs[0]) - len,
                         "\n^FF5555%s x%llu (%llu dur, have %s)", nm,
                         (unsigned long long)est,
                         (unsigned long long)raw[i].need, haveText);
      }
      if (wrote <= 0 || (size_t)wrote >= sizeof(bufs[0]) - len) {
        truncated = true;
        break;
      }
      len += (size_t)wrote;
      continue;
    }
    if (raw[i].tag != NULL) {
      nm = raw[i].tag;
      have = TipHaveTag(game, nearby, nearbyCount, raw[i].tag);
    } else {
      Item *it = Item_Get(raw[i].id);
      nm = it != NULL && it->name != NULL ? it->name : "?";
      have = TipHaveItem(game, nearby, nearbyCount, raw[i].id);
    }
    if (have >= raw[i].need)
      wrote = snprintf(buf + len, sizeof(bufs[0]) - len, "\n%s x%llu", nm,
                       (unsigned long long)raw[i].need);
    else {
      char haveText[48];
      U128_Format(haveText, sizeof(haveText), have);
      wrote = snprintf(buf + len, sizeof(bufs[0]) - len,
                       "\n^FF5555%s x%llu (have %s)", nm,
                       (unsigned long long)raw[i].need, haveText);
    }
    if (wrote <= 0 || (size_t)wrote >= sizeof(bufs[0]) - len) {
      truncated = true;
      break;
    }
    len += (size_t)wrote;
  }
  if (truncated && len < sizeof(bufs[0]))
    snprintf(buf + len, sizeof(bufs[0]) - len, "\n... (more not shown)");
  return buf;
}

void BuildBookmarkListScreen(GameState *game, GuiScreen *screen) {
  const int slotSize = GUI_SLOT_SIZE, pad = GUI_SLOT_PAD;
  int width = ITEM_LIST_COLS * (slotSize + pad) + pad;
  int x = 0, y = 0, gridY = pad + 28;
  int step = slotSize + pad;
  int height = gridY + ITEM_LIST_ROWS * step + pad + 16 - y;
  GuiScreen_Init(screen, x, y, width, height, "Bookmarks");
  screen->screenKind = GUI_SCREEN_KIND_BOOKMARKS;
  uint8_t techTier = World_GetTechTier(&game->world);
  int cap = game->world.itemBookmarkCount;
  if (cap < 1)
    cap = 1;
  static int bmIndex[ITEM_BOOKMARK_SLOTS];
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
        bmIndex[screen->itemListCount] = i;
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
        bmIndex[screen->itemListCount] = i;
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
    unsigned flags = GUI_SLOT_FLAG_ITEM_LIST | GUI_SLOT_FLAG_NO_QUICK |
                     GUI_SLOT_FLAG_BOOKMARK;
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
    if (slotIdx >= 0 && !(flags & GUI_SLOT_FLAG_FLUID_LIST)) {
      ItemBookmarkEntry *bm = &game->world.itemBookmarks[bmIndex[idx]];
      screen->slots[slotIdx].listEntry = bmIndex[idx];
      bool hovered =
          CheckCollisionPointRec(GetMousePosition(), screen->slots[slotIdx].rect);
      if (hovered && (IsKeyDown(KEY_LEFT_ALT) || IsKeyDown(KEY_RIGHT_ALT)))
        screen->slots[slotIdx].user =
            BookmarkChainTip(game, screen->itemList[idx].id,
                             bm->count > 0 ? bm->count : 1);
    }
  }
}
