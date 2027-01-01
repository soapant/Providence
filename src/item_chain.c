#include "item_chain.h"
#include "machines.h"
#include "recipes.h"
#include "energy_tier.h"
#include "gas_gen.h"
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "deps/stb_ds.h"

static int ChainAppendNode(ChainGraph *g, uint8_t kind, uint32_t id, int depth,
                           const char *tag) {
  if (g->nodeCount >= CHAIN_MAX_NODES) {
    g->truncated = true;
    return -1;
  }
  if (g->nodeCount >= g->nodeCap) {
    int cap = g->nodeCap > 0 ? g->nodeCap * 2 : 64;
    ChainNode *nn = realloc(g->nodes, sizeof(ChainNode) * (size_t)cap);
    int *np = realloc(g->producerRecipe, sizeof(int) * (size_t)cap);
    double *na = realloc(g->amount, sizeof(double) * (size_t)cap);
    if (nn == NULL || np == NULL || na == NULL) {
      g->truncated = true;
      return -1;
    }
    g->nodes = nn;
    g->producerRecipe = np;
    g->amount = na;
    g->nodeCap = cap;
  }
  int idx = g->nodeCount++;
  g->nodes[idx].kind = kind;
  g->nodes[idx].id = id;
  g->nodes[idx].depth = depth;
  snprintf(g->nodes[idx].tag, sizeof(g->nodes[idx].tag), "%s",
           tag != NULL ? tag : "");
  g->producerRecipe[idx] = -1;
  g->amount[idx] = 0.0;
  return idx;
}

static int ChainFindTagNode(const ChainGraph *g, const char *key) {
  for (int i = 0; i < g->nodeCount; i++)
    if (g->nodes[i].kind == CHAIN_KIND_TAG && strcmp(g->nodes[i].tag, key) == 0)
      return i;
  return -1;
}

static bool ChainAppendRecipe(ChainGraph *g, int recipeIndex, int depth) {
  if (g->recipeCount >= CHAIN_MAX_RECIPES) {
    g->truncated = true;
    return false;
  }
  if (g->recipeCount >= g->recipeCap) {
    int cap = g->recipeCap > 0 ? g->recipeCap * 2 : 64;
    ChainRecipeRef *next =
        realloc(g->recipes, sizeof(ChainRecipeRef) * (size_t)cap);
    if (next == NULL) {
      g->truncated = true;
      return false;
    }
    g->recipes = next;
    g->recipeCap = cap;
  }
  g->recipes[g->recipeCount].recipeIndex = recipeIndex;
  g->recipes[g->recipeCount].depth = depth;
  g->recipeCount++;
  return true;
}

static int ChainRecipeEffectiveTier(const Recipe *r);

static bool ChainNodeIsWorld(uint8_t kind, uint32_t id) {
  if (kind == CHAIN_KIND_ITEM)
    return Item_IsWorldObtainable((ItemId)id);
  return GasGen_IsCollectedFluid((FluidId)id);
}

static bool ChainFluidHasProducer(FluidId fid) {
  int total = Recipes_Count();
  for (int i = 0; i < total; i++) {
    const Recipe *r = Recipes_Get(i);
    if (r == NULL)
      continue;
    for (int j = 0; j < r->outputCount; j++)
      if (r->outputs[j].kind == INGREDIENT_FLUID &&
          r->outputs[j].fluid == fid && r->outputs[j].amount > 0)
        return true;
  }
  return false;
}

static bool ChainNodeIsLeaf(uint8_t kind, uint32_t id) {
  if (kind == CHAIN_KIND_ITEM)
    return ChainNodeIsWorld(kind, id);
  return GasGen_IsCollectedFluid((FluidId)id) &&
         !ChainFluidHasProducer((FluidId)id);
}

#define CHAIN_DEPTH_INF (1 << 28)

static int *chainItemDepth;
static int *chainFluidDepth;
static int chainDepthItemCount = -1;
static int chainDepthFluidCount = -1;
static int chainDepthRecipeCount = -1;

static void ChainDepthCacheFree(void) {
  free(chainItemDepth);
  free(chainFluidDepth);
  chainItemDepth = NULL;
  chainFluidDepth = NULL;
  chainDepthItemCount = -1;
  chainDepthFluidCount = -1;
  chainDepthRecipeCount = -1;
}

static bool ChainEnsureDepths(int itemCount, int fluidCount, int recipeCount) {
  if (chainItemDepth != NULL && chainDepthItemCount == itemCount &&
      chainDepthFluidCount == fluidCount &&
      chainDepthRecipeCount == recipeCount)
    return true;
  ChainDepthCacheFree();
  int *idepth = malloc(sizeof(int) * (size_t)itemCount);
  int *fdepth = malloc(sizeof(int) * (size_t)fluidCount);
  unsigned char *itemProd = calloc((size_t)itemCount, 1);
  unsigned char *fluidProd = calloc((size_t)fluidCount, 1);
  if (idepth == NULL || fdepth == NULL || itemProd == NULL ||
      fluidProd == NULL) {
    free(idepth);
    free(fdepth);
    free(itemProd);
    free(fluidProd);
    return false;
  }
  for (int i = 0; i < itemCount; i++)
    idepth[i] = CHAIN_DEPTH_INF;
  for (int i = 0; i < fluidCount; i++)
    fdepth[i] = CHAIN_DEPTH_INF;
  for (int i = 0; i < recipeCount; i++) {
    const Recipe *r = Recipes_Get(i);
    if (r == NULL)
      continue;
    for (int k = 0; k < r->outputCount; k++) {
      const Ingredient *o = &r->outputs[k];
      if (o->amount == 0)
        continue;
      if (o->kind == INGREDIENT_ITEM && o->item < itemCount)
        itemProd[o->item] = 1;
      else if (o->kind == INGREDIENT_FLUID && o->fluid < fluidCount)
        fluidProd[o->fluid] = 1;
    }
  }
  for (int i = 0; i < itemCount; i++)
    if (!itemProd[i] || Item_IsWorldObtainable((ItemId)i))
      idepth[i] = 0;
  for (int i = 0; i < fluidCount; i++)
    if (!fluidProd[i])
      fdepth[i] = 0;
  free(itemProd);
  free(fluidProd);

  bool changed = true;
  while (changed) {
    changed = false;
    for (int i = 0; i < recipeCount; i++) {
      const Recipe *r = Recipes_Get(i);
      if (r == NULL)
        continue;
      int worst = 0;
      bool bad = false;
      for (int k = 0; k < r->inputCount; k++) {
        const Ingredient *ing = &r->inputs[k];
        int d = 0;
        if (ing->kind == INGREDIENT_ITEM && ing->item < itemCount)
          d = idepth[ing->item];
        else if (ing->kind == INGREDIENT_FLUID && ing->fluid < fluidCount)
          d = fdepth[ing->fluid];
        else
          continue;
        if (d >= CHAIN_DEPTH_INF) {
          bad = true;
          break;
        }
        if (d > worst)
          worst = d;
      }
      if (bad)
        continue;
      int cand = worst + 1;
      for (int k = 0; k < r->outputCount; k++) {
        const Ingredient *o = &r->outputs[k];
        if (o->amount == 0)
          continue;
        if (o->kind == INGREDIENT_ITEM && o->item < itemCount &&
            cand < idepth[o->item]) {
          idepth[o->item] = cand;
          changed = true;
        } else if (o->kind == INGREDIENT_FLUID && o->fluid < fluidCount &&
                   cand < fdepth[o->fluid]) {
          fdepth[o->fluid] = cand;
          changed = true;
        }
      }
    }
  }
  chainItemDepth = idepth;
  chainFluidDepth = fdepth;
  chainDepthItemCount = itemCount;
  chainDepthFluidCount = fluidCount;
  chainDepthRecipeCount = recipeCount;
  return true;
}

typedef struct {
  const char *ids[16];
  int count;
} ChainFilter;

static bool ChainFilterAllows(const ChainFilter *filter, const char *machine) {
  if (filter == NULL || machine == NULL)
    return true;
  for (int i = 0; i < filter->count; i++)
    if (strcmp(filter->ids[i], machine) == 0)
      return false;
  return true;
}

static void ChainFilterInit(ChainFilter *filter, int rootRecipe) {
  memset(filter, 0, sizeof(*filter));
  const Recipe *root = Recipes_Get(rootRecipe);
  if (root == NULL)
    return;
  const MachineDef *rootMachine = Machine_Find(root->machine);
  if (rootMachine == NULL || rootMachine->multiblock == NULL)
    return;
  int idCount = Machine_RecipeIdCount(rootMachine) + 1;
  for (int k = 0; k < idCount && filter->count < 16; k++) {
    const char *id =
        k == 0 ? rootMachine->id : Machine_RecipeIdAt(rootMachine, k - 1);
    if (id == NULL || id[0] == '\0')
      continue;
    int owners = 0;
    for (int mi = 0; mi < Machine_Count(); mi++) {
      const MachineDef *m = Machine_Get(mi);
      bool has = strcmp(m->id, id) == 0;
      for (int r = 0; r < Machine_RecipeIdCount(m) && !has; r++) {
        const char *rid = Machine_RecipeIdAt(m, r);
        has = rid != NULL && strcmp(rid, id) == 0;
      }
      if (has)
        owners++;
    }
    if (owners == 1)
      filter->ids[filter->count++] = id;
  }
}

static int ChainLeafDepth(uint8_t kind, uint32_t id, int *memoItem,
                          int *memoFluid, unsigned char *visItem,
                          unsigned char *visFluid, int itemCount,
                          int fluidCount, int recipeCount, int depth,
                          const ChainFilter *filter) {
  if (depth > 64)
    return CHAIN_DEPTH_INF;
  int *memo = kind == CHAIN_KIND_ITEM ? memoItem : memoFluid;
  unsigned char *vis = kind == CHAIN_KIND_ITEM ? visItem : visFluid;
  int count = kind == CHAIN_KIND_ITEM ? itemCount : fluidCount;
  if ((int)id >= count)
    return CHAIN_DEPTH_INF;
  if (ChainEnsureDepths(itemCount, fluidCount, recipeCount))
    return kind == CHAIN_KIND_ITEM ? chainItemDepth[id] : chainFluidDepth[id];
  if (memo[id] >= 0)
    return memo[id];
  if (ChainNodeIsLeaf(kind, id)) {
    memo[id] = 0;
    return 0;
  }
  if (vis[id])
    return CHAIN_DEPTH_INF;
  vis[id] = 1;
  int *buf = malloc(sizeof(int) * (size_t)recipeCount);
  if (buf == NULL) {
    vis[id] = 0;
    return CHAIN_DEPTH_INF;
  }
  int found = kind == CHAIN_KIND_ITEM
                  ? Recipes_FindByOutput((ItemId)id, buf, recipeCount)
                  : 0;
  if (kind == CHAIN_KIND_ITEM) {
    int allowed = 0;
    for (int i = 0; i < found; i++) {
      const Recipe *r = Recipes_Get(buf[i]);
      if (r != NULL && ChainFilterAllows(filter, r->machine))
        buf[allowed++] = buf[i];
    }
    found = allowed;
  }
  if (kind == CHAIN_KIND_FLUID) {
    int total = Recipes_Count();
    int n = 0;
    for (int i = 0; i < total && n < recipeCount; i++) {
      const Recipe *r = Recipes_Get(i);
      if (r != NULL) {
        bool has = false;
        for (int j = 0; j < r->outputCount; j++)
          if (r->outputs[j].kind == INGREDIENT_FLUID &&
              r->outputs[j].fluid == (FluidId)id && r->outputs[j].amount > 0)
            has = true;
        if (has && ChainFilterAllows(filter, r->machine))
          buf[n++] = i;
      }
    }
    found = n;
  }
  int best = found == 0 ? 0 : CHAIN_DEPTH_INF;
  for (int fi = 0; fi < found; fi++) {
    const Recipe *r = Recipes_Get(buf[fi]);
    if (r == NULL)
      continue;
    int worst = 0;
    bool bad = false;
    for (int ii = 0; ii < r->inputCount; ii++) {
      const Ingredient *ing = &r->inputs[ii];
      int d = 0;
      if (ing->kind == INGREDIENT_ITEM)
        d = ChainLeafDepth(CHAIN_KIND_ITEM, ing->item, memoItem, memoFluid,
                           visItem, visFluid, itemCount, fluidCount,
                           recipeCount, depth + 1, filter);
      else if (ing->kind == INGREDIENT_FLUID)
        d = ChainLeafDepth(CHAIN_KIND_FLUID, ing->fluid, memoItem, memoFluid,
                           visItem, visFluid, itemCount, fluidCount,
                           recipeCount, depth + 1, filter);
      else
        continue;
      if (d >= CHAIN_DEPTH_INF) {
        bad = true;
        break;
      }
      if (d > worst)
        worst = d;
    }
    if (!bad && worst + 1 < best)
      best = worst + 1;
  }
  free(buf);
  vis[id] = 0;
  memo[id] = best;
  return best;
}

static bool RecipeHasFluid(const Recipe *r, FluidId fid, bool output) {
  int n = output ? r->outputCount : r->inputCount;
  const Ingredient *ings = output ? r->outputs : r->inputs;
  for (int i = 0; i < n; i++)
    if (ings[i].kind == INGREDIENT_FLUID && ings[i].fluid == fid &&
        ings[i].amount > 0)
      return true;
  return false;
}

static int FindFluidRecipes(FluidId fid, bool output, int *out, int max) {
  int total = Recipes_Count();
  int n = 0;
  for (int i = 0; i < total && n < max; i++) {
    const Recipe *r = Recipes_Get(i);
    if (r != NULL && RecipeHasFluid(r, fid, output))
      out[n++] = i;
  }
  return n;
}

bool ItemChain_IsFundamental(uint8_t kind, uint32_t id) {
  int total = Recipes_Count();
  if (kind == CHAIN_KIND_ITEM) {
    int found[1];
    return Recipes_FindByOutput((ItemId)id, found, 1) == 0;
  }
  for (int i = 0; i < total; i++) {
    const Recipe *r = Recipes_Get(i);
    if (r != NULL && RecipeHasFluid(r, (FluidId)id, true))
      return false;
  }
  return true;
}

bool ItemChain_Build(uint8_t targetKind, ItemId targetItem, FluidId targetFluid,
                     int direction, int maxDepth, ChainGraph *out) {
  memset(out, 0, sizeof(*out));
  out->targetKind = targetKind;
  out->targetItem = targetItem;
  out->targetFluid = targetFluid;
  out->direction = direction;
  out->maxDepth = maxDepth;
  if (maxDepth <= 0)
    maxDepth = CHAIN_DEFAULT_DEPTH;
  int itemCount = Item_Count();
  int fluidCount = Fluid_Count();
  int recipeCount = Recipes_Count();
  if (itemCount <= 0 || fluidCount <= 0 || recipeCount <= 0)
    return false;
  unsigned char *visItem = calloc((size_t)itemCount, 1);
  unsigned char *visFluid = calloc((size_t)fluidCount, 1);
  unsigned char *visRecipe = calloc((size_t)recipeCount, 1);
  int *scratch = malloc(sizeof(int) * (size_t)recipeCount);
  int *itemNodeIdx = malloc(sizeof(int) * (size_t)itemCount);
  int *fluidNodeIdx = malloc(sizeof(int) * (size_t)fluidCount);
  int *leafMemoItem = malloc(sizeof(int) * (size_t)itemCount);
  int *leafMemoFluid = malloc(sizeof(int) * (size_t)fluidCount);
  unsigned char *leafVisItem = calloc((size_t)itemCount, 1);
  unsigned char *leafVisFluid = calloc((size_t)fluidCount, 1);
  if (visItem == NULL || visFluid == NULL || visRecipe == NULL ||
      scratch == NULL || itemNodeIdx == NULL || fluidNodeIdx == NULL ||
      leafMemoItem == NULL || leafMemoFluid == NULL || leafVisItem == NULL ||
      leafVisFluid == NULL) {
    free(visItem);
    free(visFluid);
    free(visRecipe);
    free(scratch);
    free(itemNodeIdx);
    free(fluidNodeIdx);
    free(leafMemoItem);
    free(leafMemoFluid);
    free(leafVisItem);
    free(leafVisFluid);
    return false;
  }
  memset(itemNodeIdx, -1, sizeof(int) * (size_t)itemCount);
  memset(fluidNodeIdx, -1, sizeof(int) * (size_t)fluidCount);
  memset(leafMemoItem, -1, sizeof(int) * (size_t)itemCount);
  memset(leafMemoFluid, -1, sizeof(int) * (size_t)fluidCount);
  int targetIdx = ChainAppendNode(
      out, targetKind, targetKind == CHAIN_KIND_ITEM ? targetItem : targetFluid,
      0, NULL);
  if (targetKind == CHAIN_KIND_ITEM && targetItem < itemCount) {
    visItem[targetItem] = 1;
    if (targetIdx >= 0)
      itemNodeIdx[targetItem] = targetIdx;
  }
  if (targetKind == CHAIN_KIND_FLUID && targetFluid < fluidCount) {
    visFluid[targetFluid] = 1;
    if (targetIdx >= 0)
      fluidNodeIdx[targetFluid] = targetIdx;
  }
  ChainFilter filter = {0};
  for (int qi = 0; qi < out->nodeCount; qi++) {
    if (qi == 1 && out->producerRecipe[0] >= 0)
      ChainFilterInit(&filter, out->producerRecipe[0]);
    ChainNode node = out->nodes[qi];
    if (node.kind == CHAIN_KIND_TAG)
      continue;
    bool nodeLeaf = ChainNodeIsLeaf(node.kind, node.id);
    bool canExpand = node.depth < maxDepth;
    for (int pass = 0; pass < 2; pass++) {
      bool upstream = pass == 0;
      if (upstream && (direction & CHAIN_UPSTREAM) == 0)
        continue;
      if (!upstream && (direction & CHAIN_DOWNSTREAM) == 0)
        continue;
      int found = 0;
      if (upstream && nodeLeaf)
        continue;
      if (node.kind == CHAIN_KIND_ITEM)
        found =
            upstream
                ? Recipes_FindByOutput((ItemId)node.id, scratch, recipeCount)
                : Recipes_FindByInput((ItemId)node.id, scratch, recipeCount);
      else
        found =
            FindFluidRecipes((FluidId)node.id, upstream, scratch, recipeCount);
      if (qi > 0) {
        int allowed = 0;
        for (int ci = 0; ci < found; ci++) {
          const Recipe *cand = Recipes_Get(scratch[ci]);
          if (cand != NULL && ChainFilterAllows(&filter, cand->machine))
            scratch[allowed++] = scratch[ci];
        }
        found = allowed;
      }
      int chosenPos = -1;
      if (upstream && found > 0) {
        int bestDepth = CHAIN_DEPTH_INF;
        int bestChance = -1;
        bool bestCyclic = true;
        bool bestPrimary = false;
        bool bestTrace = true;
        uint64_t bestOutAmt = 0;
        uint64_t bestInputCost = UINT64_MAX;
        int bestEff = 1 << 30;
        for (int ci = 0; ci < found; ci++) {
          const Recipe *cand = Recipes_Get(scratch[ci]);
          if (cand == NULL)
            continue;
          bool cyclic = false;
          for (int ii2 = 0; ii2 < cand->inputCount && !cyclic; ii2++) {
            const Ingredient *cing = &cand->inputs[ii2];
            if (cing->kind != INGREDIENT_ITEM && cing->kind != INGREDIENT_FLUID)
              continue;
            if ((node.kind == CHAIN_KIND_ITEM &&
                 cing->kind == INGREDIENT_ITEM &&
                 cing->item == (ItemId)node.id) ||
                (node.kind == CHAIN_KIND_FLUID &&
                 cing->kind == INGREDIENT_FLUID &&
                 cing->fluid == (FluidId)node.id)) {
              cyclic = true;
              break;
            }
            int firstBuf[1];
            int firstFound =
                cing->kind == INGREDIENT_ITEM
                    ? Recipes_FindByOutput(cing->item, firstBuf, 1)
                    : FindFluidRecipes(cing->fluid, true, firstBuf, 1);
            if (firstFound <= 0)
              continue;
            const Recipe *r2 = Recipes_Get(firstBuf[0]);
            if (r2 == NULL)
              continue;
            for (int jj = 0; jj < r2->inputCount; jj++) {
              const Ingredient *ring = &r2->inputs[jj];
              if ((node.kind == CHAIN_KIND_ITEM &&
                   ring->kind == INGREDIENT_ITEM &&
                   ring->item == (ItemId)node.id) ||
                  (node.kind == CHAIN_KIND_FLUID &&
                   ring->kind == INGREDIENT_FLUID &&
                   ring->fluid == (FluidId)node.id)) {
                cyclic = true;
                break;
              }
            }
          }
          int nodeChance = 100;
          int outPos = cand->outputCount;
          uint64_t nodeOutAmt = 0;
          uint64_t maxOutAmt = 0;
          for (int oj = 0; oj < cand->outputCount; oj++) {
            const Ingredient *oing = &cand->outputs[oj];
            if ((node.kind == CHAIN_KIND_ITEM &&
                 oing->kind == INGREDIENT_ITEM) ||
                (node.kind == CHAIN_KIND_FLUID &&
                 oing->kind == INGREDIENT_FLUID)) {
              if (oing->amount > maxOutAmt)
                maxOutAmt = oing->amount;
            }
          }
          for (int oj = 0; oj < cand->outputCount; oj++) {
            const Ingredient *oing = &cand->outputs[oj];
            if ((node.kind == CHAIN_KIND_ITEM &&
                 oing->kind == INGREDIENT_ITEM &&
                 oing->item == (ItemId)node.id) ||
                (node.kind == CHAIN_KIND_FLUID &&
                 oing->kind == INGREDIENT_FLUID &&
                 oing->fluid == (FluidId)node.id)) {
              nodeChance =
                  cand->outputChance != NULL ? cand->outputChance[oj] : 100;
              nodeOutAmt = oing->amount;
              outPos = oj;
              break;
            }
          }
          bool primary = outPos == 0;
          bool trace =
              nodeOutAmt > 0 && maxOutAmt > 0 && nodeOutAmt * 20 < maxOutAmt;
          uint64_t inputCost = 0;
          for (int ii2 = 0; ii2 < cand->inputCount; ii2++) {
            uint64_t add = cand->inputs[ii2].amount;
            inputCost =
                inputCost > UINT64_MAX - add ? UINT64_MAX : inputCost + add;
          }

          int eff = ChainRecipeEffectiveTier(cand);
          int candDepth = CHAIN_DEPTH_INF;
          if (!cyclic) {
            int worst = 0;
            bool bad = false;
            for (int ii2 = 0; ii2 < cand->inputCount; ii2++) {
              const Ingredient *cing = &cand->inputs[ii2];
              int d = 0;
              if (cing->kind == INGREDIENT_ITEM)
                d = ChainLeafDepth(CHAIN_KIND_ITEM, cing->item, leafMemoItem,
                                   leafMemoFluid, leafVisItem, leafVisFluid,
                                   itemCount, fluidCount, recipeCount, 0,
                                   &filter);
              else if (cing->kind == INGREDIENT_FLUID)
                d = ChainLeafDepth(CHAIN_KIND_FLUID, cing->fluid, leafMemoItem,
                                   leafMemoFluid, leafVisItem, leafVisFluid,
                                   itemCount, fluidCount, recipeCount, 0,
                                   &filter);
              else
                continue;
              if (d >= CHAIN_DEPTH_INF) {
                bad = true;
                break;
              }
              if (d > worst)
                worst = d;
            }
            candDepth = bad ? CHAIN_DEPTH_INF : worst + 1;
          }
          bool better;
          if (chosenPos < 0)
            better = true;
          else if (cyclic != bestCyclic)
            better = !cyclic;
          else if (primary != bestPrimary)
            better = primary;
          else if (trace != bestTrace)
            better = !trace;
          else if (candDepth != bestDepth)
            better = candDepth < bestDepth;
          else if (eff != bestEff)
            better = eff < bestEff;
          else if (nodeChance != bestChance)
            better = nodeChance > bestChance;
          else if (inputCost != bestInputCost)
            better = inputCost < bestInputCost;
          else
            better = nodeOutAmt > bestOutAmt;
          if (better) {
            bestCyclic = cyclic;
            bestPrimary = primary;
            bestTrace = trace;
            bestDepth = candDepth;
            bestChance = nodeChance;
            bestOutAmt = nodeOutAmt;
            bestInputCost = inputCost;
            bestEff = eff;
            chosenPos = ci;
          }
        }
        if (chosenPos < 0)
          chosenPos = 0;
        out->producerRecipe[qi] = scratch[chosenPos];
      }
      for (int fi = 0; fi < found; fi++) {
        if (upstream && fi != chosenPos)
          continue;
        int ridx = scratch[fi];
        if (ridx < 0 || ridx >= recipeCount || visRecipe[ridx])
          continue;
        if (!canExpand) {
          out->truncated = true;
          continue;
        }
        visRecipe[ridx] = 1;
        ChainAppendRecipe(out, ridx, node.depth);
        const Recipe *r = Recipes_Get(ridx);
        if (r == NULL)
          continue;
        int n = upstream ? r->inputCount : r->outputCount;
        const Ingredient *ings = upstream ? r->inputs : r->outputs;
        for (int ii = 0; ii < n; ii++) {
          const Ingredient *ing = &ings[ii];
          if (ing->kind == INGREDIENT_ITEM && ing->item != ITEM_NONE &&
              ing->item < itemCount && !visItem[ing->item]) {
            visItem[ing->item] = 1;
            int nidx = ChainAppendNode(out, CHAIN_KIND_ITEM, ing->item,
                                       node.depth + 1, NULL);
            if (nidx < 0)
              break;
            itemNodeIdx[ing->item] = nidx;
          } else if (ing->kind == INGREDIENT_FLUID &&
                     ing->fluid != FLUID_NONE && ing->fluid < fluidCount &&
                     !visFluid[ing->fluid]) {
            visFluid[ing->fluid] = 1;
            int nidx = ChainAppendNode(out, CHAIN_KIND_FLUID, ing->fluid,
                                       node.depth + 1, NULL);
            if (nidx < 0)
              break;
            fluidNodeIdx[ing->fluid] = nidx;
          } else if (ing->kind == INGREDIENT_TAG && ing->tagCount > 0) {
            char key[64];
            key[0] = '\0';
            for (int t = 0; t < ing->tagCount; t++) {
              size_t used = strlen(key);
              if (used < sizeof(key))
                snprintf(key + used, sizeof(key) - used, "%s%s",
                         used > 0 ? "," : "", ing->tags[t]);
            }
            if (key[0] != '\0' && ChainFindTagNode(out, key) < 0 &&
                ChainAppendNode(out, CHAIN_KIND_TAG, 0, node.depth + 1, key) <
                    0)
              break;
          }
        }
      }
    }
  }
  if ((direction & CHAIN_UPSTREAM) != 0 && out->nodeCount > 0 &&
      out->amount != NULL) {
    out->amount[0] = out->targetKind == CHAIN_KIND_FLUID ? 1000.0 : 1.0;
    for (int i = 0; i < out->nodeCount; i++) {
      if (out->amount[i] <= 0 || out->producerRecipe[i] < 0)
        continue;
      const Recipe *r = Recipes_Get(out->producerRecipe[i]);
      if (r == NULL)
        continue;
      const ChainNode *nd = &out->nodes[i];
      double outAmt = 0;
      int chance = 100;
      for (int j = 0; j < r->outputCount; j++) {
        const Ingredient *o = &r->outputs[j];
        if ((nd->kind == CHAIN_KIND_ITEM && o->kind == INGREDIENT_ITEM &&
             o->item == (ItemId)nd->id) ||
            (nd->kind == CHAIN_KIND_FLUID && o->kind == INGREDIENT_FLUID &&
             o->fluid == (FluidId)nd->id)) {
          outAmt = (double)o->amount;
          chance = r->outputChance != NULL ? r->outputChance[j] : 100;
          break;
        }
      }
      if (outAmt <= 0 || chance <= 0)
        continue;
      double runs = out->amount[i] / (outAmt * (chance / 100.0));
      for (int ii = 0; ii < r->inputCount; ii++) {
        const Ingredient *ing = &r->inputs[ii];
        int idx = -1;
        if (ing->kind == INGREDIENT_ITEM && ing->item < itemCount)
          idx = itemNodeIdx[ing->item];
        else if (ing->kind == INGREDIENT_FLUID && ing->fluid < fluidCount)
          idx = fluidNodeIdx[ing->fluid];
        if (idx >= 0)
          out->amount[idx] += runs * (double)ing->amount;
      }
    }
  }
  free(visItem);
  free(visFluid);
  free(visRecipe);
  free(scratch);
  free(itemNodeIdx);
  free(fluidNodeIdx);
  free(leafMemoItem);
  free(leafMemoFluid);
  free(leafVisItem);
  free(leafVisFluid);
  return out->nodeCount > 0;
}

int ItemChain_ScanDepth(int depth, ChainScanFn fn, void *user) {
  if (depth <= 0)
    return -1;
  int itemCount = Item_Count();
  int fluidCount = Fluid_Count();
  int recipeCount = Recipes_Count();
  if (itemCount <= 0 || fluidCount <= 0 || recipeCount <= 0)
    return 0;
  unsigned char *itemOut = calloc((size_t)itemCount, 1);
  unsigned char *fluidOut = calloc((size_t)fluidCount, 1);
  unsigned char *seen = calloc((size_t)recipeCount, 1);
  if (itemOut == NULL || fluidOut == NULL || seen == NULL) {
    free(itemOut);
    free(fluidOut);
    free(seen);
    return -1;
  }
  for (int i = 0; i < recipeCount; i++) {
    const Recipe *r = Recipes_Get(i);
    if (r == NULL)
      continue;
    for (int k = 0; k < r->outputCount; k++) {
      const Ingredient *o = &r->outputs[k];
      if (o->amount == 0)
        continue;
      if (o->kind == INGREDIENT_ITEM && o->item < itemCount)
        itemOut[o->item] = 1;
      else if (o->kind == INGREDIENT_FLUID && o->fluid < fluidCount)
        fluidOut[o->fluid] = 1;
    }
  }
  int found = 0;
  bool stop = false;
  for (int kind = CHAIN_KIND_ITEM; kind <= CHAIN_KIND_FLUID && !stop; kind++) {
    int count = kind == CHAIN_KIND_ITEM ? itemCount : fluidCount;
    const unsigned char *outs = kind == CHAIN_KIND_ITEM ? itemOut : fluidOut;
    for (int id = 1; id < count && !stop; id++) {
      if (!outs[id])
        continue;
      if (kind == CHAIN_KIND_ITEM &&
          Item_FindTagPrefix((ItemId)id, "colorful:") != NULL)
        continue;
      if (ChainEnsureDepths(itemCount, fluidCount, recipeCount)) {
        int d =
            kind == CHAIN_KIND_ITEM ? chainItemDepth[id] : chainFluidDepth[id];
        if (d < depth)
          continue;
      }
      ChainGraph graph;
      if (!ItemChain_Build((uint8_t)kind,
                           kind == CHAIN_KIND_ITEM ? (ItemId)id : ITEM_NONE,
                           kind == CHAIN_KIND_FLUID ? (FluidId)id : FLUID_NONE,
                           CHAIN_UPSTREAM, depth, &graph))
        continue;
      bool reaches = false;
      for (int i = 0; i < graph.recipeCount; i++)
        if (graph.recipes[i].depth == depth - 1) {
          reaches = true;
          break;
        }
      int root = graph.recipeCount > 0 ? graph.recipes[0].recipeIndex : -1;
      if (reaches && root >= 0 && root < recipeCount && !seen[root]) {
        seen[root] = 1;
        found++;
        if (fn != NULL && !fn(root, &graph, user))
          stop = true;
      }
      ItemChain_Free(&graph);
    }
  }
  free(itemOut);
  free(fluidOut);
  free(seen);
  return found;
}

void ItemChain_Free(ChainGraph *graph) {
  if (graph == NULL)
    return;
  free(graph->nodes);
  free(graph->producerRecipe);
  free(graph->amount);
  free(graph->recipes);
  memset(graph, 0, sizeof(*graph));
}

void ItemChain_SlugName(const char *in, char *out, size_t cap) {
  if (out == NULL || cap == 0)
    return;
  out[0] = '\0';
  if (in == NULL)
    return;
  size_t n = 0;
  bool lastUnderscore = true;
  for (const char *p = in; *p != '\0' && n + 1 < cap; p++) {
    char c = *p;
    if (c >= 'A' && c <= 'Z')
      c = (char)(c - 'A' + 'a');
    bool alnum = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9');
    if (!alnum) {
      if (lastUnderscore)
        continue;
      c = '_';
      lastUnderscore = true;
    } else {
      lastUnderscore = false;
    }
    out[n++] = c;
  }
  while (n > 0 && out[n - 1] == '_')
    n--;
  out[n] = '\0';
}

static bool ChainSlugMatches(const char *candidate, const char *querySlug) {
  if (candidate == NULL)
    return false;
  char slug[160];
  ItemChain_SlugName(candidate, slug, sizeof(slug));
  return strcmp(slug, querySlug) == 0;
}

int ItemChain_Resolve(const char *name, uint8_t *kindOut, ItemId *itemOut,
                      FluidId *fluidOut) {
  if (name == NULL || name[0] == '\0')
    return 0;
  char querySlug[160];
  ItemChain_SlugName(name, querySlug, sizeof(querySlug));
  if (querySlug[0] == '\0')
    return 0;
  int matches = 0;
  int foundKind = -1;
  ItemId foundItem = ITEM_NONE;
  FluidId foundFluid = FLUID_NONE;
  int ic = Item_Count();
  for (int i = 1; i < ic; i++) {
    const Item *it = Item_Get((ItemId)i);
    if (it == NULL)
      continue;
    if (ChainSlugMatches(it->name, querySlug) ||
        ChainSlugMatches(it->displayName, querySlug)) {
      matches++;
      if (foundKind < 0) {
        foundKind = CHAIN_KIND_ITEM;
        foundItem = (ItemId)i;
      }
    }
  }
  int fc = Fluid_Count();
  for (int i = 1; i < fc; i++) {
    const Fluid *fl = Fluid_Get((FluidId)i);
    if (fl == NULL)
      continue;
    if (ChainSlugMatches(fl->name, querySlug) ||
        ChainSlugMatches(fl->displayName, querySlug)) {
      matches++;
      if (foundKind < 0) {
        foundKind = CHAIN_KIND_FLUID;
        foundFluid = (FluidId)i;
      }
    }
  }
  if (kindOut != NULL)
    *kindOut = foundKind >= 0 ? (uint8_t)foundKind : CHAIN_KIND_ITEM;
  if (itemOut != NULL)
    *itemOut = foundItem;
  if (fluidOut != NULL)
    *fluidOut = foundFluid;
  return matches;
}

static void ChainJStr(FILE *f, const char *s) {
  fputc('"', f);
  if (s != NULL) {
    for (const unsigned char *p = (const unsigned char *)s; *p; p++) {
      if (*p == '"' || *p == '\\')
        fprintf(f, "\\%c", *p);
      else if (*p < 0x20)
        fprintf(f, "\\u%04x", *p);
      else
        fputc(*p, f);
    }
  }
  fputc('"', f);
}

static void ChainWriteIngredient(FILE *f, const Ingredient *ing, int chance,
                                 bool isOutput, bool nonconsumable) {
  if (ing == NULL || ing->amount == 0) {
    fputs("null", f);
    return;
  }
  fputc('{', f);
  if (ing->kind == INGREDIENT_ITEM) {
    const Item *it = Item_Get(ing->item);
    fputs("\"item\": ", f);
    ChainJStr(f, it != NULL ? it->name : NULL);
    fprintf(f, ", \"count\": %llu", (unsigned long long)ing->amount);
  } else if (ing->kind == INGREDIENT_FLUID) {
    const Fluid *fl = Fluid_Get(ing->fluid);
    fputs("\"fluid\": ", f);
    ChainJStr(f, fl != NULL ? fl->name : NULL);
    fprintf(f, ", \"amount\": %llu", (unsigned long long)ing->amount);
  } else {
    fputs("\"tags\": [", f);
    for (int t = 0; t < ing->tagCount; t++) {
      if (t > 0)
        fputs(", ", f);
      ChainJStr(f, ing->tags[t]);
    }
    fprintf(f, "], \"count\": %llu", (unsigned long long)ing->amount);
  }
  if (isOutput)
    fprintf(f, ", \"chance\": %d", chance);
  if (!isOutput && nonconsumable)
    fputs(", \"nonconsumable\": true", f);
  fputc('}', f);
}

static int ChainNodeTier(const ChainNode *node) {
  if (node->kind == CHAIN_KIND_TAG)
    return -1;
  if (node->kind == CHAIN_KIND_ITEM) {
    const Item *it = Item_Get((ItemId)node->id);
    return it != NULL ? (int)it->scienceTier : 0;
  }
  const Fluid *fl = Fluid_Get((FluidId)node->id);
  return fl != NULL ? (int)fl->scienceTier : 0;
}

static int ChainRecipeEffectiveTier(const Recipe *r) {
  int tier =
      r->scienceTier > r->voltageFloor ? r->scienceTier : r->voltageFloor;
  for (int i = 0; i < r->inputCount; i++) {
    const Ingredient *ing = &r->inputs[i];
    int it = tier;
    if (ing->kind == INGREDIENT_ITEM) {
      const Item *item = Item_Get(ing->item);
      it = item != NULL ? (int)item->scienceTier : 0;
    } else if (ing->kind == INGREDIENT_FLUID) {
      const Fluid *fl = Fluid_Get(ing->fluid);
      it = fl != NULL ? (int)fl->scienceTier : 0;
    } else {
      continue;
    }
    if (it > tier)
      tier = it;
  }
  return tier;
}

static void ChainWriteTagMembers(FILE *f, const char *joined) {
  char tags[8][40];
  int tagCount = 0;
  const char *p = joined;
  while (p != NULL && *p != '\0' && tagCount < 8) {
    const char *comma = strchr(p, ',');
    size_t n = comma != NULL ? (size_t)(comma - p) : strlen(p);
    if (n >= sizeof(tags[0]))
      n = sizeof(tags[0]) - 1;
    memcpy(tags[tagCount], p, n);
    tags[tagCount][n] = '\0';
    tagCount++;
    if (comma == NULL)
      break;
    p = comma + 1;
  }
  int total = 0;
  int shown = 0;
  fputs(", \"members\": [", f);
  int ic = Item_Count();
  for (int i = 1; i < ic; i++) {
    bool all = tagCount > 0;
    for (int t = 0; t < tagCount; t++)
      if (!Item_HasTag((ItemId)i, tags[t])) {
        all = false;
        break;
      }
    if (!all)
      continue;
    total++;
    if (shown < 8) {
      if (shown > 0)
        fputs(", ", f);
      const Item *it = Item_Get((ItemId)i);
      ChainJStr(f, it != NULL ? it->name : NULL);
      shown++;
    }
  }
  fprintf(f, "], \"memberCount\": %d", total);
}

void ItemChain_WriteJson(FILE *f, const ChainGraph *graph) {
  const char *tk = graph->targetKind == CHAIN_KIND_ITEM ? "item" : "fluid";
  const char *tname = NULL;
  const char *tdisp = NULL;
  int ttier = 0;
  if (graph->targetKind == CHAIN_KIND_ITEM) {
    const Item *it = Item_Get(graph->targetItem);
    tname = it != NULL ? it->name : NULL;
    tdisp = it != NULL ? it->displayName : NULL;
    ttier = it != NULL ? (int)it->scienceTier : 0;
  } else {
    const Fluid *fl = Fluid_Get(graph->targetFluid);
    tname = fl != NULL ? fl->name : NULL;
    tdisp = fl != NULL ? fl->displayName : NULL;
    ttier = fl != NULL ? (int)fl->scienceTier : 0;
  }
  fputs("{\n  \"schema\": 1,\n  \"target\": {\"kind\": ", f);
  ChainJStr(f, tk);
  fputs(", \"name\": ", f);
  ChainJStr(f, tname);
  fputs(", \"displayName\": ", f);
  ChainJStr(f, tdisp);
  fprintf(f, ", \"tier\": %d", ttier);
  fprintf(f, "},\n  \"direction\": %s, \"maxDepth\": %d, \"truncated\": %s,\n",
          graph->direction == (CHAIN_UPSTREAM | CHAIN_DOWNSTREAM)
              ? "\"both\""
              : (graph->direction & CHAIN_DOWNSTREAM ? "\"downstream\""
                                                     : "\"upstream\""),
          graph->maxDepth, graph->truncated ? "true" : "false");
  fputs("  \"nodes\": [\n", f);
  for (int i = 0; i < graph->nodeCount; i++) {
    const ChainNode *node = &graph->nodes[i];
    const char *name = NULL;
    const char *disp = NULL;
    bool world = false;
    if (node->kind == CHAIN_KIND_TAG) {
      fputs("    {\"kind\": \"tag\", \"name\": ", f);
      ChainJStr(f, node->tag);
      fprintf(f, ", \"tier\": -1, \"depth\": %d", node->depth);
      ChainWriteTagMembers(f, node->tag);
      fprintf(f, "}%s\n", i + 1 < graph->nodeCount ? "," : "");
      continue;
    }
    if (node->kind == CHAIN_KIND_ITEM) {
      const Item *it = Item_Get((ItemId)node->id);
      name = it != NULL ? it->name : NULL;
      disp = it != NULL ? it->displayName : NULL;
      world = Item_HasTag((ItemId)node->id, "worldgen") ||
              Item_HasTag((ItemId)node->id, "raw") ||
              Item_HasTag((ItemId)node->id, "raw_ore");
    } else {
      const Fluid *fl = Fluid_Get((FluidId)node->id);
      name = fl != NULL ? fl->name : NULL;
      disp = fl != NULL ? fl->displayName : NULL;
      world = ChainNodeIsLeaf(CHAIN_KIND_FLUID, node->id);
    }
    fprintf(f, "    {\"kind\": \"%s\", \"name\": ",
            node->kind == CHAIN_KIND_ITEM ? "item" : "fluid");
    ChainJStr(f, name);
    fputs(", \"displayName\": ", f);
    ChainJStr(f, disp);
    fprintf(f, ", \"tier\": %d, \"depth\": %d, \"world\": %s}%s\n",
            ChainNodeTier(node), node->depth, world ? "true" : "false",
            i + 1 < graph->nodeCount ? "," : "");
  }
  fputs("  ],\n  \"recipes\": [\n", f);
  double timeByTier[VOLT_COUNT];
  memset(timeByTier, 0, sizeof(timeByTier));
  for (int i = 0; i < graph->recipeCount; i++) {
    const Recipe *r = Recipes_Get(graph->recipes[i].recipeIndex);
    if (r == NULL)
      continue;
    uint32_t ticks = r->time;
    if (ticks == 0) {
      const MachineDef *m = Machine_Find(r->machine);
      ticks = m != NULL && m->defaultTime > 0 ? m->defaultTime : 20;
    }
    double timeSeconds = ticks / 20.0;
    if (r->scienceTier < VOLT_COUNT)
      timeByTier[r->scienceTier] += timeSeconds;
    fprintf(f,
            "    {\"index\": %d, \"machine\": ", graph->recipes[i].recipeIndex);
    ChainJStr(f, r->machine);
    fprintf(f,
            ", \"mode\": %d, \"scienceTier\": %d, \"effectiveTier\": %d, "
            "\"euPerTick\": %llu, \"timeSeconds\": %g, \"depth\": %d, "
            "\"inputs\": [",
            (int)r->mode, (int)r->scienceTier, ChainRecipeEffectiveTier(r),
            (unsigned long long)r->euPerTick, timeSeconds,
            graph->recipes[i].depth);
    for (int j = 0; j < r->inputCount; j++) {
      if (j > 0)
        fputs(", ", f);
      ChainWriteIngredient(f, &r->inputs[j], 100, false,
                           r->inputNonconsumable != NULL &&
                               r->inputNonconsumable[j] != 0);
    }
    fputs("], \"outputs\": [", f);
    for (int j = 0; j < r->outputCount; j++) {
      if (j > 0)
        fputs(", ", f);
      ChainWriteIngredient(f, &r->outputs[j],
                           r->outputChance != NULL ? r->outputChance[j] : 100,
                           true, false);
    }
    fprintf(f, "]}%s\n", i + 1 < graph->recipeCount ? "," : "");
  }
  fputs("  ],\n  \"fundamentals\": [\n", f);
  bool firstFund = true;
  {
    for (int i = 0; i < graph->nodeCount; i++) {
      const ChainNode *node = &graph->nodes[i];
      if (node->kind == CHAIN_KIND_TAG)
        continue;
      bool expanded =
          graph->producerRecipe != NULL && graph->producerRecipe[i] >= 0;
      bool fundamental =
          node->kind == CHAIN_KIND_ITEM
              ? (Item_HasTag((ItemId)node->id, "worldgen") ||
                 Item_HasTag((ItemId)node->id, "raw") ||
                 Item_HasTag((ItemId)node->id, "raw_ore") || !expanded)
              : (ChainNodeIsLeaf(CHAIN_KIND_FLUID, node->id) || !expanded);
      if (!fundamental)
        continue;
      const char *name = NULL;
      bool world = false;
      if (node->kind == CHAIN_KIND_ITEM) {
        const Item *it = Item_Get((ItemId)node->id);
        name = it != NULL ? it->name : NULL;
        world = Item_HasTag((ItemId)node->id, "worldgen") ||
                Item_HasTag((ItemId)node->id, "raw") ||
                Item_HasTag((ItemId)node->id, "raw_ore");
      } else {
        const Fluid *fl = Fluid_Get((FluidId)node->id);
        name = fl != NULL ? fl->name : NULL;
        world = ChainNodeIsLeaf(CHAIN_KIND_FLUID, node->id);
      }
      if (!firstFund)
        fputs(",\n", f);
      firstFund = false;
      fprintf(f, "    {\"kind\": \"%s\", \"name\": ",
              node->kind == CHAIN_KIND_ITEM ? "item" : "fluid");
      ChainJStr(f, name);
      fprintf(f, ", \"tier\": %d, \"world\": %s", ChainNodeTier(node),
              world ? "true" : "false");
      if (graph->amount != NULL && graph->amount[i] > 0)
        fprintf(f, ", \"amount\": %g", graph->amount[i]);
      fputc('}', f);
    }
  }
  if (!firstFund)
    fputc('\n', f);
  fputs("  ],\n  \"timeByTier\": {", f);
  bool firstTime = true;
  for (int t = 0; t < VOLT_COUNT; t++) {
    if (timeByTier[t] == 0)
      continue;
    if (!firstTime)
      fputs(", ", f);
    firstTime = false;
    ChainJStr(f, VoltageTier_Name((VoltageTier)t));
    fprintf(f, ": %g", timeByTier[t]);
  }
  fputs("}\n}\n", f);
}
