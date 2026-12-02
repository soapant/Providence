#pragma once
#include "items.h"
#include "block.h"

#define MAX_RECIPES 256
#define RECIPE_MACHINE_NAME_MAX 32

#define RECIPE_MACHINE_CRAFTING_TABLE "crafting_table"
#define RECIPE_MACHINE_FURNACE "furnace"

typedef struct {
    char machine[RECIPE_MACHINE_NAME_MAX];
    bool shaped;
    ItemStack reqs[9];
    ItemStack result;
    unsigned int time;
} Recipe;

typedef struct {
    char id[RECIPE_MACHINE_NAME_MAX];
    char name[RECIPE_MACHINE_NAME_MAX];
    int inputSlots;
    int outputSlots;
    int fuelSlot;
    const char *fuelTag;
    unsigned int time;
    bool manual;
} MachineDef;

#define MAX_MACHINES 128

void Recipes_Init(void);
void Recipes_Register(Recipe recipe);
void Recipes_LoadFile(const char *path);
int Recipes_Count(void);
const Recipe *Recipes_Get(int index);
const Recipe *Recipes_MatchShaped(const char *machine, const ItemStack grid[9]);
const Recipe *Recipes_MatchShapeless(const char *machine, const ItemStack grid[9]);
const Recipe *Recipes_Match(const char *machine, const ItemStack grid[9]);
void Recipes_Consume(const Recipe *recipe, ItemStack grid[9]);

void Machines_Init(void);
bool Machine_Register(MachineDef def);

#if defined(__GNUC__)
#define MACHINE_CTOR __attribute__((constructor))
#else
#define MACHINE_CTOR
#endif

#define REGISTER_MACHINE(NAME, BLOCK_ID, BLOCK_DEF, MACHINE_DEF)    \
    static void NAME##_register(void) {                             \
        Block_RegisterAt((BLOCK_ID), (BLOCK_DEF));                  \
        Machine_Register((MACHINE_DEF));                            \
    }                                                               \
    MACHINE_CTOR static void NAME##_ctor(void) { NAME##_register(); }
const MachineDef *Machine_Find(const char *id);
int Machine_Count(void);
const MachineDef *Machine_Get(int index);
