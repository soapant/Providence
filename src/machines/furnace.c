#include "block.h"
#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define FURNACE_FUEL_SLOT 1
#define FURNACE_FUEL_TAG "fuel"

static void FurnaceTick(MachineContext *ctx) {
  Machine_ProcessRecipe(ctx, FURNACE_FUEL_SLOT, FURNACE_FUEL_TAG, TICK_HZ);
}

static void FurnaceInit(void) {
  static MachineSlot slots[] = {
      MACHINE_SLOT_IN,
      {.role = MACHINE_SLOT_AUX,
                             .acceptTag = FURNACE_FUEL_TAG},
      MACHINE_SLOT_OUT,
      MACHINE_SLOT_END,
};
  MachineDef m = {
      .id = "furnace",
      .name = "Furnace",
      .slots = slots,
      .defaultTime = TICK_HZ,
      .tickFn = FurnaceTick,
  };
  BlockDef b = {
      .name = "Furnace",
      .tex = BLOCK_TEX_TBF("assets/block/furnace_top.png",
                           "assets/block/furnace_side.png",
                           "assets/block/furnace_front.png"),
      .solid = true,
      .drop = "Furnace",
      .onInteract = MachineInteractDefault,
  };
  Machine_RegisterBlock(&m, &b, NULL);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, FurnaceInit);
