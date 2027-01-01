#include "block.h"
#include "capability.h"
#include "energy_tier.h"
#include "items.h"
#include "machines.h"
#include "module_init.h"
#include "world.h"
#include <stdint.h>

#define FLUID_CELL_BUFFER_CAPACITY 64000u

static void PushTankToNeighbors(MachineContext *ctx, BlockFluidTank *tank) {
  if (ctx == NULL || ctx->world == NULL || tank == NULL || tank->amount == 0 ||
      tank->id == FLUID_NONE)
    return;
  for (BlockDir dir = BLOCK_DIR_NEG_Y; dir < BLOCK_DIR_COUNT; dir++) {
    int dx, dy, dz;
    BlockDir_Delta(dir, &dx, &dy, &dz);
    FluidCapability nb = {0};
    if (!World_GetFluidCapability(ctx->world, ctx->x + dx, ctx->y + dy,
                                  ctx->z + dz, &nb))
      continue;
    for (int t = 0; t < nb.tankCount && tank->amount > 0; t++) {
      if (!FluidCap_TankAllowsSide(&nb, t, BlockDir_Opposite(dir)))
        continue;
      uint32_t moved = FluidCap_Add(&nb, t, tank->id, tank->amount);
      tank->amount -= moved;
      if (tank->amount == 0)
        tank->id = FLUID_NONE;
    }
  }
}

static void FluidCellBufferTick(MachineContext *ctx) {
  if (ctx == NULL || ctx->world == NULL || ctx->state == NULL ||
      ctx->state->fluidCount <= 0)
    return;
  ItemStack *in = MachineCtx_Slot(ctx, 0);
  ItemStack *out = MachineCtx_Slot(ctx, 1);
  if (in == NULL || out == NULL)
    return;
  BlockFluidTank *tank = &ctx->state->fluids[0];
  FluidCell_MoveStack(tank, in, out);
  PushTankToNeighbors(ctx, tank);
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
      .overlayTex = "assets/block/machines/fluid_cell_buffer_overlay.png",
      .solid = true,
      .drop = "Fluid Cell Buffer",
      .onInteract = MachineInteractDefault,
  };
  Machine_RegisterBlock(&m, &b, NULL);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, FluidCellBufferInit);
