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
  GameState *game;
  BlockId block;
  int facing;
  int budget;
  int placed;
} WandFill;

static bool WandPlace(void *user, int x, int y, int z) {
  WandFill *fill = user;
  if (fill->budget <= 0)
    return false;
  if (World_GetBlock(&fill->game->world, x, y, z) != BLOCK_AIR ||
      Player_BlockCollidesWithPlayer(&fill->game->player, x, y, z))
    return true;
  World_SetBlock(&fill->game->world, x, y, z, fill->block);
  World_SetBlockFacing(&fill->game->world, x, y, z, fill->facing);
  fill->budget--;
  fill->placed++;
  return fill->budget > 0;
}

static bool WandUse(Item *item, ItemStack *stack, GameState *game, int button,
                    bool holding) {
  (void)item;
  (void)stack;
  if (button != ITEM_USE_RIGHT || holding || game == NULL || !game->hasTarget)
    return false;
  Vector3 normal = game->targetNormal;
  if (normal.x == 0.0f && normal.y == 0.0f && normal.z == 0.0f)
    return false;
  int bx = (int)game->targetBlock.x;
  int by = (int)game->targetBlock.y;
  int bz = (int)game->targetBlock.z;
  BlockId block = (BlockId)World_GetBlock(&game->world, bx, by, bz);
  if (block == BLOCK_AIR)
    return false;
  ItemId blockItem = Item_ForBlock(block);
  if (blockItem == ITEM_NONE)
    return false;
  U128 available = Inv_Count(game->mainInv, INV_SLOTS, blockItem);
  if (available == 0)
    return false;
  if (available > (U128)WAND_LIMIT)
    available = (U128)WAND_LIMIT;
  Vector3 fwd = Vector3Subtract(game->player.camera.target,
                                game->player.camera.position);
  fwd.y = 0.0f;
  WandFill fill = {
      .game = game,
      .block = block,
      .facing = (int)BlockFacing_FromForward(fwd),
      .budget = (int)U128_ToU64(available),
  };
  World_ForEachFacePlane(&game->world, bx + (int)normal.x, by + (int)normal.y,
                         bz + (int)normal.z, BlockDir_FromNormal(normal), block,
                         WAND_LIMIT, WandPlace, &fill);
  if (fill.placed > 0)
    Inv_Take(game->mainInv, INV_SLOTS, blockItem, (U128)fill.placed);
  return fill.placed > 0;
}

static void ConstructionWandInit(void) {
  Item_Register((ItemDef){
      .name = WAND_NAME,
      .icon = WAND_ICON,
      .maxStack = 1,
      .type = ITEM_TYPE_TOOL,
  });
  Item_RegisterUseRuleNamed(WAND_NAME, WandUse);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, ConstructionWandInit);
