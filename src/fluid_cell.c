#include "items.h"
#include "fluids.h"
#include "world.h"
#include "game.h"
#include "gui.h"
#include "block.h"
#include "recipes.h"
#include <string.h>

#define FLUID_CELL_CAP 1000u

static bool FluidCellUse(Item *item, ItemStack *stack, struct GameState *game, int button, bool holding) {
  (void)item; (void)holding;
  if (!stack || !game) return false;
  uint32_t cap = item && item->fluidCapacity > 0 ? item->fluidCapacity : FLUID_CELL_CAP;
  if (button == ITEM_USE_RIGHT) {
    /* fill from targeted machine/block fluid storage */
    int bx=(int)game->targetBlock.x, by=(int)game->targetBlock.y, bz=(int)game->targetBlock.z;
    BlockId bid = (BlockId)World_GetBlock(&game->world, bx,by,bz);
    if (bid == BLOCK_AIR) return false;
    BlockType *bt = Block_GetType(bid);
    if (!bt) return false;
    int tankCount = bt->fluidPortCount > 0 ? bt->fluidPortCount : 0;
    /* also allow machines with fluidTanks even if block ports not set */
    if (tankCount <= 0 && bt->machine) {
      const MachineDef *m = Machine_Find(bt->machine);
      if (m) tankCount = m->fluidTankCount;
    }
    if (tankCount <= 0) tankCount = 4; /* generic fallback: probe tanks */
    for (int t=0;t<tankCount;t++) {
      FluidStack fs={0,0}; uint32_t tcap=0;
      if (!World_BlockStateGetFluid(&game->world,bx,by,bz,t,&fs,&tcap)) continue;
      if (fs.id==FLUID_NONE || fs.amount==0) continue;
      if (stack->fluidId!=0 && stack->fluidId!=fs.id) continue;
      uint32_t space = cap - stack->fluidAmount;
      if (space==0) return true;
      uint32_t moved = World_BlockStateRemoveFluid(&game->world,bx,by,bz,t,fs.id, space);
      if (moved>0) {
        stack->fluidId = fs.id;
        stack->fluidAmount += moved;
        return true;
      }
    }
    return false;
  }
  if (button == ITEM_USE_LEFT) {
    if (stack->fluidId==0 || stack->fluidAmount==0) return false;
    int bx=(int)game->targetBlock.x, by=(int)game->targetBlock.y, bz=(int)game->targetBlock.z;
    BlockId bid = (BlockId)World_GetBlock(&game->world, bx,by,bz);
    if (bid == BLOCK_AIR) return false;
    BlockType *bt = Block_GetType(bid);
    if (!bt) return false;
    int tankCount = bt->fluidPortCount > 0 ? bt->fluidPortCount : 0;
    if (tankCount <= 0 && bt->machine) {
      const MachineDef *m = Machine_Find(bt->machine);
      if (m) tankCount = m->fluidTankCount;
    }
    if (tankCount <= 0) tankCount = 4;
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

void FluidCell_RegisterItem(void) {
  Item_Register((ItemDef){
    .name="Fluid Cell",
    .displayName="Fluid Cell",
    .icon="assets/item/fluid_cell.png",
    .overlayIcon="assets/item/fluid_cell_overlay.png",
    .maxStack=1,
    .type=ITEM_TYPE_MATERIAL,
    .onUse=FluidCellUse,
    .tags="fluid_container",
    .tooltip="Holds fluids",
    .fluidCapacity=FLUID_CELL_CAP,
  });
}
