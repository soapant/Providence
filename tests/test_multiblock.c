#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include "world.h"
#include "items.h"
#include "block.h"
#include "recipes.h"
#include "fluids.h"
#include "capability.h"
#include "multiblock.h"

static void InitGame(void) {
  SetConfigFlags(FLAG_WINDOW_HIDDEN);
  InitWindow(1, 1, "t");
  SetTraceLogLevel(LOG_NONE);
  Block_LoadManifest("assets/blocks.json");
  Block_InitRegistry();
  Item_LoadManifest("assets/items.json");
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

int main(void) {
  InitGame();
  World w;
  World_Init(&w);
  w.render_distance = 2;
  for (int i = 0; i < 300; i++)
    World_Update(&w, (Vector3){0, 0, 0});

  BlockId furnace = Block_FromName("Furnace");
  BlockId stone = Block_FromName("Stone");
  BlockId dirt = Block_FromName("Dirt");
  BlockId sand = Block_FromName("Sand");
  assert(furnace != BLOCK_AIR && stone != BLOCK_AIR);
  assert(dirt != BLOCK_AIR && sand != BLOCK_AIR);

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
                      (ItemStack){Item_FromName("Stick"), 5, 0, 0}));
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

  World_Unload(&w);
  CloseWindow();
  printf("ok\n");
  return 0;
}
