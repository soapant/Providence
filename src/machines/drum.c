#include "block.h"
#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"

#define DRUM_CAPACITY 8000u

static void DrumInit(void) {
  MachineDef m = {
      .id = "drum",
      .name = "Drum",
      .fluidTanks = {{.capacity = DRUM_CAPACITY,
                      .input = true,
                      .output = true}},
  };
  BlockDef b = {
      .name = "Drum",
      .tex = BLOCK_TEX_TBS("assets/block/drum_top.png",
                           "assets/block/drum_bottom.png",
                           "assets/block/drum_side.png"),
      .solid = true,
      .transparent = true,
      .drop = "Drum",
      .onInteract = MachineInteractDefault,
  };
  b.fluidPortCount = 1;
  b.fluidPorts[0] = (BlockFluidPort){
      .tank = 0, .capacity = DRUM_CAPACITY, .canFill = true, .canDrain = true};
  Machine_RegisterBlock(&m, &b, NULL);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, DrumInit);
