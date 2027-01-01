#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "world.h"
#include "module_init.h"
#include "items.h"
#include "block.h"
#include "block_keys.h"
#include "machines.h"
#include "recipes.h"
#include "fluids.h"
#include "capability.h"
#include "stats.h"

static void InitGame(void) {
  SetTraceLogLevel(LOG_NONE);
  SetConfigFlags(FLAG_WINDOW_HIDDEN);
  InitWindow(1, 1, "t");
  Block_LoadCoreData("core/blocks_data.json");
  Module_InitPriority(MODULE_PRIO_MACHINE_CONTENT);
  Block_LoadCoreData("core/blocks_data.json");
  Block_InitRegistry();
  Item_LoadManifest("core/items_data.json");
  Item_InitRegistry();
  Recipes_Init();
  Fluid_InitRegistry();
  Fluid_LoadCoreData("core/fluid_data.json", "core/material_data.json");
}

static World w;

static Ingredient Ing(ItemId id, uint64_t n) {
  return (Ingredient){.kind = INGREDIENT_ITEM, .item = id, .amount = n};
}

static void AddTestRecipe(const char *machine, Ingredient *ins, int inN,
                          Ingredient *outs, int outN, int energyType,
                          uint32_t euPerTick, uint32_t time) {
  Recipe r = {0};
  snprintf(r.machine, sizeof(r.machine), "%s", machine);
  r.inputs = malloc(sizeof(Ingredient) * (size_t)inN);
  memcpy(r.inputs, ins, sizeof(Ingredient) * (size_t)inN);
  r.inputCount = inN;
  r.outputs = malloc(sizeof(Ingredient) * (size_t)outN);
  memcpy(r.outputs, outs, sizeof(Ingredient) * (size_t)outN);
  r.outputCount = outN;
  r.outputChance = calloc((size_t)outN, 1);
  for (int i = 0; i < outN; i++)
    r.outputChance[i] = 100;
  r.energyType = (RecipeEnergyType)energyType;
  r.euPerTick = euPerTick;
  r.time = time;
  Recipes_Register(r);
}

typedef struct {
  int x, y, z;
  BlockId id;
  BlockState *st;
  const MachineDef *m;
} Machine;

static Machine Place(int x, int y, int z, const char *name) {
  Machine mc = {x, y, z, 0, NULL, NULL};
  mc.id = Block_FromName(name);
  assert(mc.id != BLOCK_AIR);
  World_SetBlock(&w, x, y, z, mc.id);
  mc.st = World_EnsureBlockState(&w, x, y, z);
  assert(mc.st != NULL);
  mc.m = Block_GetMachineDef(mc.id);
  assert(mc.m != NULL);
  return mc;
}

static void EditSetKey(MachineContext *ctx, void *ud) {
  (void)ud;
  BlockState_SetInt(ctx->state, "testKey", 42);
}

static void EditRunTick(MachineContext *ctx, void *ud) {
  (void)ud;
  if (ctx->def != NULL && ctx->def->tickFn != NULL)
    ctx->def->tickFn(ctx);
}

static void TestEuTick(MachineContext *ctx) {
  Machine_ProcessRecipe(ctx, -1, NULL, 100);
}

static void TestNoEuTick(MachineContext *ctx) {
  Machine_ProcessRecipe(ctx, -1, NULL, 100);
}

static void TestGeneratorTick(MachineContext *ctx) {
  Machine_GenerateEu(ctx, 0, 10);
}

REGISTER_MACHINE(test_eu, "Test EU Machine",
                 (.id = "test_eu_machine", .name = "Test EU Machine",
                  .slotCount = 2,
                  .slots = MACHINE_SLOTS(MACHINE_SLOT_IN, MACHINE_SLOT_OUT),
                  .kind = MACHINE_KIND_EU_CONSUMER, .voltageTier = VOLT_ULV,
                  .energyStorageCount = 1, .energyStorages = {{.input = true}},
                  .tickFn = TestEuTick),
                 (.name = "Test EU Machine",
                  .tex = BLOCK_TEX_ALL("assets/block/stone.png"), .solid = true,
                  .drop = "Test EU Machine"));

REGISTER_MACHINE(test_noeu, "Test No-EU Machine",
                 (.id = "test_noeu_machine", .name = "Test No-EU Machine",
                  .slotCount = 2,
                  .slots = MACHINE_SLOTS(MACHINE_SLOT_IN, MACHINE_SLOT_OUT),
                  .tickFn = TestNoEuTick),
                 (.name = "Test No-EU Machine",
                  .tex = BLOCK_TEX_ALL("assets/block/stone.png"), .solid = true,
                  .drop = "Test No-EU Machine"));

static void TestFluidTick(MachineContext *ctx) {
  if (ctx->state == NULL || ctx->state->fluidCount < 1)
    return;
  BlockFluidTank *tank = &ctx->state->fluids[0];
  tank->id = 1;
  tank->amount += 10;
}

REGISTER_MACHINE(test_fluid, "Test Fluid Machine",
                 (.id = "test_fluid_machine", .name = "Test Fluid Machine",
                  .fluidTankCount = 1,
                  .fluidTanks = {{.capacity = 1000, .output = true}},
                  .tickFn = TestFluidTick),
                 (.name = "Test Fluid Machine",
                  .tex = BLOCK_TEX_ALL("assets/block/stone.png"), .solid = true,
                  .drop = "Test Fluid Machine"));

static void TestFluidOnlyTick(MachineContext *ctx) {
  Machine_ProcessRecipe(ctx, -1, NULL, 10);
}

REGISTER_MACHINE(test_fluid_only, "Test Fluid Only",
                 (.id = "test_fluid_only", .name = "Test Fluid Only",
                  .fluidTankCount = 2,
                  .fluidTanks = {{.capacity = 1000, .input = true},
                                 {.capacity = 1000, .output = true}},
                  .tickFn = TestFluidOnlyTick),
                 (.name = "Test Fluid Only",
                  .tex = BLOCK_TEX_ALL("assets/block/stone.png"), .solid = true,
                  .drop = "Test Fluid Only"));

static void TestFluidGenTick(MachineContext *ctx) {
  Machine_BurnFluidEu(ctx, 0, Machine_ParallelScaleEu(ctx, 8));
}

REGISTER_MACHINE(test_fluid_gen, "Test Fluid Generator",
                 (.id = "test_fluid_generator", .name = "Test Fluid Generator",
                  .fluidTankCount = 1,
                  .fluidTanks = {{.capacity = 1000, .input = true}},
                  .kind = MACHINE_KIND_EU_PRODUCER, .voltageTier = VOLT_ULV,
                  .energyStorageCount = 1,
                  .energyStorages = {{.output = true, .capacity = 100000}},
                  .tickFn = TestFluidGenTick),
                 (.name = "Test Fluid Generator",
                  .tex = BLOCK_TEX_ALL("assets/block/stone.png"), .solid = true,
                  .drop = "Test Fluid Generator"));

REGISTER_MACHINE(test_gen, "Test Generator",
                 (.id = "test_generator", .name = "Test Generator",
                  .kind = MACHINE_KIND_EU_PRODUCER, .voltageTier = VOLT_ULV,
                  .energyStorageCount = 1, .energyStorages = {{.output = true}},
                  .tickFn = TestGeneratorTick),
                 (.name = "Test Generator",
                  .tex = BLOCK_TEX_ALL("assets/block/stone.png"), .solid = true,
                  .drop = "Test Generator"));

static void TestMultiRecipeTick(MachineContext *ctx) {
  Machine_ProcessRecipe(ctx, -1, NULL, 4);
}

REGISTER_MACHINE(test_multi_recipe, "Test Multi Recipe Machine",
                 (.id = "test_multi_recipe",
                  .name = "Test Multi Recipe Machine", .slotCount = 2,
                  .slots = MACHINE_SLOTS(MACHINE_SLOT_IN, MACHINE_SLOT_OUT),
                  .recipeId = "test_multi_primary",
                  .extraRecipeIds = {"test_eu_machine"},
                  .extraRecipeIdCount = 1, .tickFn = TestMultiRecipeTick),
                 (.name = "Test Multi Recipe Machine",
                  .tex = BLOCK_TEX_ALL("assets/block/stone.png"), .solid = true,
                  .drop = "Test Multi Recipe Machine"));

int main(void) {
  InitGame();
  World_Init(&w, 0);
  w.render_distance = 2;
  for (int i = 0; i < 300; i++)
    World_Update(&w, (Vector3){0, 0, 0});

  ItemId sand = Item_FromName("Sand");
  ItemId stick = Item_FromName("Stick");
  assert(sand != ITEM_NONE && stick != ITEM_NONE);
  AddTestRecipe("test_eu_machine", (Ingredient[]){Ing(sand, 1)}, 1,
                (Ingredient[]){Ing(stick, 1)}, 1, RECIPE_ENERGY_EU, 2, 4);
  AddTestRecipe("test_noeu_machine", (Ingredient[]){Ing(sand, 3)}, 1,
                (Ingredient[]){Ing(stick, 1)}, 1, RECIPE_ENERGY_NONE, 0, 2);

  int y = -20;

  {
    Machine mc = Place(2, y, 2, "Test EU Machine");
    MachineContext ctx = {&w, mc.x, mc.y, mc.z, mc.st, mc.m};
    assert(Machine_Edit(&w, mc.x, mc.y, mc.z, mc.m, EditSetKey, NULL));
    BlockState *after = World_GetBlockState(&w, mc.x, mc.y, mc.z);
    assert(after != NULL);
    assert(BlockState_GetInt(after, "testKey", 0) == 42);
    ctx.state = after;

    *BlockState_Slot(after, 0) = (ItemStack){sand, 1, {0, 0}};
    *BlockState_Slot(after, 1) = (ItemStack){0};
    assert(
        World_BlockStateSetEnergyEx(&w, mc.x, mc.y, mc.z, 0, 1000, 1000, 2, 2));

    assert(!Machine_PayEu(&ctx, 2000));
    for (int i = 0; i < 300 && BlockState_Slot(after, 1)->count == 0; i++)
      Machine_ProcessRecipe(&ctx, -1, NULL, mc.m->defaultTime);
    assert(BlockState_Slot(after, 0)->count == 0);
    assert(BlockState_Slot(after, 1)->id == stick &&
           BlockState_Slot(after, 1)->count == 1);
    U128 a = 0, c = 0;
    World_BlockStateGetEnergy(&w, mc.x, mc.y, mc.z, 0, &a, &c);
    assert(a == 1000 - 8);
    assert(Machine_PayEu(&ctx, 900));
    World_BlockStateGetEnergy(&w, mc.x, mc.y, mc.z, 0, &a, &c);
    assert(a == 92);
    assert(!Machine_PayEu(&ctx, 200));
    World_BlockStateGetEnergy(&w, mc.x, mc.y, mc.z, 0, &a, &c);
    assert(a == 92);
  }

  {
    Machine mc = Place(8, y, 2, "Test EU Machine");
    MachineContext ctx = {&w, mc.x, mc.y, mc.z, mc.st, mc.m};
    *BlockState_Slot(mc.st, 0) = (ItemStack){sand, 8, {0, 0}};
    *BlockState_Slot(mc.st, 1) = (ItemStack){0};
    BlockState_SetInt(mc.st, BLOCK_MB_PARALLEL_KEY, 8);
    assert(
        World_BlockStateSetEnergyEx(&w, mc.x, mc.y, mc.z, 0, 1000, 1000, 2, 2));
    for (int i = 0; i < 4; i++)
      assert(Machine_ProcessRecipe(&ctx, -1, NULL, mc.m->defaultTime));
    assert(BlockState_Slot(mc.st, 0)->count == 0);
    assert(BlockState_Slot(mc.st, 1)->id == stick &&
           BlockState_Slot(mc.st, 1)->count == 8);
    U128 a = 0, c = 0;
    World_BlockStateGetEnergy(&w, mc.x, mc.y, mc.z, 0, &a, &c);
    assert(a == 1000 - 64);
  }

  {
    Machine mc = Place(12, y, 4, "Test EU Machine");
    MachineContext ctx = {&w, mc.x, mc.y, mc.z, mc.st, mc.m};
    *BlockState_Slot(mc.st, 0) = (ItemStack){sand, 4, {0, 0}};
    *BlockState_Slot(mc.st, 1) = (ItemStack){0};
    BlockState_SetInt(mc.st, BLOCK_MB_PARALLEL_KEY, 4);
    BlockState_SetInt(mc.st, BLOCK_MB_TIER_KEY, VOLT_LV);
    assert(
        World_BlockStateSetEnergyEx(&w, mc.x, mc.y, mc.z, 0, 20, 1000, 2, 2));
    assert(Machine_ProcessRecipe(&ctx, -1, NULL, mc.m->defaultTime));
    assert(BlockState_GetInt(mc.st, MACHINE_OC_STEPS_KEY, -1) == 0);
    assert(BlockState_GetInt(mc.st, MACHINE_PARALLEL_KEY, 0) == 4);
    U128 a = 0, c = 0;
    World_BlockStateGetEnergy(&w, mc.x, mc.y, mc.z, 0, &a, &c);
    assert(a == 12);
  }

  {
    Machine mc = Place(16, y, 4, "Test EU Machine");
    MachineContext ctx = {&w, mc.x, mc.y, mc.z, mc.st, mc.m};
    BlockState_SetInt(mc.st, BLOCK_MB_PARALLEL_KEY, 4);
    BlockState_SetInt(mc.st, BLOCK_MB_TIER_KEY, VOLT_LV);
    assert(
        World_BlockStateSetEnergyEx(&w, mc.x, mc.y, mc.z, 0, 20, 1000, 8, 8));
    assert(!Machine_TickPowered(&ctx, 200, MACHINE_POWER_EU));
    assert(BlockState_GetInt(mc.st, MACHINE_OC_STEPS_KEY, -1) == 0);
    assert(BlockState_GetInt(mc.st, MACHINE_PARALLEL_KEY, 0) == 4);
    U128 a = 0, c = 0;
    World_BlockStateGetEnergy(&w, mc.x, mc.y, mc.z, 0, &a, &c);
    assert(a == 12);
  }

  {
    Machine mc = Place(10, y, 2, "Test EU Machine");
    MachineContext ctx = {&w, mc.x, mc.y, mc.z, mc.st, mc.m};
    *BlockState_Slot(mc.st, 0) = (ItemStack){sand, 1, {0, 0}};
    *BlockState_Slot(mc.st, 1) = (ItemStack){0};
    BlockState_SetInt(mc.st, BLOCK_MB_TIER_KEY, VOLT_LV);
    BlockState_SetInt(mc.st, BLOCK_MB_PERFECT_OC_KEY, 1);
    assert(
        World_BlockStateSetEnergyEx(&w, mc.x, mc.y, mc.z, 0, 1000, 1000, 2, 2));
    assert(Machine_ProcessRecipe(&ctx, -1, NULL, mc.m->defaultTime));
    assert(BlockState_Slot(mc.st, 0)->count == 0);
    assert(BlockState_Slot(mc.st, 1)->id == stick &&
           BlockState_Slot(mc.st, 1)->count == 1);
    U128 a = 0, c = 0;
    World_BlockStateGetEnergy(&w, mc.x, mc.y, mc.z, 0, &a, &c);
    assert(a == 1000 - VoltageTier_EuPerTick(VOLT_ULV) * 4);
  }

  {
    Machine mc = Place(8, y, 4, "Test EU Machine");
    MachineContext ctx = {&w, mc.x, mc.y, mc.z, mc.st, mc.m};
    *BlockState_Slot(mc.st, 0) = (ItemStack){sand, 3, {0, 0}};
    *BlockState_Slot(mc.st, 1) = (ItemStack){0};
    BlockState_SetInt(mc.st, BLOCK_MB_PARALLEL_KEY, 8);
    assert(
        World_BlockStateSetEnergyEx(&w, mc.x, mc.y, mc.z, 0, 1000, 1000, 2, 2));
    for (int i = 0; i < 4; i++)
      assert(Machine_ProcessRecipe(&ctx, -1, NULL, mc.m->defaultTime));
    assert(BlockState_Slot(mc.st, 0)->count == 0);
    assert(BlockState_Slot(mc.st, 1)->id == stick &&
           BlockState_Slot(mc.st, 1)->count == 3);
    U128 a = 0, c = 0;
    World_BlockStateGetEnergy(&w, mc.x, mc.y, mc.z, 0, &a, &c);
    assert(a == 1000 - 24);
  }

  {
    Machine mc = Place(14, y, 2, "Test EU Machine");
    MachineContext ctx = {&w, mc.x, mc.y, mc.z, mc.st, mc.m};
    const Recipe *r = NULL;
    for (int i = 0; i < Recipes_Count() && r == NULL; i++) {
      const Recipe *rr = Recipes_Get(i);
      if (rr != NULL && strcmp(rr->machine, "test_eu_machine") == 0)
        r = rr;
    }
    assert(r != NULL);
    assert(Machine_RecipeEuPerTick(&ctx, r, 1) == 2);
    BlockState_SetInt(mc.st, BLOCK_MB_TIER_KEY, VOLT_LV);
    assert(Machine_RecipeEuPerTick(&ctx, r, 1) == 8);
    assert(Machine_RecipeEuPerTick(&ctx, r, 8) == 64);
    BlockState_SetInt(mc.st, BLOCK_MB_PERFECT_OC_KEY, 1);
    assert(Machine_RecipeEuPerTick(&ctx, r, 8) == 64);
  }

  {
    Machine mc = Place(4, y, 2, "Test EU Machine");
    MachineContext ctx = {&w, mc.x, mc.y, mc.z, mc.st, mc.m};
    *BlockState_Slot(mc.st, 0) = (ItemStack){sand, 1, {0, 0}};
    *BlockState_Slot(mc.st, 1) = (ItemStack){0};
    assert(World_BlockStateSetEnergyEx(&w, mc.x, mc.y, mc.z, 0, 0, 1000, 2, 2));
    assert(!Machine_ProcessRecipe(&ctx, -1, NULL, mc.m->defaultTime));
    assert(BlockState_GetProgress(mc.st) == 0);
    assert(BlockState_GetInt(mc.st, MACHINE_STATUS_KEY, 0) ==
           MACHINE_STATUS_NO_POWER);
    assert(BlockState_Slot(mc.st, 0)->count == 1);
  }

  {
    Machine mc = Place(6, y, 2, "Test EU Machine");
    MachineContext ctx = {&w, mc.x, mc.y, mc.z, mc.st, mc.m};
    ItemId oak = Item_FromName("Oak Log");
    assert(oak != ITEM_NONE);
    *BlockState_Slot(mc.st, 0) = (ItemStack){sand, 1, {0, 0}};
    *BlockState_Slot(mc.st, 1) = (ItemStack){oak, 1, {0, 0}};
    assert(
        World_BlockStateSetEnergyEx(&w, mc.x, mc.y, mc.z, 0, 500, 500, 2, 2));
    assert(!Machine_ProcessRecipe(&ctx, -1, NULL, mc.m->defaultTime));
    assert(BlockState_GetInt(mc.st, MACHINE_STATUS_KEY, 0) ==
           MACHINE_STATUS_OUTPUT_FULL);
    U128 a = 0, c = 0;
    World_BlockStateGetEnergy(&w, mc.x, mc.y, mc.z, 0, &a, &c);
    assert(a == 500);
    assert(BlockState_Slot(mc.st, 0)->count == 1);
  }

  {
    FluidId water = Fluid_FromName("water");
    FluidId steam = Fluid_FromName("steam");
    assert(water != FLUID_NONE && steam != FLUID_NONE);
    Ingredient fin = {.kind = INGREDIENT_FLUID, .fluid = water, .amount = 100};
    Ingredient fout = {.kind = INGREDIENT_FLUID, .fluid = steam, .amount = 100};
    AddTestRecipe("test_fluid_only", &fin, 1, &fout, 1, RECIPE_ENERGY_NONE, 0,
                  4);
    Machine mc = Place(6, y, 2, "Test Fluid Only");
    assert(World_BlockStateSetFluid(&w, mc.x, mc.y, mc.z, 0, water, 100, 1000));
    MachineContext ctx = {&w, mc.x, mc.y, mc.z, mc.st, mc.m};
    for (int i = 0; i < 100; i++)
      Machine_ProcessRecipe(&ctx, -1, NULL, 10);
    FluidStack in = {0}, out = {0};
    U128 inCap = 0, outCap = 0;
    assert(World_BlockStateGetFluid(&w, mc.x, mc.y, mc.z, 0, &in, &inCap));
    assert(World_BlockStateGetFluid(&w, mc.x, mc.y, mc.z, 1, &out, &outCap));
    assert(out.id == steam && out.amount == 100);
  }

  {
    Machine mc = Place(2, y, 4, "Test No-EU Machine");
    MachineContext ctx = {&w, mc.x, mc.y, mc.z, mc.st, mc.m};
    *BlockState_Slot(mc.st, 0) = (ItemStack){sand, 3, {0, 0}};
    *BlockState_Slot(mc.st, 1) = (ItemStack){0};
    for (int i = 0; i < 400 && BlockState_Slot(mc.st, 1)->count == 0; i++)
      Machine_ProcessRecipe(&ctx, -1, NULL, 120);
    assert(BlockState_Slot(mc.st, 0)->count == 0);
    assert(BlockState_Slot(mc.st, 1)->id == stick);
  }

  {
    FluidId gas = Fluid_FromName("natural_gas");
    FluidId water = Fluid_FromName("water");
    assert(gas != FLUID_NONE && water != FLUID_NONE);
    Machine mc = Place(10, y, 4, "Test Fluid Generator");
    MachineContext ctx = {&w, mc.x, mc.y, mc.z, mc.st, mc.m};
    assert(World_BlockStateSetFluid(&w, mc.x, mc.y, mc.z, 0, gas, 1000, 1000));
    for (int i = 0; i < 100; i++)
      mc.m->tickFn(&ctx);
    FluidStack fs = {0};
    U128 cap = 0;
    assert(World_BlockStateGetFluid(&w, mc.x, mc.y, mc.z, 0, &fs, &cap));
    assert(fs.amount > 0 && fs.amount < 1000);
    int gasSeries = Stats_FindSeries(STATS_KIND_FLUID, (uint16_t)gas);
    assert(gasSeries >= 0);
    assert(Stats_SeriesTotal(STATS_KIND_FLUID, gasSeries, true) ==
           1000 - fs.amount);
    U128 a = 0, c = 0;
    World_BlockStateGetEnergy(&w, mc.x, mc.y, mc.z, 0, &a, &c);
    assert(a == 800);

    Machine mcPar = Place(14, y, 4, "Test Fluid Generator");
    MachineContext ctxPar = {&w, mcPar.x, mcPar.y, mcPar.z, mcPar.st, mcPar.m};
    assert(World_BlockStateSetFluid(&w, mcPar.x, mcPar.y, mcPar.z, 0, gas, 1000,
                                    1000));
    BlockState_SetInt(mcPar.st, BLOCK_MB_PARALLEL_KEY, 4);
    mcPar.m->tickFn(&ctxPar);
    World_BlockStateGetEnergy(&w, mcPar.x, mcPar.y, mcPar.z, 0, &a, &c);
    assert(a == 32);

    Machine mc2 = Place(12, y, 4, "Test Fluid Generator");
    MachineContext ctx2 = {&w, mc2.x, mc2.y, mc2.z, mc2.st, mc2.m};
    assert(World_BlockStateSetFluid(&w, mc2.x, mc2.y, mc2.z, 0, water, 1000,
                                    1000));
    for (int i = 0; i < 10; i++)
      mc2.m->tickFn(&ctx2);
    assert(World_BlockStateGetFluid(&w, mc2.x, mc2.y, mc2.z, 0, &fs, &cap));
    assert(fs.amount == 1000);
    World_BlockStateGetEnergy(&w, mc2.x, mc2.y, mc2.z, 0, &a, &c);
    assert(a == 0);
  }

  {
    Machine mc = Place(4, y, 4, "Test Generator");
    MachineContext ctx = {&w, mc.x, mc.y, mc.z, mc.st, mc.m};
    assert(World_BlockStateSetEnergyEx(&w, mc.x, mc.y, mc.z, 0, 60, 64, 0, 2));
    uint64_t gen = Machine_GenerateEu(&ctx, 0, 10);
    U128 a = 0, c = 0;
    World_BlockStateGetEnergy(&w, mc.x, mc.y, mc.z, 0, &a, &c);
    assert(gen == 4 && a == 64);
    assert(Machine_GenerateEu(&ctx, 0, 10) == 0);
  }

  {
    Machine mc = Place(6, y, 4, "Test Fluid Machine");
    for (int i = 0; i < 3; i++)
      assert(Machine_Edit(&w, mc.x, mc.y, mc.z, mc.m, EditRunTick, NULL));
    FluidStack fs = {0};
    U128 cap = 0;
    assert(World_BlockStateGetFluid(&w, mc.x, mc.y, mc.z, 0, &fs, &cap));
    assert(fs.id == 1 && fs.amount == 30 && cap == 1000);
  }

  {
    ItemId glass = Item_FromName("Glass");
    ItemId cobble = Item_FromName("Cobblestone");
    assert(glass != ITEM_NONE && cobble != ITEM_NONE);
    AddTestRecipe("test_eu_machine", (Ingredient[]){Ing(glass, 1)}, 1,
                  (Ingredient[]){Ing(cobble, 1)}, 1, RECIPE_ENERGY_NONE, 0, 2);
    Machine mc = Place(2, y, 6, "Test Multi Recipe Machine");
    MachineContext ctx = {&w, mc.x, mc.y, mc.z, mc.st, mc.m};
    *BlockState_Slot(mc.st, 0) = (ItemStack){glass, 1, {0, 0}};
    *BlockState_Slot(mc.st, 1) = (ItemStack){0};
    for (int i = 0; i < 50 && BlockState_Slot(mc.st, 1)->count == 0; i++)
      Machine_ProcessRecipe(&ctx, -1, NULL, 4);
    assert(BlockState_Slot(mc.st, 0)->count == 0);
    assert(BlockState_Slot(mc.st, 1)->id == cobble &&
           BlockState_Slot(mc.st, 1)->count == 1);
  }

  World_Unload(&w);
  CloseWindow();
  printf("ok\n");
  return 0;
}
