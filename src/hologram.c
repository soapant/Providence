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
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define HOLOGRAM_ITEM_NAME "Hologram Projector"
#define HOLOGRAM_ICON "assets/item/hologram_projector.png"
#define HOLOGRAM_MAX_CELLS 4096

typedef struct {
  bool active;
  int x, y, z;
  const Multiblock *pattern;
  const MultiblockSet *set;
  int rot;
  int facing;
  int missing;
  int wrong;
  int buses;
} HologramState;

static HologramState hologram;

static Color HoloColor(unsigned char r, unsigned char g, unsigned char b,
                       float alpha) {
  return (Color){r, g, b, (unsigned char)(alpha * 255.0f)};
}

void Hologram_Clear(void) {
  memset(&hologram, 0, sizeof(hologram));
  hologram.rot = -1;
  hologram.facing = INT32_MIN;
}

static bool HologramUse(Item *item, ItemStack *stack, GameState *game,
                        int button, bool holding) {
  (void)item;
  (void)stack;
  if (button != ITEM_USE_RIGHT || holding || game == NULL || !game->hasTarget)
    return false;
  int x = (int)game->targetBlock.x;
  int y = (int)game->targetBlock.y;
  int z = (int)game->targetBlock.z;
  BlockId id = (BlockId)World_GetBlock(&game->world, x, y, z);
  const MachineDef *def = Block_GetMachineDef(id);
  if (def == NULL || def->multiblock == NULL)
    return false;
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
  hologram.missing = 0;
  hologram.wrong = 0;
  hologram.buses = 0;
  return true;
}

static void HologramInit(void) {
  Item_Register((ItemDef){
      .name = HOLOGRAM_ITEM_NAME,
      .icon = HOLOGRAM_ICON,
      .maxStack = 1,
      .type = ITEM_TYPE_TOOL,
  });
  Item_RegisterUseRuleNamed(HOLOGRAM_ITEM_NAME, HologramUse);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, HologramInit);

static bool HologramValid(GameState *game) {
  if (!hologram.active)
    return false;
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
  hologram.missing = 0;
  hologram.wrong = 0;
  hologram.buses = 0;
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
      hologram.buses++;
    } else if (cell->optional && !match) {
      col = HoloColor(140, 140, 150, 0.7f);
    } else if (match) {
      col = HoloColor(80, 220, 120, 0.55f);
    } else if (actual == BLOCK_AIR) {
      col = HoloColor(235, 70, 70, 0.95f);
      fill = true;
      hologram.missing++;
    } else {
      col = HoloColor(245, 160, 50, 0.95f);
      fill = true;
      hologram.wrong++;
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

static void HologramText(const char *text, int x, int *y, Color color) {
  DrawTextEx(Ui_Font(), text, (Vector2){(float)x, (float)*y}, Ui_Scale(16), 0,
             color);
  *y += (int)Ui_Scale(18);
}

void Hologram_DrawHud(GameState *game) {
  if (game == NULL || !HologramValid(game))
    return;
  BlockId id =
      (BlockId)World_GetBlock(&game->world, hologram.x, hologram.y, hologram.z);
  BlockType *bt = Block_GetType(id);
  char title[128];
  snprintf(title, sizeof(title), "Hologram: %s",
           bt != NULL && bt->name != NULL ? bt->name : "Multiblock");
  int x = 10;
  int y = 10 + 2 * ((int)Ui_Scale(20) + 4);
  HologramText(title, x, &y, RAYWHITE);
  char counts[96];
  snprintf(counts, sizeof(counts), "missing %d  wrong %d  buses %d",
           hologram.missing, hologram.wrong, hologram.buses);
  HologramText(counts, x, &y, HoloColor(220, 220, 220, 1.0f));
  HologramText("green present  red missing  orange wrong", x, &y,
               HoloColor(160, 220, 170, 1.0f));
  HologramText("blue bus  gray optional", x, &y,
               HoloColor(150, 180, 230, 1.0f));
  bool seen[64] = {0};
  for (int i = 0; i < hologram.pattern->cellCount; i++) {
    int kind = hologram.pattern->cells[i].busKind;
    if (kind == BUS_NONE || kind < 0 ||
        kind >= (int)(sizeof(seen) / sizeof(seen[0])) || seen[kind])
      continue;
    seen[kind] = true;
    char line[96];
    snprintf(line, sizeof(line), "bus: %s", Multiblock_BusKindName(kind));
    HologramText(line, x, &y, HoloColor(120, 180, 255, 1.0f));
  }
}
