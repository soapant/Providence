#include "inv_internal.h"
#include <stdio.h>
#include <string.h>

#define CHAIN_MAX_DEPTH 16
#define CHAIN_MAX_POOL (INV_SLOTS + 9 + 128)
#define CHAIN_MAX_CRAFTS 4096
#define CHAIN_MAX_CANDIDATES 16

typedef struct {
  ItemStack items[CHAIN_MAX_POOL];
  int count;
} ChainPool;

typedef struct {
  GameState *game;
  ChainPool pool;
  ItemId stack[CHAIN_MAX_DEPTH];
  int stackDepth;
  int crafts;
} ChainCtx;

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

static uint64_t ChainPoolCountItem(const ChainPool *p, ItemId id) {
  uint64_t n = 0;
  for (int i = 0; i < p->count; i++)
    if (p->items[i].id == id)
      n += p->items[i].count;
  return n;
}

static uint64_t ChainPoolCountIngredient(const ChainPool *p,
                                         const Ingredient *ing) {
  uint64_t n = 0;
  for (int i = 0; i < p->count; i++)
    if (Ingredient_MatchesItem(ing, p->items[i].id))
      n += p->items[i].count;
  return n;
}

static uint64_t ChainPoolTake(ChainPool *p, const Ingredient *ing,
                              uint64_t amount) {
  uint64_t taken = 0;
  for (int i = 0; i < p->count && taken < amount; i++) {
    if (p->items[i].count == 0 ||
        !Ingredient_MatchesItem(ing, p->items[i].id))
      continue;
    uint64_t take = amount - taken;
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
    int saveCrafts = cc->crafts;
    bool ok = true;
    while (ChainPoolCountItem(&cc->pool, id) < amount) {
      uint64_t have = ChainPoolCountItem(&cc->pool, id);
      uint64_t crafts = (amount - have + per - 1) / per;
      if (crafts > 8)
        crafts = 8;
      for (uint64_t t = 0; t < crafts && ok; t++) {
        for (int k = 0; k < r->inputCount && ok; k++) {
          const Ingredient *in = &r->inputs[k];
          if (in->amount == 0 || in->kind == INGREDIENT_FLUID)
            continue;
          bool noncons =
              r->inputNonconsumable != NULL && r->inputNonconsumable[k];
          if (noncons) {
            if (ChainPoolCountIngredient(&cc->pool, in) == 0)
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
    uint64_t before = si >= 0 ? start->items[si].count : 0;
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
    uint64_t after = ei >= 0 ? end->items[ei].count : 0;
    if (after < e.count) {
      e.count -= after;
      removes[removeCount++] = e;
    }
  }
  for (int i = 0; i < addCount; i++)
    if (!CanAddToInventory(game->mainInv, INV_SLOTS, adds[i]))
      return false;
  for (int i = 0; i < removeCount; i++) {
    uint64_t avail = 0;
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
    uint64_t want = removes[i].count;
    for (int k = 0; k < 9 && want > 0; k++) {
      ItemStack *sl = &game->craftInv[k];
      if (!ChainStacksMatch(sl, &removes[i]))
        continue;
      uint64_t take = want < sl->count ? want : sl->count;
      sl->count -= take;
      if (sl->count == 0)
        ItemStack_Clear(sl);
      want -= take;
    }
    for (int k = 0; k < INV_SLOTS && want > 0; k++) {
      ItemStack *sl = &game->mainInv[k];
      if (!ChainStacksMatch(sl, &removes[i]))
        continue;
      uint64_t take = want < sl->count ? want : sl->count;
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
    int saveCrafts = cc->crafts;
    bool ok = true;
    for (int k = 0; k < r->inputCount && ok; k++) {
      const Ingredient *in = &r->inputs[k];
      if (in->amount == 0 || in->kind == INGREDIENT_FLUID)
        continue;
      bool noncons =
          r->inputNonconsumable != NULL && r->inputNonconsumable[k];
      if (noncons) {
        if (ChainPoolCountIngredient(&cc->pool, in) == 0)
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
      cc->crafts = saveCrafts;
    }
  }
  cc->stackDepth--;
  return done;
}

bool ChainCraft(GameState *game, ItemId id) {
  if (game == NULL || id == ITEM_NONE)
    return false;
  ChainCtx cc = {0};
  cc.game = game;
  for (int i = 0; i < 9; i++)
    ChainPoolAdd(&cc.pool, game->craftInv[i]);
  for (int i = 0; i < INV_SLOTS; i++)
    ChainPoolAdd(&cc.pool, game->mainInv[i]);
  ChainPool start = cc.pool;
  if (!ChainCraftOnce(&cc, id))
    return false;
  return ChainApply(game, &start, &cc.pool);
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
    (*count)++;
  }
}

static void RawExpand(ItemId id, uint64_t amount, ChainRawEntry *out,
                      int *count, int max, ItemId *stack, int depth) {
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
        uint64_t crafts = (amount + per - 1) / per;
        stack[depth] = id;
        for (int k = 0; k < r->inputCount; k++) {
          const Ingredient *in = &r->inputs[k];
          if (in->amount == 0 || in->kind == INGREDIENT_FLUID)
            continue;
          bool noncons =
              r->inputNonconsumable != NULL && r->inputNonconsumable[k];
          if (in->kind == INGREDIENT_TAG) {
            if (noncons) {
              RawAddTag(out, count, max, in->tags[0], in->amount, false);
              continue;
            }
            ItemId pick = ITEM_NONE;
            int itemCount = (int)Item_Count();
            for (int it = 0; it < itemCount && pick == ITEM_NONE; it++)
              if (Ingredient_MatchesItem(in, (ItemId)it) &&
                  RawHasRecipe((ItemId)it))
                pick = (ItemId)it;
            if (pick != ITEM_NONE)
              RawExpand(pick, in->amount * crafts, out, count, max, stack,
                        depth + 1);
            else
              RawAddTag(out, count, max, in->tags[0], in->amount * crafts,
                        true);
            continue;
          }
          ItemStack stk = {0};
          if (!Ingredient_ToStack(in, &stk) || stk.id == ITEM_NONE)
            continue;
          if (noncons) {
            bool present = false;
            for (int i = 0; i < *count; i++)
              if (out[i].tag == NULL && out[i].id == stk.id)
                present = true;
            if (!present && *count < max) {
              out[*count].id = stk.id;
              out[*count].need = in->amount;
              out[*count].tag = NULL;
              (*count)++;
            }
            continue;
          }
          RawExpand(stk.id, in->amount * crafts, out, count, max, stack,
                    depth + 1);
        }
        expanded = true;
      }
    }
  }
  if (expanded)
    return;
  for (int i = 0; i < *count; i++) {
    if (out[i].tag == NULL && out[i].id == id) {
      out[i].need += amount;
      return;
    }
  }
  if (*count < max) {
    out[*count].id = id;
    out[*count].need = amount;
    out[*count].tag = NULL;
    (*count)++;
  }
}

int ChainRawCost(ItemId id, ChainRawEntry *out, int max) {
  if (id == ITEM_NONE || out == NULL || max <= 0)
    return 0;
  int count = 0;
  ItemId stack[CHAIN_MAX_DEPTH];
  RawExpand(id, 1, out, &count, max, stack, 0);
  return count;
}
