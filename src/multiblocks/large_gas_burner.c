#include "block.h"
#include "energy_tier.h"
#include "gui.h"
#include "machines.h"
#include "module_init.h"
#include "multiblock.h"
#include <stdint.h>

static const char *const largeGasBurnerLayers[][3] = {
    {"CCC", "CCC", "CCC"},
    {"CCC", "C C", "CMC"},
    {"CCC", "CCC", "CCC"},
};

static const MbLegendEntry largeGasBurnerLegend[] = {
    MB_MAP('C', .name = "Solid Steel Machine Casing"),
    MB_MAP('M', .name = "Large Gas Burner", .controller = true),
};

static Multiblock largeGasBurnerPatterns[1];
static MultiblockSet largeGasBurnerSet = {largeGasBurnerPatterns, 1};

static void LargeGasBurnerTick(MachineContext *ctx) {
  if (ctx == NULL)
    return;
  uint64_t eu = VoltageTier_EuPerTick(Machine_EffectiveTier(ctx));
  if (eu == 0)
    return;
  Machine_BurnFluidEu(ctx, 0, U128_FromU64(eu));
}

static MachineDef largeGasBurnerDef = {
    .id = "large_gas_burner",
    .name = "Large Gas Burner",
    .fluidTankCount = 1,
    .fluidTanks = {{.capacity = 16000, .input = true}},
    .energyStorageCount = 1,
    .energyStorages[0].output = true,
    .kind = MACHINE_KIND_EU_PRODUCER,
    .voltageTier = VOLT_LV,
    .multiblock = &largeGasBurnerSet,
    .tickFn = LargeGasBurnerTick,
    .onDraw = Gui_DrawMultiblockControllerInfo,
    .noRecipeOverlay = true,
};

static void LargeGasBurnerInit(void) {
  if (!MB_FROM_LAYERS(largeGasBurnerLayers, largeGasBurnerLegend,
                      &largeGasBurnerPatterns[0]))
    return;
  BlockDef b = {0};
  b.name = "Large Gas Burner";
  b.casingBlock = "Solid Steel Machine Casing";
  b.overlayTex = "assets/block/machines/gas_collector_overlay.png";
  b.solid = true;
  b.minTier = VOLT_LV;
  b.drop = "Large Gas Burner";
  b.onInteract = MachineInteractDefault;
  Machine_RegisterBlock(&largeGasBurnerDef, &b, NULL);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, LargeGasBurnerInit);
