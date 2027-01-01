#include "recipes.h"
#include "module_init.h"
#include "material_data.h"
#include <stdio.h>
#include <stdlib.h>

RECIPE_MODULE(CrusherMillRecipes, "crusher", VOLT_ULV) {
  recipe("1 Cobblestone -> 1 Crushed Stone | 10s");
  recipe("1 Oak Log -> 1 Wood Dust | 8s");
  recipe("1 Clay -> 2 Raw Kaolin + 2 Silica Dust + 1 Feldspar Dust @25% + "
         "1 Iron Oxide Dust @10% | 10s");
  recipe("1 Kaolin Clay -> 4 Raw Kaolin | 10s");

  recipe("1 Crushed Stone -> 1 Stone Dust + 1 Stone Dust @50% + 1 Granite "
         "Dust @20% + 1 Basalt Dust @20% + 1 Limestone Dust @25% | 30s");

  recipe("20 Stone Dust -> 2 Alumina Dust + 6 Silica Dust + 1 Iron Oxide Dust "
         "@75% + 1 Calcite Dust @50% + 1 Magnesia Dust @35% + 1 Kaolin Dust "
         "@25% | 60s");

  recipe("10 Stone Dust -> 5 Tailings Dust @50% | mode:1 | 50s");

  recipe(
      "10 Granite Dust -> 7 Silica Dust + 2 Alumina Dust + 1 Potash Dust @60% "
      "+ 1 Feldspar Dust @40% + 1 Lithium Ore @3% | 170s");

  recipe("10 Basalt Dust -> 5 Silica Dust + 2 Iron Oxide Dust + 1 Magnesia "
         "Dust @80% + 1 Calcite Dust @70% | 170s");

  recipe("10 Limestone Dust -> 7 Calcite Dust + 2 Magnesia Dust @60% + 1 "
         "Silica Dust @50% | 170s");
}

RECIPE_MODULE(SilicateCrushRecipes, "crusher", VOLT_LV) {
  recipe("10 Granite Dust -> 4 Silicate Rock Dust | mode:3 | 40s");
  recipe("4 Ash Dust -> 2 Silica Dust + 1 Alumina Dust + "
         "1 Iron Oxide Dust | 10s");
}

RECIPE_MODULE(SilicateLiberationRecipes, "ore_mill", VOLT_LV) {
  recipe("1 Silicate Rock Dust -> 1 Liberated Sand Dust + 1 Quartz Dust @35% "
         "+ 1 Feldspar Dust @30% + 1 Kaolin Dust @15% + 1 Illite Dust @10% + "
         "1 Chlorite Dust @10% | 20s");
}

RECIPE_MODULE(TailingsReprocessRecipes, "crusher", VOLT_ULV) {
  recipe("1 Tailings Dust -> 1 Silica Dust @30% + 1 Pyrite Dust @25% + "
         "1 Ilmenite Dust @10% + 1 Monazite Dust @5% + "
         "1 Wolframite Dust @3% + 1 Gold Dust @1% + 1 Silver Dust @1% | "
         "mode:2 | 20s");
}

static const char *const recyclableForms[] = {
    "coil",     "foil",  "gear",  "lens",   "pipe",      "ring",
    "rod_long", "rotor", "screw", "spring",     "washer", "wire_fine",
};

static uint64_t RecycleGcd(uint64_t a, uint64_t b) {
  while (b != 0) {
    uint64_t t = a % b;
    a = b;
    b = t;
  }
  return a;
}

static void RecycleRatio(double cost, uint64_t *num, uint64_t *den) {
  uint64_t bestNum = 1, bestDen = 1;
  double bestErr = 1e30;
  if (cost < 1e-9)
    cost = 1e-9;
  for (uint64_t q = 1; q <= 64; q++) {
    uint64_t p = (uint64_t)(cost * (double)q + 0.5);
    if (p < 1)
      p = 1;
    double err = cost - (double)p / (double)q;
    if (err < 0.0)
      err = -err;
    if (err < bestErr - 1e-12) {
      bestErr = err;
      bestNum = p;
      bestDen = q;
    }
  }
  uint64_t g = RecycleGcd(bestNum, bestDen);
  *num = bestNum / g;
  *den = bestDen / g;
}

static void CrusherRecyclePost(void) {
  static bool done = false;
  if (done)
    return;
  done = true;
  int icount = (int)Item_Count();
  if (icount <= 0)
    return;
  double *cost = malloc(sizeof(double) * (size_t)icount);
  if (cost == NULL)
    return;
  for (int i = 0; i < icount; i++)
    cost[i] = 1e30;
  for (int mi = 0; mi < MaterialData_Count(); mi++) {
    const MaterialData *mat = MaterialData_Get(mi);
    if (mat == NULL)
      continue;
    const char *ingot = Material_FormName("ingot", mat->name);
    const char *dust = Material_FormName("dust", mat->name);
    ItemId iid = ingot != NULL ? Item_FromName(ingot) : ITEM_NONE;
    ItemId did = dust != NULL ? Item_FromName(dust) : ITEM_NONE;
    if (iid != ITEM_NONE)
      cost[iid] = 1.0;
    if (did != ITEM_NONE)
      cost[did] = 1.0;
  }
  int count = Recipes_Count();
  for (int pass = 0; pass < 8; pass++) {
    bool changed = false;
    for (int ri = 0; ri < count; ri++) {
      const Recipe *r = Recipes_Get(ri);
      if (r == NULL)
        continue;
      int outIdx = -1;
      int outCount = 0;
      for (int o = 0; o < r->outputCount; o++) {
        if (r->outputChance != NULL && r->outputChance[o] < 100)
          continue;
        if (r->outputs[o].kind != INGREDIENT_ITEM || r->outputs[o].amount == 0)
          continue;
        outIdx = o;
        outCount++;
      }
      if (outCount != 1)
        continue;
      double sum = 0.0;
      bool known = true;
      for (int k = 0; k < r->inputCount && known; k++) {
        const Ingredient *ing = &r->inputs[k];
        if (ing->amount == 0)
          continue;
        if (r->inputNonconsumable != NULL && r->inputNonconsumable[k])
          continue;
        if (ing->kind == INGREDIENT_FLUID)
          continue;
        if (ing->kind != INGREDIENT_ITEM || ing->item >= icount ||
            cost[ing->item] >= 1e29) {
          known = false;
          break;
        }
        sum += cost[ing->item] * (double)ing->amount;
      }
      if (!known || sum <= 0.0)
        continue;
      ItemId outId = r->outputs[outIdx].item;
      uint64_t outAmount = r->outputs[outIdx].amount;
      if (outId == ITEM_NONE || outId >= icount || outAmount == 0)
        continue;
      double cand = sum / (double)outAmount;
      if (cand + 1e-9 < cost[outId]) {
        cost[outId] = cand;
        changed = true;
      }
    }
    if (!changed)
      break;
  }
  Recipes_SetContext("crusher", VOLT_ULV);
  for (int mi = 0; mi < MaterialData_Count(); mi++) {
    const MaterialData *mat = MaterialData_Get(mi);
    if (mat == NULL)
      continue;
    const char *dust = Material_FormName("dust", mat->name);
    if (dust == NULL)
      continue;
    for (size_t fi = 0;
         fi < sizeof(recyclableForms) / sizeof(recyclableForms[0]); fi++) {
      const char *form = Material_FormName(recyclableForms[fi], mat->name);
      if (form == NULL)
        continue;
      ItemId id = Item_FromName(form);
      if (id == ITEM_NONE || id >= icount || cost[id] >= 1e29)
        continue;
      uint64_t num = 1, den = 1;
      RecycleRatio(cost[id], &num, &den);
      char buf[256];
      if (den == 1)
        snprintf(buf, sizeof(buf), "1 %s -> %llu %s", form,
                 (unsigned long long)num, dust);
      else
        snprintf(buf, sizeof(buf), "%llu %s -> %llu %s",
                 (unsigned long long)den, form, (unsigned long long)num, dust);
      recipe(buf);
    }
  }
  free(cost);
}

RECIPE_MODULE(CrusherRecyclingRecipes, "crusher", VOLT_ULV) {
  Recipes_RegisterPostProcess(CrusherRecyclePost);
}

static void CrusherBlockToDust(const MaterialData *mat, void *user) {
  (void)user;
  char buf[256];
  snprintf(buf, sizeof(buf), "1 %s -> 9 %s",
           Material_FormName("block", mat->name),
           Material_FormName("dust", mat->name));
  recipe(buf);
}

RECIPE_MODULE(CrusherBlockRecipes, "crusher", VOLT_ULV) {
  Recipes_ForEachMaterialDo(MAT_FILTER_ALL, CrusherBlockToDust, NULL);
}
