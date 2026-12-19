#include "items.h"
#include "fluids.h"
#include "world.h"
#include "game.h"
#include "gui.h"
#include "block.h"
#include "recipes.h"
#include "capability.h"
#include "module_init.h"
#include <string.h>

static bool FluidContainerUse(Item *item, ItemStack *stack,
                              struct GameState *game, int button,
                              bool holding) {
  (void)holding;
  if (!item || !stack || !game || item->fluidCapacity == 0)
    return false;
  uint32_t cap = item->fluidCapacity;
  int bx = (int)game->targetBlock.x, by = (int)game->targetBlock.y,
      bz = (int)game->targetBlock.z;
  BlockId bid = (BlockId)World_GetBlock(&game->world, bx, by, bz);
  if (bid == BLOCK_AIR)
    return false;
  BlockType *bt = Block_GetType(bid);
  if (!bt)
    return false;
  FluidCapability fc = {0};
  if (!World_GetFluidCapability(&game->world, bx, by, bz, &fc))
    return false;

  if (button == ITEM_USE_RIGHT) {
    for (int t = 0; t < FluidCap_TankCount(&fc); t++) {
      FluidStack fs = {0, 0};
      uint32_t tcap = 0;
      if (!FluidCap_Get(&fc, t, &fs, &tcap))
        continue;
      if (fs.id == FLUID_NONE || fs.amount == 0)
        continue;
      if (stack->fluid.id != 0 && stack->fluid.id != fs.id)
        continue;
      uint32_t space = cap - stack->fluid.amount;
      if (space == 0)
        return true;
      uint32_t moved = FluidCap_Remove(&fc, t, fs.id, space);
      if (moved > 0) {
        stack->fluid.id = fs.id;
        stack->fluid.amount += moved;
        return true;
      }
    }
    return false;
  }
  if (button == ITEM_USE_LEFT) {
    if (stack->fluid.id == 0 || stack->fluid.amount == 0)
      return false;
    for (int t = 0; t < FluidCap_TankCount(&fc); t++) {
      uint32_t moved =
          FluidCap_Add(&fc, t, stack->fluid.id, stack->fluid.amount);
      if (moved > 0) {
        stack->fluid.amount -= moved;
        if (stack->fluid.amount == 0)
          stack->fluid.id = 0;
        return true;
      }
    }
    return false;
  }
  return false;
}

static bool FluidContainerUseRule(const Item *item) {
  return item != NULL && item->fluidCapacity > 0;
}

static void FluidCellInit(void) {
  Item_RegisterUseRule(FluidContainerUseRule, FluidContainerUse);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, FluidCellInit);