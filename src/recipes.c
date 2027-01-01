#include "recipes.h"
#include "strbuf.h"
#include "machines.h"
#include "items.h"
#include "json.h"
#include "world.h"
#include "capability.h"
#include "registry_cook.h"
#include "deps/raylib.h"
#include "deps/stb_ds.h"
#include <ctype.h>
#include <string.h>
#include <strings.h>
#include <stdio.h>
#include <stdarg.h>
#include <stdlib.h>
#include "energy_tier.h"

static Recipe *recipes;
static int recipeCount;

typedef struct {
  char text[192];
} RecipeParseError;

static RecipeParseError *recipeParseErrors;

static void RecipeParseErrorRecord(const char *file, int line,
                                   const char *field, const char *fmt, ...) {
  RecipeParseError e = {0};
  int n = snprintf(e.text, sizeof(e.text), "%s:%d: %s ", file, line, field);
  if (n < 0)
    return;
  size_t off = (size_t)n < sizeof(e.text) ? (size_t)n : sizeof(e.text) - 1;
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(e.text + off, sizeof(e.text) - off, fmt, ap);
  va_end(ap);
  arrpush(recipeParseErrors, e);
}

static void RecipeNameNormalize(const char *in, char *out, size_t cap) {
  size_t n = 0;
  if (in == NULL)
    in = "";
  for (const char *p = in; *p != '\0' && n + 1 < cap; p++) {
    char ch = *p == '_' ? ' ' : *p;
    out[n++] = (char)tolower((unsigned char)ch);
  }
  out[n] = '\0';
}

static bool IngredientLabel(const Ingredient *ing, char *out, size_t cap) {
  if (ing == NULL || ing->amount == 0)
    return false;
  if (ing->kind == INGREDIENT_ITEM) {
    const Item *it = Item_Get(ing->item);
    if (it == NULL)
      return false;
    snprintf(out, cap, "%s",
             it->displayName != NULL ? it->displayName : it->name);
    return true;
  }
  if (ing->kind == INGREDIENT_FLUID) {
    const Fluid *fl = Fluid_Get(ing->fluid);
    if (fl == NULL)
      return false;
    snprintf(out, cap, "%s",
             fl->displayName != NULL ? fl->displayName : fl->name);
    return true;
  }
  if (ing->kind == INGREDIENT_TAG) {
    if (ing->tagCount <= 0)
      return false;
    size_t n = 0;
    out[0] = '\0';
    for (int t = 0; t < ing->tagCount && n + 1 < cap; t++)
      n += (size_t)snprintf(out + n, cap - n, "%s%s", t > 0 ? "," : "",
                            ing->tags[t]);
    return true;
  }
  return false;
}

static void PrintIngredientList(const Ingredient *ings, int count) {
  bool first = true;
  for (int i = 0; i < count; i++) {
    char label[96];
    if (!IngredientLabel(&ings[i], label, sizeof(label)))
      continue;
    if (!first)
      printf(" + ");
    first = false;
    if (ings[i].kind == INGREDIENT_FLUID)
      printf("%llu mB %s", (unsigned long long)ings[i].amount, label);
    else if (ings[i].kind == INGREDIENT_TAG)
      printf("#%s x%llu", label, (unsigned long long)ings[i].amount);
    else
      printf("%llu %s", (unsigned long long)ings[i].amount, label);
  }
}

static bool RecipeMatchesQuery(const Recipe *r, const char *needle,
                               bool usesOnly, bool exact) {
  const Ingredient *list = usesOnly ? r->inputs : r->outputs;
  int n = usesOnly ? r->inputCount : r->outputCount;
  for (int i = 0; i < n; i++) {
    char label[96];
    char norm[96];
    if (!IngredientLabel(&list[i], label, sizeof(label)))
      continue;
    RecipeNameNormalize(label, norm, sizeof(norm));
    if (exact ? strcmp(norm, needle) == 0 : strstr(norm, needle) != NULL)
      return true;
  }
  return false;
}

static void PrintRecipeMatch(int index, const Recipe *r) {
  printf("#%d %s %s %ut m%d%s [%s:%d]: ", index, r->machine,
         VoltageTier_Name((VoltageTier)r->voltageFloor), r->time, (int)r->mode,
         r->shaped ? " shaped" : "", r->file, (int)r->line);
  if (r->euPerTick > 0)
    printf("[%llueu/t] ", (unsigned long long)r->euPerTick);
  PrintIngredientList(r->inputs, r->inputCount);
  printf(" -> ");
  PrintIngredientList(r->outputs, r->outputCount);
  printf("\n");
}

int Recipes_PrintMatches(const char *query, bool usesOnly) {
  char needle[96];
  RecipeNameNormalize(query, needle, sizeof(needle));
  if (needle[0] == '\0')
    return 0;
  for (int pass = 0; pass < 2; pass++) {
    bool exact = pass == 0;
    int found = 0;
    for (int i = 0; i < recipeCount; i++) {
      const Recipe *r = &recipes[i];
      if (!RecipeMatchesQuery(r, needle, usesOnly, exact))
        continue;
      PrintRecipeMatch(i, r);
      found++;
    }
    if (found > 0)
      return found;
  }
  return 0;
}

static ItemId QueryFindItem(const char *name) {
  ItemId id = Item_FromName(name);
  if (id != ITEM_NONE)
    return id;
  for (ItemId i = 1; i < Item_Count(); i++) {
    const Item *it = Item_Get(i);
    if (it == NULL)
      continue;
    if (it->name != NULL && strcasecmp(it->name, name) == 0)
      return i;
    if (it->displayName != NULL && strcasecmp(it->displayName, name) == 0)
      return i;
  }
  return ITEM_NONE;
}

static BlockId QueryFindBlock(const char *name) {
  BlockId id = Block_FromName(name);
  if (id != BLOCK_AIR)
    return id;
  for (BlockId i = 1; i < Block_Count(); i++) {
    BlockType *bt = Block_GetType(i);
    if (bt != NULL && bt->name != NULL && strcasecmp(bt->name, name) == 0)
      return i;
  }
  return BLOCK_AIR;
}

static const MachineDef *QueryFindMachine(const char *name) {
  const MachineDef *m = Machine_Find(name);
  if (m != NULL)
    return m;
  for (int i = 0; i < Machine_Count(); i++) {
    const MachineDef *c = Machine_Get(i);
    if (c != NULL && c->name[0] != '\0' && strcasecmp(c->name, name) == 0)
      return c;
  }
  return NULL;
}

static void QueryRecipeCounts(bool itemKind, uint32_t id, int *produced,
                              int *used) {
  *produced = 0;
  *used = 0;
  for (int i = 0; i < recipeCount; i++) {
    const Recipe *r = &recipes[i];
    bool p = false, u = false;
    for (int k = 0; k < r->outputCount && !p; k++) {
      const Ingredient *ing = &r->outputs[k];
      p = itemKind ? (ing->kind == INGREDIENT_ITEM && ing->item == id)
                   : (ing->kind == INGREDIENT_FLUID && ing->fluid == id);
    }
    for (int k = 0; k < r->inputCount && !u; k++) {
      const Ingredient *ing = &r->inputs[k];
      u = itemKind ? (ing->kind == INGREDIENT_ITEM && ing->item == id)
                   : (ing->kind == INGREDIENT_FLUID && ing->fluid == id);
    }
    if (p)
      (*produced)++;
    if (u)
      (*used)++;
  }
}

int Registry_QueryPrint(const char *kind, const char *name) {
  if (kind == NULL || name == NULL)
    return 1;
  if (strcmp(kind, "item") == 0) {
    ItemId id = QueryFindItem(name);
    if (id == ITEM_NONE) {
      fprintf(stderr, "no item '%s'\n", name);
      return 1;
    }
    const Item *it = Item_Get(id);
    int produced = 0, used = 0;
    QueryRecipeCounts(true, id, &produced, &used);
    printf("item: %s\n", it->name);
    printf("id: %d\n", (int)id);
    printf("display: %s\n",
           it->displayName != NULL ? it->displayName : it->name);
    printf("tier: %s\n", VoltageTier_Name((VoltageTier)it->scienceTier));
    printf("tags: %s\n", it->tags != NULL ? it->tags : "");
    printf("maxStack: %u\n", (unsigned)it->maxStack);
    if (it->blockId != 0) {
      BlockType *bt = Block_GetType(it->blockId);
      printf("block: %s\n", bt != NULL && bt->name != NULL ? bt->name : "?");
    }
    printf("recipes: produced by %d, used by %d\n", produced, used);
    return 0;
  }
  if (strcmp(kind, "fluid") == 0) {
    FluidId id = Fluid_FromName(name);
    if (id == FLUID_NONE) {
      fprintf(stderr, "no fluid '%s'\n", name);
      return 1;
    }
    const Fluid *fl = Fluid_Get(id);
    int produced = 0, used = 0;
    QueryRecipeCounts(false, id, &produced, &used);
    Color col = Fluid_Color(id);
    printf("fluid: %s\n", fl->name);
    printf("id: %d\n", (int)id);
    printf("display: %s\n",
           fl->displayName != NULL ? fl->displayName : fl->name);
    printf("tier: %s\n", VoltageTier_Name((VoltageTier)fl->scienceTier));
    printf("color: #%02X%02X%02X\n", col.r, col.g, col.b);
    printf("tooltip: %s\n", fl->tooltip != NULL ? fl->tooltip : "");
    printf("recipes: produced by %d, used by %d\n", produced, used);
    return 0;
  }
  if (strcmp(kind, "machine") == 0) {
    const MachineDef *m = QueryFindMachine(name);
    if (m == NULL) {
      fprintf(stderr, "no machine '%s'\n", name);
      return 1;
    }
    printf("machine: %s\n", m->name);
    printf("id: %s\n", m->id);
    printf("tier: %s\n", VoltageTier_Name((VoltageTier)m->voltageTier));
    printf("slots: %d (in %d, out %d)\n", m->slotCount, m->inputSlots,
           m->outputSlots);
    printf("fluid tanks: %d\n", m->fluidTankCount);
    printf("energy storages: %d\n", m->energyStorageCount);
    printf("recipe id: %s\n", m->recipeId != NULL ? m->recipeId : m->id);
    printf("multiblock: %s\n", m->multiblock != NULL ? "yes" : "no");
    if (m->multiblock != NULL)
      printf("patterns: %d\n", m->multiblock->patternCount);
    return 0;
  }
  if (strcmp(kind, "block") == 0) {
    BlockId id = QueryFindBlock(name);
    if (id == BLOCK_AIR) {
      fprintf(stderr, "no block '%s'\n", name);
      return 1;
    }
    BlockType *bt = Block_GetType(id);
    printf("block: %s\n", bt->name);
    printf("id: %d\n", (int)id);
    printf("tier: %s\n", VoltageTier_Name((VoltageTier)bt->minTier));
    printf("hardness: %.2f\n", bt->hardness);
    if (bt->machineIndex >= 0) {
      const MachineDef *m = Machine_Get(bt->machineIndex);
      if (m != NULL)
        printf("machine: %s\n", m->id);
    }
    if (bt->busKind != BUS_NONE)
      printf("busKind: %d\n", bt->busKind);
    if (bt->dropItemName != NULL)
      printf("drop: %s\n", bt->dropItemName);
    else if (bt->drop != BLOCK_AIR) {
      BlockType *dt = Block_GetType(bt->drop);
      if (dt != NULL && dt->name != NULL)
        printf("drop: %s\n", dt->name);
    }
    printf("tags: %s\n", bt->tags != NULL ? bt->tags : "");
    return 0;
  }
  if (strcmp(kind, "recipe") == 0) {
    char *end = NULL;
    long index = strtol(name, &end, 10);
    if (end == name || *end != '\0' || index < 0 || index >= recipeCount) {
      fprintf(stderr, "no recipe #%s\n", name);
      return 1;
    }
    const Recipe *r = Recipes_Get((int)index);
    if (r == NULL)
      return 1;
    printf("recipe: #%ld\n", index);
    printf("machine: %s\n", r->machine);
    printf("tier: %s\n", VoltageTier_Name((VoltageTier)r->voltageFloor));
    printf("science tier: %s\n", VoltageTier_Name((VoltageTier)r->scienceTier));
    printf("time: %u\n", r->time);
    printf("mode: %d\n", (int)r->mode);
    printf("eu/t: %llu\n", (unsigned long long)r->euPerTick);
    printf("source: %s:%d\n", r->file, (int)r->line);
    printf("inputs: ");
    PrintIngredientList(r->inputs, r->inputCount);
    printf("\noutputs: ");
    PrintIngredientList(r->outputs, r->outputCount);
    printf("\n");
    return 0;
  }
  fprintf(stderr,
          "unknown query kind '%s' (item, fluid, machine, block, recipe)\n",
          kind);
  return 1;
}

int Recipes_ParseErrorCount(void) { return (int)arrlen(recipeParseErrors); }

const char *Recipes_ParseErrorAt(int index) {
  if (index < 0 || index >= (int)arrlen(recipeParseErrors))
    return "";
  return recipeParseErrors[index].text;
}

static void Recipes_InvalidateLookupCaches(void);

static MachineDef *machines;
static int machineCount;

static struct {
  char *key;
  int value;
} *machineIdMap;

static bool machineIdMapReady;

typedef struct {
  int key;
  int *items;
  int count;
  int cap;
  bool used;
} RecipeKeyList;

typedef struct {
  int *items;
  int count;
  int cap;
  int *wildcard;
  int wildcardCount;
  int wildcardCap;
  RecipeKeyList *keyTable;
  int keyTableMask;
  int keyCount;
} RecipeBucket;

static RecipeBucket *machineBuckets;

static void RecipeIntListPush(int **arr, int *count, int *cap, int value) {
  if (*count == *cap) {
    int nc = *cap == 0 ? 16 : *cap * 2;
    int *ni = realloc(*arr, (size_t)nc * sizeof(int));
    if (ni == NULL)
      return;
    *arr = ni;
    *cap = nc;
  }
  (*arr)[(*count)++] = value;
}

static void RecipeBucket_Reset(RecipeBucket *b) {
  free(b->items);
  b->items = NULL;
  b->count = 0;
  b->cap = 0;
  free(b->wildcard);
  b->wildcard = NULL;
  b->wildcardCount = 0;
  b->wildcardCap = 0;
  if (b->keyTable != NULL) {
    int size = b->keyTableMask + 1;
    for (int i = 0; i < size; i++)
      free(b->keyTable[i].items);
    free(b->keyTable);
    b->keyTable = NULL;
  }
  b->keyTableMask = 0;
  b->keyCount = 0;
}

static void RecipeBucket_Push(RecipeBucket *b, int index) {
  RecipeIntListPush(&b->items, &b->count, &b->cap, index);
}

static void RecipeBucket_GrowKeys(RecipeBucket *b) {
  int newSize = b->keyTableMask == 0 ? 16 : (b->keyTableMask + 1) * 2;
  RecipeKeyList *old = b->keyTable;
  int oldSize = old != NULL ? b->keyTableMask + 1 : 0;
  RecipeKeyList *nt = calloc((size_t)newSize, sizeof(RecipeKeyList));
  if (nt == NULL)
    return;
  b->keyTable = nt;
  b->keyTableMask = newSize - 1;
  for (int i = 0; i < oldSize; i++) {
    if (!old[i].used)
      continue;
    uint32_t h = (uint32_t)old[i].key * 2654435761u;
    int idx = (int)((h ^ (h >> 16)) & (uint32_t)b->keyTableMask);
    while (b->keyTable[idx].used)
      idx = (idx + 1) & b->keyTableMask;
    b->keyTable[idx] = old[i];
  }
  free(old);
}

static RecipeKeyList *RecipeBucket_KeyList(RecipeBucket *b, int key,
                                           bool create) {
  if (create &&
      (b->keyTable == NULL || (b->keyCount + 1) * 2 > b->keyTableMask + 1))
    RecipeBucket_GrowKeys(b);
  if (b->keyTable == NULL)
    return NULL;
  uint32_t h = (uint32_t)key * 2654435761u;
  int idx = (int)((h ^ (h >> 16)) & (uint32_t)b->keyTableMask);
  while (b->keyTable[idx].used && b->keyTable[idx].key != key)
    idx = (idx + 1) & b->keyTableMask;
  RecipeKeyList *e = &b->keyTable[idx];
  if (!e->used) {
    if (!create)
      return NULL;
    e->used = true;
    e->key = key;
    e->items = NULL;
    e->count = 0;
    e->cap = 0;
    b->keyCount++;
  }
  return e;
}

static void RecipeBucket_IndexRecipe(RecipeBucket *b, const Recipe *r,
                                     int index) {
  if (r->shaped) {
    RecipeIntListPush(&b->wildcard, &b->wildcardCount, &b->wildcardCap, index);
    return;
  }
  int idsLen = r->inputCount > 0 ? r->inputCount : 1;
  int ids[idsLen];
  int nIds = 0;
  for (int j = 0; j < r->inputCount; j++) {
    const Ingredient *ing = &r->inputs[j];
    if (ing->kind != INGREDIENT_ITEM || ing->amount == 0 ||
        ing->item == ITEM_NONE)
      continue;
    bool seen = false;
    for (int k = 0; k < nIds; k++)
      if (ids[k] == (int)ing->item)
        seen = true;
    if (!seen)
      ids[nIds++] = (int)ing->item;
  }
  if (nIds == 0) {
    RecipeIntListPush(&b->wildcard, &b->wildcardCount, &b->wildcardCap, index);
    return;
  }
  for (int k = 0; k < nIds; k++) {
    RecipeKeyList *list = RecipeBucket_KeyList(b, ids[k], true);
    if (list != NULL)
      RecipeIntListPush(&list->items, &list->count, &list->cap, index);
  }
}

void Recipes_Register(Recipe recipe) {
  Recipes_InvalidateLookupCaches();
  int index = recipeCount;
  arrpush(recipes, recipe);
  recipeCount = (int)arrlen(recipes);
  int mi = Machine_FindIndex(recipe.machine);
  if (mi >= 0) {
    RecipeBucket_Push(&machineBuckets[mi], index);
    RecipeBucket_IndexRecipe(&machineBuckets[mi], &recipes[index], index);
  }
}

int Recipes_Count(void) { return recipeCount; }

const Recipe *Recipes_Get(int index) {
  if (index < 0 || index >= recipeCount)
    return NULL;
  return &recipes[index];
}

Recipe *Recipes_GetMutable(int index) {
  if (index < 0 || index >= recipeCount)
    return NULL;
  return &recipes[index];
}

static void CopyMachineName(char *dst, size_t cap, const char *src) {
  if (src == NULL)
    src = RECIPE_MACHINE_CRAFTING_TABLE;
  strncpy(dst, src, cap - 1);
  dst[cap - 1] = 0;
}

static void CopyTag(char *dst, const char *src) {
  if (src == NULL)
    src = "";
  strncpy(dst, src, RECIPE_TAG_LEN - 1);
  dst[RECIPE_TAG_LEN - 1] = 0;
}

static void Ingredient_Free(Ingredient *ing) {
  if (ing == NULL)
    return;
  free(ing->tags);
  ing->tags = NULL;
  ing->tagCount = 0;
}

static void Recipe_Free(Recipe *r) {
  if (r == NULL)
    return;
  for (int i = 0; i < r->inputCount; i++)
    Ingredient_Free(&r->inputs[i]);
  for (int i = 0; i < r->outputCount; i++)
    Ingredient_Free(&r->outputs[i]);
  free(r->inputs);
  free(r->outputs);
  free(r->outputChance);
  free(r->inputNonconsumable);
  r->inputs = NULL;
  r->outputs = NULL;
  r->outputChance = NULL;
  r->inputNonconsumable = NULL;
  r->inputCount = 0;
  r->outputCount = 0;
}

static void Recipes_Clear(void) {
  Recipes_InvalidateLookupCaches();
  for (int i = 0; i < (int)arrlen(recipes); i++)
    Recipe_Free(&recipes[i]);
  arrsetlen(recipes, 0);
  recipeCount = 0;
}

static bool IngredientFromJson(const Json *j, Ingredient *out, const char *path,
                               int recipeIndex, const char *field) {
  memset(out, 0, sizeof(*out));
  if (j == NULL || Json_IsNull(j))
    return true;
  if (Json_Type(j) != JSON_OBJECT) {
    TraceLog(LOG_WARNING, "[recipes] %s[%d].%s must be object", path,
             recipeIndex, field);
    return false;
  }
  const char *item = Json_Str(Json_Get(j, "item"));
  const char *fluid = Json_Str(Json_Get(j, "fluid"));
  const Json *tag = Json_Get(j, "tag");
  if (tag == NULL)
    tag = Json_Get(j, "tags");
  double count = Json_Num(Json_Get(j, "count"), 1);

  if (item != NULL) {
    ItemId id = Item_FromName(item);
    if (id == ITEM_NONE) {
      TraceLog(LOG_WARNING, "[recipes] %s[%d].%s unknown item '%s'", path,
               recipeIndex, field, item);
      return false;
    }
    if (count < 1 || count > 9.0e15) {
      TraceLog(LOG_WARNING, "[recipes] %s[%d].%s invalid count %.0f for '%s'",
               path, recipeIndex, field, count, item);
      return false;
    }
    out->kind = INGREDIENT_ITEM;
    out->item = id;
    out->amount = (uint64_t)count;
    return true;
  }

  if (fluid != NULL) {
    FluidId id = Fluid_FromName(fluid);
    if (id == FLUID_NONE) {
      TraceLog(LOG_WARNING, "[recipes] %s[%d].%s unknown fluid '%s'", path,
               recipeIndex, field, fluid);
      return false;
    }
    double amount = Json_Num(Json_Get(j, "amount"), 0);
    if (amount < 1 || amount > 4294967295.0) {
      TraceLog(LOG_WARNING, "[recipes] %s[%d].%s invalid amount %.0f for '%s'",
               path, recipeIndex, field, amount, fluid);
      return false;
    }
    out->kind = INGREDIENT_FLUID;
    out->fluid = id;
    out->amount = (uint64_t)amount;
    return true;
  }

  if (tag != NULL) {
    if (count < 1 || count > 9.0e15) {
      TraceLog(LOG_WARNING, "[recipes] %s[%d].%s invalid count %.0f", path,
               recipeIndex, field, count);
      return false;
    }
    out->kind = INGREDIENT_TAG;
    out->amount = (uint64_t)count;
    const char *single = Json_Type(tag) == JSON_STRING ? Json_Str(tag) : NULL;
    int validTags = 0;
    if (single != NULL) {
      validTags = 1;
    } else if (Json_Type(tag) == JSON_ARRAY) {
      int tn = Json_Len(tag);
      for (int t = 0; t < tn; t++) {
        const char *s = Json_Str(Json_At(tag, t));
        if (s != NULL && s[0] != 0)
          validTags++;
      }
    }
    if (validTags > 0) {
      out->tags = calloc((size_t)validTags, RECIPE_TAG_LEN);
      if (out->tags == NULL)
        return false;
      int written = 0;
      if (single != NULL) {
        CopyTag(out->tags[written++], single);
      } else {
        int tn = Json_Len(tag);
        for (int t = 0; t < tn && written < validTags; t++) {
          const char *s = Json_Str(Json_At(tag, t));
          if (s != NULL && s[0] != 0)
            CopyTag(out->tags[written++], s);
        }
      }
      out->tagCount = written;
    }
    if (out->tagCount == 0) {
      TraceLog(LOG_WARNING, "[recipes] %s[%d].%s has no valid tags", path,
               recipeIndex, field);
      return false;
    }
    return true;
  }

  TraceLog(LOG_WARNING, "[recipes] %s[%d].%s needs item, fluid or tag", path,
           recipeIndex, field);
  return false;
}

static bool RecipeEnergyFromJson(const Json *j, Recipe *r, const char *path,
                                 int recipeIndex) {
  r->energyType = RECIPE_ENERGY_NONE;
  r->euPerTick = 0;
  r->voltageFloor = 0;
  const Json *e = Json_Get(j, "energy");
  if (e == NULL || Json_IsNull(e))
    return true;
  if (Json_Type(e) != JSON_OBJECT) {
    TraceLog(LOG_WARNING, "[recipes] %s[%d].energy must be object", path,
             recipeIndex);
    return false;
  }
  const char *type = Json_Str(Json_Get(e, "type"));
  if (type == NULL || strcasecmp(type, "eu") == 0) {
    r->energyType = RECIPE_ENERGY_EU;
  } else if (strcasecmp(type, "none") == 0) {
    r->energyType = RECIPE_ENERGY_NONE;
  } else {
    TraceLog(LOG_WARNING, "[recipes] %s[%d].energy.type unknown '%s'", path,
             recipeIndex, type);
    return false;
  }
  double eu = Json_Num(Json_Get(e, "euPerTick"), 0);
  if (r->energyType == RECIPE_ENERGY_EU) {
    if (eu <= 0) {
      TraceLog(LOG_WARNING, "[recipes] %s[%d].energy.euPerTick invalid", path,
               recipeIndex);
      return false;
    }
    r->euPerTick = (uint64_t)eu;
  } else {
    r->euPerTick = eu > 0 ? (uint64_t)eu : 0;
  }
  const Json *mt = Json_Get(e, "minTier");
  if (mt && !Json_IsNull(mt)) {
    if (Json_Type(mt) == JSON_STRING) {
      const VoltageTierDef *def = VoltageTier_Find(Json_Str(mt));
      if (!def) {
        TraceLog(LOG_WARNING, "[recipes] %s[%d].energy.minTier unknown '%s'",
                 path, recipeIndex, Json_Str(mt));
        return false;
      }
      r->voltageFloor = (uint8_t)def->tier;
    } else if (Json_Type(mt) == JSON_NUM) {
      int t = (int)Json_Num(mt, -1);
      if (t < 0 || t >= VOLT_COUNT) {
        TraceLog(LOG_WARNING, "[recipes] %s[%d].energy.minTier invalid", path,
                 recipeIndex);
        return false;
      }
      r->voltageFloor = (uint8_t)t;
    } else {
      TraceLog(LOG_WARNING, "[recipes] %s[%d].energy.minTier invalid", path,
               recipeIndex);
      return false;
    }
  } else {
    r->voltageFloor = 0;
  }
  if (r->energyType == RECIPE_ENERGY_NONE) {
    r->euPerTick = 0;
    r->voltageFloor = 0;
  }
  return true;
}

static bool RecipeHasFluid(const Recipe *r) {
  for (int i = 0; i < r->inputCount; i++)
    if (r->inputs[i].kind == INGREDIENT_FLUID && r->inputs[i].amount > 0)
      return true;
  for (int i = 0; i < r->outputCount; i++)
    if (r->outputs[i].kind == INGREDIENT_FLUID && r->outputs[i].amount > 0)
      return true;
  return false;
}

static void Recipes_LoadFileInternal(const char *path, bool reset) {
  if (reset) {
    Recipes_Clear();
    for (int i = 0; i < (int)arrlen(machineBuckets); i++)
      RecipeBucket_Reset(&machineBuckets[i]);
  }

  Json *root = Json_ParseFile(path);
  if (root == NULL) {
    const JsonError *err = Json_LastError();
    TraceLog(LOG_WARNING, "[recipes] failed to parse %s:%d:%d: %s", path,
             err->line, err->column, err->message);
    return;
  }

  const Json *arr = Json_RootArray(root, "recipes");
  int n = Json_Len(arr);
  for (int i = 0; i < n; i++) {
    const Json *j = Json_At(arr, i);
    if (j == NULL)
      continue;

    Recipe r;
    memset(&r, 0, sizeof(r));
    const char *machine = Json_Str(Json_Get(j, "machine"));
    CopyMachineName(r.machine, sizeof(r.machine), machine);
    bool ok = true;
    if (Machine_Find(r.machine) == NULL) {
      TraceLog(LOG_WARNING, "[recipes] %s[%d] unknown machine '%s'", path, i,
               r.machine);
      ok = false;
    }
    r.shaped = Json_Bool(Json_Get(j, "shaped"), false);
    r.time = (unsigned int)Json_Num(Json_Get(j, "time"), 0);
    const Json *modeJson = Json_Get(j, "mode");
    if (modeJson != NULL && !Json_IsNull(modeJson)) {
      int mode = (int)Json_Num(modeJson, -1);
      if (mode < 0 || mode > 255) {
        TraceLog(LOG_WARNING, "[recipes] %s[%d].mode invalid", path, i);
        ok = false;
      } else {
        r.mode = (uint8_t)mode;
      }
    }
    if (!RecipeEnergyFromJson(j, &r, path, i)) {
      ok = false;
    }
    const Json *techTierJson = Json_Get(j, "tier");
    if (techTierJson == NULL)
      techTierJson = Json_Get(j, "tech");
    if (techTierJson != NULL) {
      if (Json_Type(techTierJson) == JSON_STRING) {
        const VoltageTierDef *td = VoltageTier_Find(Json_Str(techTierJson));
        if (td != NULL)
          r.scienceTier = (uint8_t)td->tier;
      } else {
        int t = (int)Json_Num(techTierJson, 0);
        if (t >= 0 && t < VOLT_COUNT)
          r.scienceTier = (uint8_t)t;
      }
    }
    const Json *inputs = Json_Get(j, "inputs");
    if (inputs == NULL)
      inputs = Json_Get(j, "reqs");
    int inN = inputs != NULL ? Json_Len(inputs) : 0;
    if (inN > 0) {
      r.inputs = calloc((size_t)inN, sizeof(Ingredient));
      if (r.inputs == NULL)
        ok = false;
    }
    r.inputCount = ok ? inN : 0;
    for (int c = 0; c < inN && ok; c++)
      ok = IngredientFromJson(Json_At(inputs, c), &r.inputs[c], path, i,
                              "inputs");

    const Json *outputs = Json_Get(j, "outputs");
    int outN = 0;
    if (outputs != NULL && Json_Len(outputs) > 0) {
      outN = Json_Len(outputs);
      r.outputs = calloc((size_t)outN, sizeof(Ingredient));
      r.outputChance = calloc((size_t)outN, sizeof(uint8_t));
      if (r.outputs == NULL || r.outputChance == NULL)
        ok = false;
      int kept = 0;
      for (int c = 0; c < outN; c++) {
        const Json *oj = Json_At(outputs, c);
        Ingredient ing = {0};
        double chance = Json_Num(Json_Get(oj, "chance"), 100);
        if (!IngredientFromJson(oj, &ing, path, i, "outputs")) {
          if (chance >= 100) {
            ok = false;
            break;
          }
          continue;
        }
        if (chance < 0)
          chance = 0;
        if (chance > 100)
          chance = 100;
        r.outputs[kept] = ing;
        r.outputChance[kept] = (uint8_t)chance;
        kept++;
      }
      outN = kept;
    } else {
      outN = 1;
      r.outputs = calloc(1, sizeof(Ingredient));
      r.outputChance = calloc(1, sizeof(uint8_t));
      if (r.outputs == NULL || r.outputChance == NULL)
        ok = false;
      if (ok)
        ok = IngredientFromJson(Json_Get(j, "result"), &r.outputs[0], path, i,
                                "result") &&
             r.outputs[0].amount > 0;
      if (r.outputChance != NULL)
        r.outputChance[0] = 100;
      if (!ok)
        TraceLog(LOG_WARNING, "[recipes] %s[%d] missing valid output", path, i);
    }
    r.outputCount = outN;

    for (int c = 0; ok && c < r.outputCount; c++) {
      if (r.outputs[c].amount == 0)
        continue;
      if (r.outputs[c].kind == INGREDIENT_TAG) {
        TraceLog(LOG_WARNING, "[recipes] %s[%d] output %d cannot be a tag",
                 path, i, c);
        ok = false;
      }
    }
    if (ok && r.shaped && RecipeHasFluid(&r)) {
      TraceLog(LOG_WARNING, "[recipes] %s[%d] shaped recipe cannot use fluids",
               path, i);
      ok = false;
    }

    bool hasIn = false, hasOut = false;
    for (int c = 0; c < r.inputCount; c++)
      if (r.inputs[c].amount > 0)
        hasIn = true;
    for (int c = 0; c < r.outputCount; c++)
      if (r.outputs[c].amount > 0)
        hasOut = true;
    if (!hasIn || !hasOut) {
      TraceLog(LOG_WARNING, "[recipes] %s[%d] skipped: empty inputs/outputs",
               path, i);
      ok = false;
    }
    if (ok)
      Recipes_Register(r);
    else
      Recipe_Free(&r);
  }

  Json_Free(root);
}

void Machines_Init(void) {
  MachineDef crafting = {0};
  CopyMachineName(crafting.id, sizeof(crafting.id),
                  RECIPE_MACHINE_CRAFTING_TABLE);
  CopyMachineName(crafting.name, sizeof(crafting.name), "Crafting Table");
  crafting.inputSlots = 9;
  crafting.outputSlots = 1;
  crafting.slotCount = 10;
  MachineSlot *craftingSlots = calloc(10, sizeof(MachineSlot));
  if (craftingSlots == NULL)
    return;
  for (int i = 0; i < 9; i++)
    craftingSlots[i].role = MACHINE_SLOT_INPUT;
  craftingSlots[9].role = MACHINE_SLOT_OUTPUT;
  craftingSlots[9].takeOnly = true;
  crafting.slots = craftingSlots;
  Machine_Register(crafting);
  free(craftingSlots);
}

void Recipes_LoadFile(const char *path) {
  Recipes_LoadFileInternal(path, true);
}

void Recipes_LoadFileAppend(const char *path) {
  Recipes_LoadFileInternal(path, false);
}

typedef struct {
  const char *machine;
  const RecipeDef *def;
} QueuedRecipeDef;

static QueuedRecipeDef *queuedRecipeDefs;
static int queuedRecipeDefCount;
static int queuedRecipeDefCap;
static int recipeDefErrorCount;

static void Recipes_QueueOne(const char *machine, const RecipeDef *def) {
  if (def == NULL)
    return;
  if (queuedRecipeDefCount + 1 > queuedRecipeDefCap) {
    int cap = queuedRecipeDefCap > 0 ? queuedRecipeDefCap : 64;
    while (cap < queuedRecipeDefCount + 1)
      cap *= 2;
    QueuedRecipeDef *grown =
        realloc(queuedRecipeDefs, (size_t)cap * sizeof(*grown));
    if (grown == NULL)
      return;
    queuedRecipeDefs = grown;
    queuedRecipeDefCap = cap;
  }
  queuedRecipeDefs[queuedRecipeDefCount++] = (QueuedRecipeDef){machine, def};
}

void Recipes_QueueDefsFor(const char *machine, const RecipeDef *defs,
                          int count) {
  if (RegistryCook_IsActive())
    return;
  if (defs == NULL || count <= 0)
    return;
  for (int i = 0; i < count; i++)
    Recipes_QueueOne(machine, &defs[i]);
}

static void RecipeDef_TitleWords(char *dst, size_t cap, const char *src) {
  size_t o = 0;
  bool wordStart = true;
  for (const char *p = src; *p != '\0' && o + 1 < cap; p++) {
    if (*p == '_') {
      dst[o++] = ' ';
      wordStart = true;
    } else if (wordStart) {
      dst[o++] = (char)toupper((unsigned char)*p);
      wordStart = false;
    } else {
      dst[o++] = *p;
    }
  }
  dst[o] = '\0';
}

typedef struct {
  ItemId *ids;
  int count;
  int cap;
  int itemCount;
} RecipeTagItems;

typedef struct {
  char *key;
  RecipeTagItems value;
} RecipeTagMapEntry;

static RecipeTagMapEntry *recipeTagItems;

static RecipeTagItems *RecipeTagItemsFor(const char *tag) {
  int ic = (int)Item_Count();
  RecipeTagMapEntry *entry = shgetp_null(recipeTagItems, tag);
  if (entry != NULL && entry->value.itemCount == ic)
    return &entry->value;
  if (entry == NULL) {
    char *key = strdup(tag);
    if (key == NULL)
      return NULL;
    RecipeTagItems empty = {0};
    shput(recipeTagItems, key, empty);
    entry = shgetp_null(recipeTagItems, tag);
    if (entry == NULL) {
      free(key);
      return NULL;
    }
  }
  RecipeTagItems *e = &entry->value;
  e->count = 0;
  e->itemCount = ic;
  int tagCount = 0;
  const ItemId *tagged = Item_TagItems(tag, &tagCount);
  for (int ti = 0; ti < tagCount; ti++) {
    ItemId id = tagged[ti];
    if (e->count >= e->cap) {
      int nc = e->cap == 0 ? 16 : e->cap * 2;
      ItemId *grown = realloc(e->ids, (size_t)nc * sizeof(ItemId));
      if (grown == NULL)
        break;
      e->ids = grown;
      e->cap = nc;
    }
    e->ids[e->count++] = id;
  }
  return e;
}

static ItemId RecipeDef_FindByTagAndPrefix(const char *tag,
                                           const char *prefix) {
  size_t plen = strlen(prefix);
  RecipeTagItems *e = RecipeTagItemsFor(tag);
  if (e == NULL)
    return ITEM_NONE;
  for (int i = 0; i < e->count; i++) {
    ItemId id = e->ids[i];
    const Item *it = Item_Get(id);
    if (it == NULL || it->name == NULL || strncmp(it->name, prefix, plen) != 0)
      continue;
    return id;
  }
  return ITEM_NONE;
}

static ItemId RecipeDef_FindByTagAndContains(const char *tag,
                                             const char *needle) {
  RecipeTagItems *e = RecipeTagItemsFor(tag);
  if (e == NULL)
    return ITEM_NONE;
  for (int i = 0; i < e->count; i++) {
    ItemId id = e->ids[i];
    const Item *it = Item_Get(id);
    if (it == NULL || it->name == NULL || strstr(it->name, needle) == NULL)
      continue;
    return id;
  }
  return ITEM_NONE;
}

static ItemId RecipeDef_FindVoltageFormScan(VoltageTier tier,
                                            const char *form) {
  const VoltageTierDef *td = VoltageTier_Get(tier);
  if (td == NULL || td->ingotMaterial == NULL || td->ingotMaterial[0] == '\0')
    return ITEM_NONE;
  char color[64];
  if (strcmp(td->ingotMaterial, "nbti") == 0)
    snprintf(color, sizeof(color), "NbTi");
  else
    RecipeDef_TitleWords(color, sizeof(color), td->ingotMaterial);
  char prefix[96];
  char tag[96];
  snprintf(prefix, sizeof(prefix), "%s ", color);
  snprintf(tag, sizeof(tag), "voltage_form:%s", form);
  ItemId vid = RecipeDef_FindByTagAndPrefix(tag, prefix);
  if (vid != ITEM_NONE)
    return vid;
  static const char *const adjectives[] = {"Long ", "Small ", "Pure ", "Fine "};
  for (size_t a = 0; a < sizeof(adjectives) / sizeof(adjectives[0]); a++) {
    snprintf(prefix, sizeof(prefix), "%s%s ", adjectives[a], color);
    vid = RecipeDef_FindByTagAndPrefix(tag, prefix);
    if (vid != ITEM_NONE)
      return vid;
  }
  char needle[96];
  snprintf(needle, sizeof(needle), " %s ", color);
  return RecipeDef_FindByTagAndContains(tag, needle);
}

static ItemId RecipeDef_FindVoltagePartScan(VoltageTier tier,
                                            const char *part) {
  char prefix[96];
  char tag[96];
  snprintf(prefix, sizeof(prefix), "%s ", VoltageTier_Name(tier));
  snprintf(tag, sizeof(tag), "voltage_part:%s", part);
  return RecipeDef_FindByTagAndPrefix(tag, prefix);
}

typedef struct {
  char key[64];
  ItemId id;
} VoltageLookupEntry;

static VoltageLookupEntry voltageFormCache[VOLT_COUNT][128];
static VoltageLookupEntry voltagePartCache[VOLT_COUNT][64];

static unsigned RecipeNameHash(const char *s) {
  unsigned h = 5381u;
  while (*s != '\0')
    h = h * 33u + (unsigned char)*s++;
  return h;
}

static ItemId RecipeDef_FindVoltageForm(VoltageTier tier, const char *form) {
  if (form == NULL || strlen(form) >= sizeof(voltageFormCache[0][0].key))
    return RecipeDef_FindVoltageFormScan(tier, form);
  VoltageLookupEntry *ce = &voltageFormCache[tier][RecipeNameHash(form) & 127u];
  if (ce->key[0] != '\0' && strcmp(ce->key, form) == 0)
    return ce->id;
  ItemId id = RecipeDef_FindVoltageFormScan(tier, form);
  snprintf(ce->key, sizeof(ce->key), "%s", form);
  ce->id = id;
  return id;
}

static ItemId RecipeDef_FindVoltagePart(VoltageTier tier, const char *part) {
  if (part == NULL)
    return ITEM_NONE;
  if (strlen(part) >= sizeof(voltagePartCache[0][0].key))
    return RecipeDef_FindVoltagePartScan(tier, part);
  VoltageLookupEntry *ce = &voltagePartCache[tier][RecipeNameHash(part) & 63u];
  if (ce->key[0] != '\0' && strcmp(ce->key, part) == 0)
    return ce->id;
  ItemId id = RecipeDef_FindVoltagePartScan(tier, part);
  snprintf(ce->key, sizeof(ce->key), "%s", part);
  ce->id = id;
  return id;
}

static ItemId RecipeDef_FindItemCaseInsensitive(const char *name) {
  for (ItemId id = 1; id < Item_Count(); id++) {
    const Item *it = Item_Get(id);
    if (it != NULL && it->name != NULL && strcasecmp(it->name, name) == 0)
      return id;
  }
  return ITEM_NONE;
}

static int RecipeDef_EditDistance(const char *a, const char *b) {
  size_t la = strlen(a), lb = strlen(b);
  if (la > 96 || lb > 96)
    return 1000;
  int prev[97], cur[97];
  for (size_t j = 0; j <= lb; j++)
    prev[j] = (int)j;
  for (size_t i = 1; i <= la; i++) {
    cur[0] = (int)i;
    for (size_t j = 1; j <= lb; j++) {
      int cost = a[i - 1] == b[j - 1] ? 0 : 1;
      int best = prev[j] + 1;
      if (cur[j - 1] + 1 < best)
        best = cur[j - 1] + 1;
      if (prev[j - 1] + cost < best)
        best = prev[j - 1] + cost;
      cur[j] = best;
    }
    memcpy(prev, cur, (lb + 1) * sizeof(int));
  }
  return prev[lb];
}

static const char *RecipeDef_SuggestItem(const char *name) {
  const char *best = NULL;
  int bestDist = 1000;
  for (ItemId id = 1; id < Item_Count(); id++) {
    const Item *it = Item_Get(id);
    if (it == NULL || it->name == NULL)
      continue;
    int d = RecipeDef_EditDistance(name, it->name);
    if (d < bestDist) {
      bestDist = d;
      best = it->name;
    }
  }
  return bestDist <= 3 ? best : NULL;
}

static bool RecipeDef_ResolveIO(const RecipeDef *def, const RecipeIODef *io,
                                Ingredient *out, const char *field) {
  const char *file = def != NULL && def->file != NULL ? def->file : "?";
  int line = def != NULL ? def->line : 0;
  memset(out, 0, sizeof(*out));
  if (io == NULL || (io->item == NULL && io->fluid == NULL && io->tag == NULL &&
                     io->voltageForm == NULL && io->voltagePart == NULL))
    return true;
  if (io->amount < 1) {
    TraceLog(LOG_WARNING, "[recipes] %s:%d: %s invalid amount", file, line,
             field);
    return false;
  }
  if (io->item == NULL && io->voltageForm != NULL) {
    const VoltageTierDef *td = VoltageTier_Get(def->tier);
    if (td == NULL || td->ingotMaterial == NULL ||
        td->ingotMaterial[0] == '\0') {
      TraceLog(LOG_WARNING, "[recipes] %s:%d: %s tier has no material", file,
               line, field);
      return false;
    }
    ItemId vid = RecipeDef_FindVoltageForm(def->tier, io->voltageForm);
    if (vid == ITEM_NONE)
      vid = RecipeDef_FindVoltagePart(def->tier, io->voltageForm);
    if (vid == ITEM_NONE) {
      TraceLog(LOG_WARNING,
               "[recipes] %s:%d: %s unknown voltage form '%s' for tier '%s'",
               file, line, field, io->voltageForm, VoltageTier_Name(def->tier));
      RecipeParseErrorRecord(file, line, field,
                             "unknown voltage form '%s' for tier '%s'",
                             io->voltageForm, VoltageTier_Name(def->tier));
      return false;
    }
    out->kind = INGREDIENT_ITEM;
    out->item = vid;
    out->amount = io->amount;
    return true;
  }
  if (io->item == NULL && io->voltagePart != NULL) {
    ItemId vid = RecipeDef_FindVoltagePart(def->tier, io->voltagePart);
    if (vid == ITEM_NONE) {
      TraceLog(LOG_WARNING,
               "[recipes] %s:%d: %s unknown voltage part '%s' for tier '%s'",
               file, line, field, io->voltagePart, VoltageTier_Name(def->tier));
      RecipeParseErrorRecord(file, line, field,
                             "unknown voltage part '%s' for tier '%s'",
                             io->voltagePart, VoltageTier_Name(def->tier));
      return false;
    }
    out->kind = INGREDIENT_ITEM;
    out->item = vid;
    out->amount = io->amount;
    return true;
  }
  if (io->item != NULL) {
    ItemId id = Item_FromName(io->item);
    if (id == ITEM_NONE && strchr(io->item, '_') != NULL) {
      char titled[96];
      RecipeDef_TitleWords(titled, sizeof(titled), io->item);
      id = Item_FromName(titled);
    }
    if (id == ITEM_NONE)
      id = RecipeDef_FindItemCaseInsensitive(io->item);
    if (id == ITEM_NONE) {
      char key[96];
      size_t n = 0;
      for (const char *p = io->item; *p != '\0' && n + 1 < sizeof(key); p++)
        key[n++] = (char)tolower((unsigned char)*p);
      key[n] = '\0';
      id = RecipeDef_FindVoltagePart(def->tier, key);
    }
    if (id == ITEM_NONE) {
      const char *suggestion = RecipeDef_SuggestItem(io->item);
      if (suggestion != NULL)
        TraceLog(LOG_WARNING,
                 "[recipes] %s:%d: %s unknown item '%s' (did you mean '%s'?)",
                 file, line, field, io->item, suggestion);
      else
        TraceLog(LOG_WARNING, "[recipes] %s:%d: %s unknown item '%s'", file,
                 line, field, io->item);
      RecipeParseErrorRecord(file, line, field, "unknown item '%s'%s%s%s",
                             io->item,
                             suggestion != NULL ? " (did you mean '" : "",
                             suggestion != NULL ? suggestion : "",
                             suggestion != NULL ? "'?)" : "");
      return false;
    }
    out->kind = INGREDIENT_ITEM;
    out->item = id;
    out->amount = io->amount;
    return true;
  }
  if (io->fluid != NULL) {
    FluidId id = Fluid_FromName(io->fluid);
    if (id == FLUID_NONE) {
      TraceLog(LOG_WARNING, "[recipes] %s:%d: %s unknown fluid '%s'", file,
               line, field, io->fluid);
      RecipeParseErrorRecord(file, line, field, "unknown fluid '%s'",
                             io->fluid);
      return false;
    }
    out->kind = INGREDIENT_FLUID;
    out->fluid = id;
    out->amount = io->amount;
    return true;
  }
  out->kind = INGREDIENT_TAG;
  out->amount = io->amount;
  out->tags = calloc(1, RECIPE_TAG_LEN);
  if (out->tags == NULL)
    return false;
  CopyTag(out->tags[0], io->tag);
  out->tagCount = 1;
  return true;
}

static void Recipes_FlushQueuedDefs(void) {
  memset(voltageFormCache, 0, sizeof(voltageFormCache));
  memset(voltagePartCache, 0, sizeof(voltagePartCache));
  for (int q = 0; q < queuedRecipeDefCount; q++) {
    const RecipeDef *def = queuedRecipeDefs[q].def;
    const char *machineId = def != NULL && def->machine != NULL
                                ? def->machine
                                : queuedRecipeDefs[q].machine;
    if (def == NULL || machineId == NULL)
      continue;
    const char *file = def->file != NULL ? def->file : "?";
    Recipe r;
    memset(&r, 0, sizeof(r));
    snprintf(r.file, sizeof(r.file), "%s", file);
    r.line = def->line;
    CopyMachineName(r.machine, sizeof(r.machine), machineId);
    bool ok = true;
    const MachineDef *mdef = Machine_Find(r.machine);
    if (mdef == NULL) {
      TraceLog(LOG_WARNING, "[recipes] %s:%d: unknown machine '%s'", file,
               def->line, r.machine);
      ok = false;
    }
    r.shaped = def->shaped;
    r.time = def->time;
    r.mode = def->mode;
    r.scienceTier = def->hasScienceTier ? def->scienceTier : (uint8_t)def->tier;
    if (def->euPerTick > 0) {
      r.energyType = RECIPE_ENERGY_EU;
      r.euPerTick = def->euPerTick;
      r.voltageFloor = (uint8_t)def->tier;
    } else if (def->tier > VOLT_ULV) {
      r.energyType = RECIPE_ENERGY_EU;
      r.euPerTick = VoltageTier_EuPerTick(def->tier);
      r.voltageFloor = (uint8_t)def->tier;
    } else if (mdef != NULL && mdef->kind == MACHINE_KIND_EU_CONSUMER) {
      r.energyType = RECIPE_ENERGY_EU;
      r.euPerTick = VoltageTier_EuPerTick(def->tier);
      r.voltageFloor = (uint8_t)def->tier;
    }
    if (strcasecmp(r.machine, RECIPE_MACHINE_CRAFTING_TABLE) == 0) {
      r.energyType = RECIPE_ENERGY_NONE;
      r.euPerTick = 0;
    }
    bool shapedPattern = def->shapeRows[0] != NULL;
    bool shapedNoncons[9] = {0};
    int shapeN = shapedPattern ? 9 : 0;
    int plainInN = shapedPattern || def->inputs == NULL ? 0 : def->inputCount;
    int inN = shapeN + plainInN +
              (def->nonconsumable != NULL ? def->nonconsumableCount : 0);
    if (inN > 0) {
      r.inputs = calloc((size_t)inN, sizeof(Ingredient));
      if (r.inputs == NULL)
        ok = false;
    }
    r.inputCount = ok ? inN : 0;
    if (ok && shapedPattern) {
      for (int cell = 0; ok && cell < 9; cell++) {
        char ch = def->shapeRows[cell / 3][cell % 3];
        if (ch == '.' || ch == '\0')
          continue;
        bool found = false;
        for (int k = 0; k < def->shapeKeyCount; k++) {
          if (def->shapeKeys[k].keyChar == ch) {
            ok = RecipeDef_ResolveIO(def, &def->shapeKeys[k], &r.inputs[cell],
                                     "inputs");
            shapedNoncons[cell] = def->shapeKeys[k].nonconsumable != 0;
            found = true;
            break;
          }
        }
        if (!found) {
          TraceLog(LOG_WARNING, "[recipes] %s:%d: unknown shape key '%c'", file,
                   def->line, ch);
          ok = false;
        }
      }
    }
    for (int c = 0; ok && c < plainInN; c++)
      ok = RecipeDef_ResolveIO(def, &def->inputs[c], &r.inputs[shapeN + c],
                               "inputs");
    for (int c = 0; ok && c < def->nonconsumableCount; c++)
      ok = RecipeDef_ResolveIO(def, &def->nonconsumable[c],
                               &r.inputs[shapeN + plainInN + c], "inputs");

    int outN = def->outputs != NULL ? def->outputCount : 0;
    if (outN > 0) {
      r.outputs = calloc((size_t)outN, sizeof(Ingredient));
      r.outputChance = calloc((size_t)outN, sizeof(uint8_t));
      if (r.outputs == NULL || r.outputChance == NULL)
        ok = false;
      int kept = 0;
      for (int c = 0; ok && c < outN; c++) {
        unsigned chance =
            def->outputs[c].chance != 0 ? def->outputs[c].chance : 100;
        if (chance > 100)
          chance = 100;
        Ingredient ing = {0};
        if (!RecipeDef_ResolveIO(def, &def->outputs[c], &ing, "outputs")) {
          Ingredient_Free(&ing);
          if (chance >= 100) {
            ok = false;
            break;
          }
          continue;
        }
        if (ing.kind == INGREDIENT_TAG) {
          TraceLog(LOG_WARNING, "[recipes] %s:%d: output cannot be a tag", file,
                   def->line);
          Ingredient_Free(&ing);
          ok = false;
          break;
        }
        r.outputs[kept] = ing;
        r.outputChance[kept] = (uint8_t)chance;
        kept++;
      }
      outN = kept;
    }
    r.outputCount = outN;

    if (ok && r.shaped && RecipeHasFluid(&r)) {
      TraceLog(LOG_WARNING, "[recipes] %s:%d: shaped cannot use fluids", file,
               def->line);
      ok = false;
    }
    bool hasIn = false, hasOut = false;
    for (int c = 0; c < r.inputCount; c++)
      if (r.inputs[c].amount > 0)
        hasIn = true;
    for (int c = 0; c < r.outputCount; c++)
      if (r.outputs[c].amount > 0)
        hasOut = true;
    if (!hasIn || !hasOut) {
      TraceLog(LOG_WARNING, "[recipes] %s:%d: skipped: empty inputs/outputs",
               file, def->line);
      ok = false;
    }
    bool anyNoncons = def->nonconsumableCount > 0;
    for (int c = 0; c < shapeN; c++)
      if (shapedNoncons[c])
        anyNoncons = true;
    if (ok && anyNoncons && r.inputCount > 0) {
      r.inputNonconsumable = calloc((size_t)r.inputCount, sizeof(uint8_t));
      if (r.inputNonconsumable == NULL)
        ok = false;
      else {
        for (int c = shapeN + plainInN; c < r.inputCount; c++)
          r.inputNonconsumable[c] = 1;
        for (int c = 0; c < shapeN; c++)
          if (shapedNoncons[c])
            r.inputNonconsumable[c] = 1;
      }
    }
    if (ok)
      Recipes_Register(r);
    else {
      recipeDefErrorCount++;
      Recipe_Free(&r);
    }
  }
  queuedRecipeDefCount = 0;
}

int Recipes_DefErrorCount(void) { return recipeDefErrorCount; }

static const char *recipeContextMachine;
static VoltageTier recipeContextTier;

void Recipes_SetContext(const char *machine, VoltageTier tier) {
  recipeContextMachine = machine;
  recipeContextTier = tier;
}

typedef struct {
  const char *p;
  const char *file;
  int line;
} RecipeStringParser;

typedef enum {
  RECIPE_TERM_END,
  RECIPE_TERM_ARROW,
  RECIPE_TERM_OPTIONS,
  RECIPE_TERM_FAIL,
} RecipeTermEnd;

static void RecipeStringParser_SkipWs(RecipeStringParser *P) {
  while (*P->p != '\0' && isspace((unsigned char)*P->p))
    P->p++;
}

static char *RecipeStringParser_NameRange(const char *start, const char *end) {
  while (end > start && isspace((unsigned char)end[-1]))
    end--;
  size_t len = (size_t)(end - start);
  char *name = malloc(len + 1);
  if (name == NULL)
    return NULL;
  memcpy(name, start, len);
  name[len] = '\0';
  return name;
}

static void RecipeStringParser_Classify(char *name, bool fluid,
                                        RecipeIODef *io) {
  if (fluid)
    io->fluid = name;
  else if (name[0] == '#')
    io->tag = name + 1;
  else if (strncmp(name, "tool:", 5) == 0)
    io->tag = name;
  else if (strncmp(name, "voltage_", 8) == 0)
    io->voltagePart = name + 8;
  else if (strncmp(name, "material_", 9) == 0)
    io->voltageForm = name + 9;
  else
    io->item = name;
}

static bool RecipeStringParser_Term(RecipeStringParser *P, RecipeIODef *io,
                                    bool *nonconsumable) {
  memset(io, 0, sizeof(*io));
  *nonconsumable = false;
  RecipeStringParser_SkipWs(P);
  if (*P->p == '~') {
    *nonconsumable = true;
    P->p++;
    RecipeStringParser_SkipWs(P);
  }
  uint64_t count = 1;
  if (isdigit((unsigned char)*P->p)) {
    count = strtoul(P->p, (char **)&P->p, 10);
  }
  bool fluid = false;
  uint64_t amountMult = 1;
  if (tolower((unsigned char)P->p[0]) == 'm' &&
      tolower((unsigned char)P->p[1]) == 'b') {
    fluid = true;
    P->p += 2;
  } else if (tolower((unsigned char)P->p[0]) == 'b' &&
             !isalpha((unsigned char)P->p[1])) {
    fluid = true;
    amountMult = 1000;
    P->p += 1;
  }
  RecipeStringParser_SkipWs(P);
  if (!fluid && tolower((unsigned char)P->p[0]) == 'm' &&
      tolower((unsigned char)P->p[1]) == 'b') {
    fluid = true;
    P->p += 2;
    RecipeStringParser_SkipWs(P);
  } else if (!fluid && tolower((unsigned char)P->p[0]) == 'b' &&
             !isalpha((unsigned char)P->p[1])) {
    fluid = true;
    amountMult = 1000;
    P->p += 1;
    RecipeStringParser_SkipWs(P);
  }
  const char *start = P->p;
  while (*P->p != '\0' && *P->p != '@' && *P->p != '|' && *P->p != '+' &&
         !(P->p[0] == '-' && P->p[1] == '>'))
    P->p++;
  char *name = RecipeStringParser_NameRange(start, P->p);
  if (name == NULL || name[0] == '\0') {
    TraceLog(LOG_WARNING, "[recipes] %s:%d: expected ingredient name", P->file,
             P->line);
    free(name);
    return false;
  }
  if (count < 1) {
    TraceLog(LOG_WARNING, "[recipes] %s:%d: invalid count in '%s'", P->file,
             P->line, name);
    free(name);
    return false;
  }
  io->amount = count * amountMult;
  io->nonconsumable = *nonconsumable ? 1 : 0;
  RecipeStringParser_Classify(name, fluid, io);
  if (*P->p == '@') {
    P->p++;
    if (!isdigit((unsigned char)*P->p)) {
      TraceLog(LOG_WARNING, "[recipes] %s:%d: expected chance after '@'",
               P->file, P->line);
      return false;
    }
    unsigned long chance = strtoul(P->p, (char **)&P->p, 10);
    if (*P->p == '%')
      P->p++;
    io->chance = (uint8_t)(chance > 100 ? 100 : chance);
  }
  return true;
}

static bool RecipeStringParser_Push(RecipeIODef **arr, int *count, int *cap,
                                    RecipeIODef io) {
  if (*count + 1 > *cap) {
    int nc = *cap == 0 ? 8 : *cap * 2;
    RecipeIODef *grown = realloc(*arr, (size_t)nc * sizeof(*grown));
    if (grown == NULL)
      return false;
    *arr = grown;
    *cap = nc;
  }
  (*arr)[(*count)++] = io;
  return true;
}

static RecipeTermEnd RecipeStringParser_Terms(RecipeStringParser *P,
                                              RecipeIODef **arr, int *count,
                                              int *cap, RecipeIODef **ncArr,
                                              int *ncCount, int *ncCap) {
  for (;;) {
    RecipeIODef io;
    bool nonconsumable = false;
    if (!RecipeStringParser_Term(P, &io, &nonconsumable))
      return RECIPE_TERM_FAIL;
    if (nonconsumable) {
      if (ncArr == NULL) {
        TraceLog(LOG_WARNING,
                 "[recipes] %s:%d: nonconsumable term only allowed in inputs",
                 P->file, P->line);
        return RECIPE_TERM_FAIL;
      }
      if (!RecipeStringParser_Push(ncArr, ncCount, ncCap, io))
        return RECIPE_TERM_FAIL;
    } else if (!RecipeStringParser_Push(arr, count, cap, io))
      return RECIPE_TERM_FAIL;
    RecipeStringParser_SkipWs(P);
    if (*P->p == '\0')
      return RECIPE_TERM_END;
    if (*P->p == '|')
      return RECIPE_TERM_OPTIONS;
    if (strncmp(P->p, "->", 2) == 0) {
      P->p += 2;
      return RECIPE_TERM_ARROW;
    }
    if (*P->p == '+') {
      P->p++;
      continue;
    }
    TraceLog(LOG_WARNING, "[recipes] %s:%d: expected '+', '->' or '|'", P->file,
             P->line);
    return RECIPE_TERM_FAIL;
  }
}

static bool RecipeStringParser_Options(RecipeStringParser *P, RecipeDef *def,
                                       VoltageTier *tier) {
  while (*P->p == '|') {
    P->p++;
    RecipeStringParser_SkipWs(P);
    char token[48];
    size_t n = 0;
    while (*P->p != '\0' && *P->p != '|' && !isspace((unsigned char)*P->p) &&
           n + 1 < sizeof(token))
      token[n++] = *P->p++;
    token[n] = '\0';
    if (n == 0) {
      TraceLog(LOG_WARNING, "[recipes] %s:%d: empty option", P->file, P->line);
      return false;
    }
    size_t len = strlen(token);
    const VoltageTierDef *td = VoltageTier_Find(token);
    if (td != NULL) {
      *tier = td->tier;
    } else if (len > 2 && strcmp(token + len - 2, "eu") == 0 &&
               isdigit((unsigned char)token[0])) {
      def->euPerTick = (uint64_t)strtoull(token, NULL, 10);
    } else if (len > 1 && token[len - 1] == 's' &&
               isdigit((unsigned char)token[0])) {
      def->time = (uint32_t)strtoul(token, NULL, 10) * 20u;
    } else if (len > 1 && token[len - 1] == 't' &&
               isdigit((unsigned char)token[0])) {
      def->time = (uint32_t)strtoul(token, NULL, 10);
    } else if (strncmp(token, "sci:", 4) == 0 ||
               strncmp(token, "tech:", 5) == 0) {
      const char *tname = strchr(token, ':') + 1;
      const VoltageTierDef *sci = VoltageTier_Find(tname);
      if (sci == NULL) {
        TraceLog(LOG_WARNING, "[recipes] %s:%d: unknown science tier '%s'",
                 P->file, P->line, tname);
        return false;
      }
      def->scienceTier = (uint8_t)sci->tier;
      def->hasScienceTier = true;
    } else if (strncmp(token, "mode:", 5) == 0) {
      def->mode = (uint8_t)strtoul(token + 5, NULL, 10);
    } else {
      TraceLog(LOG_WARNING, "[recipes] %s:%d: unknown option '%s'", P->file,
               P->line, token);
      return false;
    }
    RecipeStringParser_SkipWs(P);
  }
  if (*P->p != '\0') {
    TraceLog(LOG_WARNING, "[recipes] %s:%d: unexpected trailing text '%s'",
             P->file, P->line, P->p);
    return false;
  }
  return true;
}

static bool Recipe_ParseCommon(const char *file, int line, VoltageTier tier,
                               const char *str) {
  if (RegistryCook_IsActive())
    return true;
  if (recipeContextMachine == NULL) {
    TraceLog(LOG_WARNING, "[recipes] %s:%d: recipe outside RECIPE_MODULE", file,
             line);
    recipeDefErrorCount++;
    return false;
  }
  RecipeDef *def = calloc(1, sizeof(*def));
  if (def == NULL) {
    recipeDefErrorCount++;
    return false;
  }
  RecipeStringParser P = {str, file, line};
  RecipeIODef *inputs = NULL, *outputs = NULL, *noncons = NULL;
  int inN = 0, inCap = 0, outN = 0, outCap = 0, ncN = 0, ncCap = 0;
  RecipeTermEnd end = RecipeStringParser_Terms(&P, &inputs, &inN, &inCap,
                                               &noncons, &ncN, &ncCap);
  bool ok = end == RECIPE_TERM_ARROW;
  if (!ok && end != RECIPE_TERM_FAIL)
    TraceLog(LOG_WARNING, "[recipes] %s:%d: expected '->' after inputs", file,
             line);
  if (ok) {
    end = RecipeStringParser_Terms(&P, &outputs, &outN, &outCap, NULL, NULL,
                                   NULL);
    if (end == RECIPE_TERM_ARROW) {
      TraceLog(LOG_WARNING, "[recipes] %s:%d: unexpected '->' in outputs", file,
               line);
      ok = false;
    } else if (end == RECIPE_TERM_FAIL) {
      ok = false;
    }
  }
  VoltageTier useTier = tier;
  if (ok && end == RECIPE_TERM_OPTIONS)
    ok = RecipeStringParser_Options(&P, def, &useTier);
  if (!ok) {
    recipeDefErrorCount++;
    return false;
  }
  def->file = file;
  def->line = line;
  def->machine = strdup(recipeContextMachine);
  def->tier = useTier;
  def->inputs = inputs;
  def->inputCount = inN;
  def->outputs = outputs;
  def->outputCount = outN;
  def->nonconsumable = noncons;
  def->nonconsumableCount = ncN;
  Recipes_QueueOne(recipeContextMachine, def);
  return true;
}

bool Recipe_Parse(const char *file, int line, const char *str) {
  return Recipe_ParseCommon(file, line, recipeContextTier, str);
}

bool Recipe_ParseTier(const char *file, int line, VoltageTier tier,
                      const char *str) {
  return Recipe_ParseCommon(file, line, tier, str);
}

bool Recipe_ParseWithTech(const char *file, int line, VoltageTier tech,
                          const char *str) {
  char buf[2048];
  snprintf(buf, sizeof(buf), "%s | sci:%s", str, VoltageTier_Name(tech));
  return Recipe_ParseCommon(file, line, recipeContextTier, buf);
}

bool Recipe_ParseTierScoped(const char *file, int line, VoltageTier tier,
                            VoltageTier tech, const char *str) {
  char buf[2048];
  snprintf(buf, sizeof(buf), "%s | sci:%s", str, VoltageTier_Name(tech));
  return Recipe_ParseCommon(file, line, tier, buf);
}

bool Recipe_ParseShaped(const char *file, int line, const char *out,
                        const char *r1, const char *r2, const char *r3,
                        const char *const *keys, int keyCount) {
  if (RegistryCook_IsActive())
    return true;
  if (recipeContextMachine == NULL) {
    TraceLog(LOG_WARNING, "[recipes] %s:%d: shaped outside RECIPE_MODULE", file,
             line);
    recipeDefErrorCount++;
    return false;
  }
  RecipeStringParser P = {out, file, line};
  RecipeIODef outIo;
  bool shapedNonconsumable = false;
  if (!RecipeStringParser_Term(&P, &outIo, &shapedNonconsumable) ||
      shapedNonconsumable) {
    recipeDefErrorCount++;
    return false;
  }
  RecipeStringParser_SkipWs(&P);
  if (*P.p != '\0') {
    TraceLog(LOG_WARNING, "[recipes] %s:%d: shaped output has trailing text",
             file, line);
    recipeDefErrorCount++;
    return false;
  }
  RecipeIODef *shapeKeys =
      calloc((size_t)(keyCount > 0 ? keyCount : 1), sizeof(*shapeKeys));
  RecipeDef *def = calloc(1, sizeof(*def));
  RecipeIODef *outputs = malloc(sizeof(*outputs));
  if (shapeKeys == NULL || def == NULL || outputs == NULL) {
    recipeDefErrorCount++;
    return false;
  }
  for (int k = 0; k < keyCount; k++) {
    const char *kv = keys[k];
    if (kv == NULL || kv[0] == '\0' || kv[1] != '=') {
      TraceLog(LOG_WARNING,
               "[recipes] %s:%d: shaped key '%s' must look like C=Item", file,
               line, kv != NULL ? kv : "(null)");
      recipeDefErrorCount++;
      return false;
    }
    const char *nameStart = kv + 2;
    RecipeStringParser KP = {nameStart, file, line};
    RecipeIODef parsed;
    bool nc = false;
    if (!RecipeStringParser_Term(&KP, &parsed, &nc)) {
      recipeDefErrorCount++;
      return false;
    }
    RecipeStringParser_SkipWs(&KP);
    if (*KP.p != '\0') {
      TraceLog(LOG_WARNING,
               "[recipes] %s:%d: shaped key '%s' has trailing text", file, line,
               kv);
      recipeDefErrorCount++;
      return false;
    }
    shapeKeys[k] = parsed;
    shapeKeys[k].keyChar = kv[0];
  }
  *outputs = outIo;
  def->file = file;
  def->line = line;
  def->machine = strdup(recipeContextMachine);
  def->tier = recipeContextTier;
  def->shaped = true;
  def->shapeRows[0] = strdup(r1 != NULL ? r1 : "");
  def->shapeRows[1] = strdup(r2 != NULL ? r2 : "");
  def->shapeRows[2] = strdup(r3 != NULL ? r3 : "");
  def->shapeKeys = shapeKeys;
  def->shapeKeyCount = keyCount;
  def->outputs = outputs;
  def->outputCount = 1;
  Recipes_QueueOne(recipeContextMachine, def);
  return true;
}

static RecipePostProcessFn *recipePostProcesses;

void Recipes_RegisterPostProcess(RecipePostProcessFn fn) {
  if (fn != NULL)
    arrpush(recipePostProcesses, fn);
}

void Recipes_Init(void) {
  Machines_Init();
  Recipes_FlushQueuedDefs();
  for (int i = 0; i < (int)arrlen(recipePostProcesses); i++)
    recipePostProcesses[i]();
  Recipes_FlushQueuedDefs();
}

static bool RCookWriteU32(FILE *f, uint32_t v) {
  return fwrite(&v, 4, 1, f) == 1;
}

static bool RCookWriteU64(FILE *f, uint64_t v) {
  return fwrite(&v, 8, 1, f) == 1;
}

static bool RCookWriteU16(FILE *f, uint16_t v) {
  return fwrite(&v, 2, 1, f) == 1;
}

static bool RCookWriteU8(FILE *f, uint8_t v) {
  return fwrite(&v, 1, 1, f) == 1;
}

static bool RCookWriteBool(FILE *f, bool v) {
  uint8_t b = v ? 1 : 0;
  return RCookWriteU8(f, b);
}

static bool RCookReadU32(CookReader *cr, uint32_t *v) {
  return v && CookReader_Read(cr, v, 4);
}

static bool RCookReadU64(CookReader *cr, uint64_t *v) {
  return v && CookReader_Read(cr, v, 8);
}

static bool RCookReadU16(CookReader *cr, uint16_t *v) {
  return v && CookReader_Read(cr, v, 2);
}

static bool RCookReadU8(CookReader *cr, uint8_t *v) {
  return v && CookReader_Read(cr, v, 1);
}

static bool RCookReadBool(CookReader *cr, bool *v) {
  uint8_t b = 0;
  if (!RCookReadU8(cr, &b))
    return false;
  *v = b != 0;
  return true;
}

static bool RCookWriteIngredient(FILE *f, const Ingredient *ing) {
  if (!RCookWriteU8(f, ing->kind))
    return false;
  if (!RCookWriteU16(f, ing->item))
    return false;
  if (!RCookWriteU16(f, ing->fluid))
    return false;
  if (!RCookWriteU64(f, ing->amount))
    return false;
  if (!RCookWriteU32(f, (uint32_t)ing->tagCount))
    return false;
  for (int i = 0; i < ing->tagCount; i++) {
    if (fwrite(ing->tags[i], 1, RECIPE_TAG_LEN, f) != RECIPE_TAG_LEN)
      return false;
  }
  return true;
}

static bool RCookReadIngredient(CookReader *cr, Ingredient *ing) {
  memset(ing, 0, sizeof(*ing));
  uint32_t tagCount = 0;
  if (!RCookReadU8(cr, &ing->kind))
    return false;
  if (!RCookReadU16(cr, &ing->item))
    return false;
  if (!RCookReadU16(cr, &ing->fluid))
    return false;
  if (!RCookReadU64(cr, &ing->amount))
    return false;
  if (!RCookReadU32(cr, &tagCount))
    return false;
  ing->tagCount = (int)tagCount;
  if (ing->tagCount > 0) {
    ing->tags = calloc((size_t)ing->tagCount, RECIPE_TAG_LEN);
    if (ing->tags == NULL)
      return false;
    for (int i = 0; i < ing->tagCount; i++) {
      if (!CookReader_Read(cr, ing->tags[i], RECIPE_TAG_LEN))
        return false;
      ing->tags[i][RECIPE_TAG_LEN - 1] = 0;
    }
  }
  return true;
}

bool Recipes_WriteCook(FILE *f) {
  if (f == NULL)
    return false;
  if (!RCookWriteU32(f, (uint32_t)recipeCount))
    return false;
  for (int i = 0; i < recipeCount; i++) {
    const Recipe *r = &recipes[i];
    if (fwrite(r->machine, 1, RECIPE_MACHINE_NAME_MAX, f) !=
        RECIPE_MACHINE_NAME_MAX)
      return false;
    if (fwrite(r->file, 1, RECIPE_SOURCE_MAX, f) != RECIPE_SOURCE_MAX)
      return false;
    if (!RCookWriteU32(f, (uint32_t)r->line))
      return false;
    if (!RCookWriteBool(f, r->shaped))
      return false;
    if (!RCookWriteU32(f, (uint32_t)r->inputCount))
      return false;
    if (!RCookWriteU32(f, (uint32_t)r->outputCount))
      return false;
    if (!RCookWriteU32(f, r->time))
      return false;
    if (!RCookWriteU8(f, (uint8_t)r->energyType))
      return false;
    if (!RCookWriteU64(f, r->euPerTick))
      return false;
    if (!RCookWriteU8(f, r->voltageFloor))
      return false;
    if (!RCookWriteU8(f, r->scienceTier))
      return false;
    if (!RCookWriteU8(f, r->mode))
      return false;
    for (int j = 0; j < r->inputCount; j++)
      if (!RCookWriteIngredient(f, &r->inputs[j]))
        return false;
    for (int j = 0; j < r->outputCount; j++)
      if (!RCookWriteIngredient(f, &r->outputs[j]))
        return false;
    for (int j = 0; j < r->outputCount; j++) {
      uint8_t ch = r->outputChance ? r->outputChance[j] : 100;
      if (!RCookWriteU8(f, ch))
        return false;
    }
    bool hasNC = r->inputNonconsumable != NULL;
    if (!RCookWriteBool(f, hasNC))
      return false;
    if (hasNC) {
      for (int j = 0; j < r->inputCount; j++)
        if (!RCookWriteU8(f, r->inputNonconsumable[j]))
          return false;
    }
  }
  return true;
}

bool Recipes_LoadCook(CookReader *cr) {
  if (cr == NULL)
    return false;
  uint32_t count = 0;
  if (!RCookReadU32(cr, &count))
    return false;
  Recipes_Clear();
  for (int i = 0; i < (int)arrlen(machineBuckets); i++)
    RecipeBucket_Reset(&machineBuckets[i]);
  for (uint32_t i = 0; i < count; i++) {
    Recipe r;
    memset(&r, 0, sizeof(r));
    if (!CookReader_Read(cr, r.machine, RECIPE_MACHINE_NAME_MAX)) {
      Recipe_Free(&r);
      return false;
    }
    r.machine[RECIPE_MACHINE_NAME_MAX - 1] = 0;
    if (!CookReader_Read(cr, r.file, RECIPE_SOURCE_MAX)) {
      Recipe_Free(&r);
      return false;
    }
    r.file[RECIPE_SOURCE_MAX - 1] = 0;
    uint32_t srcLine = 0;
    if (!RCookReadU32(cr, &srcLine)) {
      Recipe_Free(&r);
      return false;
    }
    r.line = (int32_t)srcLine;
    uint32_t inN = 0, outN = 0;
    if (!RCookReadBool(cr, &r.shaped)) {
      Recipe_Free(&r);
      return false;
    }
    if (!RCookReadU32(cr, &inN)) {
      Recipe_Free(&r);
      return false;
    }
    if (!RCookReadU32(cr, &outN)) {
      Recipe_Free(&r);
      return false;
    }
    if (!RCookReadU32(cr, &r.time)) {
      Recipe_Free(&r);
      return false;
    }
    uint8_t et = 0;
    if (!RCookReadU8(cr, &et)) {
      Recipe_Free(&r);
      return false;
    }
    r.energyType = (RecipeEnergyType)et;
    if (!RCookReadU64(cr, &r.euPerTick)) {
      Recipe_Free(&r);
      return false;
    }
    if (!RCookReadU8(cr, &r.voltageFloor)) {
      Recipe_Free(&r);
      return false;
    }
    if (!RCookReadU8(cr, &r.scienceTier)) {
      Recipe_Free(&r);
      return false;
    }
    if (!RCookReadU8(cr, &r.mode)) {
      Recipe_Free(&r);
      return false;
    }
    r.inputCount = (int)inN;
    r.outputCount = (int)outN;
    if (r.inputCount > 0) {
      r.inputs = calloc((size_t)r.inputCount, sizeof(Ingredient));
      if (r.inputs == NULL) {
        Recipe_Free(&r);
        return false;
      }
    }
    if (r.outputCount > 0) {
      r.outputs = calloc((size_t)r.outputCount, sizeof(Ingredient));
      r.outputChance = calloc((size_t)r.outputCount, sizeof(uint8_t));
      if (r.outputs == NULL || r.outputChance == NULL) {
        Recipe_Free(&r);
        return false;
      }
    }
    for (int j = 0; j < r.inputCount; j++)
      if (!RCookReadIngredient(cr, &r.inputs[j])) {
        Recipe_Free(&r);
        return false;
      }
    for (int j = 0; j < r.outputCount; j++)
      if (!RCookReadIngredient(cr, &r.outputs[j])) {
        Recipe_Free(&r);
        return false;
      }
    for (int j = 0; j < r.outputCount; j++) {
      uint8_t ch = 100;
      if (!RCookReadU8(cr, &ch)) {
        Recipe_Free(&r);
        return false;
      }
      r.outputChance[j] = ch;
    }
    bool hasNC = false;
    if (!RCookReadBool(cr, &hasNC)) {
      Recipe_Free(&r);
      return false;
    }
    if (hasNC) {
      r.inputNonconsumable = calloc((size_t)r.inputCount, sizeof(uint8_t));
      if (r.inputNonconsumable == NULL && r.inputCount > 0) {
        Recipe_Free(&r);
        return false;
      }
      for (int j = 0; j < r.inputCount; j++)
        if (!RCookReadU8(cr, &r.inputNonconsumable[j])) {
          Recipe_Free(&r);
          return false;
        }
    }
    Recipes_Register(r);
  }
  return true;
}

void Recipes_Shutdown(void) {
  Recipes_Clear();
  for (int i = 0; i < (int)arrlen(machineBuckets); i++)
    RecipeBucket_Reset(&machineBuckets[i]);
  for (ptrdiff_t i = 0; i < hmlen(recipeTagItems); i++) {
    free(recipeTagItems[i].value.ids);
    free(recipeTagItems[i].key);
  }
  shfree(recipeTagItems);
  recipeTagItems = NULL;
}

void Machines_Shutdown(void) {
  for (int i = 0; i < (int)arrlen(machineBuckets); i++)
    RecipeBucket_Reset(&machineBuckets[i]);
  for (int i = 0; i < (int)arrlen(machines); i++) {
    for (int j = 0; j < machines[i].slotCount; j++)
      free((void *)machines[i].slots[j].acceptTag);
    free(machines[i].slots);
  }
  arrsetlen(machineBuckets, 0);
  arrsetlen(machines, 0);
  machineCount = 0;
  if (machineIdMapReady) {
    shfree(machineIdMap);
    machineIdMap = NULL;
    machineIdMapReady = false;
  }
}

bool Machine_Register(MachineDef def) {
  if (def.id[0] == 0) {
    TraceLog(LOG_WARNING, "[machines] missing id");
    return false;
  }
  for (int i = 0; i < machineCount; i++) {
    if (strcasecmp(machines[i].id, def.id) == 0) {
      TraceLog(LOG_WARNING, "[machines] duplicate id '%s'", def.id);
      return false;
    }
  }
  if (def.slotCount < 0) {
    TraceLog(LOG_WARNING, "[machines] invalid slotCount %d for '%s'",
             def.slotCount, def.id);
    return false;
  }
  if (def.slotCount == 0 && def.slots != NULL) {
    int n = 0;
    while (n < 256 && def.slots[n].role != MACHINE_SLOT_NONE)
      n++;
    def.slotCount = n;
  }
  if (def.fluidTankCount == 0) {
    int n = 0;
    while (n < BLOCK_FLUID_TANKS_MAX &&
           (def.fluidTanks[n].input || def.fluidTanks[n].output ||
            def.fluidTanks[n].capacity != 0))
      n++;
    def.fluidTankCount = n;
  }
  if (def.slotCount > 0 && def.slots == NULL) {
    TraceLog(LOG_WARNING, "[machines] missing slots for '%s'", def.id);
    return false;
  }
  bool addProvidence = def.providenceSlot != MACHINE_PROVIDENCE_SLOT_NEVER &&
                       (def.providenceSlot == MACHINE_PROVIDENCE_SLOT_ALWAYS ||
                        ((def.kind == MACHINE_KIND_EU_CONSUMER ||
                          def.kind == MACHINE_KIND_EU_PRODUCER) &&
                         def.slotCount > 0));
  int totalSlots = def.slotCount + (addProvidence ? 1 : 0);
  MachineDef copy = def;
  copy.slots = NULL;
  if (totalSlots > 0) {
    copy.slots = malloc((size_t)totalSlots * sizeof(MachineSlot));
    if (copy.slots == NULL)
      return false;
    if (def.slotCount > 0)
      memcpy(copy.slots, def.slots,
             (size_t)def.slotCount * sizeof(MachineSlot));
  }
  if (addProvidence) {
    MachineSlot *ps = &copy.slots[def.slotCount];
    memset(ps, 0, sizeof(*ps));
    ps->role = MACHINE_SLOT_AUX;
    ps->acceptTag = "providence_core";
    copy.slotCount = totalSlots;
  }
  copy.providenceSlot = addProvidence ? MACHINE_PROVIDENCE_SLOT_ALWAYS
                                      : MACHINE_PROVIDENCE_SLOT_NEVER;
  copy.inputSlots = 0;
  copy.outputSlots = 0;
  for (int i = 0; i < copy.slotCount; i++) {
    if (copy.slots[i].role == MACHINE_SLOT_INPUT)
      copy.inputSlots++;
    else if (copy.slots[i].role == MACHINE_SLOT_OUTPUT)
      copy.outputSlots++;
  }
  for (int i = 0; i < copy.slotCount; i++) {
    if (copy.slots[i].acceptTag == NULL)
      continue;
    char *tag = strdup(copy.slots[i].acceptTag);
    if (tag == NULL) {
      for (int j = 0; j < i; j++)
        free((void *)copy.slots[j].acceptTag);
      free(copy.slots);
      return false;
    }
    copy.slots[i].acceptTag = tag;
  }
  arrpush(machines, copy);
  arrpush(machineBuckets, (RecipeBucket){0});
  machineCount = (int)arrlen(machines);
  if (!machineIdMapReady) {
    sh_new_strdup(machineIdMap);
    machineIdMapReady = true;
  }
  shput(machineIdMap, machines[machineCount - 1].id, machineCount - 1);
  return true;
}

const MachineSlot *Machine_Slot(const MachineDef *m, int slot) {
  if (m == NULL || slot < 0 || slot >= m->slotCount)
    return NULL;
  return &m->slots[slot];
}

bool Machine_SlotAccept(const MachineDef *m, int slot, ItemId id, U128 count) {
  if (id == ITEM_NONE || count == 0)
    return true;
  const MachineSlot *s = Machine_Slot(m, slot);
  if (s == NULL)
    return true;
  if (s->takeOnly)
    return false;
  if (s->role == MACHINE_SLOT_OUTPUT)
    return false;
  if (s->acceptTag != NULL && !Item_HasTag(id, s->acceptTag))
    return false;
  if (s->accept != NULL && !s->accept(m, slot, id, count))
    return false;
  return true;
}

int Machine_FindIndex(const char *id) {
  if (id == NULL)
    return -1;
  if (machineIdMapReady) {
    ptrdiff_t idx = shgeti(machineIdMap, id);
    if (idx >= 0)
      return (int)idx;
  }
  for (int i = 0; i < machineCount; i++)
    if (strcasecmp(machines[i].id, id) == 0)
      return i;
  return -1;
}

const MachineDef *Machine_Find(const char *id) {
  int idx = Machine_FindIndex(id);
  return idx >= 0 ? &machines[idx] : NULL;
}

int Machine_Count(void) { return machineCount; }

const MachineDef *Machine_Get(int index) {
  if (index < 0 || index >= machineCount)
    return NULL;
  return &machines[index];
}

static ItemStack InputAt(const ItemStack *inputs, int inputCount, int i) {
  if (inputs == NULL || i < 0 || i >= inputCount)
    return (ItemStack){0};
  return inputs[i];
}

static bool ShapedGridMatches(const Recipe *r, const ItemStack *inputs,
                              int inputCount) {
  int gridW = (inputCount == 9) ? 3 : inputCount;
  int gridH = (inputCount == 9) ? 3 : 1;
  if (gridW <= 0)
    return false;

  int rminx = gridW, rminy = gridH, rmaxx = -1, rmaxy = -1;
  for (int y = 0; y < gridH; y++)
    for (int x = 0; x < gridW; x++) {
      int c = y * gridW + x;
      if (c < r->inputCount && r->inputs[c].amount > 0 &&
          r->inputs[c].kind != INGREDIENT_FLUID) {
        if (x < rminx)
          rminx = x;
        if (x > rmaxx)
          rmaxx = x;
        if (y < rminy)
          rminy = y;
        if (y > rmaxy)
          rmaxy = y;
      }
    }
  if (rmaxx < 0)
    return false;

  int imin = gridW, jmin = gridH, imax = -1, jmax = -1;
  for (int y = 0; y < gridH; y++)
    for (int x = 0; x < gridW; x++) {
      ItemStack in = InputAt(inputs, inputCount, y * gridW + x);
      if (in.count > 0) {
        if (x < imin)
          imin = x;
        if (x > imax)
          imax = x;
        if (y < jmin)
          jmin = y;
        if (y > jmax)
          jmax = y;
      }
    }
  if (imax < 0)
    return false;

  int rw = rmaxx - rminx + 1, rh = rmaxy - rminy + 1;
  if (rw != imax - imin + 1 || rh != jmax - jmin + 1)
    return false;

  for (int dy = 0; dy < rh; dy++)
    for (int dx = 0; dx < rw; dx++) {
      ItemStack in =
          InputAt(inputs, inputCount, (jmin + dy) * gridW + (imin + dx));
      const Ingredient *req = &r->inputs[(rminy + dy) * gridW + (rminx + dx)];
      bool reqE = req->amount == 0 || req->kind == INGREDIENT_FLUID;
      bool inE = in.count == 0;
      if (reqE != inE)
        return false;
      if (!reqE &&
          (!Ingredient_MatchesItem(req, in.id) || in.count < req->amount))
        return false;
    }
  return true;
}

static bool ShapelessItemsMatch(const Recipe *r, const ItemStack *inputs,
                                int inputCount) {
  for (int g = 0; g < inputCount; g++) {
    ItemStack in = InputAt(inputs, inputCount, g);
    if (in.count == 0)
      continue;
    bool found = false;
    for (int j = 0; j < r->inputCount && !found; j++) {
      const Ingredient *ing = &r->inputs[j];
      if (ing->amount == 0 || ing->kind == INGREDIENT_FLUID)
        continue;
      if (Ingredient_MatchesItem(ing, in.id))
        found = true;
    }
    if (!found)
      return false;
  }

  int n = inputCount > 0 ? inputCount : 0;
  U128 remaining[n > 0 ? n : 1];
  for (int g = 0; g < n; g++)
    remaining[g] = inputs[g].count;

  for (int j = 0; j < r->inputCount; j++) {
    const Ingredient *ing = &r->inputs[j];
    if (ing->amount == 0 || ing->kind == INGREDIENT_FLUID)
      continue;
    uint64_t need = ing->amount;
    for (int g = 0; g < n && need > 0; g++) {
      if (remaining[g] == 0)
        continue;
      if (!Ingredient_MatchesItem(ing, inputs[g].id))
        continue;
      U128 take = remaining[g] < need ? remaining[g] : (U128)need;
      remaining[g] -= take;
      need -= U128_ToU64(take);
    }
    if (need > 0)
      return false;
  }
  return true;
}

static bool FluidIngredientsMatch(const Recipe *r, const FluidStack *fluids,
                                  int fluidCount) {
  int n = fluidCount > 0 ? fluidCount : 0;
  uint64_t remaining[n > 0 ? n : 1];
  for (int g = 0; g < n; g++)
    remaining[g] = fluids ? fluids[g].amount : 0;
  for (int j = 0; j < r->inputCount; j++) {
    const Ingredient *ing = &r->inputs[j];
    if (ing->kind != INGREDIENT_FLUID || ing->amount == 0)
      continue;
    uint64_t need = ing->amount;
    for (int g = 0; g < n && need > 0; g++) {
      if (remaining[g] == 0 || fluids[g].id != ing->fluid)
        continue;
      uint64_t take = remaining[g] < need ? remaining[g] : need;
      remaining[g] -= take;
      need -= take;
    }
    if (need > 0)
      return false;
  }
  return true;
}

static const Recipe *Recipes_MatchShaped(const char *machine,
                                         const ItemStack *inputs,
                                         int inputCount) {
  int mi = Machine_FindIndex(machine);
  if (mi < 0)
    return NULL;
  RecipeBucket *bucket = &machineBuckets[mi];
  for (int b = 0; b < bucket->count; b++) {
    const Recipe *r = &recipes[bucket->items[b]];
    if (!r->shaped)
      continue;
    if (ShapedGridMatches(r, inputs, inputCount) &&
        FluidIngredientsMatch(r, NULL, 0))
      return r;
  }
  return NULL;
}

static const Recipe *Recipes_MatchShapeless(const char *machine,
                                            const ItemStack *inputs,
                                            int inputCount) {
  int mi = Machine_FindIndex(machine);
  if (mi < 0)
    return NULL;
  RecipeBucket *bucket = &machineBuckets[mi];
  for (int b = 0; b < bucket->count; b++) {
    const Recipe *r = &recipes[bucket->items[b]];
    if (r->shaped)
      continue;
    if (ShapelessItemsMatch(r, inputs, inputCount) &&
        FluidIngredientsMatch(r, NULL, 0))
      return r;
  }
  return NULL;
}

const Recipe *Recipes_Match(const char *machine, const ItemStack *inputs,
                            int inputCount) {
  const Recipe *r = Recipes_MatchShaped(machine, inputs, inputCount);
  if (r != NULL)
    return r;
  return Recipes_MatchShapeless(machine, inputs, inputCount);
}

static const Recipe *RecipesMatchExtendedMode(const char *machine,
                                              const ItemStack *items,
                                              int itemCount,
                                              const FluidStack *fluids,
                                              int fluidCount, uint8_t mode,
                                              int techTier, int hardwareTier) {
  int mi = Machine_FindIndex(machine);
  if (mi < 0)
    return NULL;
  RecipeBucket *bucket = &machineBuckets[mi];
  int maxLists = itemCount + 1;
  RecipeKeyList *lists[maxLists > 0 ? maxLists : 1];
  int cursor[maxLists > 0 ? maxLists : 1];
  int listCount = 0;
  for (int g = 0; g < itemCount; g++) {
    if (items == NULL || items[g].count == 0 || items[g].id == ITEM_NONE)
      continue;
    RecipeKeyList *list = RecipeBucket_KeyList(bucket, (int)items[g].id, false);
    if (list == NULL || list->count == 0)
      continue;
    bool dup = false;
    for (int i = 0; i < listCount; i++)
      if (lists[i] == list) {
        dup = true;
        break;
      }
    if (dup)
      continue;
    lists[listCount] = list;
    cursor[listCount] = 0;
    listCount++;
  }
  RecipeKeyList wildcard = {.items = bucket->wildcard,
                            .count = bucket->wildcardCount};
  if (wildcard.count > 0) {
    lists[listCount] = &wildcard;
    cursor[listCount] = 0;
    listCount++;
  }
  const Recipe *matches[64];
  int matchCount = 0;
  for (;;) {
    int idx = -1;
    for (int i = 0; i < listCount; i++) {
      if (cursor[i] >= lists[i]->count)
        continue;
      int v = lists[i]->items[cursor[i]];
      if (idx < 0 || v < idx)
        idx = v;
    }
    if (idx < 0)
      break;
    for (int i = 0; i < listCount; i++) {
      if (cursor[i] < lists[i]->count && lists[i]->items[cursor[i]] == idx)
        cursor[i]++;
    }
    const Recipe *r = &recipes[idx];
    if (techTier >= 0 && r->scienceTier > (uint8_t)techTier)
      continue;
    if (hardwareTier >= 0 && r->energyType == RECIPE_ENERGY_EU &&
        r->voltageFloor > (uint8_t)hardwareTier)
      continue;
    bool itemOk = r->shaped ? ShapedGridMatches(r, items, itemCount)
                            : ShapelessItemsMatch(r, items, itemCount);
    if (!itemOk)
      continue;
    if (!FluidIngredientsMatch(r, fluids, fluidCount))
      continue;
    if (r->mode == mode)
      return r;
    if (mode == 0)
      continue;
    if (matchCount < (int)(sizeof(matches) / sizeof(matches[0])))
      matches[matchCount] = r;
    matchCount++;
  }
  if (matchCount == 0)
    return NULL;
  int n = matchCount < (int)(sizeof(matches) / sizeof(matches[0]))
              ? matchCount
              : (int)(sizeof(matches) / sizeof(matches[0]));
  return matches[(mode - 1) % n];
}

const Recipe *Recipes_MatchExtended(const char *machine, const ItemStack *items,
                                    int itemCount, const FluidStack *fluids,
                                    int fluidCount) {
  return RecipesMatchExtendedMode(machine, items, itemCount, fluids, fluidCount,
                                  0, -1, -1);
}

const Recipe *Recipes_MatchExtendedMode(const char *machine,
                                        const ItemStack *items, int itemCount,
                                        const FluidStack *fluids,
                                        int fluidCount, uint8_t mode) {
  return RecipesMatchExtendedMode(machine, items, itemCount, fluids, fluidCount,
                                  mode, -1, -1);
}

const Recipe *
Recipes_MatchExtendedModeGated(const char *machine, const ItemStack *items,
                               int itemCount, const FluidStack *fluids,
                               int fluidCount, uint8_t mode, uint8_t techTier,
                               uint8_t hardwareTier) {
  return RecipesMatchExtendedMode(machine, items, itemCount, fluids, fluidCount,
                                  mode, (int)techTier, (int)hardwareTier);
}

static void ConsumeOne(ItemStack *s, U128 amount) {
  if (s->count <= amount) {
    s->count = 0;
    s->id = 0;
  } else
    s->count -= amount;
}

static uint64_t ConsumeScaleAmount(uint64_t base, uint32_t multMilli,
                                   int32_t *carry) {
  if (multMilli == 1000u)
    return base;
  if (base > UINT64_MAX / multMilli)
    return base;
  uint64_t total = base * multMilli + (carry != NULL ? (uint64_t)*carry : 0u);
  if (carry != NULL)
    *carry = (int32_t)(total % 1000u);
  return total / 1000u;
}

static void RecipesConsumeScaled(const Recipe *recipe, ItemStack *inputs,
                                 int inputCount, uint32_t multMilli,
                                 int32_t *carry) {
  if (recipe == NULL || inputs == NULL)
    return;

  if (recipe->shaped) {
    int gridW = (inputCount == 9) ? 3 : inputCount;
    int gridH = (inputCount == 9) ? 3 : 1;
    int rminx = gridW, rminy = gridH, rmaxx = -1, rmaxy = -1;
    for (int y = 0; y < gridH; y++)
      for (int x = 0; x < gridW; x++) {
        int c = y * gridW + x;
        if (c < recipe->inputCount && recipe->inputs[c].amount > 0 &&
            recipe->inputs[c].kind != INGREDIENT_FLUID) {
          if (x < rminx)
            rminx = x;
          if (x > rmaxx)
            rmaxx = x;
          if (y < rminy)
            rminy = y;
          if (y > rmaxy)
            rmaxy = y;
        }
      }
    int imin = gridW, jmin = gridH, imax = -1, jmax = -1;
    for (int y = 0; y < gridH; y++)
      for (int x = 0; x < gridW; x++) {
        ItemStack in = InputAt(inputs, inputCount, y * gridW + x);
        if (in.count > 0) {
          if (x < imin)
            imin = x;
          if (x > imax)
            imax = x;
          if (y < jmin)
            jmin = y;
          if (y > jmax)
            jmax = y;
        }
      }
    int rw = (rmaxx >= 0 && imax >= 0) ? rmaxx - rminx + 1 : 0;
    int rh = (rmaxx >= 0 && imax >= 0) ? rmaxy - rminy + 1 : 0;
    for (int dy = 0; dy < rh; dy++)
      for (int dx = 0; dx < rw; dx++) {
        const Ingredient *req =
            &recipe->inputs[(rminy + dy) * gridW + (rminx + dx)];
        int gi = (jmin + dy) * gridW + (imin + dx);
        if (req->amount > 0 && req->kind != INGREDIENT_FLUID &&
            gi < inputCount && inputs[gi].count > 0 &&
            Ingredient_MatchesItem(req, inputs[gi].id)) {
          int rc = (rminy + dy) * gridW + (rminx + dx);
          if (recipe->inputNonconsumable != NULL &&
              recipe->inputNonconsumable[rc])
            ItemStack_Wear(&inputs[gi]);
          else
            ConsumeOne(&inputs[gi],
                       ConsumeScaleAmount(req->amount, multMilli, carry));
        }
      }
    return;
  }

  for (int j = 0; j < recipe->inputCount; j++) {
    const Ingredient *ing = &recipe->inputs[j];
    if (ing->amount == 0 || ing->kind == INGREDIENT_FLUID)
      continue;
    if (recipe->inputNonconsumable != NULL && recipe->inputNonconsumable[j]) {
      for (int g = 0; g < inputCount; g++) {
        if (inputs[g].count == 0 || !Ingredient_MatchesItem(ing, inputs[g].id))
          continue;
        ItemStack_Wear(&inputs[g]);
        break;
      }
      continue;
    }
    uint64_t need = ConsumeScaleAmount(ing->amount, multMilli, carry);
    for (int g = 0; g < inputCount && need > 0; g++) {
      if (inputs[g].count == 0 || !Ingredient_MatchesItem(ing, inputs[g].id))
        continue;
      U128 take = inputs[g].count < need ? inputs[g].count : (U128)need;
      ConsumeOne(&inputs[g], take);
      need -= U128_ToU64(take);
    }
  }
}

void Recipes_Consume(const Recipe *recipe, ItemStack *inputs, int inputCount) {
  RecipesConsumeScaled(recipe, inputs, inputCount, 1000u, NULL);
}

void Recipes_ConsumeProvidence(const Recipe *recipe, ItemStack *inputs,
                               int inputCount, uint32_t multMilli,
                               int32_t *carry) {
  RecipesConsumeScaled(recipe, inputs, inputCount, multMilli, carry);
}

void Recipes_ConsumeSlots(const Recipe *recipe, ItemStack *slots,
                          int slotCount) {
  Recipes_Consume(recipe, slots, slotCount);
}

const Ingredient *Recipe_Output(const Recipe *recipe) {
  static const Ingredient empty = {0};
  if (recipe == NULL)
    return &empty;
  for (int i = 0; i < recipe->outputCount; i++)
    if (recipe->outputs[i].amount > 0)
      return &recipe->outputs[i];
  return &empty;
}

ItemId Recipe_FindItemForTag(const char *tag) {
  if (tag == NULL || tag[0] == 0)
    return ITEM_NONE;
  for (ItemId i = 1; i < Item_Count(); i++)
    if (Item_HasTag(i, tag))
      return i;
  return ITEM_NONE;
}

typedef struct {
  int key;
  int *ids;
  int count;
} RecipeLookupCacheEntry;

static RecipeLookupCacheEntry *outputLookupCache;
static RecipeLookupCacheEntry *inputLookupCache;

static void RecipeLookupCacheFree(RecipeLookupCacheEntry **cache) {
  if (*cache == NULL)
    return;
  for (ptrdiff_t i = 0; i < hmlen(*cache); i++)
    free((*cache)[i].ids);
  hmfree(*cache);
  *cache = NULL;
}

static void Recipes_InvalidateLookupCaches(void) {
  RecipeLookupCacheFree(&outputLookupCache);
  RecipeLookupCacheFree(&inputLookupCache);
}

static int RecipeLookupScan(ItemId id, int *out, int max, bool byOutput) {
  int n = 0;
  for (int i = 0; i < recipeCount && n < max; i++) {
    const Recipe *r = &recipes[i];
    int count = byOutput ? r->outputCount : r->inputCount;
    const Ingredient *ings = byOutput ? r->outputs : r->inputs;
    for (int o = 0; o < count; o++) {
      if (ings[o].amount > 0 && Ingredient_MatchesItem(&ings[o], id)) {
        out[n++] = i;
        break;
      }
    }
  }
  return n;
}

static int RecipeLookupCached(ItemId id, int *outIndices, int max,
                              bool byOutput) {
  if (max <= 0)
    return 0;
  RecipeLookupCacheEntry **cache =
      byOutput ? &outputLookupCache : &inputLookupCache;
  RecipeLookupCacheEntry *e = hmgetp_null(*cache, (int)id);
  if (e == NULL) {
    int cap = recipeCount > 0 ? recipeCount : 1;
    int *ids = malloc((size_t)cap * sizeof(int));
    if (ids == NULL)
      return RecipeLookupScan(id, outIndices, max, byOutput);
    int n = RecipeLookupScan(id, ids, cap, byOutput);
    hmputs(*cache, ((RecipeLookupCacheEntry){(int)id, ids, n}));
    e = hmgetp_null(*cache, (int)id);
    if (e == NULL) {
      free(ids);
      return RecipeLookupScan(id, outIndices, max, byOutput);
    }
  }
  int n = e->count < max ? e->count : max;
  if (outIndices != NULL)
    memcpy(outIndices, e->ids, (size_t)n * sizeof(int));
  return n;
}

int Recipes_FindByOutput(ItemId id, int *outIndices, int max) {
  return RecipeLookupCached(id, outIndices, max, true);
}

int Recipes_FindByInput(ItemId id, int *outIndices, int max) {
  return RecipeLookupCached(id, outIndices, max, false);
}

bool Recipes_MachineHasInput(const char *machine, ItemId id) {
  if (machine == NULL || id == ITEM_NONE)
    return false;
  int mi = Machine_FindIndex(machine);
  if (mi < 0)
    return false;
  RecipeBucket *bucket = &machineBuckets[mi];
  RecipeKeyList *exact = RecipeBucket_KeyList(bucket, (int)id, false);
  if (exact != NULL && exact->count > 0)
    return true;
  for (int i = 0; i < bucket->count; i++) {
    const Recipe *r = &recipes[bucket->items[i]];
    for (int j = 0; j < r->inputCount; j++)
      if (r->inputs[j].amount > 0 && Ingredient_MatchesItem(&r->inputs[j], id))
        return true;
  }
  return false;
}
