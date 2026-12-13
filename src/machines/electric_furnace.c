#include "block.h"
#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define EF_IN_SLOT 0
#define EF_OUT_SLOT 1
#define EF_SLOT_COUNT 2

static void ElectricFurnaceTick(MachineContext *ctx) {
  Machine_ProcessRecipe(ctx, -1, NULL, 220);
}

static void ElectricFurnaceInit(void) {
  static MachineSlot slots[] = {
      [EF_IN_SLOT] = {.role = MACHINE_SLOT_INPUT},
      [EF_OUT_SLOT] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
  };
  MachineDef m = {
      .id = "electric_furnace",
      .name = "Electric Furnace",
      .inputSlots = 1,
      .outputSlots = 1,
      .slotCount = 2,
      .slots = slots,
      .kind = MACHINE_KIND_EU_CONSUMER,
      .voltageTier = VOLT_ULV,
      .energyStorageCount = 1,
      .energyStorages = {{.input = true}},
      .tickFn = ElectricFurnaceTick,
  };
  BlockDef b = {
      .name = "Electric Furnace",
      .tex = BLOCK_TEX_TBF("assets/block/furnace_top.png",
                           "assets/block/furnace_side.png",
                           "assets/block/furnace_front.png"),
      .solid = true,
      .drop = "Electric Furnace",
      .onInteract = MachineInteractDefault,
  };
  Machine_RegisterBlock(&m, &b, NULL);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, ElectricFurnaceInit);
