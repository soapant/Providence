#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

static void GasBurnerTick(MachineContext *ctx) {
  if (ctx == NULL)
    return;
  uint64_t eu = VoltageTier_EuPerTick(Machine_EffectiveTier(ctx));
  if (eu == 0)
    return;
  Machine_BurnFluidEu(ctx, 0, (U128)eu);
}

static void GasBurnerInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Gas Burner",
      .overlayTex = "assets/block/machines/gas_collector_overlay.png",
      .minTier = VOLT_LV,
      .fluidTanks = {{.input = true}},
      .tickFn = GasBurnerTick,
      .energyOutput = true,
  };
  Machine_RegisterSimple(&def);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, GasBurnerInit);
