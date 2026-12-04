#include "items.h"
#include "fluids.h"
#include "world.h"
#include "game.h"
#include "gui.h"
#include "block.h"
#include "recipes.h"
#include <string.h>

static bool FluidContainerUse(Item *item, ItemStack *stack, struct GameState *game, int button, bool holding) {
  (void)holding;
  if (!item || !stack || !game || item->fluidCapacity == 0) return false;
  uint32_t cap = item->fluidCapacity;
  int bx=(int)game->targetBlock.x, by=(int)game->targetBlock.y, bz=(int)game->targetBlock.z;
  BlockId bid = (BlockId)World_GetBlock(&game->world, bx,by,bz);
  if (bid == BLOCK_AIR) return false;
  BlockType *bt = Block_GetType(bid);
  if (!bt) return false;
  int tankCount = bt->fluidPortCount > 0 ? bt->fluidPortCount : 0;
  if (tankCount <= 0 && bt->machine) {
    const MachineDef *m = Machine_Find(bt->machine);
    if (m && m->fluidTankCount > 0) tankCount = m->fluidTankCount;
  }
  if (tankCount <= 0) tankCount = BLOCK_FLUID_TANKS_MAX;

  if (button == ITEM_USE_RIGHT) {
    for (int t=0;t<tankCount;t++) {
      FluidStack fs={0,0}; uint32_t tcap=0;
      if (!World_BlockStateGetFluid(&game->world,bx,by,bz,t,&fs,&tcap)) continue;
      if (fs.id==FLUID_NONE || fs.amount==0) continue;
      if (stack->fluidId!=0 && stack->fluidId!=fs.id) continue;
      uint32_t space = cap - stack->fluidAmount;
      if (space==0) return true;
      uint32_t moved = World_BlockStateRemoveFluid(&game->world,bx,by,bz,t,fs.id, space);
      if (moved>0) { stack->fluidId = fs.id; stack->fluidAmount += moved; return true; }
    }
    return false;
  }
  if (button == ITEM_USE_LEFT) {
    if (stack->fluidId==0 || stack->fluidAmount==0) return false;
    for (int t=0;t<tankCount;t++) {
      uint32_t moved = World_BlockStateAddFluid(&game->world,bx,by,bz,t,stack->fluidId, stack->fluidAmount);
      if (moved>0) {
        stack->fluidAmount -= moved;
        if (stack->fluidAmount==0) stack->fluidId = 0;
        return true;
      }
    }
    return false;
  }
  return false;
}

void FluidContainer_AttachHandlers(void) {
  ItemId n = Item_Count();
  for (ItemId i=1;i<n;i++) {
    Item *it = Item_Get(i);
    if (!it) continue;
    if (it->fluidCapacity > 0 && it->onUse == NULL)
      it->onUse = FluidContainerUse;
  }
}
