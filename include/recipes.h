#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include "items.h"
#include "fluids.h"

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
  uint64_t amount;
  uint8_t chance;                             
} RecipeIODef;

typedef struct {
  const char *machine;
  bool shaped;
  uint32_t time;
  uint8_t mode;
  uint32_t euPerTick;                         
  const char *minTier;                                      
  const char *tier;                                          
  const RecipeIODef *inputs;
  int inputCount;
  const RecipeIODef *outputs;
  int outputCount;
  const RecipeIODef *nonconsumable;
  int nonconsumableCount;
} RecipeDef;

#define RI(item_, count_) { .item = (item_), .amount = (count_) }
#define RF(fluid_, amount_) { .fluid = (fluid_), .amount = (amount_) }
#define RT(tag_, count_) { .tag = (tag_), .amount = (count_) }
#define RIO(item_, count_, chance_) \
  { .item = (item_), .amount = (count_), .chance = (chance_) }
#define RFO(fluid_, amount_, chance_) \
  { .fluid = (fluid_), .amount = (amount_), .chance = (chance_) }
#define REMPTY { 0 }

void Recipes_QueueDefs(const RecipeDef *defs, int count);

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
