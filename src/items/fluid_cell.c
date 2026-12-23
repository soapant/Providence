#include "items.h"
#include "fluids.h"
#include "world.h"
#include "game.h"
#include "gui.h"
#include "recipes.h"
#include "capability.h"
#include "module_init.h"
#include <string.h>

static uint64_t CellSlotRoom(const ItemStack *slot, ItemId id,
                             FluidStack fluid, uint64_t want) {
  if (want == 0)
    return 0;
  uint64_t max = (uint64_t)ItemStack_Max(id);
  if (slot->count == 0)
    return want < max ? want : max;
  if (slot->id != id || slot->fluid.id != fluid.id)
    return 0;
  if (fluid.id != FLUID_NONE && slot->fluid.amount != fluid.amount)
    return 0;
  uint64_t space = slot->count < max ? max - slot->count : 0;
  return want < space ? want : space;
}

static void CellMergeInto(ItemStack *slot, ItemId id, uint64_t count,
                          FluidStack fluid) {
  ItemStack add = {id, (U128)count, fluid};
  ItemStack_MergeStack(slot, &add, U128_MAX);
}

uint64_t FluidCap_MoveCellStack(const FluidCapability *cap, int tank,
                                ItemStack *cells, ItemStack *out) {
  if (cap == NULL || cells == NULL || out == NULL || cells->count == 0)
    return 0;
  Item *cellItem = Item_Get(cells->id);
  if (cellItem == NULL || cellItem->fluidCapacity == 0)
    return 0;
  ItemId id = cells->id;
  FluidStack stored = {FLUID_NONE, 0};
  uint32_t storedCap = 0;
  if (!FluidCap_Get(cap, tank, &stored, &storedCap))
    return 0;
  uint64_t total = 0;
  if (cells->fluid.id != FLUID_NONE && cells->fluid.amount > 0) {
    if (stored.id != FLUID_NONE && stored.id != cells->fluid.id)
      return 0;
    uint32_t space = stored.amount < storedCap ? storedCap - stored.amount : 0;
    uint32_t perCell = cells->fluid.amount;
    uint64_t count = U128_ToU64(cells->count);
    uint64_t full = perCell > 0 ? space / perCell : 0;
    if (full > count)
      full = count;
    uint64_t room =
        CellSlotRoom(out, id, (FluidStack){FLUID_NONE, 0}, full);
    if (room > 0) {
      uint32_t moved =
          FluidCap_Add(cap, tank, cells->fluid.id, (uint32_t)(room * perCell));
      total += moved;
      cells->count -= (U128)room;
      if (cells->count == 0)
        ItemStack_Clear(cells);
      CellMergeInto(out, id, room, (FluidStack){FLUID_NONE, 0});
    }
    FluidCap_Get(cap, tank, &stored, &storedCap);
    if (cells->count == 1 && cells->fluid.amount > 0) {
      uint32_t space2 =
          stored.amount < storedCap ? storedCap - stored.amount : 0;
      uint32_t partial =
          cells->fluid.amount < space2 ? cells->fluid.amount : space2;
      if (partial > 0 &&
          CellSlotRoom(out, id, (FluidStack){FLUID_NONE, 0}, 1) > 0) {
        uint32_t moved = FluidCap_Add(cap, tank, cells->fluid.id, partial);
        total += moved;
        cells->fluid.amount -= moved;
        if (cells->fluid.amount == 0) {
          ItemStack_Clear(cells);
          CellMergeInto(out, id, 1, (FluidStack){FLUID_NONE, 0});
        }
      }
    }
  } else if (stored.id != FLUID_NONE && stored.amount > 0) {
    uint32_t perCell = cellItem->fluidCapacity;
    uint64_t count = U128_ToU64(cells->count);
    uint64_t full = perCell > 0 ? stored.amount / perCell : 0;
    if (full > count)
      full = count;
    uint64_t room =
        CellSlotRoom(out, id, (FluidStack){stored.id, perCell}, full);
    if (room > 0) {
      uint32_t moved = FluidCap_Remove(cap, tank, stored.id,
                                       (uint32_t)(room * perCell));
      total += moved;
      cells->count -= (U128)room;
      if (cells->count == 0)
        ItemStack_Clear(cells);
      CellMergeInto(out, id, room,
                    (FluidStack){stored.id, perCell});
    }
    FluidCap_Get(cap, tank, &stored, &storedCap);
    if (cells->count == 1 && stored.id != FLUID_NONE && stored.amount > 0) {
      uint32_t partial = stored.amount < perCell ? stored.amount : perCell;
      if (partial > 0 &&
          CellSlotRoom(out, id, (FluidStack){stored.id, partial}, 1) >
              0) {
        uint32_t moved = FluidCap_Remove(cap, tank, stored.id, partial);
        total += moved;
        ItemStack_Clear(cells);
        CellMergeInto(out, id, 1,
                      (FluidStack){stored.id, moved});
      }
    }
  }
  return total;
}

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