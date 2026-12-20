#include "items.h"
#include "block.h"
#include "game.h"
#include "module_init.h"
#include "deps/raymath.h"
#include "player.h"
#include "world.h"
#include <string.h>

#define WAND_NAME "Construction Stick"
#define WAND_ICON "assets/item/construction_wand.png"
#define WAND_LIMIT 4096

typedef struct {
  int x, y, z;
} WandCell;

static bool WandVisited(const WandCell *visited, int count, int x, int y,
                        int z) {
  for (int i = 0; i < count; i++)
    if (visited[i].x == x && visited[i].y == y && visited[i].z == z)
      return true;
  return false;
}

static int WandCountItem(GameState *game, ItemId id) {
  int total = 0;
  for (int i = 0; i < INV_SLOTS; i++) {
    if (game->mainInv[i].id != id)
      continue;
    total += (int)U128_ToU64(game->mainInv[i].count);
  }
  return total;
}

static int WandTakeItem(GameState *game, ItemId id, int amount) {
  int taken = 0;
  for (int i = 0; i < INV_SLOTS && taken < amount; i++) {
    ItemStack *sl = &game->mainInv[i];
    if (sl->id != id || sl->count == 0)
      continue;
    U128 want = (U128)(amount - taken);
    U128 take = sl->count < want ? sl->count : want;
    sl->count -= take;
    taken += (int)take;
    if (sl->count == 0)
      ItemStack_Clear(sl);
  }
  return taken;
}

static bool WandUse(Item *item, ItemStack *stack, GameState *game, int button,
                    bool holding) {
  (void)item;
  (void)stack;
  if (button != ITEM_USE_RIGHT || holding || game == NULL || !game->hasTarget)
    return false;
  int bx = (int)game->targetBlock.x;
  int by = (int)game->targetBlock.y;
  int bz = (int)game->targetBlock.z;
  int nx = (int)game->targetNormal.x;
  int ny = (int)game->targetNormal.y;
  int nz = (int)game->targetNormal.z;
  if (nx == 0 && ny == 0 && nz == 0)
    return false;
  BlockId target = (BlockId)World_GetBlock(&game->world, bx, by, bz);
  if (target == BLOCK_AIR)
    return false;
  ItemId blockItem = Item_ForBlock(target);
  if (blockItem == ITEM_NONE)
    return false;
  int available = WandCountItem(game, blockItem);
  if (available <= 0)
    return false;

  Vector3 fwd = Vector3Subtract(game->player.camera.target,
                                game->player.camera.position);
  fwd.y = 0.0f;
  int facing = (int)BlockFacing_FromForward(fwd);

  WandCell *visited = malloc(sizeof(WandCell) * WAND_LIMIT);
  WandCell *queue = malloc(sizeof(WandCell) * WAND_LIMIT);
  WandCell *planned = malloc(sizeof(WandCell) * WAND_LIMIT);
  if (visited == NULL || queue == NULL || planned == NULL) {
    free(visited);
    free(queue);
    free(planned);
    return false;
  }
  int visitedCount = 0, queueHead = 0, queueTail = 0, plannedCount = 0;
  queue[queueTail++] = (WandCell){bx + nx, by + ny, bz + nz};
  visited[visitedCount++] = queue[0];

  static const int dirs[6][3] = {{-1, 0, 0}, {1, 0, 0}, {0, -1, 0},
                                 {0, 1, 0},  {0, 0, -1}, {0, 0, 1}};
  while (queueHead < queueTail && plannedCount < WAND_LIMIT) {
    WandCell cell = queue[queueHead++];
    if (cell.y < WORLD_HEIGHT_BASE ||
        cell.y >= WORLD_HEIGHT_BASE + WORLD_HEIGHT)
      continue;
    BlockId support =
        (BlockId)World_GetBlock(&game->world, cell.x - nx, cell.y - ny,
                                cell.z - nz);
    if (support != target)
      continue;
    bool placeable = World_GetBlock(&game->world, cell.x, cell.y, cell.z) == 0 &&
                     !Player_BlockCollidesWithPlayer(&game->player, cell.x,
                                                     cell.y, cell.z);
    if (placeable)
      planned[plannedCount++] = cell;
    for (int d = 0; d < 6; d++) {
      int dx = dirs[d][0], dy = dirs[d][1], dz = dirs[d][2];
      if (dx * nx + dy * ny + dz * nz != 0)
        continue;
      int cx = cell.x + dx, cy = cell.y + dy, cz = cell.z + dz;
      if (visitedCount >= WAND_LIMIT ||
          WandVisited(visited, visitedCount, cx, cy, cz))
        continue;
      visited[visitedCount++] = (WandCell){cx, cy, cz};
      queue[queueTail++] = (WandCell){cx, cy, cz};
    }
  }

  int placeCount = plannedCount < available ? plannedCount : available;
  for (int i = 0; i < placeCount; i++) {
    World_SetBlock(&game->world, planned[i].x, planned[i].y, planned[i].z,
                   target);
    World_SetBlockFacing(&game->world, planned[i].x, planned[i].y,
                         planned[i].z, facing);
  }
  WandTakeItem(game, blockItem, placeCount);
  free(visited);
  free(queue);
  free(planned);
  return placeCount > 0;
}

static bool WandRule(const Item *item) {
  return item != NULL && item->name != NULL &&
         strcmp(item->name, WAND_NAME) == 0;
}

static void ConstructionWandInit(void) {
  ItemDef def = {0};
  def.name = WAND_NAME;
  def.displayName = WAND_NAME;
  def.icon = WAND_ICON;
  def.maxStack = 1;
  def.type = ITEM_TYPE_TOOL;
  def.tooltip = "Extends the face you point at";
  Item_Register(def);
  Item_RegisterUseRule(WandRule, WandUse);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, ConstructionWandInit);
