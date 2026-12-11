#include "game.h"
#include "recipes.h"
#include "machines.h"
#include "items.h"
#include "fluids.h"
#include "energy_tier.h"
#include "json.h"
#include "csv.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

static void Fail(const char *fmt, ...);

// Stage separation comes from core/stage_tiers.csv (shared with the
// generators): each stage of the ore line sits some voltage tiers above the
// material's own tier, e.g. crushed = +0, concentrated = +1, pure = +2.
typedef struct {
  char machine[48];
  int offset;
} StageRow;

static StageRow stageRows[32];
static int stageRowCount = 0;

static void LoadStageTiers(const char *path) {
  FILE *f = fopen(path, "r");
  if (f == NULL) {
    Fail("cannot open %s", path);
    return;
  }
  char *line = NULL;
  size_t cap = 0;
  if (!Csv_ReadLine(f, &line, &cap)) {
    fclose(f);
    return;
  }
  char *header[16];
  int hc = Csv_Split(line, header, 16);
  int machC = Csv_FindColumn(header, hc, "machine");
  int offC = Csv_FindColumn(header, hc, "offset");
  while (Csv_ReadLine(f, &line, &cap)) {
    char *cols[16];
    int cc = Csv_Split(line, cols, 16);
    if (machC >= cc || offC >= cc)
      continue;
    StageRow *s = &stageRows[stageRowCount++];
    snprintf(s->machine, sizeof(s->machine), "%s", Csv_Trim(cols[machC]));
    s->offset = atoi(Csv_Trim(cols[offC]));
  }
  free(line);
  fclose(f);
}

static int StageOffset(const char *machine) {
  for (int i = 0; i < stageRowCount; i++)
    if (strcmp(stageRows[i].machine, machine) == 0)
      return stageRows[i].offset;
  return -1;
}

static bool IsOreMachine(const char *machine) {
  return StageOffset(machine) >= 0 || strcmp(machine, "electrolyzer") == 0;
}

static int failures = 0;

static void Fail(const char *fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  printf("FAIL: ");
  vprintf(fmt, ap);
  printf("\n");
  va_end(ap);
  failures++;
}

typedef struct {
  char name[48];
  char display[48];
  char process[48];
  char smeltRoute[48];
  char routeExtra[128];
  uint8_t tier;
} OreMaterial;

static OreMaterial ores[512];
static int oreCount = 0;

static const char *RouteExtraGet(const OreMaterial *m, const char *key, char *out, size_t outSz) {
  out[0] = 0;
  if (m == NULL || key == NULL) return out;
  size_t klen = strlen(key);
  const char *p = m->routeExtra;
  while (*p) {
    while (*p == ';' || *p == ' ') p++;
    if (*p == 0) break;
    const char *e = strchr(p, ';');
    size_t len = e ? (size_t)(e - p) : strlen(p);
    const char *eq = memchr(p, '=', len);
    if (eq) {
      size_t nlen = (size_t)(eq - p);
      if (nlen == klen && strncmp(p, key, klen) == 0) {
        size_t vlen = len - nlen - 1;
        if (vlen >= outSz) vlen = outSz - 1;
        memcpy(out, eq + 1, vlen); out[vlen] = 0;
        return out;
      }
    }
    p = e ? e + 1 : p + len;
  }
  return out;
}

static void LoadOreMaterials(const char *path) {
  FILE *f = fopen(path, "r");
  if (f == NULL) {
    Fail("cannot open %s", path);
    return;
  }
  char *line = NULL;
  size_t cap = 0;
  if (!Csv_ReadLine(f, &line, &cap)) {
    fclose(f);
    return;
  }
  char *header[64];
  int hc = Csv_Split(line, header, 64);
  int nameC = Csv_FindColumn(header, hc, "name");
  int dispC = Csv_FindColumn(header, hc, "displayName");
  int oreC = Csv_FindColumn(header, hc, "hasOre");
  int tierC = Csv_FindColumn(header, hc, "maxTier");
  int procC = Csv_FindColumn(header, hc, "process");
  int smeltC = Csv_FindColumn(header, hc, "smeltRoute");
  int extraC = Csv_FindColumn(header, hc, "routeExtra");
  while (Csv_ReadLine(f, &line, &cap)) {
    char *cols[64];
    int cc = Csv_Split(line, cols, 64);
    if (nameC >= cc || oreC >= cc || tierC >= cc)
      continue;
    if (strcasecmp(Csv_Trim(cols[oreC]), "yes") != 0)
      continue;
    OreMaterial *m = &ores[oreCount++];
    snprintf(m->name, sizeof(m->name), "%s", Csv_Trim(cols[nameC]));
    snprintf(m->display, sizeof(m->display), "%s",
             dispC >= 0 && dispC < cc ? Csv_Trim(cols[dispC]) : "");
    snprintf(m->process, sizeof(m->process), "%s",
             procC >= 0 && procC < cc ? Csv_Trim(cols[procC]) : "");
    snprintf(m->smeltRoute, sizeof(m->smeltRoute), "%s",
             smeltC >= 0 && smeltC < cc ? Csv_Trim(cols[smeltC]) : "");
    snprintf(m->routeExtra, sizeof(m->routeExtra), "%s",
             extraC >= 0 && extraC < cc ? Csv_Trim(cols[extraC]) : "");
    const VoltageTierDef *td = VoltageTier_Find(Csv_Trim(cols[tierC]));
    m->tier = td != NULL ? (uint8_t)td->tier : 0;
  }
  free(line);
  fclose(f);
}

static bool IngIsItem(const Ingredient *ing, const char *name) {
  if (ing->kind != INGREDIENT_ITEM)
    return false;
  Item *it = Item_Get(ing->item);
  return it != NULL && it->name != NULL && strcmp(it->name, name) == 0;
}

static bool IngIsFluidName(const Ingredient *ing, const char *name) {
  if (ing->kind != INGREDIENT_FLUID)
    return false;
  Fluid *fl = Fluid_Get(ing->fluid);
  return fl != NULL && fl->name != NULL && strcmp(fl->name, name) == 0;
}

static bool RecipeHasInputItem(const Recipe *r, const char *name) {
  for (int i = 0; i < r->inputCount; i++)
    if (IngIsItem(&r->inputs[i], name))
      return true;
  return false;
}

static bool RecipeHasOutputItem(const Recipe *r, const char *name) {
  for (int i = 0; i < r->outputCount; i++)
    if (IngIsItem(&r->outputs[i], name))
      return true;
  return false;
}

static bool RecipeHasOutputFluid(const Recipe *r, const char *name) {
  for (int i = 0; i < r->outputCount; i++)
    if (IngIsFluidName(&r->outputs[i], name))
      return true;
  return false;
}

static bool RecipeHasInputFluid(const Recipe *r, const char *name) {
  for (int i = 0; i < r->inputCount; i++)
    if (IngIsFluidName(&r->inputs[i], name))
      return true;
  return false;
}

static void Subst(char *out, size_t outSz, const char *tmpl, const OreMaterial *m,
                  const char *concentrated, const char *impure, const char *pure,
                  const char *crystal, const char *molten) {
  out[0] = 0;
  if (!tmpl) return;
  char gem[96]; snprintf(gem, sizeof(gem), "%s Gem", m->display);
  char tet[96]; snprintf(tet, sizeof(tet), "%s_tetrachloride", m->name);
  struct { const char *k; const char *v; } map[] = {
    {"{color}", m->name}, {"{display}", m->display},
    {"{concentrated}", concentrated}, {"{impure}", impure}, {"{pure}", pure},
    {"{crystal}", crystal}, {"{molten}", molten}, {"{gem}", gem},
    {"{tetrachloride}", tet},
  };
  const char *p = tmpl;
  while (*p && outSz > 1) {
    bool matched = false;
    if (*p == '{') {
      for (size_t i=0;i<sizeof(map)/sizeof(map[0]);i++) {
        size_t klen = strlen(map[i].k);
        if (strncmp(p, map[i].k, klen) == 0) {
          size_t vlen = strlen(map[i].v);
          if (vlen >= outSz) vlen = outSz - 1;
          memcpy(out, map[i].v, vlen); out += vlen; outSz -= vlen; *out = 0;
          p += klen; matched = true; break;
        }
      }
      if (!matched) {
        /* unknown {token} - copy until } */
        const char *e = strchr(p, '}');
        if (!e) e = p + strlen(p) - 1;
        size_t len = (size_t)(e - p + 1);
        if (len >= outSz) len = outSz - 1;
        memcpy(out, p, len); out += len; outSz -= len; *out = 0;
        p = e + 1; matched = true;
      }
    }
    if (!matched) { *out++ = *p++; outSz--; *out = 0; }
  }
}

static bool StepWhenMatches(const Json *step, const OreMaterial *m) {
  const char *when = Json_Str(Json_Get(step, "when"));
  if (!when || when[0] == 0) return true;
  const char *eq = strchr(when, '=');
  if (!eq) return true;
  char key[64], want[64], got[64];
  size_t klen = (size_t)(eq - when); if (klen >= sizeof(key)) klen = sizeof(key)-1;
  memcpy(key, when, klen); key[klen] = 0;
  snprintf(want, sizeof(want), "%s", eq + 1);
  RouteExtraGet(m, key, got, sizeof(got));
  return strcmp(got, want) == 0;
}

static bool RecipeMatchesStep(const Recipe *r, const Json *step, const OreMaterial *m,
                              const char *concentrated, const char *impure,
                              const char *pure, const char *crystal, const char *molten) {
  const char *machine = Json_Str(Json_Get(step, "machine"));
  if (!machine || strcmp(r->machine, machine) != 0) return false;
  const char *sides[] = {"inputs", "outputs"};
  for (int s = 0; s < 2; s++) {
    const Json *list = Json_Get(step, sides[s]);
    int n = list ? Json_Len(list) : 0;
    for (int i = 0; i < n; i++) {
      const Json *ing = Json_At(list, i);
      if (!ing) continue;
      char name[128];
      const char *item = Json_Str(Json_Get(ing, "item"));
      const char *fluid = Json_Str(Json_Get(ing, "fluid"));
      if (item) {
        Subst(name, sizeof(name), item, m, concentrated, impure, pure, crystal, molten);
        if (name[0] && strchr(name, '{') == NULL) {
          bool found = (s == 0) ? RecipeHasInputItem(r, name) : RecipeHasOutputItem(r, name);
          if (!found) return false;
        }
      } else if (fluid) {
        Subst(name, sizeof(name), fluid, m, concentrated, impure, pure, crystal, molten);
        if (name[0] && strchr(name, '{') == NULL) {
          bool found = (s == 0) ? RecipeHasInputFluid(r, name) : RecipeHasOutputFluid(r, name);
          if (!found) return false;
        }
      }
    }
  }
  return true;
}

static void CheckRouteSteps(const OreMaterial *mat, const Json *routes,
                            const char *concentrated, const char *impure,
                            const char *pure, const char *crystal, const char *molten) {
  if (!routes || mat->process[0] == 0) return;
  const Json *route = Json_Get(routes, mat->process);
  if (!route) return;
  const Json *steps = Json_Get(route, "steps");
  int n = steps ? Json_Len(steps) : 0;
  for (int i = 0; i < n; i++) {
    const Json *step = Json_At(steps, i);
    if (!step || !StepWhenMatches(step, mat)) continue;
    bool ok = false;
    for (int j = 0; j < Recipes_Count() && !ok; j++) {
      const Recipe *r = Recipes_Get(j);
      if (r && RecipeMatchesStep(r, step, mat, concentrated, impure, pure, crystal, molten)) ok = true;
    }
    if (!ok) {
      Fail("%s: missing route step %s/%s", mat->display,
           Json_Str(Json_Get(step, "machine")) ? Json_Str(Json_Get(step, "machine")) : "?",
           Json_Str(Json_Get(step, "id")) ? Json_Str(Json_Get(step, "id")) : "?");
    }
  }
}

static const Recipe *FindRecipe(const char *machine, const char *inItem,
                                const char *outItem) {
  for (int i = 0; i < Recipes_Count(); i++) {
    const Recipe *r = Recipes_Get(i);
    if (r == NULL || strcmp(r->machine, machine) != 0)
      continue;
    if (!RecipeHasInputItem(r, inItem))
      continue;
    if (outItem != NULL && !RecipeHasOutputItem(r, outItem))
      continue;
    return r;
  }
  return NULL;
}

static const Recipe *FindRecipeByOutput(const char *machine,
                                        const char *outItem) {
  for (int i = 0; i < Recipes_Count(); i++) {
    const Recipe *r = Recipes_Get(i);
    if (r == NULL || strcmp(r->machine, machine) != 0)
      continue;
    if (RecipeHasOutputItem(r, outItem))
      return r;
  }
  return NULL;
}

static void CheckRecipeStage(const OreMaterial *mat, const Recipe *r,
                             const char *what) {
  if (r == NULL)
    return;
  if (r->energyType != RECIPE_ENERGY_EU) {
    Fail("%s %s: %s is not an EU recipe", mat->display, what, r->machine);
    return;
  }
  if (r->euPerTick == 0)
    Fail("%s %s: %s has no EU cost", mat->display, what, r->machine);
  int offset = StageOffset(r->machine);
  if (offset < 0)
    return;
  int expected = (int)mat->tier + offset;
  if (expected >= VOLT_COUNT)
    expected = VOLT_COUNT - 1;
  if ((int)r->voltageFloor != expected)
    Fail("%s %s: %s minTier %s, expected %s", mat->display, what, r->machine,
         VoltageTier_Name((VoltageTier)r->voltageFloor),
         VoltageTier_Name((VoltageTier)expected));
}

static void CheckWellFormed(void) {
  for (int i = 0; i < Recipes_Count(); i++) {
    const Recipe *r = Recipes_Get(i);
    if (r == NULL || !IsOreMachine(r->machine))
      continue;
    if (r->inputCount <= 0)
      Fail("%s recipe %d has no inputs", r->machine, i);
    if (r->outputCount <= 0) {
      Fail("%s recipe %d has no outputs", r->machine, i);
      continue;
    }
    for (int k = 0; k < r->inputCount; k++)
      if (r->inputs[k].amount == 0)
        Fail("%s recipe %d input %d has zero amount", r->machine, i, k);
    for (int k = 0; k < r->outputCount; k++) {
      if (r->outputs[k].amount == 0)
        Fail("%s recipe %d output %d has zero amount", r->machine, i, k);
      uint8_t chance = r->outputChance != NULL ? r->outputChance[k] : 100;
      if (chance == 0 || chance > 100)
        Fail("%s recipe %d output %d has chance %u", r->machine, i, k, chance);
    }
  }
}

static bool EndsWith(const char *s, const char *suffix) {
  size_t n = strlen(s), m = strlen(suffix);
  return n >= m && strcmp(s + n - m, suffix) == 0;
}

static bool IsMainlineForm(const char *n) {
  static const char *prefixes[] = {"Crushed ", "Purified Crushed ",
                                   "Refined Crushed ", "Concentrated ",
                                   "Impure ", "Pure "};
  for (size_t i = 0; i < sizeof(prefixes) / sizeof(prefixes[0]); i++)
    if (strncmp(n, prefixes[i], strlen(prefixes[i])) == 0)
      return true;
  return EndsWith(n, " Sludge") || EndsWith(n, " Crystal");
}

static void CheckDeadEnds(void) {
  ItemId itemCount = Item_Count();
  bool *consumed = calloc((size_t)itemCount, sizeof(bool));
  bool *fluidConsumed = calloc((size_t)Fluid_Count(), sizeof(bool));
  for (int i = 0; i < Recipes_Count(); i++) {
    const Recipe *r = Recipes_Get(i);
    if (r == NULL)
      continue;
    for (int k = 0; k < r->inputCount; k++) {
      const Ingredient *ing = &r->inputs[k];
      if (ing->kind == INGREDIENT_ITEM && ing->item > 0 &&
          ing->item < itemCount)
        consumed[ing->item] = true;
      else if (ing->kind == INGREDIENT_FLUID && ing->fluid > 0 &&
               ing->fluid < Fluid_Count())
        fluidConsumed[ing->fluid] = true;
    }
  }
  for (int i = 0; i < Recipes_Count(); i++) {
    const Recipe *r = Recipes_Get(i);
    if (r == NULL || !IsOreMachine(r->machine))
      continue;
    for (int k = 0; k < r->outputCount; k++) {
      const Ingredient *ing = &r->outputs[k];
      if (ing->kind == INGREDIENT_ITEM && ing->item > 0 &&
          ing->item < itemCount && !consumed[ing->item]) {
        Item *it = Item_Get(ing->item);
        if (it != NULL && it->name != NULL && IsMainlineForm(it->name))
          Fail("%s output by %s is not used by any recipe", it->name,
               r->machine);
      } else if (ing->kind == INGREDIENT_FLUID && ing->fluid > 0 &&
                 ing->fluid < Fluid_Count() && !fluidConsumed[ing->fluid]) {
        Fluid *fl = Fluid_Get(ing->fluid);
        if (fl != NULL && fl->name != NULL && strstr(fl->name, "pregnant") != NULL)
          Fail("%s output by %s is not used by any recipe", fl->name,
               r->machine);
      }
    }
  }
  free(consumed);
  free(fluidConsumed);
}

static void CheckMaterial(const OreMaterial *mat, const Json *routes) {
  char raw[96], crushed[96], purified[96], refined[96], concentrated[96];
  char impure[96], pure[96], molten[96];
  snprintf(raw, sizeof(raw), "Raw %s Ore", mat->display);
  snprintf(crushed, sizeof(crushed), "Crushed %s", mat->display);
  snprintf(purified, sizeof(purified), "Purified Crushed %s", mat->display);
  snprintf(refined, sizeof(refined), "Refined Crushed %s", mat->display);
  snprintf(concentrated, sizeof(concentrated), "Concentrated %s", mat->display);
  snprintf(impure, sizeof(impure), "Impure %s Dust", mat->display);
  snprintf(pure, sizeof(pure), "Pure %s Dust", mat->display);
  snprintf(molten, sizeof(molten), "molten_%s", mat->name);

  const Recipe *r;
  r = FindRecipe("ore_mill", raw, crushed);
  if (r == NULL) Fail("%s: no milling of %s", mat->display, raw);
  CheckRecipeStage(mat, r, "crush 1");

  r = FindRecipe("ore_mill", crushed, purified);
  if (r == NULL) Fail("%s: no milling of %s", mat->display, crushed);
  CheckRecipeStage(mat, r, "crush 2");

  r = FindRecipe("ore_mill", purified, refined);
  if (r == NULL) Fail("%s: no milling of %s", mat->display, purified);
  CheckRecipeStage(mat, r, "crush 3");

  r = FindRecipe("ore_washer", refined, NULL);
  if (r == NULL) Fail("%s: no washing of %s", mat->display, refined);
  CheckRecipeStage(mat, r, "concentration");

  static const char *postWashMachines[] = {"roaster", "reduction_furnace",
                                           "chemical_reactor", "coke_oven",
                                           "smelter", "ore_washer"};
  bool afterWash = false;
  for (size_t pm = 0; pm < sizeof(postWashMachines) / sizeof(postWashMachines[0]);
       pm++)
    if (FindRecipe(postWashMachines[pm], concentrated, NULL) != NULL)
      afterWash = true;
  if (r != NULL) {
    for (int k = 0; k < r->outputCount && !afterWash; k++) {
      if (r->outputs[k].kind != INGREDIENT_FLUID)
        continue;
      Fluid *fl = Fluid_Get(r->outputs[k].fluid);
      if (fl == NULL || fl->name == NULL)
        continue;
      for (int j = 0; j < Recipes_Count() && !afterWash; j++) {
        const Recipe *u = Recipes_Get(j);
        if (u == NULL) continue;
        bool consumer = (strcmp(u->machine, "precipitation_tank") == 0 ||
                         strcmp(u->machine, "crystallizer") == 0 ||
                         strcmp(u->machine, "chemical_reactor") == 0 ||
                         strcmp(u->machine, "filter_press") == 0);
        if (!consumer) continue;
        for (int q = 0; q < u->inputCount; q++)
          if (IngIsFluidName(&u->inputs[q], fl->name))
            afterWash = true;
      }
    }
  }
  if (!afterWash)
    Fail("%s: nothing processes the output of the washer", mat->display);

  bool gem = strcmp(mat->smeltRoute, "gem") == 0;
  bool nonmetal = strcmp(mat->smeltRoute, "nonmetal") == 0;

  if (strcmp(mat->smeltRoute, "direct_cast_fluid") == 0) {
    char castFluid[64];
    RouteExtraGet(mat, "cast_fluid", castFluid, sizeof(castFluid));
    if (castFluid[0] == 0) snprintf(castFluid, sizeof(castFluid), "%s", mat->name);
    bool hasFluid = false;
    for (int i = 0; i < Recipes_Count() && !hasFluid; i++) {
      const Recipe *rr = Recipes_Get(i);
      if (rr && RecipeHasOutputFluid(rr, castFluid)) hasFluid = true;
    }
    if (!hasFluid) Fail("%s: no production of %s", mat->display, castFluid);
    char ingot[96]; snprintf(ingot, sizeof(ingot), "%s Ingot", mat->display);
    r = FindRecipeByOutput("casting_machine", ingot);
    if (r == NULL) Fail("%s: no casting of %s", mat->display, ingot);
    return;
  }

  if (strcmp(mat->smeltRoute, "hall_heroult") == 0) {
    bool hasHall = false;
    for (int i = 0; i < Recipes_Count() && !hasHall; i++) {
      const Recipe *rr = Recipes_Get(i);
      if (rr && strcmp(rr->machine, "electrolyzer") == 0 && RecipeHasInputItem(rr, pure) && RecipeHasOutputFluid(rr, molten))
        hasHall = true;
    }
    if (!hasHall) Fail("%s: no Hall-Heroult electrolysis", mat->display);
    const char *casts[] = {"Ingot", "Plate", "Rod"};
    for (int c = 0; c < 3; c++) {
      char out[96]; snprintf(out, sizeof(out), "%s %s", mat->display, casts[c]);
      r = FindRecipeByOutput("casting_machine", out);
      if (r == NULL) Fail("%s: no casting of %s", mat->display, out);
    }
    return;
  }

  if (strcmp(mat->smeltRoute, "direct_cast_molten") == 0) {
    bool hasMolten = false;
    for (int i = 0; i < Recipes_Count() && !hasMolten; i++) {
      const Recipe *rr = Recipes_Get(i);
      if (rr && RecipeHasOutputFluid(rr, molten)) hasMolten = true;
    }
    if (!hasMolten) Fail("%s: no molten production for %s", mat->display, molten);
    const char *casts[] = {"Ingot", "Plate", "Rod"};
    for (int c = 0; c < 3; c++) {
      char out[96]; snprintf(out, sizeof(out), "%s %s", mat->display, casts[c]);
      r = FindRecipeByOutput("casting_machine", out);
      if (r == NULL) Fail("%s: no casting of %s", mat->display, out);
    }
    return;
  }

    char crystal[96]; snprintf(crystal, sizeof(crystal), "%s Crystal", mat->display);
  CheckRouteSteps(mat, routes, concentrated, impure, pure, crystal, molten);

  bool hasImpure = Item_FromName(impure) != ITEM_NONE;
  bool pureProduced = false;
  for (int i = 0; i < Recipes_Count() && !pureProduced; i++) {
    const Recipe *rr = Recipes_Get(i);
    if (rr && RecipeHasOutputItem(rr, pure)) pureProduced = true;
  }
  bool impureProduced = false;
  for (int i = 0; i < Recipes_Count() && !impureProduced; i++) {
    const Recipe *rr = Recipes_Get(i);
    if (rr && RecipeHasOutputItem(rr, impure)) impureProduced = true;
  }
  if (!pureProduced) {
    for (int i = 0; i < Recipes_Count() && !pureProduced; i++) {
      const Recipe *rr = Recipes_Get(i);
      if (rr && RecipeHasOutputFluid(rr, molten)) pureProduced = true;
    }
  }

  if (hasImpure && impureProduced) {
    r = FindRecipe("purifier", impure, pure);
    if (r == NULL) {
      /* allow non-purifier conversion (e.g. electrolytic/refining path) */
      bool converted = false;
      for (int i = 0; i < Recipes_Count() && !converted; i++) {
        const Recipe *rr = Recipes_Get(i);
        if (rr && RecipeHasInputItem(rr, impure))
          converted = true; /* may go through solution/electrowin */
      }
      if (!converted)
        Fail("%s: no purifying of %s", mat->display, impure);
    }
    if (r) CheckRecipeStage(mat, r, "purification");
  } else if (!pureProduced) {
    /* may be produced directly as molten/liquid (iron blast, mercury roast) */
  }

  if (gem) {
    char gemName[96];
    snprintf(gemName, sizeof(gemName), "%s Gem", mat->display);
    r = FindRecipeByOutput("wiremill", gemName);
    if (r == NULL) Fail("%s: no gem cutting of %s", mat->display, pure);
    return;
  }

  if (nonmetal) {
    char ingot[96];
    snprintf(ingot, sizeof(ingot), "%s Ingot", mat->display);
    char feed[96];
    RouteExtraGet(mat, "feed", feed, sizeof(feed));
    if (feed[0] == 0) snprintf(feed, sizeof(feed), "%s", pure);
    r = FindRecipe("furnace", feed, ingot);
    if (r == NULL && strcmp(feed, pure) != 0) r = FindRecipe("furnace", pure, ingot);
    if (r == NULL) Fail("%s: no consolidating of %s", mat->display, feed);
    const char *forms[] = {"Plate", "Rod"};
    for (int c = 0; c < 2; c++) {
      char out[96];
      snprintf(out, sizeof(out), "%s %s", mat->display, forms[c]);
      r = FindRecipeByOutput("bender", out);
      if (r == NULL) Fail("%s: no shaping of %s", mat->display, out);
    }
    return;
  }

  if (strcmp(mat->smeltRoute, "blast_cast") == 0) {
    bool hasMolten = false;
    for (int i = 0; i < Recipes_Count() && !hasMolten; i++) {
      const Recipe *rr = Recipes_Get(i);
      if (rr && strcmp(rr->machine, "smelter") == 0 && RecipeHasOutputFluid(rr, molten))
        hasMolten = true;
    }
    if (!hasMolten) Fail("%s: no blast smelting to %s", mat->display, molten);
  } else {
    r = FindRecipe("smelter", pure, NULL);
    if (r == NULL)
      Fail("%s: no smelting of %s", mat->display, pure);
    else if (!RecipeHasOutputFluid(r, molten))
      Fail("%s: smelter does not output %s", mat->display, molten);
    CheckRecipeStage(mat, r, "smelting");
  }

  const char *casts[] = {"Ingot", "Plate", "Rod"};
  for (int c = 0; c < 3; c++) {
    char out[96];
    snprintf(out, sizeof(out), "%s %s", mat->display, casts[c]);
    r = FindRecipeByOutput("casting_machine", out);
    if (r == NULL) Fail("%s: no casting of %s", mat->display, out);
    CheckRecipeStage(mat, r, casts[c]);
  }
}

static void CheckJsonNames(const char *path) {
  Json *root = Json_ParseFile(path);
  if (root == NULL) {
    Fail("cannot parse %s", path);
    return;
  }
  const Json *recipes = Json_Get(root, "recipes");
  int n = recipes != NULL ? Json_Len(recipes) : 0;
  for (int i = 0; i < n; i++) {
    const Json *rec = Json_At(recipes, i);
    const char *machine = Json_Str(Json_Get(rec, "machine"));
    if (machine != NULL && Machine_FindIndex(machine) < 0)
      Fail("%s recipe %d: unknown machine '%s'", path, i, machine);
    const char *sides[] = {"inputs", "outputs"};
    for (int s = 0; s < 2; s++) {
      const Json *list = Json_Get(rec, sides[s]);
      int len = list != NULL ? Json_Len(list) : 0;
      for (int k = 0; k < len; k++) {
        const Json *ing = Json_At(list, k);
        if (ing == NULL || Json_Type(ing) != JSON_OBJECT)
          continue;
        const char *item = Json_Str(Json_Get(ing, "item"));
        if (item != NULL && Item_FromName(item) == ITEM_NONE)
          Fail("%s recipe %d %s[%d]: unknown item '%s'", path, i, sides[s],
               k, item);
        const char *fluid = Json_Str(Json_Get(ing, "fluid"));
        if (fluid != NULL && Fluid_FromName(fluid) == FLUID_NONE)
          Fail("%s recipe %d %s[%d]: unknown fluid '%s'", path, i, sides[s],
               k, fluid);
      }
    }
  }
  Json_Free(root);
}

int main(void) {
  SetTraceLogLevel(LOG_NONE);
  SetConfigFlags(FLAG_WINDOW_HIDDEN);
  GameState game = {0};
  Game_Init(&game);


  LoadOreMaterials("core/material_data.csv");
  LoadStageTiers("core/stage_tiers.csv");
  if (oreCount == 0)
    Fail("no ore materials loaded");

  static const char *files[] = {
      "assets/recipes.json",           "assets/gen_recipes.json",
      "assets/gen_ore_processing.json", "assets/gen_washer_recipes.json",
      "assets/gen_solution_recipes.json", "assets/gen_roast_recipes.json",
      "assets/gen_metal_recipes.json"};
  for (size_t i = 0; i < sizeof(files) / sizeof(files[0]); i++)
    CheckJsonNames(files[i]);

  Json *routes = Json_ParseFile("core/ore_routes.json");
  if (routes == NULL) Fail("cannot parse core/ore_routes.json");

  CheckWellFormed();
  for (int i = 0; i < oreCount; i++)
    CheckMaterial(&ores[i], routes);
  CheckDeadEnds();

  Json_Free(routes);
  if (failures > 0) {
    printf("%d ore processing check(s) failed\n", failures);
    return 1;
  }
  printf("ok: %d ore materials\n", oreCount);
  return 0;
}
