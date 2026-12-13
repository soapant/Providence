#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include "items.h"
#include "fluids.h"
#include "energy_tier.h"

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

typedef struct {
  char machine[RECIPE_MACHINE_NAME_MAX];
  bool shaped;
  Ingredient *inputs;
  int inputCount;
  Ingredient *outputs;
  int outputCount;
  uint8_t *outputChance;
  unsigned int time;
  RecipeEnergyType energyType;
  uint32_t euPerTick;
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
  uint32_t euPerTick;
  const RecipeIODef *inputs;
  int inputCount;
  const RecipeIODef *outputs;
  int outputCount;
  const RecipeIODef *nonconsumable;
  int nonconsumableCount;
} RecipeDef;

#define SEC(n_) ((uint32_t)(n_) * 20u)
#define COUNT(T, ...) \
  ((int)(sizeof((const T[]){__VA_ARGS__}) / sizeof(T)))
#define IN(...) \
  .inputs = (const RecipeIODef[]){__VA_ARGS__}, \
  .inputCount = COUNT(RecipeIODef, __VA_ARGS__)
#define OUT(...) \
  .outputs = (const RecipeIODef[]){__VA_ARGS__}, \
  .outputCount = COUNT(RecipeIODef, __VA_ARGS__)
#define RI(item_, count_) { .item = (item_), .amount = (count_) }
#define RF(fluid_, amount_) { .fluid = (fluid_), .amount = (amount_) }
#define RT(tag_, count_) { .tag = (tag_), .amount = (count_) }
#define RV(form_, count_) { .voltageForm = (form_), .amount = (count_) }
#define RP(part_, count_) { .voltagePart = (part_), .amount = (count_) }
#define RIO(item_, count_, chance_) \
  { .item = (item_), .amount = (count_), .chance = (chance_) }
#define RFO(fluid_, amount_, chance_) \
  { .fluid = (fluid_), .amount = (amount_), .chance = (chance_) }
#define REMPTY { 0 }
#define SKEY(ch_, item_) { .keyChar = (ch_), .item = (item_), .amount = 1 }
#define OUT1(item_) RI(item_, 1)
#define SHAPED(OUT_, R1_, R2_, R3_, ...) \
  .shaped = true, \
  .shapeRows = { R1_, R2_, R3_ }, \
  .shapeKeys = (const RecipeIODef[]){__VA_ARGS__}, \
  .shapeKeyCount = COUNT(RecipeIODef, __VA_ARGS__), \
  OUT(OUT_)
#define R(...) { .file = __FILE__, .line = __LINE__, __VA_ARGS__ }
#define RECIPES(MACHINE_, ...) \
  static const RecipeDef defs[] = { __VA_ARGS__ }; \
  static void RegisterRecipes(void) { \
    Recipes_QueueDefsFor((MACHINE_), defs, \
                         (int)(sizeof(defs) / sizeof(defs[0]))); \
  } \
  REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, RegisterRecipes)

void Recipes_QueueDefsFor(const char *machine, const RecipeDef *defs,
                          int count);

typedef struct RecipeBuilder RecipeBuilder;
RecipeBuilder *Recipe_BeginAt(const char *machine, VoltageTier tier,
                              const char *file, int line);
#define Recipe_Begin(machine_, tier_) \
  Recipe_BeginAt((machine_), (tier_), __FILE__, __LINE__)
void Recipe_In(RecipeBuilder *b, const char *item, uint64_t count);
void Recipe_InFluid(RecipeBuilder *b, const char *fluid, uint64_t amount);
void Recipe_InTag(RecipeBuilder *b, const char *tag, uint64_t count);
void Recipe_Out(RecipeBuilder *b, const char *item, uint64_t count);
void Recipe_OutFluid(RecipeBuilder *b, const char *fluid, uint64_t amount);
void Recipe_OutChance(RecipeBuilder *b, const char *item, uint64_t count,
                      unsigned chance);
void Recipe_Time(RecipeBuilder *b, uint32_t ticks);
void Recipe_EuPerTick(RecipeBuilder *b, uint32_t euPerTick);
void Recipe_Commit(RecipeBuilder *b);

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

void Recipes_Init(void);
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
                                        const FluidStack *fluids, int fluidCount,
                                        uint8_t mode);
void Recipes_ConsumeSlots(const Recipe *recipe, ItemStack *slots,
                          int slotCount);
const Ingredient *Recipe_Output(const Recipe *recipe);
ItemId Recipe_FindItemForTag(const char *tag);
int Recipes_FindByOutput(ItemId id, int *outIndices, int max);
int Recipes_FindByInput(ItemId id, int *outIndices, int max);

static inline bool Ingredient_ToStack(const Ingredient *ing, ItemStack *out) {
  if (out)
    *out = (ItemStack){0};
  if (ing == NULL || out == NULL || ing->amount == 0)
    return false;
  out->count = ing->amount;
  if (ing->kind == INGREDIENT_ITEM) {
    out->id = ing->item;
    return true;
  }
  if (ing->kind == INGREDIENT_TAG) {
    for (int i = 0; i < ing->tagCount; i++) {
      ItemId id = Recipe_FindItemForTag(ing->tags[i]);
      if (id != ITEM_NONE) {
        out->id = id;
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
