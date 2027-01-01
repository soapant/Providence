#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include "recipe_info.h"
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

static void GasBurnerTick(MachineContext *ctx) {
  if (ctx == NULL)
    return;
  uint64_t eu = VoltageTier_EuPerTick(Machine_EffectiveTier(ctx));
  if (eu == 0)
    return;
  U128 scaledEu = Machine_ParallelScaleEu(ctx, (U128)eu);
  Machine_BurnFluidEu(ctx, 0, scaledEu);
}

static bool GasBurnerInfo(GameState *game, ItemId item, FluidId fluid, int mode,
                          RecipeInfoPage *out) {
  (void)game;
  (void)item;
  if (mode != 1 || fluid == FLUID_NONE)
    return false;
  Fluid *f = Fluid_Get(fluid);
  if (f == NULL || f->fuelValue == 0)
    return false;
  snprintf(out->title, sizeof(out->title), "%s",
           f->displayName ? f->displayName : f->name);
  snprintf(out->header, sizeof(out->header), "Gas Burner");
  out->iconItem = Item_FromName("LV Gas Burner");
  RecipeInfo_Line(out, "Fuel value: %u EU/B", (unsigned)f->fuelValue);
  RecipeInfo_Line(out, "Burns in: Gas Burner (LV..MAX)");
  RecipeInfo_Line(out, "Output: one amp of the burner's tier");
  uint64_t euLv = VoltageTier_EuPerTick(VOLT_LV);
  if (euLv > 0)
    RecipeInfo_Line(out, "LV: %llu ticks per bucket",
                    (unsigned long long)((uint64_t)f->fuelValue / euLv));
  return true;
}

static void GasBurnerInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Gas Burner",
      .overlayTex = "assets/block/machines/gas_burner_overlay.png",
      .minTier = VOLT_LV,
      .fluidTanks = {{.input = true}},
      .tickFn = GasBurnerTick,
      .energyOutput = true,
      .multiblockCasing = "Heated Casing",
      .perfectOverclock = true,
  };
  Machine_RegisterSimple(&def);
  RecipeInfo_Register(GasBurnerInfo);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, GasBurnerInit);
