#pragma once
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "items.h"
#include "fluids.h"
#include "energy_tier.h"
#include "material_data.h"

#define RECIPE_MACHINE_NAME_MAX 64
#define RECIPE_TAG_LEN 32

#define RECIPE_MACHINE_CRAFTING_TABLE "crafting_table"

typedef enum RecipeEnergyType {
  RECIPE_ENERGY_NONE = 0,
  RECIPE_ENERGY_EU = 1,
} RecipeEnergyType;

typedef enum IngredientKind {
  INGREDIENT_ITEM = 0,
  INGREDIENT_TAG = 1,
  INGREDIENT_FLUID = 2,
} IngredientKind;

typedef struct {
  uint8_t kind;
  ItemId item;
  FluidId fluid;
  uint64_t amount;
  int tagCount;
  char (*tags)[RECIPE_TAG_LEN];
} Ingredient;

#define RECIPE_SOURCE_MAX 96

typedef struct {
  char machine[RECIPE_MACHINE_NAME_MAX];
  char file[RECIPE_SOURCE_MAX];
  int32_t line;
  bool shaped;
  Ingredient *inputs;
  int inputCount;
  Ingredient *outputs;
  int outputCount;
  uint8_t *outputChance;
  uint8_t *inputNonconsumable;
  unsigned int time;
  RecipeEnergyType energyType;
  uint64_t euPerTick;
  uint8_t voltageFloor;
  uint8_t scienceTier;
  uint8_t mode;
} Recipe;

typedef struct {
  const char *item;
  const char *fluid;
  const char *tag;
  const char *voltageForm;
  const char *voltagePart;
  char keyChar;
  uint64_t amount;
  uint8_t chance;
  uint8_t nonconsumable;
} RecipeIODef;

typedef struct {
  const char *file;
  int line;
  const char *machine;
  bool shaped;
  const char *shapeRows[3];
  const RecipeIODef *shapeKeys;
  int shapeKeyCount;
  uint32_t time;
  uint8_t mode;
  VoltageTier tier;
  bool hasScienceTier;
  uint8_t scienceTier;
  uint64_t euPerTick;
  const RecipeIODef *inputs;
  int inputCount;
  const RecipeIODef *outputs;
  int outputCount;
  const RecipeIODef *nonconsumable;
  int nonconsumableCount;
} RecipeDef;

void Recipes_QueueDefsFor(const char *machine, const RecipeDef *defs,
                          int count);

void Recipes_SetContext(const char *machine, VoltageTier tier);
bool Recipe_Parse(const char *file, int line, const char *str);
bool Recipe_ParseTier(const char *file, int line, VoltageTier tier,
                      const char *str);
bool Recipe_ParseWithTech(const char *file, int line, VoltageTier tech,
                          const char *str);
bool Recipe_ParseTierScoped(const char *file, int line, VoltageTier tier,
                            VoltageTier tech, const char *str);
bool Recipe_ParseShaped(const char *file, int line, const char *out,
                        const char *r1, const char *r2, const char *r3,
                        const char *const *keys, int keyCount);
int Recipes_DefErrorCount(void);

#define recipe(str_) Recipe_Parse(__FILE__, __LINE__, (str_))
#define recipe_tier(tier_, str_)                                               \
  Recipe_ParseTier(__FILE__, __LINE__, (tier_), (str_))
#define recipe_tech(tech_, str_)                                               \
  Recipe_ParseWithTech(__FILE__, __LINE__, (tech_), (str_))
#define recipe_tier_scoped(tier_, tech_, str_)                                 \
  Recipe_ParseTierScoped(__FILE__, __LINE__, (tier_), (tech_), (str_))

static inline int Recipe_MaterialTier(const MaterialData *mat) {
  int tier = Material_VoltageTierIndex(mat);
  if (tier < 0) {
    const VoltageTierDef *td = VoltageTier_Find(mat->maxTier);
    tier = td != NULL ? (int)td->tier : 0;
  }
  return tier;
}

static inline void Recipe_AddTieredImpl(const char *file, int line, int tier,
                                        const char *fmt, ...) {
  char buf[1024];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(buf, sizeof(buf), fmt, ap);
  va_end(ap);
  Recipe_ParseTierScoped(file, line, (VoltageTier)tier, (VoltageTier)tier, buf);
}

#define Recipe_AddTieredAt(tier, fmt, ...)                                     \
  Recipe_AddTieredImpl(__FILE__, __LINE__, (tier), (fmt), ##__VA_ARGS__)

#define MAT_FILTER_ALL 0u
#define MAT_FILTER_VOLTAGE (1u << 0)
#define MAT_FILTER_ORE (1u << 1)
#define MAT_FILTER_CRYSTAL (1u << 2)

void Recipes_ForEachMaterialAt(const char *file, int line, uint32_t filter,
                               VoltageTier tier, const char *tmpl);
#define Recipes_ForEachMaterial(filter, tier, tmpl)                            \
  Recipes_ForEachMaterialAt(__FILE__, __LINE__, (filter), (tier), (tmpl))

typedef void (*RecipeMaterialFn)(const MaterialData *mat, void *user);

void Recipes_ForEachMaterialDo(uint32_t filter, RecipeMaterialFn fn,
                               void *user);

void Recipes_ForEachVoltageAt(const char *file, int line, const char *tmpl);
#define Recipes_ForEachVoltage(tmpl)                                           \
  Recipes_ForEachVoltageAt(__FILE__, __LINE__, (tmpl))
#define shaped(out_, r1_, r2_, r3_, ...)                                       \
  Recipe_ParseShaped(                                                          \
      __FILE__, __LINE__, (out_), (r1_), (r2_), (r3_),                         \
      (const char *[]){__VA_ARGS__},                                           \
      (int)(sizeof((const char *[]){__VA_ARGS__}) / sizeof(const char *)))
#define RECIPE_MODULE(fn_, machine_, tier_)                                    \
  static void fn_(void);                                                       \
  static void fn_##_register(void) {                                           \
    Recipes_SetContext((machine_), (tier_));                                   \
    fn_();                                                                     \
  }                                                                            \
  REGISTER_MODULE(MODULE_PRIO_RECIPE_CONTENT, fn_##_register);                 \
  static void fn_(void)

static inline bool Ingredient_IsEmpty(const Ingredient *ing) {
  return ing == NULL || ing->amount == 0;
}

static inline bool Ingredient_MatchesItem(const Ingredient *ing, ItemId id) {
  if (ing == NULL || id == ITEM_NONE)
    return false;
  if (ing->kind == INGREDIENT_ITEM)
    return ing->item == id;
  if (ing->kind == INGREDIENT_TAG)
    for (int i = 0; i < ing->tagCount; i++)
      if (Item_HasTag(id, ing->tags[i]))
        return true;
  return false;
}

typedef void (*RecipePostProcessFn)(void);
void Recipes_RegisterPostProcess(RecipePostProcessFn fn);
void Recipes_Init(void);
int Recipes_PrintMatches(const char *query, bool usesOnly);
int Registry_QueryPrint(const char *kind, const char *name);
int Recipes_ParseErrorCount(void);
const char *Recipes_ParseErrorAt(int index);
void Recipes_Shutdown(void);
void Recipes_Register(Recipe recipe);
void Recipes_LoadFile(const char *path);
void Recipes_LoadFileAppend(const char *path);
int Recipes_Count(void);
const Recipe *Recipes_Get(int index);
Recipe *Recipes_GetMutable(int index);
const Recipe *Recipes_Match(const char *machine, const ItemStack *inputs,
                            int inputCount);
void Recipes_Consume(const Recipe *recipe, ItemStack *inputs, int inputCount);
void Recipes_ConsumeProvidence(const Recipe *recipe, ItemStack *inputs,
                               int inputCount, uint32_t multMilli,
                               int32_t *carry);
const Recipe *Recipes_MatchExtended(const char *machine, const ItemStack *items,
                                    int itemCount, const FluidStack *fluids,
                                    int fluidCount);
const Recipe *Recipes_MatchExtendedMode(const char *machine,
                                        const ItemStack *items, int itemCount,
                                        const FluidStack *fluids,
                                        int fluidCount, uint8_t mode);
const Recipe *
Recipes_MatchExtendedModeGated(const char *machine, const ItemStack *items,
                               int itemCount, const FluidStack *fluids,
                               int fluidCount, uint8_t mode, uint8_t techTier,
                               uint8_t hardwareTier);
void Recipes_ConsumeSlots(const Recipe *recipe, ItemStack *slots,
                          int slotCount);
const Ingredient *Recipe_Output(const Recipe *recipe);
ItemId Recipe_FindItemForTag(const char *tag);
int Recipes_FindByOutput(ItemId id, int *outIndices, int max);
int Recipes_FindByInput(ItemId id, int *outIndices, int max);
bool Recipes_MachineHasInput(const char *machine, ItemId id);

static inline bool Ingredient_ToStack(const Ingredient *ing, ItemStack *out) {
  if (out)
    *out = (ItemStack){0};
  if (ing == NULL || out == NULL || ing->amount == 0)
    return false;
  out->count = ing->amount;
  if (ing->kind == INGREDIENT_ITEM) {
    out->id = ing->item;
    Item *it = Item_Get(ing->item);
    out->durability = it != NULL ? it->durability : 0;
    return true;
  }
  if (ing->kind == INGREDIENT_TAG) {
    for (int i = 0; i < ing->tagCount; i++) {
      ItemId id = Recipe_FindItemForTag(ing->tags[i]);
      if (id != ITEM_NONE) {
        out->id = id;
        Item *it = Item_Get(id);
        out->durability = it != NULL ? it->durability : 0;
        return true;
      }
    }
    out->count = 0;
    return false;
  }
  if (ing->kind == INGREDIENT_FLUID) {
    for (ItemId i = 1; i < Item_Count(); i++) {
      Item *it = Item_Get(i);
      if (it != NULL && it->fluidCapacity > 0) {
        out->id = i;
        out->count = 1;
        out->fluid.id = ing->fluid;
        out->fluid.amount = ing->amount;
        return true;
      }
    }
    out->count = 0;
    return false;
  }
  out->count = 0;
  return false;
}
