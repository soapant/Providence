#include "item_chain.h"
#include "recipes.h"
#include "energy_tier.h"
#include "gas_gen.h"
#include <stdlib.h>
#include <string.h>
#include <strings.h>

static bool ChainAppendNode(ChainGraph *g, uint8_t kind, uint32_t id,
                            int depth) {
  if (g->nodeCount >= CHAIN_MAX_NODES) {
    g->truncated = true;
    return false;
  }
  if (g->nodeCount >= g->nodeCap) {
    int cap = g->nodeCap > 0 ? g->nodeCap * 2 : 64;
    ChainNode *next = realloc(g->nodes, sizeof(ChainNode) * (size_t)cap);
    if (next == NULL) {
      g->truncated = true;
      return false;
    }
    g->nodes = next;
    g->nodeCap = cap;
  }
  g->nodes[g->nodeCount].kind = kind;
  g->nodes[g->nodeCount].id = id;
  g->nodes[g->nodeCount].depth = depth;
  g->nodeCount++;
  return true;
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
  if (visItem == NULL || visFluid == NULL || visRecipe == NULL ||
      scratch == NULL) {
    free(visItem);
    free(visFluid);
    free(visRecipe);
    free(scratch);
    return false;
  }
  ChainAppendNode(out, targetKind,
                  targetKind == CHAIN_KIND_ITEM ? targetItem : targetFluid, 0);
  if (targetKind == CHAIN_KIND_ITEM && targetItem < itemCount)
    visItem[targetItem] = 1;
  if (targetKind == CHAIN_KIND_FLUID && targetFluid < fluidCount)
    visFluid[targetFluid] = 1;
  for (int qi = 0; qi < out->nodeCount; qi++) {
    ChainNode node = out->nodes[qi];
    bool canExpand = node.depth < maxDepth;
    for (int pass = 0; pass < 2; pass++) {
      bool upstream = pass == 0;
      if (upstream && (direction & CHAIN_UPSTREAM) == 0)
        continue;
      if (!upstream && (direction & CHAIN_DOWNSTREAM) == 0)
        continue;
      int found = 0;
      if (node.kind == CHAIN_KIND_ITEM)
        found = upstream ? Recipes_FindByOutput((ItemId)node.id, scratch,
                                                 recipeCount)
                         : Recipes_FindByInput((ItemId)node.id, scratch,
                                               recipeCount);
      else
        found = FindFluidRecipes((FluidId)node.id, upstream, scratch,
                                 recipeCount);
      for (int fi = 0; fi < found; fi++) {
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
          if (ing->kind == INGREDIENT_ITEM && ing->item < itemCount &&
              !visItem[ing->item]) {
            visItem[ing->item] = 1;
            if (!ChainAppendNode(out, CHAIN_KIND_ITEM, ing->item,
                                 node.depth + 1))
              break;
          } else if (ing->kind == INGREDIENT_FLUID &&
                     ing->fluid < fluidCount && !visFluid[ing->fluid]) {
            visFluid[ing->fluid] = 1;
            if (!ChainAppendNode(out, CHAIN_KIND_FLUID, ing->fluid,
                                 node.depth + 1))
              break;
          }
        }
      }
    }
  }
  free(visItem);
  free(visFluid);
  free(visRecipe);
  free(scratch);
  return out->nodeCount > 0;
}

void ItemChain_Free(ChainGraph *graph) {
  if (graph == NULL)
    return;
  free(graph->nodes);
  free(graph->recipes);
  memset(graph, 0, sizeof(*graph));
}

int ItemChain_Resolve(const char *name, uint8_t *kindOut, ItemId *itemOut,
                      FluidId *fluidOut) {
  if (name == NULL || name[0] == '\0')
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
    if ((it->name != NULL && strcasecmp(it->name, name) == 0) ||
        (it->displayName != NULL && strcasecmp(it->displayName, name) == 0)) {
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
    if ((fl->name != NULL && strcasecmp(fl->name, name) == 0) ||
        (fl->displayName != NULL && strcasecmp(fl->displayName, name) == 0)) {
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
  if (node->kind == CHAIN_KIND_ITEM) {
    const Item *it = Item_Get((ItemId)node->id);
    return it != NULL ? (int)it->scienceTier : 0;
  }
  const Fluid *fl = Fluid_Get((FluidId)node->id);
  return fl != NULL ? (int)fl->scienceTier : 0;
}

static int ChainRecipeEffectiveTier(const Recipe *r) {
  int tier = r->scienceTier > r->voltageFloor ? r->scienceTier : r->voltageFloor;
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
  fprintf(f,
          "},\n  \"direction\": %s, \"maxDepth\": %d, \"truncated\": %s,\n",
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
      world = GasGen_IsCollectedFluid((FluidId)node->id);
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
  unsigned long long timeByTier[VOLT_COUNT];
  memset(timeByTier, 0, sizeof(timeByTier));
  for (int i = 0; i < graph->recipeCount; i++) {
    const Recipe *r = Recipes_Get(graph->recipes[i].recipeIndex);
    if (r == NULL)
      continue;
    if (r->scienceTier < VOLT_COUNT)
      timeByTier[r->scienceTier] += r->time;
    fprintf(f, "    {\"index\": %d, \"machine\": ", graph->recipes[i].recipeIndex);
    ChainJStr(f, r->machine);
    fprintf(f,
            ", \"mode\": %d, \"scienceTier\": %d, \"effectiveTier\": %d, "
            "\"euPerTick\": %u, \"timeTicks\": %u, \"depth\": %d, \"inputs\": [",
            (int)r->mode, (int)r->scienceTier, ChainRecipeEffectiveTier(r),
            (unsigned)r->euPerTick, (unsigned)r->time,
            graph->recipes[i].depth);
    for (int j = 0; j < r->inputCount; j++) {
      if (j > 0)
        fputs(", ", f);
      ChainWriteIngredient(
          f, &r->inputs[j], 100, false,
          r->inputNonconsumable != NULL && r->inputNonconsumable[j] != 0);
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
  int ic2 = Item_Count();
  unsigned char *hasProdItem = calloc((size_t)(ic2 > 0 ? ic2 : 1), 1);
  int fc2 = Fluid_Count();
  unsigned char *hasProdFluid = calloc((size_t)(fc2 > 0 ? fc2 : 1), 1);
  if (hasProdItem != NULL && hasProdFluid != NULL) {
    int total2 = Recipes_Count();
    for (int ri = 0; ri < total2; ri++) {
      const Recipe *r = Recipes_Get(ri);
      if (r == NULL)
        continue;
      for (int j = 0; j < r->outputCount; j++) {
        if (r->outputs[j].kind == INGREDIENT_ITEM &&
            r->outputs[j].item < ic2)
          hasProdItem[r->outputs[j].item] = 1;
        else if (r->outputs[j].kind == INGREDIENT_FLUID &&
                 r->outputs[j].fluid < fc2)
          hasProdFluid[r->outputs[j].fluid] = 1;
      }
    }
    for (int i = 0; i < graph->nodeCount; i++) {
      const ChainNode *node = &graph->nodes[i];
      bool fundamental =
          node->kind == CHAIN_KIND_ITEM
              ? (node->id < (uint32_t)ic2 && !hasProdItem[node->id])
              : (node->id < (uint32_t)fc2 && !hasProdFluid[node->id]);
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
        world = GasGen_IsCollectedFluid((FluidId)node->id);
      }
      if (!firstFund)
        fputs(",\n", f);
      firstFund = false;
      fprintf(f, "    {\"kind\": \"%s\", \"name\": ",
              node->kind == CHAIN_KIND_ITEM ? "item" : "fluid");
      ChainJStr(f, name);
      fprintf(f, ", \"tier\": %d, \"world\": %s}", ChainNodeTier(node),
              world ? "true" : "false");
    }
  }
  free(hasProdItem);
  free(hasProdFluid);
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
    fprintf(f, ": %llu", timeByTier[t]);
  }
  fputs("}\n}\n", f);
}
