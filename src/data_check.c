#include "game.h"
#include "machines.h"
#include "recipes.h"
#include "items.h"
#include "fluids.h"
#include "gas_gen.h"
#include "item_chain.h"
#include "block.h"
#include "energy_tier.h"
#include "tech.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

typedef struct {
  FILE *out;
  int errors;
  int warnings;
  int catCounts[32];
} CheckCtx;

static const char *checkCategories[] = {
    "recipe-machine",   "recipe-empty-slot",  "recipe-empty",
    "recipe-shaped",    "tag-unknown",        "machine-capacity",
    "duplicate-recipe", "recipe-overlap",      "item-tier",
    "fluid-tier",       "item-no-producer",   "item-no-consumer",
    "item-orphan",      "fluid-no-producer",  "fluid-no-consumer",
    "fluid-orphan",     "machine-no-recipes", "machine-no-producer",
    "recipe-shadowed",  "recipe-tier",        "recipe-ingredient",
    "machine-tier",
};
static const char *checkOnly[32];
static int checkOnlyCount;
static const char *checkSuppress[32];
static int checkSuppressCount;
static bool checkSuppressAll;
static bool checkErrorsOnly;
static bool checkWarningsOnly;
static bool checkLoose;

static bool CheckCategoryKnown(const char *cat) {
  for (size_t i = 0; i < sizeof(checkCategories) / sizeof(checkCategories[0]);
       i++)
    if (strcmp(checkCategories[i], cat) == 0)
      return true;
  return false;
}

static bool CheckCategoryVisible(const char *cat) {
  if (checkSuppressAll)
    return false;
  for (int i = 0; i < checkSuppressCount; i++)
    if (strcmp(checkSuppress[i], cat) == 0)
      return false;
  if (checkOnlyCount == 0)
    return true;
  for (int i = 0; i < checkOnlyCount; i++)
    if (strcmp(checkOnly[i], cat) == 0)
      return true;
  return false;
}

static bool CheckWants(const char *cat) { return CheckCategoryVisible(cat); }

static void CheckAddOnly(const char *cat) {
  if (checkOnlyCount < 32)
    checkOnly[checkOnlyCount++] = strdup(cat);
}

static void CheckAddSuppress(const char *cat) {
  if (checkSuppressCount < 32)
    checkSuppress[checkSuppressCount++] = strdup(cat);
}

bool Game_CheckIsLoose(void) { return checkLoose; }

void Game_CheckFilterArg(const char *arg) {
  if (arg == NULL)
    return;
  static const char *const itemCats[] = {
      "item-no-producer",
      "item-no-consumer",
      "item-orphan",
  };
  if (strcmp(arg, "--machines") == 0 || strcmp(arg, "-machines") == 0) {
    CheckAddOnly("machine-no-recipes");
    CheckAddOnly("machine-no-producer");
    return;
  }
  if (strcmp(arg, "--items") == 0 || strcmp(arg, "-items") == 0) {
    for (size_t i = 0; i < sizeof(itemCats) / sizeof(itemCats[0]); i++)
      CheckAddOnly(itemCats[i]);
    return;
  }
  if (strcmp(arg, "--no-machines") == 0 || strcmp(arg, "-no-machines") == 0) {
    CheckAddSuppress("machine-no-recipes");
    CheckAddSuppress("machine-no-producer");
    return;
  }
  if (strcmp(arg, "--no-items") == 0 || strcmp(arg, "-no-items") == 0) {
    for (size_t i = 0; i < sizeof(itemCats) / sizeof(itemCats[0]); i++)
      CheckAddSuppress(itemCats[i]);
    return;
  }
  if (strcmp(arg, "--loose") == 0 || strcmp(arg, "-loose") == 0) {
    checkLoose = true;
    return;
  }
  if (strcmp(arg, "-error") == 0 || strcmp(arg, "-errors") == 0 ||
      strcmp(arg, "-errors-only") == 0 || strcmp(arg, "--errors-only") == 0) {
    checkErrorsOnly = true;
    checkWarningsOnly = false;
    return;
  }
  if (strcmp(arg, "-warning") == 0 || strcmp(arg, "-warnings") == 0 ||
      strcmp(arg, "-warnings-only") == 0 ||
      strcmp(arg, "--warnings-only") == 0) {
    checkWarningsOnly = true;
    checkErrorsOnly = false;
    return;
  }
  const char *spec = arg;
  bool suppress = false;
  if (spec[0] == '-' && (spec[1] == 'W' || spec[1] == 'w') && spec[2] == 'n' &&
      spec[3] == 'o' && spec[4] == '-') {
    suppress = true;
    spec += 5;
  } else if (spec[0] == '-' && (spec[1] == 'W' || spec[1] == 'w')) {
    spec += 2;
  } else if (spec[0] == '-') {
    spec += 1;
  } else {
    return;
  }
  if (spec[0] == '\0')
    return;
  if (strcmp(spec, "content") == 0) {
    static const char *const contentCats[] = {
        "recipe-machine",  "recipe-empty-slot", "recipe-empty",
        "recipe-shaped",   "tag-unknown",       "machine-capacity",
        "duplicate-recipe", "recipe-overlap",   "recipe-shadowed",
        "recipe-tier",     "recipe-ingredient", "machine-tier",
        "item-tier",       "fluid-tier"};
    for (size_t i = 0; i < sizeof(contentCats) / sizeof(contentCats[0]); i++) {
      if (suppress)
        CheckAddSuppress(contentCats[i]);
      else
        CheckAddOnly(contentCats[i]);
    }
    return;
  }
  if (strcmp(spec, "all") == 0) {
    if (suppress)
      checkSuppressAll = true;
    else {
      checkOnlyCount = 0;
      checkSuppressAll = false;
    }
    return;
  }
  if (!CheckCategoryKnown(spec)) {
    fprintf(stderr, "unknown check category '%s' (known:", spec);
    for (size_t i = 0; i < sizeof(checkCategories) / sizeof(checkCategories[0]);
         i++)
      fprintf(stderr, " %s", checkCategories[i]);
    fprintf(stderr, ")\n");
    return;
  }
  if (suppress)
    CheckAddSuppress(spec);
  else
    CheckAddOnly(spec);
}

static void CheckCountCat(CheckCtx *c, const char *cat) {
  for (size_t i = 0; i < sizeof(checkCategories) / sizeof(checkCategories[0]);
       i++)
    if (strcmp(checkCategories[i], cat) == 0) {
      c->catCounts[i]++;
      return;
    }
}

static void Err(CheckCtx *c, const char *cat, const char *fmt, ...) {
  if (checkWarningsOnly || !CheckCategoryVisible(cat))
    return;
  CheckCountCat(c, cat);
  va_list ap;
  va_start(ap, fmt);
  fprintf(c->out, "[check] ERROR %s: ", cat);
  vfprintf(c->out, fmt, ap);
  fputc('\n', c->out);
  va_end(ap);
  c->errors++;
}

static void Warn(CheckCtx *c, const char *cat, const char *fmt, ...) {
  if (checkErrorsOnly || !CheckCategoryVisible(cat))
    return;
  CheckCountCat(c, cat);
  va_list ap;
  va_start(ap, fmt);
  fprintf(c->out, "[check] WARN %s: ", cat);
  vfprintf(c->out, fmt, ap);
  fputc('\n', c->out);
  va_end(ap);
  c->warnings++;
}

static const char *RecipeLoc(const Recipe *r) {
  static char buf[160];
  if (r == NULL || r->file[0] == '\0')
    return "";
  snprintf(buf, sizeof(buf), "%s:%d: ", r->file, (int)r->line);
  return buf;
}

static const char *TierName(uint8_t tier) {
  return tier < VOLT_COUNT ? VoltageTier_Name((VoltageTier)tier) : "?";
}

static const char *ItemName(ItemId id) {
  const Item *it = Item_Get(id);
  return it != NULL ? it->name : "?";
}

static const char *FluidName(FluidId id) {
  const Fluid *fl = Fluid_Get(id);
  return fl != NULL ? fl->name : "?";
}

static const char *OutputName(const Recipe *r) {
  if (r == NULL || r->outputCount <= 0)
    return "?";
  const Ingredient *o = &r->outputs[0];
  if (o->kind == INGREDIENT_FLUID)
    return FluidName(o->fluid);
  if (o->kind == INGREDIENT_ITEM)
    return ItemName(o->item);
  return "?";
}

static void IngredientText(const Ingredient *ing, char *buf, size_t cap) {
  if (ing == NULL || ing->amount == 0) {
    snprintf(buf, cap, "empty");
    return;
  }
  switch (ing->kind) {
  case INGREDIENT_ITEM:
    snprintf(buf, cap, "%s x%llu", ItemName(ing->item),
             (unsigned long long)ing->amount);
    break;
  case INGREDIENT_FLUID:
    snprintf(buf, cap, "%s %llu mB", FluidName(ing->fluid),
             (unsigned long long)ing->amount);
    break;
  case INGREDIENT_TAG:
    snprintf(buf, cap, "tag:%s x%llu", ing->tagCount > 0 ? ing->tags[0] : "?",
             (unsigned long long)ing->amount);
    break;
  default:
    snprintf(buf, cap, "?");
    break;
  }
}

static bool IngredientEq(const Ingredient *a, const Ingredient *b) {
  if (a->amount != b->amount || a->kind != b->kind)
    return false;
  switch (a->kind) {
  case INGREDIENT_ITEM:
    return a->item == b->item;
  case INGREDIENT_FLUID:
    return a->fluid == b->fluid;
  case INGREDIENT_TAG:
    if (a->tagCount != b->tagCount)
      return false;
    for (int i = 0; i < a->tagCount; i++)
      if (strcmp(a->tags[i], b->tags[i]) != 0)
        return false;
    return true;
  default:
    return true;
  }
}

static bool RecipeInputsEq(const Recipe *a, const Recipe *b) {
  if (a->inputCount != b->inputCount)
    return false;
  for (int i = 0; i < a->inputCount; i++)
    if (!IngredientEq(&a->inputs[i], &b->inputs[i]))
      return false;
  return true;
}

static bool RecipeOutputsEq(const Recipe *a, const Recipe *b) {
  if (a->outputCount != b->outputCount)
    return false;
  for (int i = 0; i < a->outputCount; i++) {
    if (!IngredientEq(&a->outputs[i], &b->outputs[i]))
      return false;
    if (a->outputChance[i] != b->outputChance[i])
      return false;
  }
  return true;
}

static bool IngredientSameIdentity(const Ingredient *a, const Ingredient *b) {
  if (a->kind != b->kind)
    return false;
  switch (a->kind) {
  case INGREDIENT_ITEM:
    return a->item == b->item;
  case INGREDIENT_FLUID:
    return a->fluid == b->fluid;
  case INGREDIENT_TAG:
    if (a->tagCount != b->tagCount)
      return false;
    for (int i = 0; i < a->tagCount; i++) {
      bool found = false;
      for (int j = 0; j < b->tagCount && !found; j++)
        if (strcmp(a->tags[i], b->tags[j]) == 0)
          found = true;
      if (!found)
        return false;
    }
    return true;
  default:
    return true;
  }
}

static bool RecipeSingleGuaranteedOutput(const Recipe *r) {
  int n = 0;
  for (int i = 0; i < r->outputCount; i++) {
    if (r->outputs[i].amount == 0)
      continue;
    if (r->outputChance != NULL && r->outputChance[i] != 100)
      return false;
    if (r->outputs[i].amount != 1)
      return false;
    n++;
  }
  return n == 1;
}

static bool RecipeInputsSameIdentities(const Recipe *a, const Recipe *b) {
  int an = 0, bn = 0;
  for (int i = 0; i < a->inputCount; i++)
    if (a->inputs[i].amount > 0)
      an++;
  for (int i = 0; i < b->inputCount; i++)
    if (b->inputs[i].amount > 0)
      bn++;
  if (an == 0 || an != bn)
    return false;
  int ai[an], bi[bn];
  int ax = 0, bx = 0;
  for (int i = 0; i < a->inputCount; i++)
    if (a->inputs[i].amount > 0)
      ai[ax++] = i;
  for (int i = 0; i < b->inputCount; i++)
    if (b->inputs[i].amount > 0)
      bi[bx++] = i;
  bool used[bn];
  memset(used, 0, sizeof(used));
  for (int k = 0; k < an; k++) {
    const Ingredient *ia = &a->inputs[ai[k]];
    int match = -1;
    for (int l = 0; l < bn && match < 0; l++)
      if (!used[l] && IngredientSameIdentity(ia, &b->inputs[bi[l]]))
        match = l;
    if (match < 0)
      return false;
    used[match] = true;
  }
  return true;
}

static void CheckMachineExists(CheckCtx *c) {
  if (!CheckWants("recipe-machine"))
    return;
  int count = Recipes_Count();
  for (int i = 0; i < count; i++) {
    const Recipe *r = Recipes_Get(i);
    if (Machine_Find(r->machine) == NULL)
      Err(c, "recipe-machine", "%srecipe #%d uses unknown machine '%s'",
          RecipeLoc(r), i, r->machine);
  }
}

static void CheckMachinesHaveRecipes(CheckCtx *c) {
  if (!CheckWants("machine-no-recipes"))
    return;
  int count = Recipes_Count();
  int mcount = Machine_Count();
  for (int mi = 0; mi < mcount; mi++) {
    const MachineDef *m = Machine_Get(mi);
    if (m->recipeId == NULL || m->recipeId[0] == 0)
      continue;
    bool found = false;
    for (int i = 0; i < count && !found; i++) {
      const Recipe *r = Recipes_Get(i);
      const MachineDef *rm = Machine_Find(r->machine);
      if (rm != NULL && rm->recipeId != NULL && rm->recipeId[0] != 0 &&
          strcmp(rm->recipeId, m->recipeId) == 0)
        found = true;
    }
    if (!found) {
      bool already = false;
      for (int prev = 0; prev < mi && !already; prev++) {
        const MachineDef *pm = Machine_Get(prev);
        if (pm->recipeId != NULL && pm->recipeId[0] != 0 &&
            strcmp(pm->recipeId, m->recipeId) == 0)
          already = true;
      }
      if (!already)
        Warn(c, "machine-no-recipes",
             "machine '%s' (recipeId '%s') has no recipes", m->id, m->recipeId);
    }
  }
}

static void MachineBaseName(const MachineDef *m, char *out, size_t cap) {
  const char *name = m->name[0] != '\0' ? m->name : m->id;
  for (VoltageTier t = VOLT_ULV; t < VOLT_COUNT; t++) {
    const char *tn = VoltageTier_Name(t);
    size_t tl = strlen(tn);
    if (strncmp(name, tn, tl) == 0 && name[tl] == ' ') {
      snprintf(out, cap, "%s", name + tl + 1);
      return;
    }
  }
  snprintf(out, cap, "%s", name);
}

static ItemId MachineBlockItem(BlockId b) {
  ItemId item = Item_ForBlock(b);
  if (item == ITEM_NONE) {
    BlockType *bt = Block_GetType(b);
    if (bt != NULL && bt->drop != BLOCK_AIR)
      item = Item_ForBlock(bt->drop);
  }
  return item;
}

static void CheckMachinesHaveProducers(CheckCtx *c) {
  if (!CheckWants("machine-no-producer"))
    return;
  int icount = (int)Item_Count();
  unsigned char *iprod = calloc((size_t)(icount > 0 ? icount : 1), 1);
  if (iprod == NULL)
    return;
  int count = Recipes_Count();
  for (int i = 0; i < count; i++) {
    const Recipe *r = Recipes_Get(i);
    for (int k = 0; k < r->outputCount; k++) {
      const Ingredient *ing = &r->outputs[k];
      if (ing->amount == 0 || r->outputChance[k] == 0)
        continue;
      if (ing->kind == INGREDIENT_ITEM && ing->item < icount)
        iprod[ing->item] = 1;
    }
  }
  int bcount = (int)Block_Count();
  char **seen = calloc((size_t)(bcount > 0 ? bcount : 1), sizeof(*seen));
  if (seen == NULL) {
    free(iprod);
    return;
  }
  int seenCount = 0;
  for (BlockId b = 1; b < Block_Count(); b++) {
    const MachineDef *m = Block_GetMachineDef(b);
    if (m == NULL)
      continue;
    char base[128];
    MachineBaseName(m, base, sizeof(base));
    bool already = false;
    for (int s = 0; s < seenCount && !already; s++)
      already = strcmp(seen[s], base) == 0;
    if (already)
      continue;
    seen[seenCount++] = strdup(base);
    bool anyProduced = false;
    ItemId firstItem = ITEM_NONE;
    const MachineDef *missingDefs[64];
    ItemId missingItems[64];
    int missingCount = 0;
    for (BlockId b2 = 1; b2 < Block_Count(); b2++) {
      const MachineDef *m2 = Block_GetMachineDef(b2);
      if (m2 == NULL)
        continue;
      char base2[128];
      MachineBaseName(m2, base2, sizeof(base2));
      if (strcmp(base2, base) != 0)
        continue;
      ItemId item2 = MachineBlockItem(b2);
      if (item2 == ITEM_NONE || item2 >= icount)
        continue;
      if (firstItem == ITEM_NONE)
        firstItem = item2;
      if (iprod[item2]) {
        anyProduced = true;
      } else if (missingCount < 64) {
        missingDefs[missingCount] = m2;
        missingItems[missingCount] = item2;
        missingCount++;
      }
    }
    if (!anyProduced && firstItem != ITEM_NONE) {
      Warn(c, "machine-no-producer",
           "machine '%s' block item '%s' is never produced", base,
           ItemName(firstItem));
    } else {
      for (int mi = 0; mi < missingCount; mi++)
        Warn(c, "machine-no-producer",
             "machine '%s' block item '%s' is never produced",
             missingDefs[mi]->name, ItemName(missingItems[mi]));
    }
  }
  for (int s = 0; s < seenCount; s++)
    free(seen[s]);
  free(seen);
  free(iprod);
}

static void CheckRecipeShape(CheckCtx *c) {
  if (!CheckWants("recipe-empty-slot") &&
      !CheckWants("recipe-empty") && !CheckWants("recipe-shaped"))
    return;
  int count = Recipes_Count();
  for (int i = 0; i < count; i++) {
    const Recipe *r = Recipes_Get(i);
    int nonEmptyIn = 0;
    for (int k = 0; k < r->inputCount; k++) {
      if (r->inputs[k].amount == 0) {
        if (!r->shaped)
          Err(c, "recipe-empty-slot",
              "%srecipe #%d (%s) has an empty input slot but is not shaped",
              RecipeLoc(r), i, r->machine);
      } else {
        nonEmptyIn++;
      }
    }
    if (nonEmptyIn == 0)
      Err(c, "recipe-empty", "%srecipe #%d (%s) has no inputs", RecipeLoc(r),
          i, r->machine);
    int nonEmptyOut = 0;
    for (int k = 0; k < r->outputCount; k++)
      if (r->outputs[k].amount > 0)
        nonEmptyOut++;
    if (nonEmptyOut == 0)
      Err(c, "recipe-empty", "%srecipe #%d (%s) has no outputs",
          RecipeLoc(r), i, r->machine);
    if (r->shaped && r->inputCount != 9)
      Err(c, "recipe-shaped",
          "%sshaped recipe #%d (%s) has %d input slots (expected 9)",
          RecipeLoc(r), i, r->machine, r->inputCount);
  }
}

static void CheckTags(CheckCtx *c) {
  if (!CheckWants("tag-unknown"))
    return;
  int count = Recipes_Count();
  int icount = (int)Item_Count();
  for (int i = 0; i < count; i++) {
    const Recipe *r = Recipes_Get(i);
    for (int k = 0; k < r->inputCount; k++) {
      const Ingredient *ing = &r->inputs[k];
      if (ing->amount == 0 || ing->kind != INGREDIENT_TAG)
        continue;
      for (int t = 0; t < ing->tagCount; t++) {
        bool found = false;
        for (int id = 1; id < icount && !found; id++)
          if (Item_HasTag((ItemId)id, ing->tags[t]))
            found = true;
        if (!found)
          Err(c, "tag-unknown",
              "recipe #%d (%s) uses tag '%s' but no item has it", i, r->machine,
              ing->tags[t]);
      }
    }
  }
}

static void CheckOrphans(CheckCtx *c) {
  if (!CheckWants("item-no-producer") &&
      !CheckWants("item-no-consumer") && !CheckWants("item-orphan") &&
      !CheckWants("fluid-no-producer") &&
      !CheckWants("fluid-no-consumer") && !CheckWants("fluid-orphan"))
    return;
  int icount = (int)Item_Count();
  int fcount = (int)Fluid_Count();
  unsigned char *iprod = calloc((size_t)icount, 1);
  unsigned char *icons = calloc((size_t)icount, 1);
  unsigned char *fprod = calloc((size_t)fcount, 1);
  unsigned char *fcons = calloc((size_t)fcount, 1);
  if (iprod == NULL || icons == NULL || fprod == NULL || fcons == NULL) {
    free(iprod);
    free(icons);
    free(fprod);
    free(fcons);
    return;
  }

  int count = Recipes_Count();
  for (int i = 0; i < count; i++) {
    const Recipe *r = Recipes_Get(i);
    for (int k = 0; k < r->inputCount; k++) {
      const Ingredient *ing = &r->inputs[k];
      if (ing->amount == 0)
        continue;
      if (ing->kind == INGREDIENT_ITEM && ing->item < icount)
        icons[ing->item] = 1;
      else if (ing->kind == INGREDIENT_FLUID && ing->fluid < fcount)
        fcons[ing->fluid] = 1;
      else if (ing->kind == INGREDIENT_TAG) {
        for (int id = 1; id < icount; id++)
          for (int t = 0; t < ing->tagCount; t++)
            if (Item_HasTag((ItemId)id, ing->tags[t]))
              icons[id] = 1;
      }
    }
    for (int k = 0; k < r->outputCount; k++) {
      const Ingredient *ing = &r->outputs[k];
      if (ing->amount == 0 || r->outputChance[k] == 0)
        continue;
      if (ing->kind == INGREDIENT_ITEM && ing->item < icount)
        iprod[ing->item] = 1;
      else if (ing->kind == INGREDIENT_FLUID && ing->fluid < fcount)
        fprod[ing->fluid] = 1;
    }
  }

  for (int i = 1; i < icount; i++) {
    if (Item_HasTag((ItemId)i, "worldgen") || Item_HasTag((ItemId)i, "raw") ||
        Item_HasTag((ItemId)i, "raw_ore") ||
        Item_HasTag((ItemId)i, "voltage_part:circuit"))
      continue;
    bool prod = iprod[i] != 0, cons = icons[i] != 0;
    Item *item = Item_Get((ItemId)i);
    bool isMachine =
        item != NULL && item->type == ITEM_TYPE_BLOCK &&
        Block_GetMachineDef((BlockId)item->blockId) != NULL;
    if (!prod && cons)
      Err(c, "item-no-producer", "item '%s' is used but never produced",
          ItemName((ItemId)i));
    else if (prod && !cons && !isMachine)
      Warn(c, "item-no-consumer", "item '%s' is produced but never used",
           ItemName((ItemId)i));
    else if (!prod && !cons)
      Warn(c, "item-orphan", "item '%s' has no producer or consumer",
           ItemName((ItemId)i));
  }
  for (int i = 1; i < fcount; i++) {
    if (GasGen_IsCollectedFluid((FluidId)i))
      continue;
    bool prod = fprod[i] != 0, cons = fcons[i] != 0;
    if (!prod && cons)
      Err(c, "fluid-no-producer", "fluid '%s' is used but never produced",
          FluidName((FluidId)i));
    else if (prod && !cons)
      Warn(c, "fluid-no-consumer", "fluid '%s' is produced but never used",
           FluidName((FluidId)i));
    else if (!prod && !cons)
      Warn(c, "fluid-orphan", "fluid '%s' has no producer or consumer",
           FluidName((FluidId)i));
  }

  free(iprod);
  free(icons);
  free(fprod);
  free(fcons);
}

static void CheckTiers(CheckCtx *c) {
  if (!CheckWants("item-tier") && !CheckWants("fluid-tier"))
    return;
  int count = Recipes_Count();
  int icount = (int)Item_Count();
  int fcount = (int)Fluid_Count();
  int *imin = malloc((size_t)icount * sizeof(int));
  int *fmin = malloc((size_t)fcount * sizeof(int));
  if (imin == NULL || fmin == NULL) {
    free(imin);
    free(fmin);
    return;
  }
  for (int i = 0; i < icount; i++)
    imin[i] = -1;
  for (int i = 0; i < fcount; i++)
    fmin[i] = -1;

  for (int i = 0; i < count; i++) {
    const Recipe *r = Recipes_Get(i);
    int gate = Tech_EffectiveGate(r);
    for (int k = 0; k < r->outputCount; k++) {
      const Ingredient *ing = &r->outputs[k];
      if (ing->amount == 0 ||
          (r->outputChance != NULL && r->outputChance[k] == 0))
        continue;
      if (ing->kind == INGREDIENT_ITEM && ing->item < icount) {
        if (imin[ing->item] < 0 || gate < imin[ing->item])
          imin[ing->item] = gate;
      } else if (ing->kind == INGREDIENT_FLUID && ing->fluid < fcount) {
        if (fmin[ing->fluid] < 0 || gate < fmin[ing->fluid])
          fmin[ing->fluid] = gate;
      }
    }
  }

  for (int i = 1; i < icount; i++) {
    if (imin[i] < 0 || Item_IsWorldObtainable((ItemId)i))
      continue;
    const Item *it = Item_Get((ItemId)i);
    int declared = it != NULL ? it->scienceTier : 0;
    if (imin[i] > declared)
      Err(c, "item-tier",
          "item '%s' declared tier %s but can only be made at %s+", it->name,
          TierName((uint8_t)declared), TierName((uint8_t)imin[i]));
  }
  for (int i = 1; i < fcount; i++) {
    if (fmin[i] < 0)
      continue;
    const Fluid *fl = Fluid_Get((FluidId)i);
    int declared = fl != NULL ? fl->scienceTier : 0;
    if (fmin[i] > declared)
      Err(c, "fluid-tier",
          "fluid '%s' declared tier %s but can only be made at %s+", fl->name,
          TierName((uint8_t)declared), TierName((uint8_t)fmin[i]));
  }

  free(imin);
  free(fmin);
}

static void CheckCapacity(CheckCtx *c) {
  if (!CheckWants("machine-capacity"))
    return;
  int count = Recipes_Count();
  for (int i = 0; i < count; i++) {
    const Recipe *r = Recipes_Get(i);
    const MachineDef *m = Machine_Find(r->machine);
    if (m == NULL)
      continue;
    int itemIn = 0, fluidIn = 0, itemOut = 0, fluidOut = 0;
    for (int k = 0; k < r->inputCount; k++) {
      if (r->inputs[k].amount == 0)
        continue;
      if (r->inputs[k].kind == INGREDIENT_FLUID)
        fluidIn++;
      else
        itemIn++;
    }
    for (int k = 0; k < r->outputCount; k++) {
      if (r->outputs[k].amount == 0 || r->outputChance[k] == 0)
        continue;
      if (r->outputs[k].kind == INGREDIENT_FLUID)
        fluidOut++;
      else
        itemOut++;
    }
    int tankIn = 0, tankOut = 0;
    for (int t = 0; t < m->fluidTankCount; t++) {
      if (m->fluidTanks[t].input)
        tankIn++;
      if (m->fluidTanks[t].output)
        tankOut++;
    }
    int itemInSlots = 0;
    for (int sl = 0; sl < m->slotCount; sl++)
      if (m->slots[sl].role == MACHINE_SLOT_INPUT ||
          m->slots[sl].role == MACHINE_SLOT_NONCONSUMABLE)
        itemInSlots++;
    if (itemIn > itemInSlots)
      Err(c, "machine-capacity",
          "%srecipe #%d (%s, %s) has %d item inputs but machine has %d input "
          "slots",
          RecipeLoc(r), i, m->id, OutputName(r), itemIn, itemInSlots);
    if (itemOut > m->outputSlots)
      Err(c, "machine-capacity",
          "%srecipe #%d (%s) has %d item outputs but machine has %d output "
          "slots",
          RecipeLoc(r), i, m->id, itemOut, m->outputSlots);
    if (fluidIn > tankIn)
      Err(c, "machine-capacity",
          "%srecipe #%d (%s) has %d fluid inputs but machine has %d input "
          "tanks",
          RecipeLoc(r), i, m->id, fluidIn, tankIn);
    if (fluidOut > tankOut)
      Err(c, "machine-capacity",
          "%srecipe #%d (%s) has %d fluid outputs but machine has %d output "
          "tanks",
          RecipeLoc(r), i, m->id, fluidOut, tankOut);
    if (r->shaped && m->inputSlots < 9)
      Err(c, "machine-capacity",
          "%sshaped recipe #%d (%s) needs 9 input slots but machine has %d",
          RecipeLoc(r), i, m->id, m->inputSlots);
  }
}

static bool InputsShadowEq(const Ingredient *a, const Ingredient *b) {
  if (a->kind != b->kind)
    return false;
  switch (a->kind) {
  case INGREDIENT_ITEM:
    return a->item == b->item;
  case INGREDIENT_FLUID:
    return a->fluid == b->fluid;
  case INGREDIENT_TAG:
    return IngredientSameIdentity(a, b);
  default:
    return true;
  }
}

static bool RecipeShadows(const Recipe *a, const Recipe *b) {
  int an = 0;
  int ai[32];
  for (int i = 0; i < a->inputCount && an < 32; i++)
    if (a->inputs[i].amount > 0)
      ai[an++] = i;
  int bn = 0;
  int bi[32];
  for (int i = 0; i < b->inputCount && bn < 32; i++)
    if (b->inputs[i].amount > 0)
      bi[bn++] = i;
  if (an != bn)
    return false;
  bool used[32];
  memset(used, 0, sizeof(used));
  for (int k = 0; k < bn; k++) {
    bool found = false;
    for (int l = 0; l < an && !found; l++)
      if (!used[l] && InputsShadowEq(&b->inputs[bi[k]], &a->inputs[ai[l]])) {
        used[l] = true;
        found = true;
      }
    if (!found)
      return false;
  }
  for (int k = 0; k < an; k++) {
    bool covered = false;
    for (int l = 0; l < bn && !covered; l++)
      if (InputsShadowEq(&a->inputs[ai[k]], &b->inputs[bi[l]]) &&
          a->inputs[ai[k]].amount <= b->inputs[bi[l]].amount)
        covered = true;
    if (!covered)
      return false;
  }
  return true;
}

static void CheckMachineItemTiers(CheckCtx *c) {
  if (!CheckWants("machine-tier"))
    return;
  for (BlockId b = 1; b < Block_Count(); b++) {
    const MachineDef *m = Block_GetMachineDef(b);
    if (m == NULL || m->name[0] == '\0')
      continue;
    int nameTier = -1;
    for (VoltageTier t = VOLT_ULV; t < VOLT_COUNT && nameTier < 0; t++) {
      const char *tn = VoltageTier_Name(t);
      if (tn == NULL)
        continue;
      size_t len = strlen(tn);
      if (strncmp(m->name, tn, len) == 0 && m->name[len] == ' ')
        nameTier = (int)t;
    }
    if (nameTier < 0)
      nameTier = (int)m->voltageTier;
    ItemId item = MachineBlockItem(b);
    if (item == ITEM_NONE)
      continue;
    const Item *it = Item_Get(item);
    if (it == NULL)
      continue;
    if ((int)it->scienceTier > nameTier)
      Err(c, "machine-tier",
          "machine '%s' is %s tier but its item requires %s", m->name,
          TierName((uint8_t)nameTier), TierName(it->scienceTier));
  }
}

static void CheckShadowed(CheckCtx *c) {
  if (!CheckWants("recipe-shadowed"))
    return;
  int count = Recipes_Count();
  for (int i = 0; i < count; i++) {
    const Recipe *a = Recipes_Get(i);
    if (a->shaped)
      continue;
    for (int j = i + 1; j < count; j++) {
      const Recipe *b = Recipes_Get(j);
      if (b->shaped || strcmp(a->machine, b->machine) != 0 ||
          a->mode != b->mode)
        continue;
      if (!RecipeShadows(a, b))
        continue;
      if (RecipeOutputsEq(a, b))
        continue;
      Err(c, "recipe-shadowed",
          "%srecipe #%d (%s, mode %d, %s) can never run: shadowed by #%d (%s)",
          RecipeLoc(b), j, b->machine, (int)b->mode, OutputName(b), i,
          OutputName(a));
    }
  }
}

static void CheckRecipeTiers(CheckCtx *c) {
  if (!CheckWants("recipe-tier"))
    return;
  int count = Recipes_Count();
  for (int i = 0; i < count; i++) {
    const Recipe *r = Recipes_Get(i);
    int gate = (int)r->voltageFloor;
    if ((int)r->scienceTier > gate)
      gate = r->scienceTier;
    for (int k = 0; k < r->inputCount; k++) {
      const Ingredient *ing = &r->inputs[k];
      if (ing->amount == 0)
        continue;
      int tier = 0;
      const char *name = NULL;
      if (ing->kind == INGREDIENT_ITEM) {
        const Item *it = Item_Get(ing->item);
        if (it == NULL)
          continue;
        tier = it->scienceTier;
        name = it->name;
      } else if (ing->kind == INGREDIENT_FLUID) {
        const Fluid *fl = Fluid_Get(ing->fluid);
        if (fl == NULL)
          continue;
        tier = fl->scienceTier;
        name = fl->name;
      } else {
        continue;
      }
      if (tier > gate)
        Err(c, "recipe-tier",
            "%srecipe #%d (%s) at %s consumes %s (%s)", RecipeLoc(r), i,
            r->machine, TierName((uint8_t)gate), name, TierName((uint8_t)tier));
    }
    for (int k = 0; k < r->outputCount; k++) {
      const Ingredient *ing = &r->outputs[k];
      if (ing->amount == 0)
        continue;
      if (r->outputChance != NULL && r->outputChance[k] < 100)
        continue;
      int tier = 0;
      const char *name = NULL;
      if (ing->kind == INGREDIENT_ITEM) {
        const Item *it = Item_Get(ing->item);
        if (it == NULL)
          continue;
        tier = it->scienceTier;
        name = it->name;
      } else if (ing->kind == INGREDIENT_FLUID) {
        const Fluid *fl = Fluid_Get(ing->fluid);
        if (fl == NULL)
          continue;
        tier = fl->scienceTier;
        name = fl->name;
      } else {
        continue;
      }
      if (tier > gate) {
        bool nextScience = ing->kind == INGREDIENT_ITEM &&
                           tier == gate + 1 &&
                           Item_HasTag(ing->item, "science");
        if (!nextScience)
          Err(c, "recipe-tier",
              "%srecipe #%d (%s) at %s produces %s (%s)", RecipeLoc(r), i,
              r->machine, TierName((uint8_t)gate), name,
              TierName((uint8_t)tier));
      }
    }
  }
}

static void CheckParseErrors(CheckCtx *c) {
  if (!CheckWants("recipe-ingredient"))
    return;
  int n = Recipes_ParseErrorCount();
  for (int i = 0; i < n; i++)
    Err(c, "recipe-ingredient", "%s", Recipes_ParseErrorAt(i));
}

static void CheckDuplicates(CheckCtx *c) {
  if (!CheckWants("duplicate-recipe") &&
      !CheckWants("recipe-overlap"))
    return;
  int count = Recipes_Count();
  for (int i = 0; i < count; i++) {
    const Recipe *a = Recipes_Get(i);
    for (int j = i + 1; j < count; j++) {
      const Recipe *b = Recipes_Get(j);
      if (strcmp(a->machine, b->machine) != 0)
        continue;
      if (a->mode != b->mode)
        continue;
      if (!a->shaped && !b->shaped && !RecipeOutputsEq(a, b) &&
          RecipeSingleGuaranteedOutput(a) &&
          RecipeSingleGuaranteedOutput(b) &&
          a->voltageFloor == b->voltageFloor &&
          a->scienceTier == b->scienceTier &&
          RecipeInputsSameIdentities(a, b))
        Err(c, "recipe-overlap", "%s has the same recipe as %s", OutputName(a),
            OutputName(b));
      if (a->shaped != b->shaped)
        continue;
      if (!RecipeInputsEq(a, b) || !RecipeOutputsEq(a, b))
        continue;
      char out[128];
      IngredientText(a->outputCount > 0 ? &a->outputs[0] : NULL, out,
                     sizeof(out));
      Err(c, "duplicate-recipe",
          "recipes #%d and #%d are identical (%s, mode %d, output %s)", i, j,
          a->machine, (int)a->mode, out);
    }
  }
}

int Game_CheckData(FILE *out) {
  if (out == NULL)
    out = stdout;
  CheckCtx c = {.out = out, .errors = 0, .warnings = 0};
  CheckMachineExists(&c);
  CheckRecipeShape(&c);
  CheckTags(&c);
  CheckCapacity(&c);
  CheckDuplicates(&c);
  CheckShadowed(&c);
  CheckRecipeTiers(&c);
  CheckMachineItemTiers(&c);
  CheckParseErrors(&c);
  CheckTiers(&c);
  CheckOrphans(&c);
  CheckMachinesHaveRecipes(&c);
  CheckMachinesHaveProducers(&c);
  fprintf(out, "[check] %d errors, %d warnings\n", c.errors, c.warnings);
  bool anyCat = false;
  for (size_t i = 0; i < sizeof(checkCategories) / sizeof(checkCategories[0]);
       i++)
    if (c.catCounts[i] > 0)
      anyCat = true;
  if (anyCat) {
    fprintf(out, "[check] by category:");
    for (size_t i = 0; i < sizeof(checkCategories) / sizeof(checkCategories[0]);
         i++)
      if (c.catCounts[i] > 0)
        fprintf(out, " %s=%d", checkCategories[i], c.catCounts[i]);
    fprintf(out, "\n");
  }
  return checkLoose ? 0 : c.errors;
}

int Game_CheckChainTier(FILE *out, int targetTier, char **targets,
                        int targetCount) {
  int failures = 0;
  const char *tierName = TierName((uint8_t)targetTier);
  for (int t = 0; t < targetCount; t++) {
    uint8_t kind = CHAIN_KIND_ITEM;
    ItemId item = ITEM_NONE;
    FluidId fluid = FLUID_NONE;
    int matches = ItemChain_Resolve(targets[t], &kind, &item, &fluid);
    if (matches != 1) {
      fprintf(out,
              "[check-chain] %s: FAIL (cannot resolve target: %d matches)\n",
              targets[t], matches);
      failures++;
      continue;
    }
    ChainGraph g;
    if (!ItemChain_Build(kind, item, fluid, CHAIN_UPSTREAM, CHAIN_DEFAULT_DEPTH,
                         &g)) {
      fprintf(out, "[check-chain] %s: FAIL (chain build failed)\n", targets[t]);
      failures++;
      continue;
    }
    int bad = 0;
    if (g.truncated) {
      fprintf(out, "  chain truncated (size caps hit)\n");
      bad++;
    }
    for (int i = 0; i < g.recipeCount; i++) {
      const Recipe *r = Recipes_Get(g.recipes[i].recipeIndex);
      if (r == NULL)
        continue;
      int eff = Tech_EffectiveGate(r);
      if (eff > targetTier) {
        fprintf(out, "  recipe #%d (%s) effective tier %s > %s\n",
                g.recipes[i].recipeIndex, r->machine, TierName((uint8_t)eff),
                tierName);
        bad++;
      }
    }
    for (int i = 0; i < g.nodeCount; i++) {
      ChainNode *n = &g.nodes[i];
      if (n->kind == CHAIN_KIND_TAG) {
        char scratch[64];
        snprintf(scratch, sizeof(scratch), "%s", n->tag);
        int best = VOLT_COUNT;
        char *savePtr = NULL;
        char *tags[8];
        int ntags = 0;
        for (char *tok = strtok_r(scratch, ",", &savePtr);
             tok != NULL && ntags < 8; tok = strtok_r(NULL, ",", &savePtr))
          tags[ntags++] = tok;
        for (int ii = 1; ii < (int)Item_Count() && best > 0; ii++) {
          bool all = true;
          for (int tt = 0; tt < ntags && all; tt++)
            all = Item_HasTag((ItemId)ii, tags[tt]);
          if (!all)
            continue;
          const Item *it = Item_Get((ItemId)ii);
          if (it != NULL && (int)it->scienceTier < best)
            best = it->scienceTier;
        }
        if (best > targetTier) {
          fprintf(out, "  tag '%s' has no member at or below %s\n", n->tag,
                  tierName);
          bad++;
        }
        continue;
      }
      if (g.producerRecipe[i] >= 0)
        continue;
      int declared = 0;
      const char *name = NULL;
      bool exempt = false;
      if (n->kind == CHAIN_KIND_ITEM) {
        const Item *it = Item_Get((ItemId)n->id);
        if (it == NULL)
          continue;
        declared = it->scienceTier;
        name = it->name;
        exempt = Item_HasTag((ItemId)n->id, "worldgen") ||
                 Item_HasTag((ItemId)n->id, "raw") ||
                 Item_HasTag((ItemId)n->id, "raw_ore");
      } else if (n->kind == CHAIN_KIND_FLUID) {
        const Fluid *fl = Fluid_Get((FluidId)n->id);
        if (fl == NULL)
          continue;
        declared = fl->scienceTier;
        name = fl->name;
        exempt = GasGen_IsCollectedFluid((FluidId)n->id);
      } else {
        continue;
      }
      if (!exempt && declared > targetTier) {
        fprintf(out, "  fundamental '%s' tier %s > %s\n", name,
                TierName((uint8_t)declared), tierName);
        bad++;
      }
    }
    if (bad == 0) {
      fprintf(out, "[check-chain] %s: PASS (%s, %d nodes, %d recipes)\n",
              targets[t], tierName, g.nodeCount, g.recipeCount);
    } else {
      fprintf(out, "[check-chain] %s: FAIL (%s, %d offenders)\n", targets[t],
              tierName, bad);
      failures++;
    }
    ItemChain_Free(&g);
  }
  return failures;
}
