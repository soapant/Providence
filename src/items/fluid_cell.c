#include "items.h"
#include "fluids.h"
#include "world.h"
#include "game.h"
#include "gui.h"
#include "recipes.h"
#include "capability.h"
#include "module_init.h"
#include <string.h>

static bool FluidContainerUse(Item *item, ItemStack *stack,
                              struct GameState *game, int button,
                              bool holding) {
  (void)holding;
  if (!item || !stack || !game || item->fluidCapacity == 0 || !game->hasTarget)
    return false;
  int bx = (int)game->targetBlock.x, by = (int)game->targetBlock.y,
      bz = (int)game->targetBlock.z;
  if (World_GetBlock(&game->world, bx, by, bz) == BLOCK_AIR)
    return false;
  FluidCapability fc = {0};
  if (!World_GetFluidCapability(&game->world, bx, by, bz, &fc))
    return false;
  int tanks = FluidCap_TankCount(&fc);
  if (button == ITEM_USE_RIGHT) {
    for (int t = 0; t < tanks; t++)
      if (FluidCap_DrainInto(&fc, t, &stack->fluid, item->fluidCapacity,
                             UINT32_MAX) > 0)
        return true;
    return false;
  }
  if (button == ITEM_USE_LEFT) {
    for (int t = 0; t < tanks; t++)
      if (FluidCap_FillFrom(&fc, t, &stack->fluid, UINT32_MAX) > 0)
        return true;
    return false;
  }
  return false;
}

static void FluidCellInit(void) {
  Item_RegisterUseRuleFluid(FluidContainerUse);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, FluidCellInit);