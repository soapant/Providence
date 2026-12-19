#include "inv_internal.h"
#include <stdio.h>
#include <string.h>

#define CHAIN_MAX_DEPTH 32
#define CHAIN_MAX_POOL (INV_SLOTS + 9 + 128)
#define CHAIN_MAX_CRAFTS 4096 * 4
#define CHAIN_MAX_CANDIDATES 16

typedef struct {
  ItemStack items[CHAIN_MAX_POOL];
  int count;
} ChainPool;

#define CHAIN_MAX_TOOLS 64

typedef struct {
  ItemId id;
  uint32_t dur;
  uint8_t kind;
  int16_t slot;
} ChainTool;

typedef struct {
  GameState *game;
  ChainPool pool;
  ChainTool tools[CHAIN_MAX_TOOLS];
  int toolCount;
  ItemId stack[CHAIN_MAX_DEPTH];
  int stackDepth;
  int crafts;
} ChainCtx;

static uint32_t ToolRemaining(const ItemStack *st) {
  Item *it = Item_Get(st->id);
  if (it == NULL || it->durability == 0 || st->count == 0)
    return 0;
  return st->durability != 0 ? st->durability : it->durability;
}

static void ChainCollectTools(ChainCtx *cc, const ItemStack *sl, int kind,
                              int slot) {
  uint32_t dur = ToolRemaining(sl);
  if (dur == 0 || cc->toolCount >= CHAIN_MAX_TOOLS)
    return;
  ChainTool *t = &cc->tools[cc->toolCount++];
  t->id = sl->id;
  t->dur = dur;
  t->kind = (uint8_t)kind;
  t->slot = (int16_t)slot;
}

static bool ChainUseTool(ChainCtx *cc, const Ingredient *ing) {
  for (int i = 0; i < cc->toolCount; i++) {
    if (cc->tools[i].dur == 0)
      continue;
    if (!Ingredient_MatchesItem(ing, cc->tools[i].id))
      continue;
    cc->tools[i].dur--;
    return true;
  }
  return false;
}

static bool ChainStacksMatch(const ItemStack *a, const ItemStack *b) {
  return a->id == b->id && a->fluid.id == b->fluid.id &&
         a->fluid.amount == b->fluid.amount && a->instanceId == b->instanceId;
}

static int ChainPoolFind(const ChainPool *p, const ItemStack *it) {
  for (int i = 0; i < p->count; i++)
    if (ChainStacksMatch(&p->items[i], it))
      return i;
  return -1;
}

static void ChainPoolAdd(ChainPool *p, ItemStack it) {
  if (it.count == 0 || it.id == ITEM_NONE)
    return;
  int i = ChainPoolFind(p, &it);
  if (i >= 0) {
    p->items[i].count += it.count;
    return;
  }
  if (p->count < CHAIN_MAX_POOL)
    p->items[p->count++] = it;
}

static U128 ChainPoolCountItem(const ChainPool *p, ItemId id) {
  U128 n = 0;
  for (int i = 0; i < p->count; i++)
    if (p->items[i].id == id)
      n += p->items[i].count;
  return n;
}

static U128 ChainPoolCountIngredient(const ChainPool *p,
                                     const Ingredient *ing) {
  U128 n = 0;
  for (int i = 0; i < p->count; i++)
    if (Ingredient_MatchesItem(ing, p->items[i].id))
      n += p->items[i].count;
  return n;
}

static U128 ChainPoolTake(ChainPool *p, const Ingredient *ing,
                          uint64_t amount) {
  U128 taken = 0;
  for (int i = 0; i < p->count && taken < amount; i++) {
    if (p->items[i].count == 0 ||
        !Ingredient_MatchesItem(ing, p->items[i].id))
      continue;
    U128 take = (U128)amount - taken;
    if (take > p->items[i].count)
      take = p->items[i].count;
    p->items[i].count -= take;
    taken += take;
  }
  return taken;
}

static uint64_t RecipeOutputAmount(const Recipe *r, ItemId id) {
  uint64_t per = 0;
  for (int o = 0; o < r->outputCount; o++) {
    if (r->outputs[o].kind == INGREDIENT_FLUID || r->outputs[o].amount == 0)
      continue;
    if (Ingredient_MatchesItem(&r->outputs[o], id))
      per += r->outputs[o].amount;
  }
  return per;
}

static bool ChainEnsureIngredient(ChainCtx *cc, const Ingredient *ing,
                                  uint64_t amount);

static bool ChainEnsureItem(ChainCtx *cc, ItemId id, uint64_t amount) {
  if (id == ITEM_NONE || amount == 0)
    return true;
  if (ChainPoolCountItem(&cc->pool, id) >= amount)
    return true;
  if (cc->stackDepth >= CHAIN_MAX_DEPTH || cc->crafts >= CHAIN_MAX_CRAFTS)
    return false;
  for (int i = 0; i < cc->stackDepth; i++)
    if (cc->stack[i] == id)
      return false;
  int idx[CHAIN_MAX_CANDIDATES];
  int n = Recipes_FindByOutput(id, idx, CHAIN_MAX_CANDIDATES);
  cc->stack[cc->stackDepth++] = id;
  bool done = false;
  for (int c = 0; c < n && !done; c++) {
    const Recipe *r = Recipes_Get(idx[c]);
    if (r == NULL || strcasecmp(r->machine, RECIPE_MACHINE_CRAFTING_TABLE) != 0)
      continue;
    uint64_t per = RecipeOutputAmount(r, id);
    if (per == 0)
      continue;
    ChainPool save = cc->pool;
    ChainTool saveTools[CHAIN_MAX_TOOLS];
    int saveToolCount = cc->toolCount;
    memcpy(saveTools, cc->tools, sizeof(saveTools));
    int saveCrafts = cc->crafts;
    bool ok = true;
    while (ChainPoolCountItem(&cc->pool, id) < amount) {
      U128 have = ChainPoolCountItem(&cc->pool, id);
      U128 craftsWide = (amount - have + per - 1) / (U128)per;
      uint64_t crafts = craftsWide > 8 ? 8 : U128_ToU64(craftsWide);
      for (uint64_t t = 0; t < crafts && ok; t++) {
        for (int k = 0; k < r->inputCount && ok; k++) {
          const Ingredient *in = &r->inputs[k];
          if (in->amount == 0 || in->kind == INGREDIENT_FLUID)
            continue;
          bool noncons =
              r->inputNonconsumable != NULL && r->inputNonconsumable[k];
          if (noncons) {
            if (!ChainUseTool(cc, in))
              ok = false;
            continue;
          }
          if (!ChainEnsureIngredient(cc, in, in->amount)) {
            ok = false;
            break;
          }
          if (ChainPoolTake(&cc->pool, in, in->amount) != in->amount)
            ok = false;
        }
        if (!ok)
          break;
        for (int o = 0; o < r->outputCount; o++) {
          if (r->outputs[o].kind == INGREDIENT_FLUID)
            continue;
          ItemStack stk = {0};
          if (Ingredient_ToStack(&r->outputs[o], &stk))
            ChainPoolAdd(&cc->pool, stk);
        }
        cc->crafts++;
      }
      if (!ok || cc->crafts >= CHAIN_MAX_CRAFTS)
        break;
    }
    if (ok && ChainPoolCountItem(&cc->pool, id) >= amount)
      done = true;
    else {
      cc->pool = save;
      memcpy(cc->tools, saveTools, sizeof(saveTools));
      cc->toolCount = saveToolCount;
      cc->crafts = saveCrafts;
    }
  }
  cc->stackDepth--;
  return done;
}

static bool ChainEnsureIngredient(ChainCtx *cc, const Ingredient *ing,
                                  uint64_t amount) {
  if (ing->amount == 0 || ing->kind == INGREDIENT_FLUID)
    return true;
  if (ChainPoolCountIngredient(&cc->pool, ing) >= amount)
    return true;
  if (ing->kind == INGREDIENT_ITEM)
    return ChainEnsureItem(cc, ing->item, amount);
  int itemCount = (int)Item_Count();
  for (int i = 0; i < itemCount; i++) {
    ItemId id = (ItemId)i;
    if (id == ITEM_NONE || !Ingredient_MatchesItem(ing, id))
      continue;
    ChainPool save = cc->pool;
    if (ChainEnsureItem(cc, id, amount))
      return true;
    cc->pool = save;
  }
  return false;
}

static bool ChainApply(GameState *game, const ChainPool *start,
                       const ChainPool *end) {
  ItemStack adds[CHAIN_MAX_POOL];
  int addCount = 0;
  ItemStack removes[CHAIN_MAX_POOL];
  int removeCount = 0;
  for (int i = 0; i < end->count; i++) {
    ItemStack e = end->items[i];
    if (e.count == 0)
      continue;
    int si = ChainPoolFind(start, &e);
    U128 before = si >= 0 ? start->items[si].count : 0;
    if (e.count > before) {
      e.count -= before;
      adds[addCount++] = e;
    }
  }
  for (int i = 0; i < start->count; i++) {
    ItemStack e = start->items[i];
    if (e.count == 0)
      continue;
    int ei = ChainPoolFind(end, &e);
    U128 after = ei >= 0 ? end->items[ei].count : 0;
    if (after < e.count) {
      e.count -= after;
      removes[removeCount++] = e;
    }
  }
  for (int i = 0; i < addCount; i++)
    if (!CanAddToInventory(game->mainInv, INV_SLOTS, adds[i]))
      return false;
  for (int i = 0; i < removeCount; i++) {
    U128 avail = 0;
    for (int k = 0; k < 9; k++)
      if (ChainStacksMatch(&game->craftInv[k], &removes[i]))
        avail += game->craftInv[k].count;
    for (int k = 0; k < INV_SLOTS; k++)
      if (ChainStacksMatch(&game->mainInv[k], &removes[i]))
        avail += game->mainInv[k].count;
    if (avail < removes[i].count)
      return false;
  }
  for (int i = 0; i < removeCount; i++) {
    U128 want = removes[i].count;
    for (int k = 0; k < 9 && want > 0; k++) {
      ItemStack *sl = &game->craftInv[k];
      if (!ChainStacksMatch(sl, &removes[i]))
        continue;
      U128 take = want < sl->count ? want : sl->count;
      sl->count -= take;
      if (sl->count == 0)
        ItemStack_Clear(sl);
      want -= take;
    }
    for (int k = 0; k < INV_SLOTS && want > 0; k++) {
      ItemStack *sl = &game->mainInv[k];
      if (!ChainStacksMatch(sl, &removes[i]))
        continue;
      U128 take = want < sl->count ? want : sl->count;
      sl->count -= take;
      if (sl->count == 0)
        ItemStack_Clear(sl);
      want -= take;
    }
  }
  for (int i = 0; i < addCount; i++)
    AddToInventory(game->mainInv, INV_SLOTS, adds[i]);
  return true;
}

static bool ChainCraftOnce(ChainCtx *cc, ItemId id) {
  int idx[CHAIN_MAX_CANDIDATES];
  int n = Recipes_FindByOutput(id, idx, CHAIN_MAX_CANDIDATES);
  cc->stack[cc->stackDepth++] = id;
  bool done = false;
  for (int c = 0; c < n && !done; c++) {
    const Recipe *r = Recipes_Get(idx[c]);
    if (r == NULL || strcasecmp(r->machine, RECIPE_MACHINE_CRAFTING_TABLE) != 0)
      continue;
    if (RecipeOutputAmount(r, id) == 0)
      continue;
    ChainPool save = cc->pool;
    ChainTool saveTools[CHAIN_MAX_TOOLS];
    int saveToolCount = cc->toolCount;
    memcpy(saveTools, cc->tools, sizeof(saveTools));
    int saveCrafts = cc->crafts;
    bool ok = true;
    for (int k = 0; k < r->inputCount && ok; k++) {
      const Ingredient *in = &r->inputs[k];
      if (in->amount == 0 || in->kind == INGREDIENT_FLUID)
        continue;
      bool noncons =
          r->inputNonconsumable != NULL && r->inputNonconsumable[k];
      if (noncons) {
        if (!ChainUseTool(cc, in))
          ok = false;
        continue;
      }
      if (!ChainEnsureIngredient(cc, in, in->amount)) {
        ok = false;
        break;
      }
      if (ChainPoolTake(&cc->pool, in, in->amount) != in->amount)
        ok = false;
    }
    if (ok) {
      for (int o = 0; o < r->outputCount; o++) {
        if (r->outputs[o].kind == INGREDIENT_FLUID)
          continue;
        ItemStack stk = {0};
        if (Ingredient_ToStack(&r->outputs[o], &stk))
          ChainPoolAdd(&cc->pool, stk);
      }
      done = true;
    } else {
      cc->pool = save;
      memcpy(cc->tools, saveTools, sizeof(saveTools));
      cc->toolCount = saveToolCount;
      cc->crafts = saveCrafts;
    }
  }
  cc->stackDepth--;
  return done;
}

bool ChainCraft(GameState *game, ItemId id, uint32_t amount) {
  if (game == NULL || id == ITEM_NONE)
    return false;
  ChainCtx cc = {0};
  cc.game = game;
  for (int i = 0; i < 9; i++) {
    ChainPoolAdd(&cc.pool, game->craftInv[i]);
    ChainCollectTools(&cc, &game->craftInv[i], 0, i);
  }
  for (int i = 0; i < INV_SLOTS; i++) {
    ChainPoolAdd(&cc.pool, game->mainInv[i]);
    ChainCollectTools(&cc, &game->mainInv[i], 1, i);
  }
  ChainPool start = cc.pool;
  uint32_t count = amount > 0 ? amount : 1;
  for (uint32_t n = 0; n < count; n++)
    if (!ChainCraftOnce(&cc, id))
      return false;
  if (!ChainApply(game, &start, &cc.pool))
    return false;
  for (int i = 0; i < cc.toolCount; i++) {
    ItemStack *sl = cc.tools[i].kind == 0 ? &game->craftInv[cc.tools[i].slot]
                                         : &game->mainInv[cc.tools[i].slot];
    if (sl->id != cc.tools[i].id)
      continue;
    Item *it = Item_Get(cc.tools[i].id);
    if (cc.tools[i].dur == 0)
      ItemStack_Clear(sl);
    else if (it != NULL && cc.tools[i].dur < it->durability)
      sl->durability = (uint16_t)cc.tools[i].dur;
    else
      sl->durability = 0;
  }
  return true;
}

static bool RawHasRecipe(ItemId id) {
  int idx[CHAIN_MAX_CANDIDATES];
  int n = Recipes_FindByOutput(id, idx, CHAIN_MAX_CANDIDATES);
  for (int c = 0; c < n; c++) {
    const Recipe *r = Recipes_Get(idx[c]);
    if (r != NULL &&
        strcasecmp(r->machine, RECIPE_MACHINE_CRAFTING_TABLE) == 0 &&
        RecipeOutputAmount(r, id) > 0)
      return true;
  }
  return false;
}

static void RawAddTool(ChainRawEntry *out, int *count, int max,
                       const char *tag, ItemId id, uint64_t dur) {
  for (int i = 0; i < *count; i++) {
    ChainRawEntry *e = &out[i];
    if (!e->tool)
      continue;
    if (tag != NULL ? (e->tag != NULL && strcmp(e->tag, tag) == 0)
                    : (e->tag == NULL && e->id == id)) {
      e->need += dur;
      return;
    }
  }
  if (*count < max) {
    ChainRawEntry *e = &out[*count];
    e->id = tag != NULL ? ITEM_NONE : id;
    e->need = dur;
    e->tag = tag;
    e->tool = true;
    (*count)++;
  }
}

static void RawAddTag(ChainRawEntry *out, int *count, int max,
                      const char *tag, uint64_t amount, bool addAmount) {
  if (tag == NULL)
    return;
  for (int i = 0; i < *count; i++) {
    if (out[i].tag == NULL || strcmp(out[i].tag, tag) != 0)
      continue;
    if (addAmount)
      out[i].need += amount;
    return;
  }
  if (*count < max) {
    out[*count].id = ITEM_NONE;
    out[*count].need = amount;
    out[*count].tag = tag;
    out[*count].tool = false;
    (*count)++;
  }
}

typedef struct {
  ItemStack *items;
  int count;
} RawPool;

static U128 RawPoolTake(RawPool *pool, const Ingredient *ing,
                         U128 amount) {
  if (pool == NULL || amount == 0)
    return 0;
  U128 taken = 0;
  for (int i = 0; i < pool->count && taken < amount; i++) {
    if (pool->items[i].count == 0 ||
        !Ingredient_MatchesItem(ing, pool->items[i].id))
      continue;
    U128 take = (U128)amount - taken;
    if (take > pool->items[i].count)
      take = pool->items[i].count;
    pool->items[i].count -= take;
    taken += take;
  }
  return taken;
}

static void RawAddItem(ChainRawEntry *out, int *count, int max, ItemId id,
                       uint64_t amount) {
  if (id == ITEM_NONE || amount == 0)
    return;
  for (int i = 0; i < *count; i++) {
    if (out[i].tag == NULL && !out[i].tool && out[i].id == id) {
      out[i].need += amount;
      return;
    }
  }
  if (*count < max) {
    out[*count].id = id;
    out[*count].need = amount;
    out[*count].tag = NULL;
    out[*count].tool = false;
    (*count)++;
  }
}

static void RawExpand(ItemId id, uint64_t amount, ChainRawEntry *out,
                      int *count, int max, ItemId *stack, int depth,
                      RawPool *have, RawPool *prefer) {
  bool expanded = false;
  if (depth < CHAIN_MAX_DEPTH) {
    bool cycle = false;
    for (int i = 0; i < depth; i++)
      if (stack[i] == id)
        cycle = true;
    if (!cycle) {
      int idx[CHAIN_MAX_CANDIDATES];
      int n = Recipes_FindByOutput(id, idx, CHAIN_MAX_CANDIDATES);
      for (int c = 0; c < n && !expanded; c++) {
        const Recipe *r = Recipes_Get(idx[c]);
        if (r == NULL ||
            strcasecmp(r->machine, RECIPE_MACHINE_CRAFTING_TABLE) != 0)
          continue;
        uint64_t per = RecipeOutputAmount(r, id);
        if (per == 0)
          continue;
        Ingredient self = {.kind = INGREDIENT_ITEM, .item = id, .amount = 1};
        U128 remaining = amount;
        if (depth > 0) {
          U128 covered = RawPoolTake(have, &self, remaining);
          if (covered > 0) {
            RawAddItem(out, count, max, id, U128_ToU64(covered));
            remaining -= covered;
          }
          if (remaining > 0 && prefer != NULL) {
            U128 preferred = RawPoolTake(prefer, &self, remaining);
            if (preferred > 0) {
              RawAddItem(out, count, max, id, U128_ToU64(preferred));
              remaining -= preferred;
            }
          }
        }
        if (remaining == 0) {
          expanded = true;
          break;
        }
        uint64_t crafts = U128_ToU64((remaining + per - 1) / per);
        stack[depth] = id;
        for (int k = 0; k < r->inputCount; k++) {
          const Ingredient *in = &r->inputs[k];
          if (in->amount == 0 || in->kind == INGREDIENT_FLUID)
            continue;
          bool noncons =
              r->inputNonconsumable != NULL && r->inputNonconsumable[k];
          if (noncons) {
            if (in->kind == INGREDIENT_TAG)
              RawAddTool(out, count, max, in->tags[0], ITEM_NONE, crafts);
            else {
              ItemStack tstk = {0};
              if (Ingredient_ToStack(in, &tstk) && tstk.id != ITEM_NONE)
                RawAddTool(out, count, max, NULL, tstk.id, crafts);
            }
            continue;
          }
          if (in->kind == INGREDIENT_TAG) {
            U128 need = (U128)in->amount * crafts;
            U128 got = RawPoolTake(have, in, need);
            if (got < need)
              got += RawPoolTake(prefer, in, need - got);
            if (got > 0) {
              RawAddTag(out, count, max, in->tags[0], U128_ToU64(got), true);
              need -= got;
            }
            if (need == 0)
              continue;
            ItemId pick = ITEM_NONE;
            int itemCount = (int)Item_Count();
            for (int it = 0; it < itemCount && pick == ITEM_NONE; it++)
              if (Ingredient_MatchesItem(in, (ItemId)it) &&
                  RawHasRecipe((ItemId)it))
                pick = (ItemId)it;
            if (pick != ITEM_NONE)
              RawExpand(pick, U128_ToU64(need), out, count, max, stack, depth + 1,
                        have, prefer);
            else
              RawAddTag(out, count, max, in->tags[0], U128_ToU64(need), true);
            continue;
          }
          ItemStack stk = {0};
          if (!Ingredient_ToStack(in, &stk) || stk.id == ITEM_NONE)
            continue;
          RawExpand(stk.id, in->amount * crafts, out, count, max, stack,
                    depth + 1, have, prefer);
        }
        expanded = true;
      }
    }
  }
  if (expanded)
    return;
  RawAddItem(out, count, max, id, amount);
}

int ChainRawCostEx(ItemId id, uint64_t amount, const ItemStack *have,
                   int haveCount, const ItemStack *prefer, int preferCount,
                   ChainRawEntry *out, int max) {
  if (id == ITEM_NONE || out == NULL || max <= 0)
    return 0;
  if (amount == 0)
    amount = 1;
  ItemStack *haveCopy = NULL;
  ItemStack *preferCopy = NULL;
  if (have != NULL && haveCount > 0) {
    haveCopy = malloc(sizeof(ItemStack) * (size_t)haveCount);
    if (haveCopy != NULL)
      memcpy(haveCopy, have, sizeof(ItemStack) * (size_t)haveCount);
  }
  if (prefer != NULL && preferCount > 0) {
    preferCopy = malloc(sizeof(ItemStack) * (size_t)preferCount);
    if (preferCopy != NULL)
      memcpy(preferCopy, prefer, sizeof(ItemStack) * (size_t)preferCount);
  }
  RawPool havePool = {haveCopy, haveCopy != NULL ? haveCount : 0};
  RawPool preferPool = {preferCopy, preferCopy != NULL ? preferCount : 0};
  int count = 0;
  ItemId stack[CHAIN_MAX_DEPTH];
  RawExpand(id, amount, out, &count, max, stack, 0,
            havePool.count > 0 ? &havePool : NULL,
            preferPool.count > 0 ? &preferPool : NULL);
  free(haveCopy);
  free(preferCopy);
  return count;
}

int ChainRawCost(ItemId id, uint64_t amount, ChainRawEntry *out, int max) {
  return ChainRawCostEx(id, amount, NULL, 0, NULL, 0, out, max);
}
