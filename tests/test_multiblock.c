#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include "world.h"
#include "module_init.h"
#include "items.h"
#include "block.h"
#include "recipes.h"
#include "machines.h"
#include "fluids.h"
#include "capability.h"
#include "multiblock.h"
#include "providence.h"
#include "world_internal.h"
#include "gui.h"
#include "game.h"

static MultiblockCell fakeFlatCells[9];
static MultiblockCell fakeVertCells[9];
static Multiblock fakePatterns[2];
static MultiblockSet fakeSet;
static bool fakePatternsReady = false;

static void FakeInitPatterns(void) {
  if (fakePatternsReady)
    return;
  BlockId stone = Block_FromName("Stone");
  BlockId ctrl = Block_FromName("Fake Multiblock Controller");
  int flatCount = 0;
  int vertCount = 0;
  fakeFlatCells[flatCount++] = (MultiblockCell){0, 0, 0, ctrl, NULL, 0, false};
  fakeVertCells[vertCount++] = (MultiblockCell){0, 0, 0, ctrl, NULL, 0, false};
  for (int dx = -1; dx <= 1; dx++) {
    for (int dz = -1; dz <= 1; dz++) {
      if (dx == 0 && dz == 0)
        continue;
      fakeFlatCells[flatCount++] =
          (MultiblockCell){dx, 0, dz, stone, NULL, 0, false};
    }
  }
  for (int dx = -1; dx <= 1; dx++) {
    for (int dy = -1; dy <= 1; dy++) {
      if (dx == 0 && dy == 0)
        continue;
      fakeVertCells[vertCount++] =
          (MultiblockCell){dx, dy, 0, stone, NULL, 0, false};
    }
  }
  fakePatterns[0] = (Multiblock){fakeFlatCells, flatCount, false};
  fakePatterns[1] = (Multiblock){fakeVertCells, vertCount, false};
  fakeSet = (MultiblockSet){fakePatterns, 2};
  fakePatternsReady = true;
}

static void FakeMbTick(MachineContext *ctx) {
  FakeInitPatterns();
  if (!Multiblock_TickValidateSet(ctx->world, ctx->x, ctx->y, ctx->z, &fakeSet,
                                  ctx->state))
    return;
  ItemStack *in = MachineCtx_Slot(ctx, 0);
  ItemStack *out = MachineCtx_Slot(ctx, 1);
  if (in != NULL && out != NULL && in->count > 0 && out->count == 0) {
    *out = *in;
    ItemStack_Clear(in);
  }
}

static bool FakeMbInteract(struct World *w, int x, int y, int z,
                           struct GameState *game) {
  FakeInitPatterns();
  if (!Multiblock_TickValidateSet(w, x, y, z, &fakeSet, NULL))
    return false;
  return Gui_OpenMachine(game, w, x, y, z, Machine_Find("fake_multiblock"));
}

REGISTER_MACHINE(fake_mb, "Fake Multiblock Controller",
                 (.id = "fake_multiblock", .name = "Fake Multiblock Controller",
                  .inputSlots = 1, .outputSlots = 1, .slotCount = 2,
                  .slots = MACHINE_SLOTS([0] = {.role = MACHINE_SLOT_INPUT},
                            [1] = {.role = MACHINE_SLOT_OUTPUT,
                                   .takeOnly = true}),
                  .tickFn = FakeMbTick),
                 (.name = "Fake Multiblock Controller",
                  .tex = BLOCK_TEX_TBF("assets/block/furnace_top.png",
                                       "assets/block/furnace_side.png",
                                       "assets/block/furnace_front.png"),
                  .solid = true, .drop = "Fake Multiblock Controller",
                  .tickInterval = 1, .tickOnPlace = true,
                  .onInteract = FakeMbInteract));

static const MultiblockCell fakeBusCells[] = {
    MB_CELL_NAME(0, 0, 0, "Fake Bus Controller"),
    MB_CELL_BUS(-1, 0, 0, BUS_ITEM_OUTPUT),
    MB_CELL_BUS(1, 0, 0, BUS_ITEM_INPUT),
    MB_CELL_NAME(0, 1, 0, "Stone"),
    MB_CELL_NAME(0, -1, 0, "Stone"),
    MB_CELL_NAME(-1, 1, 0, "Stone"),
    MB_CELL_NAME(1, 1, 0, "Stone"),
    MB_CELL_NAME(-1, -1, 0, "Stone"),
    MB_CELL_NAME(1, -1, 0, "Stone"),
};
static const Multiblock fakeBusPatterns[] = {MB_PATTERN(fakeBusCells)};
static const MultiblockSet fakeBusSet = {fakeBusPatterns, 1};

static void FakeBusTick(MachineContext *ctx) {
  ItemStack *in = MachineCtx_Slot(ctx, 0);
  ItemStack *out = MachineCtx_Slot(ctx, 1);
  if (in != NULL && out != NULL && in->count > 0 && out->count == 0) {
    *out = *in;
    ItemStack_Clear(in);
  }
}

REGISTER_MACHINE(fake_bus_mb, "Fake Bus Controller",
                 (.id = "fake_bus_mb", .name = "Fake Bus Controller",
                  .inputSlots = 1, .outputSlots = 1, .slotCount = 2,
                  .slots = MACHINE_SLOTS([0] = {.role = MACHINE_SLOT_INPUT},
                            [1] = {.role = MACHINE_SLOT_OUTPUT,
                                   .takeOnly = true}),
                  .tickFn = FakeBusTick, .multiblock = &fakeBusSet),
                 (.name = "Fake Bus Controller",
                  .tex = BLOCK_TEX_TBF("assets/block/furnace_top.png",
                                       "assets/block/furnace_side.png",
                                       "assets/block/furnace_front.png"),
                  .solid = true, .drop = "Fake Bus Controller",
                  .tickInterval = 1, .tickOnPlace = true));

static void InitGame(void) {
  SetTraceLogLevel(LOG_WARNING);
  SetConfigFlags(FLAG_WINDOW_HIDDEN);
  InitWindow(1, 1, "t");

  Block_LoadManifest("assets/blocks.json");
  VoltageTier_LoadData("core/voltage_data.csv");
  Providence_LoadData("core/providence_data.csv");
  Buses_Init();
  Module_InitPriority(MODULE_PRIO_MACHINE_CONTENT);
  Block_InitRegistry();
  Item_LoadManifest("assets/items.json");
  Item_LoadManifest("assets/providence.json");
  Item_InitRegistry();
  Recipes_Init();
  Fluid_InitRegistry();
  Fluid_LoadManifest("assets/fluids.json");
}

static bool ResolvesTo(World *w, int px, int py, int pz, int cx, int cy,
                       int cz) {
  int rx, ry, rz;
  return World_ResolveBlockController(w, px, py, pz, &rx, &ry, &rz) &&
         rx == cx && ry == cy && rz == cz;
}

static void GuiScrolledExtent(const GuiScreen *s, int *cols, int *rows) {
  int maxCol = 0, maxRow = 0;
  int step = GUI_SLOT_SIZE + GUI_SLOT_PAD;
  for (int i = 0; i < s->slotCount; i++) {
    const GuiSlot *gs = &s->slots[i];
    if (!gs->scrolled)
      continue;
    int c = (int)((gs->rect.x - s->scrollRect.x) / step) + 1;
    int r = (int)((gs->rect.y - s->scrollRect.y) / step) + 1;
    if (c > maxCol)
      maxCol = c;
    if (r > maxRow)
      maxRow = r;
  }
  *cols = maxCol;
  *rows = maxRow;
}

int main(void) {
  InitGame();
  World w;
  World_Init(&w, 0);
  w.render_distance = 2;
  for (int i = 0; i < 300; i++)
    World_Update(&w, (Vector3){0, 0, 0});

  BlockId furnace = Block_FromName("Furnace");
  BlockId stone = Block_FromName("Stone");
  BlockId dirt = Block_FromName("Dirt");
  BlockId sand = Block_FromName("Sand");
  assert(furnace != BLOCK_AIR && stone != BLOCK_AIR);
  assert(dirt != BLOCK_AIR && sand != BLOCK_AIR);

  const MachineDef *ivBus = Machine_Find("iv_input_bus");
  const MachineDef *maxBus = Machine_Find("max_input_bus");
  const MachineDef *ivHatch = Machine_Find("iv_input_hatch");
  const MachineDef *ivEnergy = Machine_Find("iv_energy_input_hatch");
  assert(ivBus != NULL && ivBus->slotCount == 32);
  assert(maxBus != NULL && maxBus->slotCount == BUS_MAX_ITEM_SLOTS);
  assert(ivHatch != NULL && ivHatch->fluidTanks[0].capacity == 256000u);
  assert(ivEnergy != NULL &&
         ivEnergy->energyStorages[0].capacity ==
             VoltageTier_EuPerTick(VOLT_IV) * 4ull &&
         ivEnergy->energyStorages[0].maxReceive ==
             VoltageTier_EuPerTick(VOLT_IV) * 2ull);

  World_SetBlock(&w, 10, -20, 10, furnace);
  World_SetBlockFacing(&w, 10, -20, 10, BLOCK_FACING_NEG_Z);
  World_EnsureBlockRuntimeState(&w, 10, -20, 10, furnace);
  World_SetBlock(&w, 9, -20, 10, stone);
  World_SetBlock(&w, 11, -20, 10, stone);
  World_SetBlock(&w, 10, -19, 10, stone);
  World_SetBlock(&w, 10, -20, 9, dirt);
  World_SetBlock(&w, 11, -19, 10, sand);
  World_SetBlock(&w, 10, -20, 11, dirt);

  BlockId casingAlts[2] = {stone, dirt};
  MultiblockCell cellsA[7] = {
      MB_CELL(0, 0, 0, furnace),       MB_CELL(-1, 0, 0, stone),
      MB_CELL(1, 0, 0, stone),         MB_CELL(0, 1, 0, stone),
      MB_CELL_ANY(0, 0, -1),           MB_CELL_ANYOF(1, 1, 0, casingAlts),
      MB_CELL_OPTIONAL(0, 0, 1, stone),
  };
  Multiblock patternA = MB_PATTERN(cellsA);

  assert(Multiblock_Check(&w, 10, -20, 10, &patternA) == MB_INCOMPLETE);
  assert(!Multiblock_Form(&w, 10, -20, 10, &patternA));
  assert(!Multiblock_IsFormed(&w, 10, -20, 10));

  World_SetBlock(&w, 11, -19, 10, dirt);
  assert(Multiblock_Check(&w, 10, -20, 10, &patternA) == MB_OK);
  assert(Multiblock_Form(&w, 10, -20, 10, &patternA));
  assert(Multiblock_IsFormed(&w, 10, -20, 10));
  assert(ResolvesTo(&w, 9, -20, 10, 10, -20, 10));
  assert(ResolvesTo(&w, 11, -20, 10, 10, -20, 10));
  assert(ResolvesTo(&w, 10, -19, 10, 10, -20, 10));
  assert(ResolvesTo(&w, 10, -20, 9, 10, -20, 10));
  assert(ResolvesTo(&w, 11, -19, 10, 10, -20, 10));
  assert(!ResolvesTo(&w, 10, -20, 11, 10, -20, 10));

  ItemCapability partCap = {0};
  assert(World_GetItemCapability(&w, 9, -20, 10, &partCap));
  assert(partCap.x == 10 && partCap.y == -20 && partCap.z == 10);
  assert(ItemCap_Set(&partCap, 1,
                      (ItemStack){Item_FromName("Stick"), 5, {0, 0}}));
  ItemStack slot = {0};
  assert(World_BlockStateGetSlot(&w, 10, -20, 10, 1, &slot));
  assert(slot.count == 5 && slot.id == Item_FromName("Stick"));

  World_SetBlock(&w, 13, -20, 10, furnace);
  World_SetBlockFacing(&w, 13, -20, 10, BLOCK_FACING_NEG_Z);
  MultiblockCell cellsSteal[2] = {MB_CELL(0, 0, 0, furnace),
                                  MB_CELL(-4, 0, 0, stone)};
  Multiblock patternSteal = MB_PATTERN(cellsSteal);
  assert(Multiblock_Check(&w, 13, -20, 10, &patternSteal) == MB_OK);
  assert(!Multiblock_Form(&w, 13, -20, 10, &patternSteal));
  assert(ResolvesTo(&w, 9, -20, 10, 10, -20, 10));
  World_SetBlock(&w, 13, -20, 10, BLOCK_AIR);

  World_SetBlock(&w, 10, -20, 11, stone);
  assert(Multiblock_TickValidate(&w, 10, -20, 10, &patternA));
  assert(ResolvesTo(&w, 10, -20, 11, 10, -20, 10));

  World_SetBlock(&w, 9, -20, 10, BLOCK_AIR);
  assert(!Multiblock_TickValidate(&w, 10, -20, 10, &patternA));
  assert(!Multiblock_IsFormed(&w, 10, -20, 10));
  assert(!ResolvesTo(&w, 11, -20, 10, 10, -20, 10));
  assert(!ResolvesTo(&w, 10, -20, 11, 10, -20, 10));

  int bx, by, bz, cx2, cy2, cz2;
  BlockDir_ToOffset(BlockDir_LocalToWorld(BLOCK_DIR_POS_X, BLOCK_FACING_POS_X),
                    &bx, &by, &bz);
  BlockDir_ToOffset(BlockDir_LocalToWorld(BLOCK_DIR_POS_Z, BLOCK_FACING_POS_X),
                    &cx2, &cy2, &cz2);
  for (int dx = -3; dx <= 3; dx++)
    for (int dz = -3; dz <= 3; dz++)
      World_SetBlock(&w, -10 + dx, -20, -10 + dz, BLOCK_AIR);
  World_SetBlock(&w, -10, -20, -10, furnace);
  World_SetBlockFacing(&w, -10, -20, -10, BLOCK_FACING_POS_X);
  World_SetBlock(&w, -8, -20, -10, stone);
  World_SetBlock(&w, -9, -20, -10, stone);
  World_SetBlock(&w, -10, -20, -9, stone);
  MultiblockCell cellsC[4] = {
      MB_CELL(0, 0, 0, furnace), MB_CELL(2, 0, 0, stone),
      MB_CELL(1, 0, 0, stone),   MB_CELL(0, 0, 1, stone),
  };
  Multiblock patternC = MB_PATTERN(cellsC);
  assert(Multiblock_Check(&w, -10, -20, -10, &patternC) == MB_INCOMPLETE);
  World_SetBlock(&w, -10 + 2 * bx, -20, -10 + 2 * bz, stone);
  World_SetBlock(&w, -10 + bx, -20, -10 + bz, stone);
  World_SetBlock(&w, -10 + cx2, -20, -10 + cz2, stone);
  assert(Multiblock_Check(&w, -10, -20, -10, &patternC) == MB_OK);
  assert(Multiblock_Form(&w, -10, -20, -10, &patternC));
  assert(ResolvesTo(&w, -10 + 2 * bx, -20, -10 + 2 * bz, -10, -20, -10));
  assert(ResolvesTo(&w, -10 + cx2, -20, -10 + cz2, -10, -20, -10));
  assert(!ResolvesTo(&w, -8, -20, -10, -10, -20, -10));

  World_SetBlock(&w, -8, -20, -10, BLOCK_AIR);
  World_SetBlock(&w, -9, -20, -10, BLOCK_AIR);
  World_SetBlock(&w, -10, -20, -9, BLOCK_AIR);
  World_SetBlockFacing(&w, -10, -20, -10, BLOCK_FACING_NEG_Z);
  assert(!Multiblock_TickValidate(&w, -10, -20, -10, &patternC));
  assert(!ResolvesTo(&w, -10 + 2 * bx, -20, -10 + 2 * bz, -10, -20, -10));
  assert(!Multiblock_IsFormed(&w, -10, -20, -10));

  World_SetBlock(&w, 46, -20, 0, furnace);
  World_SetBlockFacing(&w, 46, -20, 0, BLOCK_FACING_NEG_Z);
  World_SetBlock(&w, 47, -20, 0, stone);
  MultiblockCell cellsB[2] = {MB_CELL(0, 0, 0, furnace),
                              MB_CELL(1, 0, 0, stone)};
  Multiblock patternB = MB_PATTERN(cellsB);
  assert(Multiblock_Form(&w, 46, -20, 0, &patternB));
  MultiblockCell cellsB2[3] = {MB_CELL(0, 0, 0, furnace),
                               MB_CELL(1, 0, 0, stone),
                               MB_CELL(2, 0, 0, stone)};
  Multiblock patternB2 = MB_PATTERN(cellsB2);
  assert(World_GetBlock(&w, 48, -20, 0) == BLOCK_AIR);
  assert(Multiblock_Check(&w, 46, -20, 0, &patternB2) == MB_UNAVAILABLE);
  assert(Multiblock_TickValidate(&w, 46, -20, 0, &patternB2));
  assert(Multiblock_IsFormed(&w, 46, -20, 0));
  assert(ResolvesTo(&w, 47, -20, 0, 46, -20, 0));

  World_SetBlock(&w, 30, -20, -5, furnace);
  World_SetBlockFacing(&w, 30, -20, -5, BLOCK_FACING_NEG_Z);
  BlockId cycle[3] = {stone, dirt, sand};
  MultiblockCell *cellsHuge = malloc(41 * sizeof(MultiblockCell));
  assert(cellsHuge != NULL);
  cellsHuge[0] = (MultiblockCell)MB_CELL(0, 0, 0, furnace);
  for (int i = 1; i <= 40; i++) {
    BlockId id = cycle[i % 3];
    cellsHuge[i] = (MultiblockCell){0, i, 0, id, NULL, 0, false};
    World_SetBlock(&w, 30, -20 + i, -5, id);
  }
  Multiblock patternHuge = {cellsHuge, 41, false};
  assert(Multiblock_Form(&w, 30, -20, -5, &patternHuge));
  assert(ResolvesTo(&w, 30, 20, -5, 30, -20, -5));
  assert(ResolvesTo(&w, 30, -5, -5, 30, -20, -5));
  free(cellsHuge);

  BlockId fakeCtrl = Block_FromName("Fake Multiblock Controller");
  assert(fakeCtrl != BLOCK_AIR);
  assert(Machine_Find("fake_multiblock") != NULL);
  for (int dx = -2; dx <= 2; dx++)
    for (int dy = -2; dy <= 2; dy++)
      for (int dz = -2; dz <= 2; dz++)
        World_SetBlock(&w, -20 + dx, -20 + dy, 10 + dz, BLOCK_AIR);
  World_SetBlock(&w, -20, -20, 10, fakeCtrl);
  World_SetBlockFacing(&w, -20, -20, 10, BLOCK_FACING_NEG_Z);
  World_EnsureBlockRuntimeState(&w, -20, -20, 10, fakeCtrl);
  assert(World_BlockStateEnsureSlots(&w, -20, -20, 10, 2));
  World_SetBlock(&w, -21, -21, 10, stone);
  World_SetBlock(&w, -19, -21, 10, stone);
  World_SetBlock(&w, -20, -19, 10, stone);
  assert(World_BlockStateSetSlot(
      &w, -20, -20, 10, 0, (ItemStack){Item_FromName("Stick"), 1, {0, 0}}));
  for (int i = 0; i < 24; i++)
    World_Tick(&w);
  ItemStack fslot = {0};
  assert(World_BlockStateGetSlot(&w, -20, -20, 10, 1, &fslot));
  assert(fslot.count == 0);
  assert(!ResolvesTo(&w, -21, -21, 10, -20, -20, 10));
  GameState *game = calloc(1, sizeof(GameState));
  game->w = WIDTH;
  game->h = HEIGHT;
  assert(game != NULL);
  game->w = 1280;
  game->h = 720;
  assert(!Block_Interact(&w, -20, -20, 10, game));
  assert(!game->guiOpen);

  World_SetBlock(&w, -21, -20, 10, stone);
  World_SetBlock(&w, -19, -20, 10, stone);
  World_SetBlock(&w, -21, -19, 10, stone);
  World_SetBlock(&w, -19, -19, 10, stone);
  World_SetBlock(&w, -20, -21, 10, stone);
  bool fakeLinked = false;
  for (int i = 0; i < 120 && !fakeLinked; i++) {
    World_Tick(&w);
    fakeLinked = ResolvesTo(&w, -21, -21, 10, -20, -20, 10);
  }
  assert(fakeLinked);
  assert(Multiblock_IsFormed(&w, -20, -20, 10));
  assert(Block_Interact(&w, -20, -20, 10, game));
  assert(game->guiOpen);
  assert(game->guiBlockX == -20 && game->guiBlockY == -20 &&
         game->guiBlockZ == 10);
  game->guiOpen = false;
  World_SetBlock(&w, -17, -20, 10, stone);
  assert(!Block_Interact(&w, -17, -20, 10, game));
  assert(Block_Interact(&w, -21, -21, 10, game));
  assert(game->guiOpen);
  assert(game->guiBlockX == -20 && game->guiBlockY == -20 &&
         game->guiBlockZ == 10);

  bool fakeProcessed = false;
  for (int i = 0; i < 200 && !fakeProcessed; i++) {
    World_Tick(&w);
    ItemStack in = {0}, out = {0};
    if (World_BlockStateGetSlot(&w, -20, -20, 10, 0, &in) &&
        World_BlockStateGetSlot(&w, -20, -20, 10, 1, &out) &&
        out.count == 1 && in.count == 0)
      fakeProcessed = true;
  }
  assert(fakeProcessed);

  World_SetBlock(&w, -20, -19, 10, BLOCK_AIR);
  for (int i = 0; i < 24; i++)
    World_Tick(&w);
  assert(!Multiblock_IsFormed(&w, -20, -20, 10));
  assert(!ResolvesTo(&w, -21, -21, 10, -20, -20, 10));
  assert(World_BlockStateSetSlot(
      &w, -20, -20, 10, 0, (ItemStack){Item_FromName("Stick"), 1, {0, 0}}));
  for (int i = 0; i < 24; i++)
    World_Tick(&w);
  ItemStack fin = {0}, fout = {0};
  assert(World_BlockStateGetSlot(&w, -20, -20, 10, 0, &fin));
  assert(World_BlockStateGetSlot(&w, -20, -20, 10, 1, &fout));
  assert(fin.count == 1 && fout.count == 1);

  {
    MultiblockCell cellsAO[5] = {
        MB_CELL(0, 0, 0, furnace), MB_CELL(1, 0, 0, stone),
        MB_CELL(-1, 0, 0, stone), MB_CELL(0, 1, 0, stone),
        MB_CELL(0, -1, 0, stone)};
    Multiblock patternAO = MB_PATTERN_AO(cellsAO);
    for (int dx = -2; dx <= 2; dx++)
      for (int dy = -2; dy <= 2; dy++)
        for (int dz = -2; dz <= 2; dz++)
          World_SetBlock(&w, 22 + dx, -20 + dy, 22 + dz, BLOCK_AIR);
    World_SetBlock(&w, 22, -20, 22, furnace);
    World_SetBlock(&w, 23, -20, 22, stone);
    World_SetBlock(&w, 21, -20, 22, stone);
    World_SetBlock(&w, 22, -19, 22, stone);
    World_SetBlock(&w, 22, -21, 22, stone);
    assert(Multiblock_Check(&w, 22, -20, 22, &patternAO) == MB_OK);
    assert(Multiblock_Form(&w, 22, -20, 22, &patternAO));
    assert(Multiblock_IsFormed(&w, 22, -20, 22));
    assert(ResolvesTo(&w, 23, -20, 22, 22, -20, 22));
    assert(ResolvesTo(&w, 22, -19, 22, 22, -20, 22));
    World_SetBlock(&w, 22, -19, 22, BLOCK_AIR);
    assert(!Multiblock_TickValidate(&w, 22, -20, 22, &patternAO));
    assert(!Multiblock_IsFormed(&w, 22, -20, 22));
  }

  World_SetBlock(&w, -20, -19, 10, stone);
  bool reformed = false;
  for (int i = 0; i < 120 && !reformed; i++) {
    World_Tick(&w);
    reformed = Multiblock_IsFormed(&w, -20, -20, 10);
  }
  assert(reformed);
  assert(World_BlockStateSetSlot(&w, -20, -20, 10, 1,
                                 (ItemStack){0, 0, {0, 0}}));
  assert(World_BlockStateSetSlot(&w, -20, -20, 10, 0,
                                 (ItemStack){0, 0, {0, 0}}));
  bool detached = false;
  for (int i = 0; i < 600 && !detached; i++) {
    World_Update(&w, (Vector3){200, 0, 200});
    WaitTime(0.002);
    detached = World_GetBlockState(&w, -20, -20, 10) == NULL;
  }
  assert(detached);
  BlockId detachedId = BLOCK_AIR;
  WORLD_LOCK(&w);
  BlockState *dstate =
      World_FindDetachedStateLocked(&w, -20, -20, 10, &detachedId);
  assert(dstate != NULL && detachedId == fakeCtrl);
  assert(dstate->slotCount >= 2);
  dstate->slots[0] = (ItemStack){Item_FromName("Stick"), 1, {0, 0}};
  dstate->slots[1] = (ItemStack){0, 0, {0, 0}};
  WORLD_UNLOCK(&w);
  for (int i = 0; i < 100; i++)
    World_Tick(&w);
  WORLD_LOCK(&w);
  dstate = World_FindDetachedStateLocked(&w, -20, -20, 10, &detachedId);
  assert(dstate != NULL && detachedId == fakeCtrl);
  bool processedDetached = dstate->slots[1].id == Item_FromName("Stick") &&
                           dstate->slots[1].count == 1 &&
                           dstate->slots[0].count == 0;
  WORLD_UNLOCK(&w);
  assert(processedDetached);
  for (int i = 0;
       i < 600 && World_GetBlockState(&w, -20, -20, 10) == NULL; i++) {
    World_Update(&w, (Vector3){0, 0, 0});
    WaitTime(0.002);
  }
  assert(World_GetBlockState(&w, -20, -20, 10) != NULL);

  BlockId fakeBusCtrl = Block_FromName("Fake Bus Controller");
  BlockId itemInBus = Block_FromName("ULV Input Bus");
  BlockId itemOutBus = Block_FromName("ULV Output Bus");
  assert(fakeBusCtrl != BLOCK_AIR && itemInBus != BLOCK_AIR &&
         itemOutBus != BLOCK_AIR);
  for (int dx = -2; dx <= 2; dx++)
    for (int dy = -2; dy <= 2; dy++)
      for (int dz = -2; dz <= 2; dz++)
        World_SetBlock(&w, -20 + dx, -20 + dy, 20 + dz, BLOCK_AIR);
  World_SetBlock(&w, -20, -20, 20, fakeBusCtrl);
  for (int i = 0;
       i < 600 && World_GetBlockState(&w, -20, -20, 20) == NULL; i++) {
    World_Update(&w, (Vector3){0, 0, 0});
    WaitTime(0.002);
  }
  World_SetBlockFacing(&w, -20, -20, 20, BLOCK_FACING_NEG_Z);
  World_EnsureBlockRuntimeState(&w, -20, -20, 20, fakeBusCtrl);
  World_SetBlock(&w, -20, -19, 20, stone);
  World_SetBlock(&w, -20, -21, 20, stone);
  World_SetBlock(&w, -21, -19, 20, stone);
  World_SetBlock(&w, -19, -19, 20, stone);
  World_SetBlock(&w, -21, -21, 20, stone);
  World_SetBlock(&w, -19, -21, 20, stone);
  World_SetBlock(&w, -21, -20, 20, itemOutBus);
  World_SetBlock(&w, -19, -20, 20, stone);
  assert(Multiblock_Check(&w, -20, -20, 20, &fakeBusPatterns[0]) ==
         MB_INCOMPLETE);
  World_SetBlock(&w, -19, -20, 20, itemInBus);
  World_EnsureBlockRuntimeState(&w, -19, -20, 20, itemInBus);
  World_EnsureBlockRuntimeState(&w, -21, -20, 20, itemOutBus);
  ItemCapability tmpCap = {0};
  assert(!World_GetItemCapability(&w, -20, -19, 20, &tmpCap));
  assert(!World_GetItemCapability(&w, -20, -20, 20, &tmpCap));
  assert(World_GetItemCapability(&w, -19, -20, 20, &tmpCap));
  assert(tmpCap.slotCount == 1 && tmpCap.x == -19 && tmpCap.y == -20 &&
         tmpCap.z == 20);
  assert(!Block_Interact(&w, -20, -20, 20, game));
  assert(ItemCap_Set(&tmpCap, 0, (ItemStack){Item_FromName("Stick"), 3, {0, 0}}));
  bool busProcessed = false;
  for (int i = 0; i < 120 && !busProcessed; i++) {
    World_Tick(&w);
    ItemStack out = {0};
    if (World_BlockStateGetSlot(&w, -21, -20, 20, 0, &out) &&
        out.id == Item_FromName("Stick") && out.count == 3)
      busProcessed = true;
  }
  assert(busProcessed);
  assert(Multiblock_IsFormed(&w, -20, -20, 20));
  ItemStack busIn = {0};
  assert(World_BlockStateGetSlot(&w, -19, -20, 20, 0, &busIn));
  assert(busIn.count == 0);

  World_SetBlock(&w, -21, -20, 20, itemInBus);
  for (int i = 0; i < 24; i++)
    World_Tick(&w);
  assert(!Multiblock_IsFormed(&w, -20, -20, 20));

  BlockId megaBlock = Block_FromName("Mega Furnace");
  BlockId cobbleBlock = Block_FromName("Cobblestone");
  assert(megaBlock != BLOCK_AIR && cobbleBlock != BLOCK_AIR);
  for (int dx = -2; dx <= 2; dx++)
    for (int dy = -2; dy <= 2; dy++)
      for (int dz = -2; dz <= 2; dz++)
        World_SetBlock(&w, 20 + dx, -20 + dy, 20 + dz, BLOCK_AIR);
  World_SetBlock(&w, 20, -20, 20, megaBlock);
  for (int i = 0;
       i < 600 && World_GetBlockState(&w, 20, -20, 20) == NULL; i++) {
    World_Update(&w, (Vector3){0, 0, 0});
    WaitTime(0.002);
  }
  World_EnsureBlockRuntimeState(&w, 20, -20, 20, megaBlock);
  assert(World_BlockStateEnsureSlots(&w, 20, -20, 20, 3));
  for (int dx = -1; dx <= 1; dx++)
    for (int dz = -1; dz <= 1; dz++) {
      if (dx == 0 && dz == 0)
        continue;
      World_SetBlock(&w, 20 + dx, -20, 20 + dz, cobbleBlock);
    }
  BlockId mvInBus = Block_FromName("MV Input Bus");
  BlockId mvOutBus = Block_FromName("MV Output Bus");
  assert(mvInBus != BLOCK_AIR && mvOutBus != BLOCK_AIR);
  World_SetBlock(&w, 19, -20, 20, mvInBus);
  World_SetBlock(&w, 21, -20, 20, mvOutBus);
  World_EnsureBlockRuntimeState(&w, 19, -20, 20, mvInBus);
  World_EnsureBlockRuntimeState(&w, 21, -20, 20, mvOutBus);
  ItemCapability megaIn = {0};
  assert(World_GetItemCapability(&w, 19, -20, 20, &megaIn));
  assert(ItemCap_Set(&megaIn, 0,
                     (ItemStack){Item_FromName("Sand"), 1, {0, 0}}));
  assert(ItemCap_Set(&megaIn, 1,
                     (ItemStack){Item_FromName("Stick"), 1, {0, 0}}));
  bool megaSmelted = false;
  for (int i = 0; i < 800 && !megaSmelted; i++) {
    World_Tick(&w);
    ItemStack out = {0};
    if (World_BlockStateGetSlot(&w, 21, -20, 20, 0, &out) &&
        out.id == Item_FromName("Glass") && out.count == 1)
      megaSmelted = true;
  }
  assert(megaSmelted);
  assert(Multiblock_IsFormed(&w, 20, -20, 20));

  BlockId provHatch = Block_FromName("Providence 3 Hatch");
  ItemId provCore = Item_FromName("Providence 3 Core");
  assert(provHatch != BLOCK_AIR && provCore != ITEM_NONE);
  World_SetBlock(&w, 20, -20, 21, provHatch);
  World_EnsureBlockRuntimeState(&w, 20, -20, 21, provHatch);
  ItemCapability provCap = {0};
  assert(World_GetItemCapability(&w, 20, -20, 21, &provCap));
  assert(ItemCap_Set(&provCap, 0, (ItemStack){provCore, 1, {0, 0}}));
  for (int i = 0; i < 4; i++)
    World_Tick(&w);
  assert(Multiblock_IsFormed(&w, 20, -20, 20));
  BlockState *ctrlState = World_GetBlockState(&w, 20, -20, 20);
  assert(ctrlState != NULL);
  assert(BlockState_GetInt(ctrlState, BLOCK_MB_PROVIDENCE_KEY, 0) == 3);
  const ProvidenceTier *prov3 = Providence_Get(3);
  assert(prov3 != NULL);
  uint64_t expectGlass =
      1 + (uint64_t)prov3->outputMult / PROVIDENCE_MULT_SCALE;
  assert(ItemCap_Set(&megaIn, 0, (ItemStack){Item_FromName("Sand"), 1, {0, 0}}));
  assert(ItemCap_Set(&megaIn, 1, (ItemStack){Item_FromName("Stick"), 1, {0, 0}}));
  bool provSmelted = false;
  for (int i = 0; i < 800 && !provSmelted; i++) {
    World_Tick(&w);
    ItemStack out = {0};
    if (World_BlockStateGetSlot(&w, 21, -20, 20, 0, &out) &&
        out.id == Item_FromName("Glass") && out.count == expectGlass)
      provSmelted = true;
  }
  assert(provSmelted);

  game->guiOpen = false;
  assert(Block_Interact(&w, 21, -20, 20, game));
  assert(game->guiOpen);
  assert(game->guiBlockX == 21 && game->guiBlockY == -20 &&
         game->guiBlockZ == 20);

  BlockId maxInBus = Block_FromName("MAX Input Bus");
  assert(maxInBus != BLOCK_AIR);
  World_SetBlock(&w, 22, -20, 20, maxInBus);
  World_EnsureBlockRuntimeState(&w, 22, -20, 20, maxInBus);
  game->guiOpen = false;
  assert(Block_Interact(&w, 22, -20, 20, game));
  assert(game->gui.scrollMax > 0);
  int scrolledSlots = 0;
  for (int i = 0; i < game->gui.slotCount; i++)
    if (game->gui.slots[i].scrolled)
      scrolledSlots++;
  assert(scrolledSlots == BUS_MAX_ITEM_SLOTS);
  int gridCols = 0, gridRows = 0;
  GuiScrolledExtent(&game->gui, &gridCols, &gridRows);
  int viewCols = (int)((game->gui.scrollRect.width + GUI_SLOT_PAD) /
                       (GUI_SLOT_SIZE + GUI_SLOT_PAD));
  assert(gridCols == viewCols && gridRows > 3);

  BlockId hvInBus = Block_FromName("HV Input Bus");
  assert(hvInBus != BLOCK_AIR);
  World_SetBlock(&w, 23, -20, 20, hvInBus);
  World_EnsureBlockRuntimeState(&w, 23, -20, 20, hvInBus);
  game->guiOpen = false;
  assert(Block_Interact(&w, 23, -20, 20, game));
  assert(game->gui.scrollMax == 0);
  GuiScrolledExtent(&game->gui, &gridCols, &gridRows);
  assert(gridCols == 3 && gridRows == 3);

  for (int dx = -2; dx <= 2; dx++)
    for (int dy = -2; dy <= 2; dy++)
      for (int dz = -2; dz <= 2; dz++)
        World_SetBlock(&w, 30 + dx, -20 + dy, 20 + dz, BLOCK_AIR);
  MultiblockCell limitCells[3] = {MB_CELL(0, 0, 0, furnace),
                                  MB_CELL_BUS(1, 0, 0, BUS_ITEM_INPUT),
                                  MB_CELL_BUS(-1, 0, 0, BUS_ITEM_OUTPUT)};
  Multiblock limitPattern = {limitCells, 3, false, false, 1};
  MultiblockSet limitSet = {&limitPattern, 1};
  World_SetBlock(&w, 30, -20, 20, furnace);
  for (int i = 0;
       i < 600 && World_GetBlockState(&w, 30, -20, 20) == NULL; i++) {
    World_Update(&w, (Vector3){0, 0, 0});
    WaitTime(0.002);
  }
  World_SetBlockFacing(&w, 30, -20, 20, BLOCK_FACING_NEG_Z);
  World_SetBlock(&w, 31, -20, 20, itemInBus);
  World_SetBlock(&w, 29, -20, 20, itemOutBus);
  assert(Multiblock_Check(&w, 30, -20, 20, &limitPattern) == MB_INCOMPLETE);
  char limitReason[128];
  assert(Multiblock_ExplainIncomplete(&w, 30, -20, 20, &limitSet,
                                      limitReason, sizeof(limitReason)));
  assert(strstr(limitReason, "Too many buses") != NULL);
  World_SetBlock(&w, 29, -20, 20, stone);
  assert(Multiblock_Check(&w, 30, -20, 20, &limitPattern) == MB_INCOMPLETE);
  assert(Multiblock_ExplainIncomplete(&w, 30, -20, 20, &limitSet,
                                      limitReason, sizeof(limitReason)));
  assert(strstr(limitReason, "Item Output Bus") != NULL);

  BlockState tierTest = {0};
  MachineContext tierCtx = {0};
  tierCtx.def = Machine_Find("fake_bus_mb");
  tierCtx.state = &tierTest;
  assert(tierCtx.def != NULL);
  assert(Machine_EffectiveTier(&tierCtx) == (VoltageTier)tierCtx.def->voltageTier);
  assert(BlockState_SetInt(&tierTest, BLOCK_MB_TIER_KEY, VOLT_EV));
  assert(Machine_EffectiveTier(&tierCtx) == VOLT_EV);
  assert(BlockState_SetInt(&tierTest, BLOCK_MB_TIER_KEY, VOLT_COUNT + 3));
  assert(Machine_EffectiveTier(&tierCtx) == (VoltageTier)tierCtx.def->voltageTier);

  for (int dx = -2; dx <= 2; dx++)
    for (int dy = -2; dy <= 2; dy++)
      for (int dz = -2; dz <= 2; dz++)
        World_SetBlock(&w, 34 + dx, -20 + dy, 20 + dz, BLOCK_AIR);
  MultiblockCell tierCells[2] = {MB_CELL_NAME(0, 0, 0, "Fake Bus Controller"),
                                 MB_CELL_BUS(1, 0, 0, BUS_ENERGY_INPUT)};
  Multiblock tierPattern = MB_PATTERN(tierCells);
  MultiblockSet tierSet = {&tierPattern, 1};
  BlockId ivHatchBlock = Block_FromName("IV Energy Input Hatch");
  BlockId lvHatchBlock = Block_FromName("LV Energy Input Hatch");
  assert(ivHatchBlock != BLOCK_AIR && lvHatchBlock != BLOCK_AIR);
  World_SetBlock(&w, 34, -20, 20, fakeBusCtrl);
  for (int i = 0; i < 600 && World_GetBlockState(&w, 34, -20, 20) == NULL; i++) {
    World_Update(&w, (Vector3){0, 0, 0});
    WaitTime(0.002);
  }
  World_EnsureBlockRuntimeState(&w, 34, -20, 20, fakeBusCtrl);
  World_SetBlockFacing(&w, 34, -20, 20, BLOCK_FACING_NEG_Z);
  World_SetBlock(&w, 35, -20, 20, ivHatchBlock);
  World_EnsureBlockRuntimeState(&w, 35, -20, 20, ivHatchBlock);
  assert(Multiblock_Check(&w, 34, -20, 20, &tierPattern) == MB_OK);
  assert(Multiblock_Form(&w, 34, -20, 20, &tierPattern));
  BlockState *tierState = World_GetBlockState(&w, 34, -20, 20);
  assert(tierState != NULL);
  assert(Multiblock_PumpBuses(&w, 34, -20, 20, &tierSet, tierState));
  assert(BlockState_GetInt(tierState, BLOCK_MB_TIER_KEY, -1) == VOLT_IV);
  World_SetBlock(&w, 35, -20, 20, lvHatchBlock);
  World_EnsureBlockRuntimeState(&w, 35, -20, 20, lvHatchBlock);
  assert(Multiblock_PumpBuses(&w, 34, -20, 20, &tierSet, tierState));
  assert(BlockState_GetInt(tierState, BLOCK_MB_TIER_KEY, -1) == VOLT_LV);

  World_Unload(&w);
  CloseWindow();
  printf("ok\n");
  return 0;
}
