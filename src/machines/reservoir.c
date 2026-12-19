#include "block.h"
#include "capability.h"
#include "fluids.h"
#include "machines.h"
#include "module_init.h"
#include "energy_tier.h"
#include "world.h"
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#define RESERVOIR_CAPACITY 64000u
#define RESERVOIR_PUSH_PER_TICK 50u

static void ReservoirTick(World *world, int x, int y, int z, BlockId id,
                          uint64_t tickTime) {
  (void)id;
  (void)tickTime;
  if (world == NULL)
    return;
  FluidId water = Fluid_FromName("Water");
  if (water == FLUID_NONE)
    return;
  FluidCapability cap = {0};
  if (!World_GetFluidCapability(world, x, y, z, &cap))
    return;
  FluidCap_Add(&cap, 0, water, RESERVOIR_PUSH_PER_TICK);
  FluidCap_PushToNeighbors(&cap, 0, UINT32_MAX);
}

static void ReservoirInit(void) {
  MachineDef m = {0};
  snprintf(m.id, sizeof(m.id), "water_reservoir");
  snprintf(m.name, sizeof(m.name), "Water Reservoir");
  m.kind = MACHINE_KIND_PRIMITIVE;
  m.voltageTier = (uint8_t)VOLT_ULV;
  m.fluidTankCount = 1;
  m.fluidTanks[0].capacity = RESERVOIR_CAPACITY;
  m.fluidTanks[0].output = true;
  m.defaultTime = 1;

  BlockDef b = {0};
  b.name = "Water Reservoir";
  for (int f = 0; f < 6; f++)
    b.tex[f] = "assets/block/reservoir.png";
  b.solid = true;
  b.hardness = 2.0f;
  b.tooltip = "Infinite Water Source";
  b.tick = ReservoirTick;
  b.tickInterval = 1;
  b.tickOnPlace = true;
  b.machine = m.id;
  b.onInteract = MachineInteractDefault;
  Machine_RegisterBlock(&m, &b, NULL);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, ReservoirInit);
