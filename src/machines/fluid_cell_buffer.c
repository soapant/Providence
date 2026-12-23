#include "block.h"
#include "capability.h"
#include "energy_tier.h"
#include "items.h"
#include "machines.h"
#include "module_init.h"
#include "world.h"
#include <stdint.h>

#define FLUID_CELL_BUFFER_CAPACITY 64000u

static void FluidCellBufferTick(MachineContext *ctx) {
  if (ctx == NULL || ctx->world == NULL || ctx->state == NULL)
    return;
  ItemStack *in = MachineCtx_Slot(ctx, 0);
  ItemStack *out = MachineCtx_Slot(ctx, 1);
  if (in == NULL || out == NULL)
    return;
  FluidCapability cap = {0};
  if (!World_GetFluidCapability(ctx->world, ctx->x, ctx->y, ctx->z, &cap))
    return;
  FluidCap_MoveCellStack(&cap, 0, in, out);
  FluidCap_PushToNeighbors(&cap, 0, UINT32_MAX);
}

static void FluidCellBufferInit(void) {
  static MachineSlot slots[] = {
      MACHINE_SLOT_IN,
      MACHINE_SLOT_OUT,
      MACHINE_SLOT_END,
  };
  slots[0].acceptTag = "fluid_container";
  slots[1].takeOnly = true;
  MachineDef m = {
      .id = "fluid_cell_buffer",
      .name = "Fluid Cell Buffer",
      .slots = slots,
      .fluidTankCount = 1,
      .fluidTanks = {{.capacity = FLUID_CELL_BUFFER_CAPACITY, .output = true}},
      .tickFn = FluidCellBufferTick,
  };
  BlockDef b = {
      .name = "Fluid Cell Buffer",
      .casingBlock = "Drum",
      .overlayTex = "assets/block/machines/fluid_solidifier_overlay.png",
      .solid = true,
      .drop = "Fluid Cell Buffer",
      .onInteract = MachineInteractDefault,
  };
  Machine_RegisterBlock(&m, &b, NULL);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, FluidCellBufferInit);
