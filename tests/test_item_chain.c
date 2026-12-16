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
  Item_InitRegistry();
  Fluid_InitRegistry();
}

static void RegisterTestItem(const char *name, const char *tags) {
  ItemDef def = {0};
  def.name = name;
  def.displayName = name;
  def.icon = "";
  def.maxStack = 64;
  def.type = ITEM_TYPE_MATERIAL;
  def.tags = tags;
  Item_Register(def);
}

static Ingredient ItemIng(ItemId id, uint64_t amt) {
  Ingredient ing = {0};
  ing.kind = INGREDIENT_ITEM;
  ing.item = id;
  ing.amount = amt;
  return ing;
}

static Ingredient FluidIng(FluidId id, uint64_t amt) {
  Ingredient ing = {0};
  ing.kind = INGREDIENT_FLUID;
  ing.fluid = id;
  ing.amount = amt;
  return ing;
}

static Ingredient TagIng(const char *tag) {
  Ingredient ing = {0};
  ing.kind = INGREDIENT_TAG;
  ing.amount = 1;
  ing.tagCount = 1;
  ing.tags = malloc(sizeof(*ing.tags));
  assert(ing.tags != NULL);
  snprintf(ing.tags[0], RECIPE_TAG_LEN, "%s", tag);
  return ing;
}

static void AddTestRecipe(const char *machine, Ingredient *ins, int inN,
                          Ingredient *outs, int outN) {
  Recipe r = {0};
  snprintf(r.machine, sizeof(r.machine), "%s", machine);
  r.inputs = ins;
  r.inputCount = inN;
  r.outputs = outs;
  r.outputCount = outN;
  r.outputChance = calloc((size_t)outN, sizeof(uint8_t));
  assert(r.outputChance != NULL);
  for (int i = 0; i < outN; i++)
    r.outputChance[i] = 100;
  r.energyType = RECIPE_ENERGY_NONE;
  Recipes_Register(r);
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

static double NodeAmount(const ChainGraph *g, uint8_t kind, uint32_t id) {
  for (int i = 0; i < g->nodeCount; i++)
    if (g->nodes[i].kind == kind && g->nodes[i].id == id)
      return g->amount != NULL ? g->amount[i] : -1;
  return -1;
}

int main(void) {
  InitGame();

  RegisterTestItem("ChainTest Widget", "");
  RegisterTestItem("ChainTest Part", "");
  RegisterTestItem("ChainTest Leaf", "worldgen");
  RegisterTestItem("ChainTest Ingot", "");
  RegisterTestItem("ChainTest Nugget", "");
  RegisterTestItem("ChainTest Raw", "worldgen");
  Item_InitRegistry();
  ItemId widget = Item_FromName("ChainTest Widget");
  ItemId part = Item_FromName("ChainTest Part");
  ItemId leaf = Item_FromName("ChainTest Leaf");
  ItemId cycIngot = Item_FromName("ChainTest Ingot");
  ItemId cycNugget = Item_FromName("ChainTest Nugget");
  ItemId rawTest = Item_FromName("ChainTest Raw");
  assert(widget != ITEM_NONE && part != ITEM_NONE && leaf != ITEM_NONE &&
         cycIngot != ITEM_NONE && cycNugget != ITEM_NONE &&
         rawTest != ITEM_NONE);

  FluidDef fluidDef = {0};
  fluidDef.name = "chain_test_fluid";
  fluidDef.displayName = "Chain Test Fluid";
  fluidDef.texture = "";
  fluidDef.tooltip = "";
  FluidId synthFluid = Fluid_Register(fluidDef);
  assert(synthFluid != FLUID_NONE);

  AddTestRecipe("crafting_table",
                (Ingredient[]){ItemIng(part, 2), FluidIng(synthFluid, 250),
                               TagIng("tool:hammer")},
                3, (Ingredient[]){ItemIng(widget, 1)}, 1);
  AddTestRecipe("crafting_table", (Ingredient[]){ItemIng(leaf, 3)}, 1,
                (Ingredient[]){ItemIng(part, 2)}, 1);
  AddTestRecipe("crafting_table", (Ingredient[]){ItemIng(cycNugget, 9)}, 1,
                (Ingredient[]){ItemIng(cycIngot, 1)}, 1);
  AddTestRecipe("crafting_table", (Ingredient[]){ItemIng(cycIngot, 1)}, 1,
                (Ingredient[]){ItemIng(cycNugget, 9)}, 1);
  AddTestRecipe("crafting_table", (Ingredient[]){ItemIng(rawTest, 6)}, 1,
                (Ingredient[]){ItemIng(cycIngot, 1)}, 1);

  uint8_t kind = CHAIN_KIND_ITEM;
  ItemId item = ITEM_NONE;
  FluidId fluid = FLUID_NONE;
  assert(ItemChain_Resolve("ChainTest Widget", &kind, &item, &fluid) >= 1);
  assert(kind == CHAIN_KIND_ITEM && item == widget);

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
  assert(GraphHasItem(&g, "ChainTest Part"));
  assert(GraphHasItem(&g, "ChainTest Leaf"));
  assert(GraphHasFluid(&g, "chain_test_fluid"));
  {
    bool hasTag = false;
    for (int i = 0; i < g.nodeCount; i++)
      if (g.nodes[i].kind == CHAIN_KIND_TAG &&
          strcmp(g.nodes[i].tag, "tool:hammer") == 0)
        hasTag = true;
    assert(hasTag);
  }
  double partAmt = NodeAmount(&g, CHAIN_KIND_ITEM, part);
  double fluidAmt = NodeAmount(&g, CHAIN_KIND_FLUID, synthFluid);
  double leafAmt = NodeAmount(&g, CHAIN_KIND_ITEM, leaf);
  assert(partAmt > 1.999 && partAmt < 2.001);
  assert(fluidAmt > 249.0 && fluidAmt < 251.0);
  assert(leafAmt > 2.999 && leafAmt < 3.001);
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
  assert(strstr(buf, "ChainTest Leaf") != NULL);
  free(buf);
  fclose(tmp);
  ItemChain_Free(&g);

  {
    ChainGraph up;
    assert(ItemChain_Build(CHAIN_KIND_ITEM, cycIngot, FLUID_NONE,
                           CHAIN_UPSTREAM, 128, &up));
    assert(GraphHasItem(&up, "ChainTest Raw"));
    assert(!GraphHasItem(&up, "ChainTest Nugget"));
    double rawAmt = NodeAmount(&up, CHAIN_KIND_ITEM, rawTest);
    assert(rawAmt > 5.999 && rawAmt < 6.001);
    for (int i = 0; i < up.nodeCount; i++) {
      if (up.nodes[i].kind == CHAIN_KIND_TAG)
        continue;
      assert(up.amount != NULL && up.amount[i] > 0);
    }
    ItemChain_Free(&up);
  }

  ChainGraph shallow;
  assert(ItemChain_Build(CHAIN_KIND_ITEM, widget, FLUID_NONE, CHAIN_UPSTREAM, 1,
                         &shallow));
  for (int i = 0; i < shallow.nodeCount; i++)
    assert(shallow.nodes[i].depth <= 1);
  ItemChain_Free(&shallow);

  return 0;
}
