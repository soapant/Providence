#include "game.h"
#include "machines.h"
#include "recipes.h"
#include "items.h"
#include "fluids.h"
#include "gas_gen.h"
#include "item_chain.h"
#include "quests.h"
#include "block.h"
#include "energy_tier.h"
#include "tech.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "deps/stb_ds.h"
#include "strbuf.h"

typedef struct {
  FILE *out;
  int errors;
  int warnings;
  int catCounts[32];
} CheckCtx;

static const char *checkCategories[] = {
    "recipe-machine",   "recipe-empty-slot",  "recipe-empty",
    "recipe-shaped",    "tag-unknown",        "machine-capacity",
    "duplicate-recipe", "recipe-overlap",     "item-tier",
    "fluid-tier",       "item-no-producer",   "item-no-consumer",
    "item-orphan",      "fluid-no-producer",  "fluid-no-consumer",
    "fluid-orphan",     "machine-no-recipes", "machine-no-producer",
    "recipe-shadowed",  "recipe-tier",        "recipe-ingredient",
    "machine-tier",     "machine-self-input", "quest",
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
        "recipe-machine",     "recipe-empty-slot",
        "recipe-empty",       "recipe-shaped",
        "tag-unknown",        "machine-capacity",
        "duplicate-recipe",   "recipe-overlap",
        "recipe-shadowed",    "recipe-tier",
        "recipe-ingredient",  "machine-tier",
        "machine-self-input", "item-tier",
        "fluid-tier",         "quest"};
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

  struct {
    char *key;
    int value;
  } *recipeIds = NULL;

  int count = Recipes_Count();
  for (int i = 0; i < count; i++) {
    const Recipe *r = Recipes_Get(i);
    const MachineDef *rm = Machine_Find(r->machine);
    if (rm == NULL)
      continue;
    if (r->machine[0] != '\0')
      shput(recipeIds, r->machine, 1);
    for (int k = 0; k < Machine_RecipeIdCount(rm); k++) {
      const char *id = Machine_RecipeIdAt(rm, k);
      if (id != NULL && id[0] != '\0')
        shput(recipeIds, id, 1);
    }
  }
  int mcount = Machine_Count();
  for (int mi = 0; mi < mcount; mi++) {
    const MachineDef *m = Machine_Get(mi);
    if (m->tickFn != NULL)
      continue;
    bool hasId = false;
    for (int k = 0; k < Machine_RecipeIdCount(m) && !hasId; k++) {
      const char *id = Machine_RecipeIdAt(m, k);
      if (id != NULL && id[0] != '\0')
        hasId = true;
    }
    if (!hasId)
      continue;
    bool any = false;
    for (int k = 0; k < Machine_RecipeIdCount(m) && !any; k++) {
      const char *id = Machine_RecipeIdAt(m, k);
      if (id == NULL || id[0] == '\0')
        continue;
      ptrdiff_t state = shgeti(recipeIds, id);
      if (state >= 0 && recipeIds[state].value != 0)
        any = true;
    }
    if (any)
      continue;
    Warn(c, "machine-no-recipes", "machine '%s' (recipeId '%s') has no recipes",
         m->id, m->recipeId != NULL ? m->recipeId : "");
    for (int k = 0; k < Machine_RecipeIdCount(m); k++) {
      const char *id = Machine_RecipeIdAt(m, k);
      if (id != NULL && id[0] != '\0')
        shput(recipeIds, id, 2);
    }
  }
  hmfree(recipeIds);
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

  typedef struct {
    const MachineDef *def;
    ItemId item;
  } ProducerItem;

  typedef struct {
    char *base;
    ProducerItem *items;
  } ProducerGroup;

  ProducerGroup *groups = NULL;

  struct {
    char *key;
    int value;
  } *groupIndex = NULL;

  for (BlockId b = 1; b < Block_Count(); b++) {
    const MachineDef *m = Block_GetMachineDef(b);
    if (m == NULL)
      continue;
    char base[128];
    MachineBaseName(m, base, sizeof(base));
    ptrdiff_t gi = shgeti(groupIndex, base);
    if (gi < 0) {
      ProducerGroup g = {0};
      g.base = strdup(base);
      arrput(groups, g);
      shput(groupIndex, groups[arrlen(groups) - 1].base,
            (int)arrlen(groups) - 1);
      gi = shgeti(groupIndex, base);
    }
    if (gi < 0)
      continue;
    ItemId item = MachineBlockItem(b);
    if (item == ITEM_NONE || item >= icount)
      continue;
    arrput(groups[groupIndex[gi].value].items, ((ProducerItem){m, item}));
  }
  for (int g = 0; g < (int)arrlen(groups); g++) {
    ProducerItem *items = groups[g].items;
    bool anyProduced = false;
    ItemId firstItem = ITEM_NONE;
    const MachineDef *missingDefs[64];
    ItemId missingItems[64];
    int missingCount = 0;
    for (int i = 0; i < (int)arrlen(items); i++) {
      if (firstItem == ITEM_NONE)
        firstItem = items[i].item;
      if (iprod[items[i].item]) {
        anyProduced = true;
      } else if (missingCount < 64) {
        missingDefs[missingCount] = items[i].def;
        missingItems[missingCount] = items[i].item;
        missingCount++;
      }
    }
    if (!anyProduced && firstItem != ITEM_NONE) {
      Warn(c, "machine-no-producer",
           "machine '%s' block item '%s' is never produced", groups[g].base,
           ItemName(firstItem));
    } else {
      for (int mi = 0; mi < missingCount; mi++)
        Warn(c, "machine-no-producer",
             "machine '%s' block item '%s' is never produced",
             missingDefs[mi]->name, ItemName(missingItems[mi]));
    }
    arrfree(items);
    free(groups[g].base);
  }
  arrfree(groups);
  hmfree(groupIndex);
  free(iprod);
}

static void CheckRecipeShape(CheckCtx *c) {
  if (!CheckWants("recipe-empty-slot") && !CheckWants("recipe-empty") &&
      !CheckWants("recipe-shaped"))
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
      Err(c, "recipe-empty", "%srecipe #%d (%s) has no inputs", RecipeLoc(r), i,
          r->machine);
    int nonEmptyOut = 0;
    for (int k = 0; k < r->outputCount; k++)
      if (r->outputs[k].amount > 0)
        nonEmptyOut++;
    if (nonEmptyOut == 0)
      Err(c, "recipe-empty", "%srecipe #%d (%s) has no outputs", RecipeLoc(r),
          i, r->machine);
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
  for (int i = 0; i < count; i++) {
    const Recipe *r = Recipes_Get(i);
    for (int k = 0; k < r->inputCount; k++) {
      const Ingredient *ing = &r->inputs[k];
      if (ing->amount == 0 || ing->kind != INGREDIENT_TAG)
        continue;
      for (int t = 0; t < ing->tagCount; t++) {
        int found = 0;
        Item_TagItems(ing->tags[t], &found);
        if (found == 0)
          Err(c, "tag-unknown",
              "recipe #%d (%s) uses tag '%s' but no item has it", i, r->machine,
              ing->tags[t]);
      }
    }
  }
}

static void CheckOrphans(CheckCtx *c) {
  if (!CheckWants("item-no-producer") && !CheckWants("item-no-consumer") &&
      !CheckWants("item-orphan") && !CheckWants("fluid-no-producer") &&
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

  unsigned char *skip = calloc((size_t)(icount > 0 ? icount : 1), 1);
  if (skip == NULL) {
    free(iprod);
    free(icons);
    free(fprod);
    free(fcons);
    return;
  }
  static const char *const exemptTags[] = {"worldgen", "raw", "raw_ore",
                                           "voltage_part:circuit",
                                           "voltage_part:mystery_box"};
  for (size_t e = 0; e < sizeof(exemptTags) / sizeof(exemptTags[0]); e++) {
    int n = 0;
    const ItemId *ids = Item_TagItems(exemptTags[e], &n);
    for (int k = 0; k < n; k++)
      if ((int)ids[k] < icount)
        skip[ids[k]] = 1;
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
        for (int t = 0; t < ing->tagCount; t++) {
          int n = 0;
          const ItemId *ids = Item_TagItems(ing->tags[t], &n);
          for (int k = 0; k < n; k++)
            if ((int)ids[k] < icount)
              icons[ids[k]] = 1;
        }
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
    if (skip[i])
      continue;
    bool prod = iprod[i] != 0, cons = icons[i] != 0;
    Item *item = Item_Get((ItemId)i);
    bool isMachine = item != NULL && item->type == ITEM_TYPE_BLOCK &&
                     Block_GetMachineDef((BlockId)item->blockId) != NULL;
    if (!prod && cons) {
      // Temporary until recipes exist for all components/tier parts.
      const char *name = ItemName((ItemId)i);
      if (!ItemHasVoltageTierName(name)) {
        Err(c, "item-no-producer", "item '%s' is used but never produced",
            name);
      }
    } else if (prod && !cons && !isMachine)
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
  free(skip);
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
    int declared = (int)Tech_AuthoredItemTier((ItemId)i);
    if (declared == 0)
      continue;
    if (imin[i] > declared)
      Err(c, "item-tier",
          "item '%s' declared tier %s but can only be made at %s+", it->name,
          TierName((uint8_t)declared), TierName((uint8_t)imin[i]));
  }
  for (int i = 1; i < fcount; i++) {
    if (fmin[i] < 0)
      continue;
    const Fluid *fl = Fluid_Get((FluidId)i);
    int declared = (int)Tech_AuthoredFluidTier((FluidId)i);
    if (declared == 0)
      continue;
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
    if (m == NULL || m->multiblock != NULL)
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
      Err(c, "machine-tier", "machine '%s' is %s tier but its item requires %s",
          m->name, TierName((uint8_t)nameTier), TierName(it->scienceTier));
  }
}

typedef struct {
  char *key;
  int *value;
} CheckBucket;

static void CheckIngredientIdentity(const Ingredient *ing, char *out,
                                    size_t cap) {
  if (ing == NULL || ing->amount == 0) {
    snprintf(out, cap, "-");
    return;
  }
  if (ing->kind == INGREDIENT_ITEM) {
    snprintf(out, cap, "i%u", (unsigned)ing->item);
    return;
  }
  if (ing->kind == INGREDIENT_FLUID) {
    snprintf(out, cap, "f%u", (unsigned)ing->fluid);
    return;
  }
  if (ing->kind == INGREDIENT_TAG) {
    const char *sorted[32];
    int tc = ing->tagCount < 32 ? ing->tagCount : 32;
    for (int i = 0; i < tc; i++)
      sorted[i] = ing->tags[i];
    for (int i = 1; i < tc; i++) {
      const char *v = sorted[i];
      int j = i - 1;
      while (j >= 0 && strcmp(sorted[j], v) > 0) {
        sorted[j + 1] = sorted[j];
        j--;
      }
      sorted[j + 1] = v;
    }
    char tags[256];
    size_t n = 0;
    tags[0] = '\0';
    for (int i = 0; i < tc; i++)
      n += (size_t)snprintf(tags + n, sizeof(tags) - n, "%s%s",
                            i > 0 ? "," : "", sorted[i]);
    snprintf(out, cap, "t%s", tags);
    return;
  }
  snprintf(out, cap, "?%d", (int)ing->kind);
}

static void CheckRecipeBucketKey(const Recipe *r, char *out, size_t cap) {
  char ids[32][80];
  int n = 0;
  for (int i = 0; i < r->inputCount && n < 32; i++) {
    if (r->inputs[i].amount == 0)
      continue;
    CheckIngredientIdentity(&r->inputs[i], ids[n], sizeof(ids[n]));
    n++;
  }
  for (int i = 1; i < n; i++) {
    char v[80];
    snprintf(v, sizeof(v), "%s", ids[i]);
    int j = i - 1;
    while (j >= 0 && strcmp(ids[j], v) > 0) {
      memcpy(ids[j + 1], ids[j], sizeof(ids[j + 1]));
      j--;
    }
    snprintf(ids[j + 1], sizeof(ids[j + 1]), "%s", v);
  }
  size_t used = (size_t)snprintf(out, cap, "%s|%d|", r->machine, (int)r->mode);
  for (int i = 0; i < n && used < cap; i++)
    used += (size_t)snprintf(out + used, cap - used, "%s;", ids[i]);
}

static CheckBucket *CheckBuildBuckets(int **outBucketOf) {
  CheckBucket *buckets = NULL;
  int count = Recipes_Count();
  int *bucketOf = malloc(sizeof(int) * (size_t)(count > 0 ? count : 1));
  if (bucketOf == NULL)
    return NULL;
  for (int i = 0; i < count; i++) {
    const Recipe *r = Recipes_Get(i);
    char key[4096];
    CheckRecipeBucketKey(r, key, sizeof(key));
    ptrdiff_t idx = shgeti(buckets, key);
    if (idx < 0) {
      int *list = NULL;
      arrput(list, i);
      shput(buckets, strdup(key), list);
      idx = shgeti(buckets, key);
    } else {
      arrput(buckets[idx].value, i);
    }
    bucketOf[i] = (int)idx;
  }
  *outBucketOf = bucketOf;
  return buckets;
}

static void CheckFreeBuckets(CheckBucket *buckets) {
  for (ptrdiff_t i = 0; i < shlen(buckets); i++)
    arrfree(buckets[i].value);
  hmfree(buckets);
}

static void CheckShadowed(CheckCtx *c) {
  if (!CheckWants("recipe-shadowed"))
    return;
  int *bucketOf = NULL;
  CheckBucket *buckets = CheckBuildBuckets(&bucketOf);
  if (buckets == NULL) {
    free(bucketOf);
    return;
  }
  int count = Recipes_Count();
  for (int i = 0; i < count; i++) {
    const Recipe *a = Recipes_Get(i);
    if (a->shaped)
      continue;
    int *list = buckets[bucketOf[i]].value;
    for (int k = 0; k < (int)arrlen(list); k++) {
      int j = list[k];
      if (j <= i)
        continue;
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
  free(bucketOf);
  CheckFreeBuckets(buckets);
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
        Err(c, "recipe-tier", "%srecipe #%d (%s) at %s consumes %s (%s)",
            RecipeLoc(r), i, r->machine, TierName((uint8_t)gate), name,
            TierName((uint8_t)tier));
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
        bool nextScience = ing->kind == INGREDIENT_ITEM && tier == gate + 1 &&
                           Item_HasTag(ing->item, "science");
        if (!nextScience)
          Err(c, "recipe-tier", "%srecipe #%d (%s) at %s produces %s (%s)",
              RecipeLoc(r), i, r->machine, TierName((uint8_t)gate), name,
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
  if (!CheckWants("duplicate-recipe") && !CheckWants("recipe-overlap"))
    return;
  int *bucketOf = NULL;
  CheckBucket *buckets = CheckBuildBuckets(&bucketOf);
  if (buckets == NULL) {
    free(bucketOf);
    return;
  }
  int count = Recipes_Count();
  for (int i = 0; i < count; i++) {
    const Recipe *a = Recipes_Get(i);
    int *list = buckets[bucketOf[i]].value;
    for (int k = 0; k < (int)arrlen(list); k++) {
      int j = list[k];
      if (j <= i)
        continue;
      const Recipe *b = Recipes_Get(j);
      if (strcmp(a->machine, b->machine) != 0)
        continue;
      if (a->mode != b->mode)
        continue;
      if (!a->shaped && !b->shaped && !RecipeOutputsEq(a, b) &&
          RecipeSingleGuaranteedOutput(a) && RecipeSingleGuaranteedOutput(b) &&
          a->voltageFloor == b->voltageFloor &&
          a->scienceTier == b->scienceTier && RecipeInputsSameIdentities(a, b))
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
  free(bucketOf);
  CheckFreeBuckets(buckets);
}

static void CheckQuests(CheckCtx *c) {
  if (!CheckWants("quest"))
    return;
  int count = Quests_Count();
  for (int i = 0; i < count; i++) {
    const Quest *q = Quests_ByIndex(i);
    if (q->taskCount == 0)
      Err(c, "quest", "quest '%s' has no tasks", q->id);
    if (q->icon == ITEM_NONE)
      Err(c, "quest", "quest '%s' has no icon", q->id);
    for (int t = 0; t < q->taskCount; t++) {
      const Item *it = Item_Get(q->tasks[t].item);
      if (it != NULL && it->scienceTier > q->minTier)
        Err(c, "quest", "quest '%s' at %s requires %s (%s)", q->id,
            TierName(q->minTier), it->name, TierName(it->scienceTier));
    }
    int choices = 0;
    for (int r = 0; r < q->rewardCount; r++) {
      const QuestReward *rw = &q->rewards[r];
      if (rw->type == QUEST_REWARD_CHOICE)
        choices++;
      for (int o = 0; o < rw->optionCount; o++) {
        const Item *it = Item_Get(rw->options[o]);
        if (it != NULL && it->scienceTier > q->minTier)
          Err(c, "quest", "quest '%s' at %s rewards %s (%s)", q->id,
              TierName(q->minTier), it->name, TierName(it->scienceTier));
      }
    }
    if (choices > 1)
      Err(c, "quest", "quest '%s' has %d choice rewards (max 1)", q->id,
          choices);
    for (int d = 0; d < q->depCount; d++)
      if (q->depIndex[d] < 0)
        Err(c, "quest", "quest '%s' depends on unknown quest '%s'", q->id,
            q->depIds[d]);
  }
  for (int i = 0; i < count; i++)
    for (int j = i + 1; j < count; j++)
      if (strcmp(Quests_ByIndex(i)->id, Quests_ByIndex(j)->id) == 0)
        Err(c, "quest", "duplicate quest id '%s'", Quests_ByIndex(i)->id);
  for (int ch = 0; ch < Quests_ChapterCount(); ch++) {
    const QuestChapter *chap = Quests_ChapterByIndex(ch);
    if (Quests_ChapterQuestCount(ch) == 0)
      Err(c, "quest", "chapter '%s' has no quests", chap->id);
    if (chap->icon == ITEM_NONE)
      Err(c, "quest", "chapter '%s' has no icon", chap->id);
    for (int other = ch + 1; other < Quests_ChapterCount(); other++)
      if (strcmp(chap->id, Quests_ChapterByIndex(other)->id) == 0)
        Err(c, "quest", "duplicate chapter id '%s'", chap->id);
  }
  if (count > 0) {
    uint8_t *mark = calloc((size_t)count, 1);
    if (mark != NULL) {
      for (int i = 0; i < count; i++) {
        if (mark[i] != 0)
          continue;
        int stack[256];
        int pos[256];
        int sp = 0;
        stack[0] = i;
        pos[0] = 0;
        mark[i] = 1;
        while (sp >= 0) {
          const Quest *q = Quests_ByIndex(stack[sp]);
          if (pos[sp] >= q->depCount) {
            mark[stack[sp]] = 2;
            sp--;
            continue;
          }
          int d = q->depIndex[pos[sp]++];
          if (d < 0)
            continue;
          if (mark[d] == 1) {
            Err(c, "quest", "quest dependency cycle at '%s'", q->id);
            mark[d] = 2;
          } else if (mark[d] == 0 && sp + 1 < 256) {
            sp++;
            stack[sp] = d;
            pos[sp] = 0;
            mark[d] = 1;
          }
        }
      }
      free(mark);
    }
  }
}

static int SelfInputFind(int *parent, int i) {
  while (parent[i] != i) {
    parent[i] = parent[parent[i]];
    i = parent[i];
  }
  return i;
}

static void SelfInputUnion(int *parent, int a, int b) {
  a = SelfInputFind(parent, a);
  b = SelfInputFind(parent, b);
  if (a != b)
    parent[b] = a;
}

static bool SelfInputGuaranteed(const Recipe *r, int k) {
  return r->outputs[k].amount > 0 &&
         (r->outputChance == NULL || r->outputChance[k] >= 100);
}

static bool SelfInputProducedOnlyBy(const int *groups, int group) {
  if (groups == NULL || arrlen(groups) == 0)
    return false;
  for (int i = 0; i < (int)arrlen(groups); i++)
    if (groups[i] != group)
      return false;
  return true;
}

static bool SelfInputProducedByOther(const int *groups, int group) {
  for (int i = 0; i < (int)arrlen(groups); i++)
    if (groups[i] != group)
      return true;
  return false;
}

static bool SelfInputItemAvailable(ItemId item, int group,
                                   const unsigned char *itemAvail,
                                   int *const *itemProducers) {
  if (item == ITEM_NONE || item >= Item_Count())
    return false;
  if (itemAvail[item])
    return true;
  if (Item_IsWorldObtainable(item))
    return true;
  return SelfInputProducedByOther(itemProducers[item], group);
}

static bool SelfInputFluidAvailable(FluidId fluid, int group,
                                    const unsigned char *fluidAvail,
                                    int *const *fluidProducers) {
  if (fluid == FLUID_NONE || fluid >= Fluid_Count())
    return false;
  if (fluidAvail[fluid])
    return true;
  if (GasGen_IsCollectedFluid(fluid))
    return true;
  return SelfInputProducedByOther(fluidProducers[fluid], group);
}

static bool SelfInputIngredientAvailable(const Ingredient *ing, int group,
                                         const unsigned char *itemAvail,
                                         const unsigned char *fluidAvail,
                                         int *const *itemProducers,
                                         int *const *fluidProducers) {
  if (ing == NULL || ing->amount == 0)
    return true;
  if (ing->kind == INGREDIENT_ITEM)
    return SelfInputItemAvailable(ing->item, group, itemAvail, itemProducers);
  if (ing->kind == INGREDIENT_FLUID)
    return SelfInputFluidAvailable(ing->fluid, group, fluidAvail,
                                   fluidProducers);
  if (ing->kind == INGREDIENT_TAG) {
    for (int t = 0; t < ing->tagCount; t++) {
      int n = 0;
      const ItemId *ids = Item_TagItems(ing->tags[t], &n);
      for (int i = 0; i < n; i++)
        if (SelfInputItemAvailable(ids[i], group, itemAvail, itemProducers))
          return true;
    }
    return false;
  }
  return true;
}

static bool SelfInputIngredientOnlyGroup(const Ingredient *ing, int group,
                                         int *const *itemProducers,
                                         int *const *fluidProducers) {
  if (ing == NULL || ing->amount == 0)
    return false;
  if (ing->kind == INGREDIENT_ITEM) {
    if (Item_IsWorldObtainable(ing->item))
      return false;
    return SelfInputProducedOnlyBy(itemProducers[ing->item], group);
  }
  if (ing->kind == INGREDIENT_FLUID) {
    if (GasGen_IsCollectedFluid(ing->fluid))
      return false;
    return SelfInputProducedOnlyBy(fluidProducers[ing->fluid], group);
  }
  if (ing->kind == INGREDIENT_TAG) {
    bool any = false;
    for (int t = 0; t < ing->tagCount; t++) {
      int n = 0;
      const ItemId *ids = Item_TagItems(ing->tags[t], &n);
      for (int i = 0; i < n; i++) {
        if (Item_IsWorldObtainable(ids[i]))
          return false;
        if (!SelfInputProducedOnlyBy(itemProducers[ids[i]], group))
          return false;
        any = true;
      }
    }
    return any;
  }
  return false;
}

static void CheckMachineSelfInput(CheckCtx *c) {
  if (!CheckWants("machine-self-input"))
    return;
  int machineCount = Machine_Count();
  int recipeCount = Recipes_Count();
  if (machineCount <= 0 || recipeCount <= 0)
    return;
  int *parent = malloc((size_t)machineCount * sizeof(int));
  if (parent == NULL)
    return;
  for (int i = 0; i < machineCount; i++)
    parent[i] = i;

  struct {
    char *key;
    int value;
  } *idOwner = NULL;

  for (int i = 0; i < machineCount; i++) {
    const MachineDef *m = Machine_Get(i);
    int idCount = Machine_RecipeIdCount(m) + 1;
    for (int k = 0; k < idCount; k++) {
      const char *id = k == 0 ? m->id : Machine_RecipeIdAt(m, k - 1);
      if (id == NULL || id[0] == '\0')
        continue;
      ptrdiff_t pos = shgeti(idOwner, id);
      if (pos < 0)
        shput(idOwner, id, i);
      else
        SelfInputUnion(parent, i, idOwner[pos].value);
    }
  }

  struct {
    char *key;
    int value;
  } *idGroup = NULL;

  for (int i = 0; i < hmlen(idOwner); i++)
    shput(idGroup, idOwner[i].key, SelfInputFind(parent, idOwner[i].value));

  int *recipeGroup = malloc((size_t)recipeCount * sizeof(int));
  int **groupRecipes = calloc((size_t)machineCount, sizeof(int *));
  if (recipeGroup == NULL || groupRecipes == NULL) {
    free(recipeGroup);
    free(groupRecipes);
    hmfree(idGroup);
    hmfree(idOwner);
    free(parent);
    return;
  }
  for (int i = 0; i < recipeCount; i++) {
    recipeGroup[i] = -1;
    const Recipe *r = Recipes_Get(i);
    ptrdiff_t pos = shgeti(idGroup, r->machine);
    if (pos < 0)
      continue;
    int g = SelfInputFind(parent, idGroup[pos].value);
    recipeGroup[i] = g;
    arrput(groupRecipes[g], i);
  }

  int itemCount = (int)Item_Count();
  int fluidCount = (int)Fluid_Count();
  int **itemProducers =
      calloc((size_t)(itemCount > 0 ? itemCount : 1), sizeof(int *));
  int **fluidProducers =
      calloc((size_t)(fluidCount > 0 ? fluidCount : 1), sizeof(int *));
  if (itemProducers == NULL || fluidProducers == NULL) {
    free(itemProducers);
    free(fluidProducers);
    for (int i = 0; i < machineCount; i++)
      arrfree(groupRecipes[i]);
    free(groupRecipes);
    free(recipeGroup);
    hmfree(idGroup);
    hmfree(idOwner);
    free(parent);
    return;
  }
  for (int i = 0; i < recipeCount; i++) {
    int g = recipeGroup[i];
    if (g < 0)
      continue;
    const Recipe *r = Recipes_Get(i);
    for (int k = 0; k < r->outputCount; k++) {
      if (!SelfInputGuaranteed(r, k))
        continue;
      const Ingredient *o = &r->outputs[k];
      int **list = NULL;
      if (o->kind == INGREDIENT_ITEM && o->item < itemCount)
        list = &itemProducers[o->item];
      else if (o->kind == INGREDIENT_FLUID && o->fluid < fluidCount)
        list = &fluidProducers[o->fluid];
      if (list == NULL)
        continue;
      int len = (int)arrlen(*list);
      if (len == 0 || (*list)[len - 1] != g)
        arrput(*list, g);
    }
  }

  for (int g = 0; g < machineCount; g++) {
    int n = (int)arrlen(groupRecipes[g]);
    if (n == 0)
      continue;
    unsigned char *reachable = calloc((size_t)n, 1);
    unsigned char *itemAvail =
        calloc((size_t)(itemCount > 0 ? itemCount : 1), 1);
    unsigned char *fluidAvail =
        calloc((size_t)(fluidCount > 0 ? fluidCount : 1), 1);
    if (reachable == NULL || itemAvail == NULL || fluidAvail == NULL) {
      free(reachable);
      free(itemAvail);
      free(fluidAvail);
      continue;
    }
    bool changed = true;
    while (changed) {
      changed = false;
      for (int p = 0; p < n; p++) {
        if (reachable[p])
          continue;
        const Recipe *r = Recipes_Get(groupRecipes[g][p]);
        bool ok = true;
        for (int k = 0; k < r->inputCount && ok; k++)
          if (!SelfInputIngredientAvailable(&r->inputs[k], g, itemAvail,
                                            fluidAvail, itemProducers,
                                            fluidProducers))
            ok = false;
        if (!ok)
          continue;
        reachable[p] = 1;
        changed = true;
        for (int k = 0; k < r->outputCount; k++) {
          if (!SelfInputGuaranteed(r, k))
            continue;
          const Ingredient *o = &r->outputs[k];
          if (o->kind == INGREDIENT_ITEM && o->item < itemCount)
            itemAvail[o->item] = 1;
          else if (o->kind == INGREDIENT_FLUID && o->fluid < fluidCount)
            fluidAvail[o->fluid] = 1;
        }
      }
    }

    struct {
      char *key;
      int value;
    } *reported = NULL;

    for (int p = 0; p < n; p++) {
      if (reachable[p])
        continue;
      int ri = groupRecipes[g][p];
      const Recipe *r = Recipes_Get(ri);
      for (int k = 0; k < r->inputCount; k++) {
        const Ingredient *ing = &r->inputs[k];
        if (SelfInputIngredientAvailable(ing, g, itemAvail, fluidAvail,
                                         itemProducers, fluidProducers))
          continue;
        if (!SelfInputIngredientOnlyGroup(ing, g, itemProducers,
                                          fluidProducers))
          continue;
        char ingText[160];
        IngredientText(ing, ingText, sizeof(ingText));
        char key[192];
        snprintf(key, sizeof(key), "%d|%s", g, ingText);
        if (shgeti(reported, key) >= 0)
          continue;
        shput(reported, key, 1);
        Err(c, "machine-self-input",
            "%srecipe #%d (%s) needs '%s' but %s is its only producer and "
            "cannot bootstrap it",
            RecipeLoc(r), ri, r->machine, ingText, r->machine);
      }
    }
    hmfree(reported);
    free(reachable);
    free(itemAvail);
    free(fluidAvail);
  }

  for (int i = 0; i < itemCount; i++)
    arrfree(itemProducers[i]);
  for (int i = 0; i < fluidCount; i++)
    arrfree(fluidProducers[i]);
  free(itemProducers);
  free(fluidProducers);
  for (int i = 0; i < machineCount; i++)
    arrfree(groupRecipes[i]);
  free(groupRecipes);
  free(recipeGroup);
  hmfree(idGroup);
  hmfree(idOwner);
  free(parent);
}

int Game_CheckSelfInput(FILE *out) {
  if (out == NULL)
    out = stdout;
  CheckCtx c = {.out = out, .errors = 0, .warnings = 0};
  CheckMachineSelfInput(&c);
  return c.errors;
}

int Game_CheckData(FILE *out) {
  if (out == NULL)
    out = stdout;
  CheckCtx c = {.out = out, .errors = 0, .warnings = 0};
  CheckMachineExists(&c);
  CheckRecipeShape(&c);
  CheckTags(&c);
  CheckCapacity(&c);
  CheckMachineSelfInput(&c);
  CheckDuplicates(&c);
  CheckShadowed(&c);
  CheckRecipeTiers(&c);
  CheckMachineItemTiers(&c);
  CheckQuests(&c);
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
