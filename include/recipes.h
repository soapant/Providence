#pragma once
#include "items.h"

#define MAX_RECIPES 256

typedef enum {
    RECIPE_MACHINE_CRAFTING_TABLE = 0,
    RECIPE_MACHINE_FURNACE,
} RecipeMachine;

typedef struct {
    RecipeMachine machine;
    bool shaped;
    ItemStack reqs[9];
    ItemStack result;
} Recipe;

void Recipes_Init(void);
void Recipes_Register(Recipe recipe);
void Recipes_LoadFile(const char *path);
int Recipes_Count(void);
const Recipe *Recipes_Get(int index);
const Recipe *Recipes_MatchShaped(RecipeMachine machine, const ItemStack grid[9]);
const Recipe *Recipes_MatchShapeless(RecipeMachine machine, const ItemStack grid[9]);
const Recipe *Recipes_Match(RecipeMachine machine, const ItemStack grid[9]);
