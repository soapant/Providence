#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "world.h"
#include "module_init.h"
#include "items.h"
#include "block.h"
#include "material_data.h"
#include "recipes.h"
#include "machines.h"
#include "fluids.h"
#include "capability.h"
#include "cable.h"
#include "ore_gen.h"

static void TierTestTick(MachineContext *ctx) { (void)ctx; }

REGISTER_MACHINE(tier_test, "Tier Test",
                 (.id = "tier_test", .name = "Tier Test", .slotCount = 1,
                  .slots = MACHINE_SLOTS({.role = MACHINE_SLOT_INPUT}),
                  .kind = MACHINE_KIND_EU_CONSUMER, .voltageTier = VOLT_ULV,
                  .energyStorageCount = 1,
                  .energyStorages = {{.input = true, .tier = VOLT_LV, .hasTier = true}},
                  .tickFn = TierTestTick),
                 (.name = "Tier Test",
                  .tex = BLOCK_TEX_ALL("assets/block/stone.png"), .solid = true,
                  .drop = "Tier Test", .tickInterval = 1, .tickOnPlace = true));

static void RegisterTestFluidPipe(void) {
  ConnectableDef def = {0};
  def.block.name = "Test Fluid Pipe";
  for (int f = 0; f < 6; f++)
    def.block.tex[f] = "assets/block/stone.png";
  def.block.solid = true;
  def.block.transparent = true;
  def.block.hardness = 0.5f;
  def.block.drop = "Test Fluid Pipe";
  def.block.connectKindMask = CONNECT_KIND_MASK(CAP_FLUID);
  def.block.connectThickness = 0.5f;
  def.tags = "test_fluid_pipe";
  Connectable_Register(&def);
}

static int gDropCount = 0;
static ItemId gLastDropId = ITEM_NONE;

static void CountDrop(World *world, Vector3 pos, ItemId id, int count,
                      void *ctx) {
  (void)world;
  (void)pos;
  (void)ctx;
  gDropCount++;
  gLastDropId = id;
  assert(count > 0);
}

static void InitGame(void) {
  SetTraceLogLevel(LOG_NONE);
  SetConfigFlags(FLAG_WINDOW_HIDDEN);
  InitWindow(1, 1, "t");

  Block_LoadManifest("assets/blocks.json");
  VoltageTier_LoadData("core/voltage_data.json");
  MaterialData_Load("core/material_data.json");
  Cable_RegisterMaterials();
  RegisterTestFluidPipe();
  Module_InitPriority(MODULE_PRIO_CONDUIT_CONTENT);
  Module_InitPriority(MODULE_PRIO_MACHINE_CONTENT);
  Block_InitRegistry();
  OreGen_LoadData();
  Item_LoadManifest("assets/ores.json");
  Item_LoadManifest("assets/misc.json");
  Item_LoadManifest("assets/items.json");
  Item_InitRegistry();
  Recipes_Init();
  Fluid_InitRegistry();
  Fluid_LoadManifest("assets/fluids.json");
}

int main(void) {
  InitGame();
  World w;
  World_Init(&w, 0);
  w.render_distance = 2;
  for (int i = 0; i < 300; i++)
    World_Update(&w, (Vector3){0, 0, 0});

  BlockId burner = Block_FromName("Burner Generator");
  BlockId furnace = Block_FromName("Electric Furnace");
  BlockId cable8 = Block_FromName("Antimony 8x Wire");
  BlockId annealed8 = Block_FromName("Annealed Copper 8x Wire");
  BlockId tin1 = Block_FromName("Antimony 1x Wire");
  assert(Block_GetEnergyStorageTier(annealed8, 0) == VOLT_EV);
  assert(Block_GetEnergyStorageTier(cable8, 0) == VOLT_ULV);
  assert(Block_GetEnergyStorageTier(furnace, 0) == VOLT_ULV);
  assert(Block_GetEnergyStorageTier(burner, 0) == VOLT_ULV);
  assert((int)Block_GetEnergyStorageTier(BLOCK_AIR, 0) < 0);
  BlockId fluidPipe = Block_FromName("Test Fluid Pipe");
  BlockId tierTest = Block_FromName("Tier Test");
  assert(fluidPipe != BLOCK_AIR && tierTest != BLOCK_AIR);
  assert((int)Block_GetEnergyStorageTier(fluidPipe, 0) < 0);
  assert(Block_GetEnergyStorageTier(tierTest, 0) == VOLT_LV);
  assert(!Block_ConnectsTo(cable8, fluidPipe));
  assert(!Block_ConnectsTo(fluidPipe, cable8));
  assert(Block_ConnectsTo(cable8, cable8));
  assert(Block_ConnectsTo(cable8, furnace));
  assert(!Block_ConnectsTo(fluidPipe, furnace));
  assert(burner != BLOCK_AIR && furnace != BLOCK_AIR);
  assert(cable8 != BLOCK_AIR && annealed8 != BLOCK_AIR && tin1 != BLOCK_AIR);

  int y = -20, z = 0;
  World_SetBlock(&w, 0, y, z, burner);
  World_SetBlock(&w, 1, y, z, cable8);
  World_SetBlock(&w, 2, y, z, furnace);

  BlockState *gs = World_EnsureBlockState(&w, 0, y, z);
  assert(gs);
  BlockState_EnsureSlots(gs, 1);
  gs->slots[0] = (ItemStack){Item_FromName("Stick"), 10, {0, 0}};
  BlockState *fs = World_EnsureBlockState(&w, 2, y, z);
  assert(fs);
  BlockState_EnsureSlots(fs, 2);
  fs->slots[0] = (ItemStack){Item_FromName("Sand"), 1, {0, 0}};

  for (int i = 0; i < 600; i++)
    World_Tick(&w);

  assert(World_GetBlock(&w, 1, y, z) == (int)cable8);
  assert(World_GetBlock(&w, 2, y, z) == (int)furnace);
  fs = World_GetBlockState(&w, 2, y, z);
  assert(fs);
  assert(fs->slots[1].id == Item_FromName("Glass"));
  assert(fs->slots[1].count >= 1);

  World_SetBlock(&w, 10, y, z, annealed8);
  World_SetBlock(&w, 11, y, z, furnace);
  assert(World_BlockStateSetEnergyEx(&w, 10, y, z, 0, 20, 32, 32, 32));
  for (int i = 0; i < 5; i++)
    World_Tick(&w);
  assert(World_GetBlock(&w, 11, y, z) == BLOCK_AIR);
  assert(World_GetBlock(&w, 10, y, z) == (int)annealed8);

  World_SetBlock(&w, 20, y, z, tin1);
  World_SetBlock(&w, 21, y, z, furnace);
  assert(World_BlockStateSetEnergyEx(&w, 20, y, z, 0, 50, 64, 64, 64));
  for (int i = 0; i < 50; i++)
    World_Tick(&w);
  assert(World_GetBlock(&w, 20, y, z) == (int)tin1);
  assert(World_GetBlock(&w, 21, y, z) == (int)furnace);

  World_SetBlock(&w, 30, y, z, annealed8);
  World_SetBlock(&w, 31, y, z, furnace);
  World_SetBlock(&w, 32, y, z, fluidPipe);
  World_SetBlock(&w, 40, y, z, tierTest);
  for (int i = 0; i < 20; i++)
    World_Tick(&w);
  assert(World_GetBlock(&w, 30, y, z) == (int)annealed8);
  assert(World_GetBlock(&w, 31, y, z) == (int)furnace);
  assert(World_GetBlock(&w, 32, y, z) == (int)fluidPipe);
  uint64_t ta=0,tc=0,tmr=0,tme=0;
  assert(World_BlockStateGetEnergyEx(&w, 40, y, z, 0, &ta, &tc, &tmr, &tme));
  assert(tc == VoltageTier_EuPerTick(VOLT_LV) * 32ull);
  assert(tmr == VoltageTier_EuPerTick(VOLT_LV));
  assert(tme == VoltageTier_EuPerTick(VOLT_LV));

  {
    BlockId drum = Block_FromName("Drum");
    BlockId fluidConduit = Block_FromName("Fluid Conduit");
    BlockId itemConduit = Block_FromName("Item Conduit");
    assert(drum != BLOCK_AIR && fluidConduit != BLOCK_AIR &&
           itemConduit != BLOCK_AIR);
    {
      BlockId oreBlock = Block_FromName("Aluminium Ore");
      assert(oreBlock != BLOCK_AIR);
      BlockType *obt = Block_GetType(oreBlock);
      assert(obt && obt->dropItemName != NULL);
      assert(Item_FromName(obt->dropItemName) != ITEM_NONE);
      assert(Item_FromName(obt->dropItemName) ==
             Item_FromName("Raw Aluminium Ore"));
      assert(Item_FromName("Aluminium Crystal") != ITEM_NONE);
      assert(Item_FromName("Brass Ingot") != ITEM_NONE);
      {
        ItemStack brassNuggets[9];
        for (int gi = 0; gi < 9; gi++)
          brassNuggets[gi] =
              (ItemStack){Item_FromName("Brass Nugget"), 1, {0, 0}};
        const Recipe *brassRecipe =
            Recipes_Match("crafting_table", brassNuggets, 9);
        assert(brassRecipe != NULL);
        assert(Recipe_Output(brassRecipe)->item ==
               Item_FromName("Brass Ingot"));
        assert(Item_FromName("Brass Block") != ITEM_NONE);
      }
      assert(Item_FromName("Brass Bolt") != ITEM_NONE);
      assert(Item_FromName("Raw Brass Ore") == ITEM_NONE);
      assert(Item_FromName("Brass Dust") != ITEM_NONE);
      ItemId oreItem = Item_FromName("Aluminium Ore");
      assert(oreItem != ITEM_NONE);
      assert(Item_Get(oreItem)->type == ITEM_TYPE_BLOCK);
      assert(Item_Get(oreItem)->blockId == oreBlock);
      {
        ItemStack ingotGrid[9];
        for (int gi = 0; gi < 9; gi++)
          ingotGrid[gi] =
              (ItemStack){Item_FromName("Aluminium Ingot"), 1, {0, 0}};
        const Recipe *blockRecipe =
            Recipes_Match("crafting_table", ingotGrid, 9);
        assert(blockRecipe != NULL);
        assert(blockRecipe->shaped);
        assert(Recipe_Output(blockRecipe)->item ==
               Item_FromName("Aluminium Block"));
      }
    }
    FluidId lava = Fluid_FromName("lava");
    assert(lava != FLUID_NONE);
    World_SetBlock(&w, 33, y, z, drum);
    World_SetBlock(&w, 34, y, z, fluidConduit);
    World_SetBlock(&w, 35, y, z, drum);
    assert(World_BlockStateSetFluid(&w, 33, y, z, 0, lava, 5000, 8000));
    for (int i = 0; i < 10; i++)
      World_Tick(&w);
    {
      FluidCapability fcD = {0};
      FluidStack fsD = {0};
      uint32_t capD = 0;
      assert(World_GetFluidCapability(&w, 35, y, z, &fcD));
      assert(FluidCap_Get(&fcD, 0, &fsD, &capD));
      assert(fsD.amount == 0);
    }
    assert(Block_PickArmDir(fluidConduit, 34, y, 0,
                            (Vector3){34.8f, (float)y + 0.5f, 3.0f},
                            (Vector3){0, 0, -1}) == BLOCK_DIR_POS_X);
    assert(Block_PickArmDir(fluidConduit, 34, y, 0,
                            (Vector3){37.0f, (float)y + 0.5f, 0.5f},
                            (Vector3){-1, 0, 0}) == BLOCK_DIR_POS_X);
    assert((int)Block_PickArmDir(fluidConduit, 34, y, 0,
                                 (Vector3){34.05f, (float)y + 0.05f, 3.0f},
                                 (Vector3){0, 0, -1}) < 0);
    BlockType *fbt = Block_GetType(fluidConduit);
    assert(fbt && fbt->onCrouchInteract);
    assert(fbt->onCrouchInteract(&w, 34, y, z, BLOCK_DIR_POS_X, NULL));
    for (int i = 0; i < 30; i++)
      World_Tick(&w);
    FluidCapability fcA = {0}, fcB = {0};
    FluidStack fsA = {0}, fsB = {0};
    uint32_t capA = 0, capB = 0;
    assert(World_GetFluidCapability(&w, 33, y, z, &fcA));
    assert(World_GetFluidCapability(&w, 35, y, z, &fcB));
    assert(FluidCap_Get(&fcA, 0, &fsA, &capA));
    assert(FluidCap_Get(&fcB, 0, &fsB, &capB));
    assert(fsB.amount > 0);
    assert(fsA.amount < 5000);

    World_SetBlock(&w, 44, y, z, furnace);
    World_SetBlock(&w, 45, y, z, itemConduit);
    World_SetBlock(&w, 46, y, z, furnace);
    BlockState *isrc = World_EnsureBlockState(&w, 44, y, z);
    assert(isrc);
    BlockState_EnsureSlots(isrc, 3);
    isrc->slots[0] = (ItemStack){Item_FromName("Stick"), 10, {0, 0}};
    BlockType *ibt = Block_GetType(itemConduit);
    assert(ibt && ibt->onCrouchInteract);
    assert(ibt->onCrouchInteract(&w, 45, y, z, BLOCK_DIR_POS_X, NULL));
    BlockState *idst = World_EnsureBlockState(&w, 46, y, z);
    assert(idst);
    BlockState_EnsureSlots(idst, 3);
    for (int i = 0; i < 20; i++)
      World_Tick(&w);
    idst = World_GetBlockState(&w, 46, y, z);
    isrc = World_GetBlockState(&w, 44, y, z);
    assert(idst && isrc);
    assert(idst->slots[0].count > 0);
    assert(isrc->slots[0].count < 10);
  }

  BlockId plainFurnace = Block_FromName("Furnace");
  assert(plainFurnace != BLOCK_AIR);
  World_SetBlock(&w, 30, y, z, plainFurnace);
  World_SetBlock(&w, 32, y, z, plainFurnace);
  ItemCapability srcCap = {0}, dstCap = {0};
  assert(World_GetItemCapability(&w, 30, y, z, &srcCap));
  assert(World_GetItemCapability(&w, 32, y, z, &dstCap));
  assert(ItemCap_Set(&srcCap, 0, (ItemStack){Item_FromName("Stick"), 5, {0, 0}}));
  assert(ItemCap_TransferOnSide(&srcCap, 0, &dstCap, 1, 5, BLOCK_DIR_POS_X,
                                BLOCK_DIR_NEG_X) == 5);
  assert(ItemCap_Set(&dstCap, 1, (ItemStack){0, 0, {0, 0}}));
  assert(ItemCap_Set(&srcCap, 0, (ItemStack){Item_FromName("Dirt"), 5, {0, 0}}));
  assert(ItemCap_TransferOnSide(&srcCap, 0, &dstCap, 1, 5, BLOCK_DIR_POS_X,
                                BLOCK_DIR_NEG_X) == 0);
  assert(ItemCap_Set(&srcCap, 0, (ItemStack){Item_FromName("Stick"), 5, {0, 0}}));
  assert(ItemCap_TransferOnSide(&srcCap, 0, &dstCap, 2, 5, BLOCK_DIR_POS_X,
                                BLOCK_DIR_NEG_X) == 0);

  BlockId conduit = Block_FromName("Item Conduit");
  assert(conduit != BLOCK_AIR);
  World_SetBlock(&w, 40, y, z, conduit);
  ItemCapability conduitCap = {&w, 40, y, z, 1};
  assert(ItemCap_Ensure(&conduitCap, 1));
  assert(ItemCap_Set(&conduitCap, 0,
                     (ItemStack){Item_FromName("Stick"), 3, {0, 0}}));
  w.dropFn = CountDrop;
  gDropCount = 0;
  World_SetBlock(&w, 40, y, z, BLOCK_AIR);
  assert(gDropCount == 1);
  assert(gLastDropId == Item_FromName("Stick"));

  World_SetBlock(&w, 42, y, z, plainFurnace);
  ItemCapability furnaceCap = {0};
  assert(World_GetItemCapability(&w, 42, y, z, &furnaceCap));
  assert(ItemCap_Set(&furnaceCap, 0,
                     (ItemStack){Item_FromName("Sand"), 2, {0, 0}}));
  gDropCount = 0;
  World_SetBlock(&w, 42, y, z, BLOCK_AIR);
  assert(gDropCount == 1);
  assert(gLastDropId == Item_FromName("Sand"));

  {
    int foundOre = 0;
    for (int sx = 0; sx < 4; sx++)
      for (int sz = 0; sz < 4; sz++)
        for (int x = sx * 64; x < sx * 64 + 64; x++)
          for (int z = sz * 64; z < sz * 64 + 64; z++)
            for (int yy = WORLD_HEIGHT_BASE;
                 yy < WORLD_HEIGHT_BASE + WORLD_HEIGHT; yy++) {
              BlockId bid = (BlockId)World_GetBlock(&w, x, yy, z);
              if (bid == BLOCK_AIR)
                continue;
              BlockType *bt = Block_GetType(bid);
              if (bt && bt->name) {
                const char *nm = bt->name;
                size_t len = strlen(nm);
                if (len > 4 && strcmp(nm + len - 4, " Ore") == 0)
                  foundOre++;
              }
            }
    assert(foundOre > 0);
  }

  World_Unload(&w);
  CloseWindow();
  printf("ok\n");
  return 0;
}
