#include "recipes.h"
#include "module_init.h"

/* 12 recipes formerly in assets/recipes.json (see migration_recipes.txt). */
static const RecipeIODef in0[] = { RI("Tailings Dust", 15) };
static const RecipeIODef out0[] = { RI("Coal Dust", 5), RI("Raw Titanium Ore", 1), RI("Raw Tin Ore", 1) };
static const RecipeIODef in1[] = { RI("Tailings Dust", 15) };
static const RecipeIODef out1[] = { RI("Coal Dust", 5), RI("Rich Dust", 2) };
static const RecipeIODef in2[] = { RI("Rich Dust", 25) };
static const RecipeIODef out2[] = { RI("Iron Oxide Dust", 2), RI("Chromite Sand Dust", 3) };
static const RecipeIODef in3[] = { RI("Soot Dust", 2) };
static const RecipeIODef out3[] = { RIO("Raw Iron Ore", 1, 20), RIO("Raw Copper Ore", 1, 20), RIO("Ash Dust", 1, 30), RIO("Raw Aluminium Ore", 1, 10), RIO("Raw Zinc Ore", 1, 10), RIO("Raw Lead Ore", 1, 10) };
static const RecipeIODef in4[] = { RI("Soot Dust", 10) };
static const RecipeIODef out4[] = { RI("Raw Iron Ore", 10) };
static const RecipeIODef in5[] = { RI("Soot Dust", 10) };
static const RecipeIODef out5[] = { RI("Raw Copper Ore", 8) };
static const RecipeIODef in6[] = { RI("Soot Dust", 10) };
static const RecipeIODef out6[] = { RI("Raw Zinc Ore", 8) };
static const RecipeIODef in7[] = { RI("Soot Dust", 10) };
static const RecipeIODef out7[] = { RI("Raw Lead Ore", 8) };
static const RecipeIODef in8[] = { RI("Soot Dust", 10) };
static const RecipeIODef out8[] = { RI("Raw Aluminium Ore", 10) };
static const RecipeIODef in9[] = { RI("Soot Dust", 10) };
static const RecipeIODef out9[] = { RIO("Gold Dust", 1, 5) };
static const RecipeIODef in10[] = { RI("Soot Dust", 10) };
static const RecipeIODef out10[] = { RIO("Silver Dust", 1, 3) };
static const RecipeIODef in11[] = { RI("Coke Dust", 4) };
static const RecipeIODef out11[] = { RI("Carbon Dust", 2), RI("Ash Dust", 1) };

static const RecipeDef defs[] = {
    { .machine = "centrifuge", .euPerTick = 32, .minTier = "MV", .inputs = in0, .inputCount = 1, .outputs = out0, .outputCount = 3 },
    { .machine = "centrifuge", .euPerTick = 32, .minTier = "MV", .inputs = in1, .inputCount = 1, .outputs = out1, .outputCount = 2 },
    { .machine = "centrifuge", .euPerTick = 32, .minTier = "MV", .inputs = in2, .inputCount = 1, .outputs = out2, .outputCount = 2 },
    { .machine = "centrifuge", .time = 1200, .euPerTick = 32, .minTier = "MV", .inputs = in3, .inputCount = 1, .outputs = out3, .outputCount = 6 },
    { .machine = "centrifuge", .time = 600, .euPerTick = 32, .minTier = "MV", .inputs = in4, .inputCount = 1, .outputs = out4, .outputCount = 1 },
    { .machine = "centrifuge", .time = 600, .euPerTick = 32, .minTier = "MV", .inputs = in5, .inputCount = 1, .outputs = out5, .outputCount = 1 },
    { .machine = "centrifuge", .time = 600, .euPerTick = 32, .minTier = "MV", .inputs = in6, .inputCount = 1, .outputs = out6, .outputCount = 1 },
    { .machine = "centrifuge", .time = 600, .euPerTick = 32, .minTier = "MV", .inputs = in7, .inputCount = 1, .outputs = out7, .outputCount = 1 },
    { .machine = "centrifuge", .time = 600, .euPerTick = 32, .minTier = "MV", .inputs = in8, .inputCount = 1, .outputs = out8, .outputCount = 1 },
    { .machine = "centrifuge", .time = 600, .euPerTick = 32, .minTier = "MV", .inputs = in9, .inputCount = 1, .outputs = out9, .outputCount = 1 },
    { .machine = "centrifuge", .time = 600, .euPerTick = 32, .minTier = "MV", .inputs = in10, .inputCount = 1, .outputs = out10, .outputCount = 1 },
    { .machine = "centrifuge", .euPerTick = 32, .minTier = "MV", .inputs = in11, .inputCount = 1, .outputs = out11, .outputCount = 2 },
};

static void CentrifugeRecipes(void) {
  Recipes_QueueDefs(defs, (int)(sizeof(defs) / sizeof(defs[0])));
}
REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, CentrifugeRecipes);
