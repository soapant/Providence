#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game.h"
#include "item_chain.h"
#include "recipes.h"

static void InitGame(void) {
  SetTraceLogLevel(LOG_NONE);
  SetConfigFlags(FLAG_WINDOW_HIDDEN);
  InitWindow(1, 1, "t");
  Game_InitData();
}

static bool GraphHasItem(const ChainGraph *g, const char *name) {
  for (int i = 0; i < g->nodeCount; i++) {
    if (g->nodes[i].kind != CHAIN_KIND_ITEM)
      continue;
    const Item *it = Item_Get((ItemId)g->nodes[i].id);
    if (it != NULL && it->name != NULL && strcmp(it->name, name) == 0)
      return true;
  }
  return false;
}

static bool GraphHasFluid(const ChainGraph *g, const char *name) {
  for (int i = 0; i < g->nodeCount; i++) {
    if (g->nodes[i].kind != CHAIN_KIND_FLUID)
      continue;
    const Fluid *fl = Fluid_Get((FluidId)g->nodes[i].id);
    if (fl != NULL && fl->name != NULL && strcmp(fl->name, name) == 0)
      return true;
  }
  return false;
}

int main(void) {
  InitGame();

  uint8_t kind = CHAIN_KIND_ITEM;
  ItemId item = ITEM_NONE;
  FluidId fluid = FLUID_NONE;
  assert(ItemChain_Resolve("Circuit Board", &kind, &item, &fluid) >= 1);
  assert(kind == CHAIN_KIND_ITEM && item != ITEM_NONE);

  {
    uint8_t nk = CHAIN_KIND_ITEM;
    ItemId ni = ITEM_NONE;
    FluidId nf = FLUID_NONE;
    assert(ItemChain_Resolve("no_such_thing_xyz", &nk, &ni, &nf) == 0);
  }

  ChainGraph g;
  assert(ItemChain_Build(CHAIN_KIND_ITEM, item, fluid,
                         CHAIN_UPSTREAM | CHAIN_DOWNSTREAM, 128, &g));
  assert(g.nodeCount > 2);
  assert(g.recipeCount > 0);
  int targets = 0;
  for (int i = 0; i < g.nodeCount; i++)
    if (g.nodes[i].depth == 0)
      targets++;
  assert(targets == 1);
  assert(GraphHasItem(&g, "Copper Clad Laminate"));
  assert(GraphHasFluid(&g, "ferric_chloride"));
  {
    int ferricIdx = -1;
    for (int i = 0; i < g.nodeCount; i++) {
      if (g.nodes[i].kind != CHAIN_KIND_FLUID)
        continue;
      const Fluid *fl = Fluid_Get((FluidId)g.nodes[i].id);
      if (fl != NULL && fl->name != NULL &&
          strcmp(fl->name, "ferric_chloride") == 0)
        ferricIdx = i;
    }
    assert(ferricIdx >= 0);
    assert(g.amount != NULL && g.amount[ferricIdx] > 249.0 &&
           g.amount[ferricIdx] < 251.0);
  }
  for (int i = 0; i < g.recipeCount; i++)
    assert(Recipes_Get(g.recipes[i].recipeIndex) != NULL);

  FILE *tmp = tmpfile();
  assert(tmp != NULL);
  ItemChain_WriteJson(tmp, &g);
  assert(fflush(tmp) == 0);
  long size = ftell(tmp);
  assert(size > 100);
  rewind(tmp);
  char *buf = malloc((size_t)size + 1);
  assert(buf != NULL);
  assert(fread(buf, 1, (size_t)size, tmp) == (size_t)size);
  buf[size] = '\0';
  assert(strstr(buf, "\"fundamentals\"") != NULL);
  assert(strstr(buf, "\"timeByTier\"") != NULL);
  assert(strstr(buf, "Copper Clad Laminate") != NULL);
  free(buf);
  fclose(tmp);
  ItemChain_Free(&g);

  {
    uint8_t tk = CHAIN_KIND_ITEM;
    ItemId titem = ITEM_NONE;
    FluidId tfluid = FLUID_NONE;
    assert(ItemChain_Resolve("Aluminium Wrench", &tk, &titem, &tfluid) >= 1);
    assert(tk == CHAIN_KIND_ITEM);
    ChainGraph tg;
    assert(ItemChain_Build(tk, titem, tfluid, CHAIN_UPSTREAM, 2, &tg));
    bool hasTag = false;
    for (int i = 0; i < tg.nodeCount; i++)
      if (tg.nodes[i].kind == CHAIN_KIND_TAG &&
          strcmp(tg.nodes[i].tag, "tool:hammer") == 0)
        hasTag = true;
    assert(hasTag);
    ItemChain_Free(&tg);
  }

  {
    ChainGraph up;
    assert(ItemChain_Build(CHAIN_KIND_ITEM, item, fluid, CHAIN_UPSTREAM, 128,
                           &up));
    assert(!GraphHasItem(&up, "Raw Tungsten Ore"));
    assert(GraphHasItem(&up, "Raw Copper Ore"));
    for (int i = 0; i < up.nodeCount; i++) {
      if (up.nodes[i].kind == CHAIN_KIND_TAG)
        continue;
      assert(up.amount != NULL && up.amount[i] > 0);
    }
    ItemChain_Free(&up);
  }

  uint8_t k2 = CHAIN_KIND_ITEM;
  ItemId item2 = ITEM_NONE;
  FluidId fluid2 = FLUID_NONE;
  assert(ItemChain_Resolve("Circuit Board", &k2, &item2, &fluid2) >= 1);
  ChainGraph shallow;
  assert(ItemChain_Build(k2, item2, fluid2, CHAIN_UPSTREAM, 1, &shallow));
  for (int i = 0; i < shallow.nodeCount; i++)
    assert(shallow.nodes[i].depth <= 1);
  ItemChain_Free(&shallow);

  return 0;
}
