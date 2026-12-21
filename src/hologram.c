#include "hologram.h"
#include "block.h"
#include "game.h"
#include "gui.h"
#include "items.h"
#include "machines.h"
#include "module_init.h"
#include "multiblock.h"
#include "player.h"
#include "world.h"
#include "deps/raymath.h"
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define HOLOGRAM_ITEM_NAME "Hologram Projector"
#define HOLOGRAM_ICON "assets/item/hologram_projector.png"
#define HOLOGRAM_MAX_CELLS 4096
#define HOLOGRAM_SECONDS 5.0

typedef struct {
  bool active;
  int x, y, z;
  const Multiblock *pattern;
  const MultiblockSet *set;
  int rot;
  int facing;
  double expiresAt;
} HologramState;

static HologramState hologram;

static bool HologramValid(GameState *game);

static Color HoloColor(unsigned char r, unsigned char g, unsigned char b,
                       float alpha) {
  return (Color){r, g, b, (unsigned char)(alpha * 255.0f)};
}

void Hologram_Clear(void) {
  memset(&hologram, 0, sizeof(hologram));
  hologram.rot = -1;
  hologram.facing = INT32_MIN;
}

static BlockId HologramExpectedBlock(const MultiblockCell *cell,
                                     GameState *game) {
  if (cell->name != NULL)
    return Block_FromName(cell->name);
  if (cell->anyOf != NULL && cell->anyOfCount > 0) {
    BlockId fallback = BLOCK_AIR;
    for (int i = 0; i < cell->anyOfCount; i++) {
      BlockId id = cell->anyOf[i];
      if (id == MB_ANY_BLOCK)
        continue;
      if (fallback == BLOCK_AIR)
        fallback = id;
      ItemId item = Item_ForBlock(id);
      if (item != ITEM_NONE && Inv_Count(game->mainInv, INV_SLOTS, item) != 0)
        return id;
    }
    return fallback;
  }
  if (cell->id == MB_ANY_BLOCK)
    return BLOCK_AIR;
  return cell->id;
}

static int HologramPlaceFromInventory(GameState *game) {
  if (!HologramValid(game))
    return 0;
  const Multiblock *pattern = hologram.pattern;
  int maxDist = 0;
  for (int i = 0; i < pattern->cellCount; i++) {
    const MultiblockCell *cell = &pattern->cells[i];
    int d = cell->dx * cell->dx + cell->dy * cell->dy + cell->dz * cell->dz;
    if (d > maxDist)
      maxDist = d;
  }
  Vector3 fwd = Vector3Subtract(game->player.camera.target,
                                game->player.camera.position);
  fwd.y = 0.0f;
  int facing = (int)BlockFacing_FromForward(fwd);
  int placed = 0;
  for (int d = maxDist; d >= 0; d--) {
    for (int i = 0; i < pattern->cellCount; i++) {
      const MultiblockCell *cell = &pattern->cells[i];
      if (cell->dx * cell->dx + cell->dy * cell->dy + cell->dz * cell->dz != d)
        continue;
      if (cell->busKind != BUS_NONE)
        continue;
      int px, py, pz;
      Multiblock_CellPos(&game->world, hologram.x, hologram.y, hologram.z,
                         pattern, cell, hologram.facing, hologram.rot, &px,
                         &py, &pz);
      if (py < WORLD_HEIGHT_BASE || py >= WORLD_HEIGHT_BASE + WORLD_HEIGHT)
        continue;
      if (World_GetBlock(&game->world, px, py, pz) != BLOCK_AIR)
        continue;
      if (Player_BlockCollidesWithPlayer(&game->player, px, py, pz))
        continue;
      BlockId want = HologramExpectedBlock(cell, game);
      if (want == BLOCK_AIR)
        continue;
      ItemId item = Item_ForBlock(want);
      if (item == ITEM_NONE || Inv_Count(game->mainInv, INV_SLOTS, item) == 0)
        continue;
      World_SetBlock(&game->world, px, py, pz, want);
      World_SetBlockFacing(&game->world, px, py, pz, facing);
      Inv_Take(game->mainInv, INV_SLOTS, item, 1);
      placed++;
    }
  }
  return placed;
}

static bool HologramUse(Item *item, ItemStack *stack, GameState *game,
                        int button, bool holding) {
  (void)item;
  (void)stack;
  if (button != ITEM_USE_RIGHT || game == NULL)
    return false;
  if (game->player.crouching && hologram.active) {
    HologramPlaceFromInventory(game);
    return true;
  }
  if (!game->hasTarget)
    return false;
  int x = (int)game->targetBlock.x;
  int y = (int)game->targetBlock.y;
  int z = (int)game->targetBlock.z;
  BlockId id = (BlockId)World_GetBlock(&game->world, x, y, z);
  const MachineDef *def = Block_GetMachineDef(id);
  if (def == NULL || def->multiblock == NULL)
    return false;
  if (holding)
    return true;
  if (hologram.active && hologram.x == x && hologram.y == y &&
      hologram.z == z) {
    Hologram_Clear();
    return true;
  }
  const Multiblock *pattern = NULL;
  int rot = -1;
  int facing = INT32_MIN;
  if (!Multiblock_BestView(&game->world, x, y, z, def->multiblock, &pattern,
                           &rot, &facing))
    return false;
  hologram.active = true;
  hologram.x = x;
  hologram.y = y;
  hologram.z = z;
  hologram.pattern = pattern;
  hologram.set = def->multiblock;
  hologram.rot = rot;
  hologram.facing = facing;
  hologram.expiresAt = GetTime() + HOLOGRAM_SECONDS;
  return true;
}

static void HologramInit(void) {
  Item_Register((ItemDef){
      .name = HOLOGRAM_ITEM_NAME,
      .icon = HOLOGRAM_ICON,
      .scienceTier = VOLT_LV,
      .maxStack = 1,
      .type = ITEM_TYPE_TOOL,
  });
  Item_RegisterUseRuleNamed(HOLOGRAM_ITEM_NAME, HologramUse);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, HologramInit);

static bool HologramValid(GameState *game) {
  if (!hologram.active)
    return false;
  if (GetTime() >= hologram.expiresAt) {
    Hologram_Clear();
    return false;
  }
  BlockId id =
      (BlockId)World_GetBlock(&game->world, hologram.x, hologram.y, hologram.z);
  const MachineDef *def = Block_GetMachineDef(id);
  if (def == NULL || def->multiblock != hologram.set ||
      hologram.pattern == NULL) {
    Hologram_Clear();
    return false;
  }
  return true;
}

void Hologram_Draw(GameState *game) {
  if (game == NULL || !HologramValid(game))
    return;
  const Multiblock *pattern = hologram.pattern;
  Vector3 cam = game->player.camera.position;
  float maxDist = (float)(game->world.render_distance + 1) * CHUNK_SIZE;
  int drawn = 0;
  for (int i = 0; i < pattern->cellCount; i++) {
    const MultiblockCell *cell = &pattern->cells[i];
    int px, py, pz;
    Multiblock_CellPos(&game->world, hologram.x, hologram.y, hologram.z,
                       pattern, cell, hologram.facing, hologram.rot, &px, &py,
                       &pz);
    if (py < WORLD_HEIGHT_BASE || py >= WORLD_HEIGHT_BASE + WORLD_HEIGHT)
      continue;
    Vector3 center = {(float)px + 0.5f, (float)py + 0.5f, (float)pz + 0.5f};
    float dx = center.x - cam.x;
    float dy = center.y - cam.y;
    float dz = center.z - cam.z;
    if (dx * dx + dy * dy + dz * dz > maxDist * maxDist)
      continue;
    BlockId actual = (BlockId)World_GetBlock(&game->world, px, py, pz);
    bool match = Multiblock_CellMatches(cell, actual);
    Color col;
    bool fill = false;
    if (cell->busKind != BUS_NONE) {
      col = HoloColor(70, 150, 245, 0.95f);
      fill = true;
    } else if (cell->optional && !match) {
      col = HoloColor(140, 140, 150, 0.7f);
    } else if (match) {
      col = HoloColor(80, 220, 120, 0.55f);
    } else if (actual == BLOCK_AIR) {
      col = HoloColor(235, 70, 70, 0.95f);
      fill = true;
    } else {
      col = HoloColor(245, 160, 50, 0.95f);
      fill = true;
    }
    if (fill)
      DrawCube(center, 0.96f, 0.96f, 0.96f,
               HoloColor(col.r, col.g, col.b, 0.22f));
    DrawCubeWires(center, 1.0f, 1.0f, 1.0f, col);
    drawn++;
    if (drawn >= HOLOGRAM_MAX_CELLS)
      break;
  }
}
