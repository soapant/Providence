#include "inv_internal.h"

static bool RecipeHasFluidIngredient(const Recipe *r, FluidId fid, bool input) {
  int n = input ? r->inputCount : r->outputCount;
  const Ingredient *ings = input ? r->inputs : r->outputs;
  for (int i = 0; i < n; i++)
    if (ings[i].kind == INGREDIENT_FLUID && ings[i].fluid == fid &&
        ings[i].amount > 0)
      return true;
  return false;
}

static bool RecipeViewMachineHas(const MachineDef *m, const char *machine) {
  if (m == NULL || machine == NULL)
    return false;
  if (strcmp(m->id, machine) == 0)
    return true;
  int count = Machine_RecipeIdCount(m);
  for (int i = 0; i < count; i++) {
    const char *id = Machine_RecipeIdAt(m, i);
    if (id != NULL && strcmp(id, machine) == 0)
      return true;
  }
  return false;
}

int RecipeView_Indices(GameState *game, int *out, int max) {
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
    const MachineDef *viewMachine = Machine_Find(game->recipeView.machine);
    int total = Recipes_Count();
    for (int i = 0; i < total && n < max; i++) {
      const Recipe *r = Recipes_Get(i);
      if (r == NULL || r->scienceTier > tech)
        continue;
      bool match;
      if (viewMachine != NULL)
        match = RecipeViewMachineHas(viewMachine, r->machine);
      else
        match = strcmp(r->machine, game->recipeView.machine) == 0;
      if (!match)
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

bool RecipeView_HistoryGo(GameState *game, int delta) {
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
  int infoCount = RecipeInfo_BuildAll(game, id, FLUID_NONE, mode, NULL, 0);
  if (count <= 0 && infoCount <= 0) {
    game->recipeView = prev;
    return false;
  }
  bool leadingInfo = RecipeInfo_HasLeadingInfo(game, id, FLUID_NONE, mode);
  game->recipeView.open = true;
  game->recipeView.index = leadingInfo || count <= 0 ? 0 : infoCount + pick;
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
  int infoCount = RecipeInfo_BuildAll(game, ITEM_NONE, id, mode, NULL, 0);
  if (count <= 0 && infoCount <= 0) {
    game->recipeView = prev;
    return false;
  }
  bool leadingInfo = RecipeInfo_HasLeadingInfo(game, ITEM_NONE, id, mode);
  game->recipeView.open = true;
  game->recipeView.index = leadingInfo || count <= 0 ? 0 : infoCount + pick;
  RecipeView_HistoryPush(game);
  return true;
}

bool RecipeView_OpenMachine(GameState *game, const MachineDef *m) {
  if (m == NULL)
    return false;
  RecipeViewState prev = game->recipeView;
  snprintf(game->recipeView.machine, sizeof(game->recipeView.machine), "%s",
           m->id);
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
  if (machine == NULL || !RecipeView_OpenMachine(game, machine))
    RecipeView_Open(game, id, mode);
  if (pushHistory)
    ItemHistory_Push(&game->world, id);
}

void RecipeView_OpenTarget(GameState *game, ItemId item, FluidId fluid,
                           int mode) {
  if (fluid != FLUID_NONE) {
    RecipeView_OpenFluid(game, fluid, mode);
    ItemHistory_PushFluid(&game->world, fluid);
  } else if (item != ITEM_NONE)
    RecipeView_Activate(game, item, mode, true);
}

void RecipeView_BookmarkTarget(GameState *game, ItemId item, FluidId fluid) {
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

void BookmarkSweepReset(void) {
  bookmarkSweepActive = false;
  bookmarkSweepItem = ITEM_NONE;
  bookmarkSweepFluid = FLUID_NONE;
  bookmarkSweepStart = 0.0;
}

bool BookmarkSweepConsume(ItemId item, FluidId fluid) {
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

bool RecipeView_SlotTarget(GuiSlot *sl, GuiScreen *slScreen, ItemId *item,
                           FluidId *fluid) {
  if (sl == NULL)
    return false;
  FluidId fid = SlotFluid(sl);
  if (fid != FLUID_NONE) {
    *fluid = fid;
    return true;
  }
  ItemStack st = Gui_GetSlotStack(sl);
  if (st.count > 0 && st.fluid.id != FLUID_NONE && st.fluid.amount > 0) {
    *fluid = st.fluid.id;
    return true;
  }
  ItemId id = ITEM_NONE;
  if (sl->flags & GUI_SLOT_FLAG_HISTORY) {
    ItemStack hs = Gui_GetSlotStack(sl);
    if (hs.count > 0)
      id = hs.id;
  } else if (sl->flags & GUI_SLOT_FLAG_ITEM_LIST) {
    if (slScreen != NULL && slScreen->itemList != NULL && sl->index >= 0 &&
        sl->index < slScreen->itemListCount)
      id = slScreen->itemList[sl->index].id;
    if (id == ITEM_NONE) {
      ItemStack is = Gui_GetSlotStack(sl);
      if (is.count > 0)
        id = is.id;
    }
  } else {
    ItemStack is = Gui_GetSlotStack(sl);
    if (is.count > 0)
      id = is.id;
  }
  if (id == ITEM_NONE)
    return false;
  *item = id;
  return true;
}

bool RecipeView_SlotTargetAt(GuiScreen *slScreen, Vector2 mouse, ItemId *item,
                             FluidId *fluid) {
  if (slScreen == NULL)
    return false;
  ItemId ghostItem = ITEM_NONE;
  FluidId ghostFluid = FLUID_NONE;
  bool hasGhost = false;
  for (int i = slScreen->slotCount - 1; i >= 0; i--) {
    GuiSlot *sl = &slScreen->slots[i];
    if (!GuiSlotHoverable(slScreen, sl, mouse))
      continue;
    ItemId it = ITEM_NONE;
    FluidId fl = FLUID_NONE;
    if (!RecipeView_SlotTarget(sl, slScreen, &it, &fl))
      continue;
    bool ghost = (sl->flags & GUI_SLOT_FLAG_GHOST) != 0 && !sl->worldBound;
    if (!ghost) {
      *item = it;
      *fluid = fl;
      return true;
    }
    if (!hasGhost) {
      ghostItem = it;
      ghostFluid = fl;
      hasGhost = true;
    }
  }
  if (hasGhost) {
    *item = ghostItem;
    *fluid = ghostFluid;
    return true;
  }
  return false;
}

#define TAG_MATCH_CACHE_MAX 256

static TagMatchCacheEntry tagMatchCache[TAG_MATCH_CACHE_MAX];
static int tagMatchCacheCount;
static uint8_t tagMatchCacheTier;
static bool tagMatchCacheTierSet;

static void TagMatchCacheFree(void) {
  for (int i = 0; i < tagMatchCacheCount; i++)
    free(tagMatchCache[i].ids);
  tagMatchCacheCount = 0;
}

static bool TagMatchPredAccept(ItemId id, const void *ud) {
  return Item_HasTag(id, (const char *)ud);
}

bool TagMatchPredIngredient(ItemId id, const void *ud) {
  return Ingredient_MatchesItem((const Ingredient *)ud, id);
}

TagMatchCacheEntry TagMatchGet(const char *key, uint8_t techTier,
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
      if (cand != NULL && cand->scienceTier <= techTier && pred((ItemId)id, ud))
        ids[n++] = (ItemId)id;
    }
    e.ids = ids;
    e.count = n;
  }
  snprintf(e.key, sizeof(e.key), "%s", key);
  tagMatchCache[tagMatchCacheCount++] = e;
  return e;
}

void IngredientMatchKey(const Ingredient *ing, char *out, size_t cap) {
  size_t o = 0;
  out[0] = '\0';
  for (int i = 0; i < ing->tagCount && o + 1 < cap; i++) {
    int n = snprintf(out + o, cap - o, "%s%s", i > 0 ? "|" : "", ing->tags[i]);
    if (n > 0)
      o += (size_t)n;
  }
}

void RecipeViewFillSlots(const Recipe *r, const MachineDef *m, ItemStack *slots,
                         uint8_t techTier) {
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
            (r->inputs[ii].kind == INGREDIENT_FLUID &&
             (m->fluidTankCount > 0 || m->multiblock != NULL))))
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
            (r->outputs[oi].kind == INGREDIENT_FLUID &&
             (m->fluidTankCount > 0 || m->multiblock != NULL))))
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

void RecipeViewMarkChances(const Recipe *r, const MachineDef *m,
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

void RecipeViewFillTanks(const Recipe *r, const MachineDef *m,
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

ItemId RecipeView_MachineBlockItem(const char *machineId) {
  if (machineId == NULL || machineId[0] == '\0')
    return ITEM_NONE;
  ItemId fallback = ITEM_NONE;
  for (BlockId b = 1; b < Block_Count(); b++) {
    const MachineDef *md = Block_GetMachineDef(b);
    if (md == NULL)
      continue;
    bool idMatch = strcmp(md->id, machineId) == 0;
    bool recipeMatch =
        md->recipeId != NULL && strcmp(md->recipeId, machineId) == 0;
    if (!idMatch && !recipeMatch)
      continue;
    ItemId item = Item_ForBlock(b);
    if (item == ITEM_NONE) {
      BlockType *bt = Block_GetType(b);
      if (bt != NULL && bt->drop != BLOCK_AIR)
        item = Item_ForBlock(bt->drop);
    }
    if (item == ITEM_NONE)
      continue;
    if (idMatch || md->multiblock == NULL)
      return item;
    if (fallback == ITEM_NONE)
      fallback = item;
  }
  if (fallback != ITEM_NONE)
    return fallback;
  const MachineDef *m = Machine_Find(machineId);
  if (m != NULL && m->name[0] != '\0')
    return Item_FromName(m->name);
  return Item_FromName(machineId);
}

bool RecipeViewBuildFilteredDef(const Recipe *r, const MachineDef *m,
                                const ItemStack *slots, MachineDef *outDef,
                                MachineSlot *outSlots,
                                MachineFluidTankDef *outTanks,
                                ItemStack *outStacks) {
  if (m == NULL || (m->slotCount <= 0 && m->multiblock == NULL))
    return false;
  int fn = 0;
  for (int i = 0; i < m->slotCount; i++) {
    if (Machine_HasProvidenceSlot(m) && i == m->slotCount - 1)
      continue;
    if (slots[i].id == ITEM_NONE || slots[i].count == 0)
      continue;
    outSlots[fn] = m->slots[i];
    outStacks[fn] = slots[i];
    fn++;
  }
  int tn = 0;
  if (m->multiblock != NULL) {
    for (int i = 0; i < r->inputCount && tn < BLOCK_FLUID_TANKS_MAX; i++) {
      const Ingredient *ing = &r->inputs[i];
      if (ing->kind != INGREDIENT_FLUID || ing->amount == 0)
        continue;
      outTanks[tn++] = (MachineFluidTankDef){
          .input = true,
          .capacity =
              ing->amount > UINT32_MAX ? UINT32_MAX : (uint32_t)ing->amount};
    }
    for (int i = 0; i < r->outputCount && tn < BLOCK_FLUID_TANKS_MAX; i++) {
      const Ingredient *ing = &r->outputs[i];
      if (ing->kind != INGREDIENT_FLUID || ing->amount == 0)
        continue;
      outTanks[tn++] = (MachineFluidTankDef){
          .output = true,
          .capacity =
              ing->amount > UINT32_MAX ? UINT32_MAX : (uint32_t)ing->amount};
    }
  } else {
    int inIdx = 0, outIdx = 0;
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

U128 RecipeView_InvCountIngredient(GameState *game, const Ingredient *ing) {
  U128 total = 0;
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

ItemId RecipeView_FirstInvMatch(GameState *game, const Ingredient *ing,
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

bool RecipeView_SameIngredient(const Ingredient *a, const Ingredient *b) {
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
