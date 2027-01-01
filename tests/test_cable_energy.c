#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdio.h>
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

static void InitGame(void) {
  SetTraceLogLevel(LOG_NONE);
  SetConfigFlags(FLAG_WINDOW_HIDDEN);
  InitWindow(1, 1, "t");
  Block_LoadCoreData("core/blocks_data.json");
  Module_InitPriority(MODULE_PRIO_MACHINE_CONTENT);
  Module_InitPriority(MODULE_PRIO_CABLE_CONTENT);
  Module_InitPriority(MODULE_PRIO_CONDUIT_CONTENT);
  Block_LoadCoreData("core/blocks_data.json");
  Block_InitRegistry();
  Item_LoadManifest("core/items_data.json");
  Item_InitRegistry();
  Recipes_Init();
  Fluid_InitRegistry();
  Fluid_LoadCoreData("core/fluid_data.json", "core/material_data.json");
}

REGISTER_MACHINE(test_power_source, "Test Power Source",
                 (.id = "test_power_source", .name = "Test Power Source",
                  .kind = MACHINE_KIND_EU_PRODUCER, .voltageTier = VOLT_ULV,
                  .energyStorageCount = 1,
                  .energyStorages = {{.output = true}}),
                 (.name = "Test Power Source",
                  .tex = BLOCK_TEX_ALL("assets/block/stone.png"), .solid = true,
                  .drop = "Test Power Source"));

REGISTER_MACHINE(test_power_sink, "Test Power Sink",
                 (.id = "test_power_sink", .name = "Test Power Sink",
                  .voltageTier = VOLT_ULV, .energyStorageCount = 1,
                  .energyStorages = {{.input = true}}),
                 (.name = "Test Power Sink",
                  .tex = BLOCK_TEX_ALL("assets/block/stone.png"), .solid = true,
                  .drop = "Test Power Sink"));

REGISTER_MACHINE(test_item_source, "Test Item Source",
                 (.id = "test_item_source", .name = "Test Item Source",
                  .slotCount = 1, .slots = MACHINE_SLOTS(MACHINE_SLOT_OUT)),
                 (.name = "Test Item Source",
                  .tex = BLOCK_TEX_ALL("assets/block/stone.png"), .solid = true,
                  .drop = "Test Item Source"));

REGISTER_MACHINE(test_item_sink, "Test Item Sink",
                 (.id = "test_item_sink", .name = "Test Item Sink",
                  .slotCount = 1, .slots = MACHINE_SLOTS(MACHINE_SLOT_IN)),
                 (.name = "Test Item Sink",
                  .tex = BLOCK_TEX_ALL("assets/block/stone.png"), .solid = true,
                  .drop = "Test Item Sink"));

REGISTER_MACHINE(
    test_fluid_source, "Test Fluid Source",
    (.id = "test_fluid_source", .name = "Test Fluid Source",
     .fluidTankCount = 1,
     .fluidTanks = {{.capacity = 8000, .input = true, .output = true}}),
    (.name = "Test Fluid Source",
     .tex = BLOCK_TEX_ALL("assets/block/stone.png"), .solid = true,
     .drop = "Test Fluid Source"));

REGISTER_MACHINE(test_fluid_sink, "Test Fluid Sink",
                 (.id = "test_fluid_sink", .name = "Test Fluid Sink",
                  .fluidTankCount = 1,
                  .fluidTanks = {{.capacity = 8000, .input = true}}),
                 (.name = "Test Fluid Sink",
                  .tex = BLOCK_TEX_ALL("assets/block/stone.png"), .solid = true,
                  .drop = "Test Fluid Sink"));

REGISTER_MACHINE(test_fluid_multi_sink, "Test Fluid Multi Sink",
                 (.id = "test_fluid_multi_sink",
                  .name = "Test Fluid Multi Sink", .fluidTankCount = 2,
                  .fluidTanks = {{.capacity = 1000, .input = true},
                                 {.capacity = 1000, .input = true}}),
                 (.name = "Test Fluid Multi Sink",
                  .tex = BLOCK_TEX_ALL("assets/block/stone.png"), .solid = true,
                  .drop = "Test Fluid Multi Sink"));

static World w;

static uint64_t EnergyAt(int x, int y, int z) {
  U128 a = 0, c = 0;
  World_BlockStateGetEnergy(&w, x, y, z, 0, &a, &c);
  return a;
}

static BlockId Place(int x, int y, int z, const char *name) {
  BlockId id = Block_FromName(name);
  assert(id != BLOCK_AIR);
  World_SetBlock(&w, x, y, z, id);
  return id;
}

static uint32_t FluidAt(int x, int y, int z, int tank) {
  FluidStack fs = {0};
  U128 cap = 0;
  if (!World_BlockStateGetFluid(&w, x, y, z, tank, &fs, &cap))
    return 0;
  return fs.amount;
}

static U128 ItemAt(int x, int y, int z, int slot) {
  ItemStack st = {0};
  if (!World_BlockStateGetSlot(&w, x, y, z, slot, &st))
    return 0;
  return st.count;
}

static BlockState *StateAt(int x, int y, int z) {
  BlockState *st = World_EnsureBlockState(&w, x, y, z);
  assert(st != NULL);
  return st;
}

int main(void) {
  InitGame();
  World_Init(&w, 0);
  w.render_distance = 2;
  for (int i = 0; i < 300; i++)
    World_Update(&w, (Vector3){0, 0, 0});

  int y = -20;

  {
    int x0 = 2, z0 = 2;
    Place(x0, y, z0, "Test Power Source");
    Place(x0 + 1, y, z0, "Tin 2x Wire");
    Place(x0 + 1, y, z0 + 1, "Test Power Sink");
    assert(
        World_BlockStateSetEnergyEx(&w, x0, y, z0, 0, 100000, 100000, 0, 1000));
    for (int t = 0; t < 100; t++)
      World_Tick(&w);
    assert(EnergyAt(x0 + 1, y, z0 + 1) > 0);
    assert(EnergyAt(x0, y, z0) + EnergyAt(x0 + 1, y, z0) +
               EnergyAt(x0 + 1, y, z0 + 1) ==
           100000);
  }

  {
    int x0 = 2, z0 = 8;
    Place(x0, y, z0, "Test Power Source");
    for (int i = 1; i <= 6; i++)
      Place(x0 + i, y, z0, "Tin 2x Wire");
    for (int i = 1; i <= 6; i++)
      Place(x0 + i, y, z0 + 1, "Test Power Sink");
    assert(
        World_BlockStateSetEnergyEx(&w, x0, y, z0, 0, 100000, 100000, 0, 1000));
    for (int t = 0; t < 600; t++)
      World_Tick(&w);
    uint64_t total = EnergyAt(x0, y, z0);
    for (int i = 1; i <= 6; i++) {
      total += EnergyAt(x0 + i, y, z0);
      total += EnergyAt(x0 + i, y, z0 + 1);
    }
    assert(total == 100000);
    for (int i = 1; i <= 6; i++)
      fprintf(stderr, "DBG sink[%d]=%llu\n", i,
              (unsigned long long)EnergyAt(x0 + i, y, z0 + 1));
    for (int i = 1; i <= 6; i++)
      assert(EnergyAt(x0 + i, y, z0 + 1) > 0);
  }

  {
    const int loads = 22;
    int x0 = 2, z0 = 40;
    Place(x0, y, z0, "Test Power Source");
    assert(World_BlockStateSetEnergyEx(&w, x0, y, z0, 0, 1000000000ull,
                                       1000000000ull, 0, 1000000));
    for (int i = 1; i <= loads; i++) {
      Place(x0 + i, y, z0, "Tin 64x Wire");
      Place(x0 + i, y, z0 + 1, "Test Power Sink");
      assert(World_BlockStateSetEnergyEx(&w, x0 + i, y, z0 + 1, 0, 0,
                                         1000000000ull, 1000000, 0));
    }
    for (int t = 0; t < 1200; t++)
      World_Tick(&w);
    int zeroLoads = 0;
    for (int i = 1; i <= loads; i++)
      if (EnergyAt(x0 + i, y, z0 + 1) == 0)
        zeroLoads++;
    assert(zeroLoads == 0);
  }

  {
    int x0 = 2, z0 = 14;
    Place(x0, y, z0, "Test Item Source");
    Place(x0 + 1, y, z0, "Item Conduit");
    Place(x0 + 2, y, z0, "Test Item Sink");
    BlockState *kst = World_EnsureBlockState(&w, x0 + 1, y, z0);
    assert(kst != NULL);
    assert(BlockState_SetInt(kst, BLOCK_FACE_MODE_KEY, 1 << BLOCK_DIR_POS_X));
    ItemId sand = Item_FromName("Sand");
    assert(sand != ITEM_NONE);
    assert(World_BlockStateSetSlot(&w, x0, y, z0, 0,
                                   (ItemStack){sand, 16, {0, 0}}));
    for (int t = 0; t < 60; t++)
      World_Tick(&w);
    ItemStack got = {0};
    assert(World_BlockStateGetSlot(&w, x0 + 2, y, z0, 0, &got));
    assert(got.id == sand && got.count > 0);

    assert(World_BlockStateSetSlot(&w, x0, y, z0, 0,
                                   (ItemStack){sand, 16, {0, 0}}));
    assert(Machine_CycleSideIo(&w, x0 + 2, y, z0, BLOCK_DIR_NEG_X));
    assert(Machine_CycleSideIo(&w, x0 + 2, y, z0, BLOCK_DIR_NEG_X));
    uint64_t before = got.count;
    for (int t = 0; t < 60; t++)
      World_Tick(&w);
    assert(World_BlockStateGetSlot(&w, x0 + 2, y, z0, 0, &got));
    assert(got.count == before);
  }

  {
    int x0 = 2, z0 = 26;
    Place(x0, y, z0, "Test Fluid Source");
    Place(x0 + 1, y, z0, "Fluid Conduit");
    Place(x0 + 2, y, z0, "Test Fluid Sink");
    BlockState *kst = World_EnsureBlockState(&w, x0 + 1, y, z0);
    assert(kst != NULL);
    assert(BlockState_SetInt(kst, BLOCK_FACE_MODE_KEY, 1 << BLOCK_DIR_POS_X));
    FluidId water = Fluid_FromName("water");
    assert(water != FLUID_NONE);
    assert(World_BlockStateSetFluid(&w, x0, y, z0, 0, water, 4000, 8000));
    assert(World_BlockStateSetFluid(&w, x0 + 1, y, z0, 0, water, 1000, 16000));
    for (int t = 0; t < 120; t++)
      World_Tick(&w);
    FluidStack got = {0};
    U128 cap = 0;
    assert(World_BlockStateGetFluid(&w, x0 + 2, y, z0, 0, &got, &cap));
    assert(got.id == water && got.amount > 0);
    assert(World_BlockStateGetFluid(&w, x0, y, z0, 0, &got, &cap));
    assert(got.amount <= 4000);
    assert(World_BlockStateGetFluid(&w, x0 + 1, y, z0, 0, &got, &cap));
    assert(got.amount < cap);
  }

  {
    int x0 = 10, z0 = 26;
    Place(x0, y, z0, "Test Fluid Source");
    Place(x0 + 1, y, z0, "Fluid Conduit");
    Place(x0 + 2, y, z0, "Fluid Conduit");
    Place(x0 + 3, y, z0, "Fluid Conduit");
    Place(x0 + 4, y, z0, "Test Fluid Sink");
    BlockState *kst = World_EnsureBlockState(&w, x0 + 3, y, z0);
    assert(kst != NULL);
    assert(BlockState_SetInt(kst, BLOCK_FACE_MODE_KEY, 1 << BLOCK_DIR_POS_X));
    FluidId water = Fluid_FromName("water");
    assert(water != FLUID_NONE);
    assert(World_BlockStateSetFluid(&w, x0, y, z0, 0, water, 4000, 8000));
    for (int t = 0; t < 120; t++)
      World_Tick(&w);
    FluidStack got = {0};
    U128 cap = 0;
    uint32_t sum = 0;
    for (int i = 0; i <= 4; i++) {
      assert(World_BlockStateGetFluid(&w, x0 + i, y, z0, 0, &got, &cap));
      sum += got.amount;
    }
    assert(sum == 4000);
    assert(World_BlockStateGetFluid(&w, x0 + 4, y, z0, 0, &got, &cap));
    assert(got.id == water && got.amount > 0);
    assert(World_BlockStateGetFluid(&w, x0, y, z0, 0, &got, &cap));
    assert(got.amount < 4000);
  }

  {
    int x0 = 10, z0 = 14;
    Place(x0, y, z0, "Test Fluid Source");
    Place(x0 + 1, y, z0, "Fluid Conduit");
    Place(x0 + 2, y, z0, "Test Fluid Multi Sink");
    BlockState *kst = World_EnsureBlockState(&w, x0 + 1, y, z0);
    assert(kst != NULL);
    assert(BlockState_SetInt(kst, BLOCK_FACE_MODE_KEY, 1 << BLOCK_DIR_POS_X));
    FluidId water = Fluid_FromName("water");
    assert(water != FLUID_NONE);
    assert(World_BlockStateSetFluid(&w, x0, y, z0, 0, water, 8000, 8000));
    for (int t = 0; t < 240; t++)
      World_Tick(&w);
    FluidStack got = {0};
    U128 cap = 0;
    assert(World_BlockStateGetFluid(&w, x0 + 2, y, z0, 0, &got, &cap));
    assert(got.id == water && got.amount == cap && cap > 0);
    assert(World_BlockStateGetFluid(&w, x0 + 2, y, z0, 1, &got, &cap));
    assert(got.amount == 0);
  }

  {
    int x0 = 18, z0 = 26;
    Place(x0, y, z0, "Test Fluid Source");
    Place(x0 + 1, y, z0, "Fluid Conduit");
    Place(x0 + 2, y, z0, "Fluid Conduit");
    Place(x0 + 3, y, z0, "Test Fluid Sink");
    BlockState *kst = World_EnsureBlockState(&w, x0 + 1, y, z0);
    BlockState *kst2 = World_EnsureBlockState(&w, x0 + 2, y, z0);
    assert(kst != NULL && kst2 != NULL);
    assert(BlockState_SetInt(kst2, BLOCK_FACE_MODE_KEY, 1 << BLOCK_DIR_POS_X));
    FluidId water = Fluid_FromName("water");
    FluidId steam = Fluid_FromName("steam");
    assert(water != FLUID_NONE && steam != FLUID_NONE);
    assert(BlockState_SetFluid(kst, "filter0", water));
    assert(BlockState_SetFluid(kst2, "filter0", steam));
    assert(World_BlockStateSetFluid(&w, x0, y, z0, 0, water, 2000, 8000));
    FluidStack got = {0};
    U128 cap = 0;
    {
      FluidCapability dstCap = {0};
      assert(World_GetFluidCapabilityOnSide(&w, x0 + 1, y, z0, BLOCK_DIR_NEG_X,
                                            &dstCap));
      assert(FluidCap_Add(&dstCap, 0, steam, 100) == 0);
    }
    for (int t = 0; t < 120; t++)
      World_Tick(&w);
    assert(World_BlockStateGetFluid(&w, x0 + 3, y, z0, 0, &got, &cap));
    assert(got.amount == 0);
    assert(World_BlockStateGetFluid(&w, x0 + 1, y, z0, 0, &got, &cap));
    assert(got.id == water && got.amount > 0);
    assert(BlockState_SetFluid(kst2, "filter0", water));
    for (int t = 0; t < 120; t++)
      World_Tick(&w);
    assert(World_BlockStateGetFluid(&w, x0 + 3, y, z0, 0, &got, &cap));
    assert(got.id == water && got.amount > 0);
  }

  {
    int x0 = 26, z0 = 14;
    Place(x0, y, z0, "Test Item Source");
    Place(x0 + 1, y, z0, "Item Conduit");
    Place(x0 + 1, y, z0 + 1, "Test Item Sink");
    Place(x0 + 1, y, z0 - 1, "Test Item Sink");
    assert(BlockState_SetInt(StateAt(x0 + 1, y, z0), BLOCK_FACE_MODE_KEY,
                             (1 << BLOCK_DIR_POS_Z) | (1 << BLOCK_DIR_NEG_Z)));
    ItemId sand = Item_FromName("Sand");
    assert(sand != ITEM_NONE);
    assert(World_BlockStateSetSlot(&w, x0, y, z0, 0,
                                   (ItemStack){sand, 16, {0, 0}}));
    for (int t = 0; t < 120; t++)
      World_Tick(&w);
    U128 s1 = ItemAt(x0 + 1, y, z0 + 1, 0);
    U128 s2 = ItemAt(x0 + 1, y, z0 - 1, 0);
    assert(s1 > 0 && s2 > 0);
    assert(s1 + s2 == 16);
    printf("item_rr: %llu %llu\n", (unsigned long long)U128_ToU64(s1),
           (unsigned long long)U128_ToU64(s2));
  }

  {
    int x0 = 26, z0 = 20;
    Place(x0, y, z0, "Test Item Source");
    Place(x0 + 1, y, z0, "Item Conduit");
    Place(x0 + 2, y, z0, "Test Item Sink");
    BlockState *kst = StateAt(x0 + 1, y, z0);
    assert(BlockState_SetInt(kst, BLOCK_FACE_MODE_KEY, 1 << BLOCK_DIR_POS_X));
    ItemId sand = Item_FromName("Sand");
    ItemId cobble = Item_FromName("Cobblestone");
    assert(sand != ITEM_NONE && cobble != ITEM_NONE);
    assert(World_BlockStateSetSlot(&w, x0, y, z0, 0,
                                   (ItemStack){sand, 8, {0, 0}}));
    assert(BlockState_SetItem(kst, "filter0", cobble));
    for (int t = 0; t < 60; t++)
      World_Tick(&w);
    assert(ItemAt(x0 + 2, y, z0, 0) == 0);
    assert(ItemAt(x0, y, z0, 0) == 8);
    assert(BlockState_SetItem(kst, "filter0", sand));
    for (int t = 0; t < 60; t++)
      World_Tick(&w);
    assert(ItemAt(x0 + 2, y, z0, 0) == 8);
    assert(ItemAt(x0, y, z0, 0) == 0);
    assert(World_BlockStateSetSlot(&w, x0, y, z0, 0,
                                   (ItemStack){cobble, 8, {0, 0}}));
    assert(BlockState_SetItem(kst, "filter0", cobble));
    assert(BlockState_SetInt(kst, "filterMode", 1));
    for (int t = 0; t < 60; t++)
      World_Tick(&w);
    assert(ItemAt(x0 + 2, y, z0, 0) == 8);
    assert(ItemAt(x0, y, z0, 0) == 8);
    printf("item_filter: %llu %llu\n",
           (unsigned long long)U128_ToU64(ItemAt(x0 + 2, y, z0, 0)),
           (unsigned long long)U128_ToU64(ItemAt(x0, y, z0, 0)));
  }

  {
    int x0 = 26, z0 = 26;
    Place(x0, y, z0, "Test Item Source");
    Place(x0 + 1, y, z0, "Item Conduit");
    Place(x0 + 2, y, z0, "Test Item Sink");
    BlockState *kst = StateAt(x0 + 1, y, z0);
    assert(BlockState_SetInt(kst, BLOCK_FACE_MODE_KEY, 1 << BLOCK_DIR_POS_X));
    assert(BlockState_SetInt(kst, BLOCK_FACE_OFF_KEY, 1 << BLOCK_DIR_POS_X));
    ItemId sand = Item_FromName("Sand");
    assert(World_BlockStateSetSlot(&w, x0, y, z0, 0,
                                   (ItemStack){sand, 4, {0, 0}}));
    for (int t = 0; t < 60; t++)
      World_Tick(&w);
    assert(ItemAt(x0 + 2, y, z0, 0) == 0);
    assert(BlockState_SetInt(kst, BLOCK_FACE_OFF_KEY, 0));
    for (int t = 0; t < 60; t++)
      World_Tick(&w);
    assert(ItemAt(x0 + 2, y, z0, 0) == 4);
    printf("item_face_off: %llu\n",
           (unsigned long long)U128_ToU64(ItemAt(x0 + 2, y, z0, 0)));
  }

  {
    int x0 = 26, z0 = 32;
    Place(x0, y, z0, "Fluid Conduit");
    FluidId water = Fluid_FromName("water");
    assert(World_BlockStateSetFluid(&w, x0, y, z0, 0, water, 1000, 16000));
    for (int t = 0; t < 100; t++)
      World_Tick(&w);
    assert(FluidAt(x0, y, z0, 0) == 1000);
    printf("fluid_no_sink: %u\n", FluidAt(x0, y, z0, 0));
  }

  {
    int x0 = 34, z0 = 32;
    Place(x0, y, z0, "Test Fluid Source");
    Place(x0 + 1, y, z0, "Fluid Conduit");
    FluidId water = Fluid_FromName("water");
    assert(World_BlockStateSetFluid(&w, x0 + 1, y, z0, 0, water, 2000, 16000));
    for (int t = 0; t < 60; t++)
      World_Tick(&w);
    assert(FluidAt(x0, y, z0, 0) == 0);
    assert(FluidAt(x0 + 1, y, z0, 0) == 2000);
    assert(BlockState_SetInt(StateAt(x0 + 1, y, z0), BLOCK_FACE_MODE_KEY,
                             1 << BLOCK_DIR_NEG_X));
    for (int t = 0; t < 60; t++)
      World_Tick(&w);
    uint32_t drum = FluidAt(x0, y, z0, 0);
    uint32_t pipe = FluidAt(x0 + 1, y, z0, 0);
    assert(drum > 0 && drum + pipe == 2000);
    printf("fluid_strict_faces: %u %u\n", drum, pipe);
  }

  {
    int x0 = 34, z0 = 26;
    Place(x0, y, z0, "Test Fluid Source");
    Place(x0 + 1, y, z0, "Fluid Conduit");
    Place(x0 + 2, y, z0, "Test Fluid Sink");
    BlockState *kst = StateAt(x0 + 1, y, z0);
    assert(BlockState_SetInt(kst, BLOCK_FACE_MODE_KEY, 1 << BLOCK_DIR_POS_X));
    FluidId water = Fluid_FromName("water");
    assert(BlockState_SetFluid(kst, "filter0", water));
    assert(BlockState_SetInt(kst, "filterMode", 1));
    assert(World_BlockStateSetFluid(&w, x0, y, z0, 0, water, 4000, 8000));
    for (int t = 0; t < 60; t++)
      World_Tick(&w);
    assert(FluidAt(x0 + 2, y, z0, 0) == 0);
    assert(FluidAt(x0 + 1, y, z0, 0) == 0);
    assert(BlockState_SetInt(kst, "filterMode", 0));
    for (int t = 0; t < 60; t++)
      World_Tick(&w);
    assert(FluidAt(x0 + 2, y, z0, 0) > 0);
    printf("fluid_filter_mode: %u\n", FluidAt(x0 + 2, y, z0, 0));
  }

  World_Unload(&w);
  CloseWindow();
  printf("ok\n");
  return 0;
}
