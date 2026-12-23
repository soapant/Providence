#include "block.h"
#include "energy_tier.h"
#include "gas_gen.h"
#include "gui.h"
#include "machines.h"
#include "module_init.h"
#include "multiblock.h"
#include "stats.h"
#include "world_internal.h"
#include <stdint.h>

#define LARGE_GAS_COLLECTOR_RECIPE_ID "gas_collector"

static MachineSlot largeGasCollectorSlots[] = {
    MACHINE_SLOT_END,
};

static const char *const largeGasCollectorLayers[][3] = {
    {"CCC", "CCC", "CCC"},
    {"CCC", "C C", "CMC"},
    {"CCC", "CCC", "CCC"},
};

static const MbLegendEntry largeGasCollectorLegend[] = {
    MB_MAP('C', .name = "Chemically Inert Casing"),
    MB_MAP('M', .name = "Large Gas Collector", .controller = true),
};

static Multiblock largeGasCollectorPatterns[1];
static MultiblockSet largeGasCollectorSet = {largeGasCollectorPatterns, 1};

static void LargeGasCollectorTick(MachineContext *ctx) {
  if (ctx == NULL || ctx->state == NULL || ctx->world == NULL)
    return;
  GasNodeInfo node;
  if (!GasGen_NodeAt(ctx->world->seed, ChunkCoord(ctx->x),
                     ChunkCoord(ctx->z), &node)) {
    MachineCtx_SetProgress(ctx, 0);
    return;
  }
  uint32_t space = Multiblock_FluidSpace(ctx->world, ctx->x, ctx->y, ctx->z,
                                        ctx->state);
  if (space == 0)
    return;
  VoltageTier tier = Machine_EffectiveTier(ctx);
  if (!Machine_PayEu(ctx, U128_FromU64(VoltageTier_EuPerTick(tier))))
    return;
  uint32_t cycle = ctx->def->defaultTime > 0 ? ctx->def->defaultTime : 200;
  int progress = MachineCtx_GetProgress(ctx) + 1;
  if (progress < (int)cycle) {
    MachineCtx_SetProgress(ctx, progress);
    return;
  }
  uint32_t amount = 100u * (uint32_t)(tier + 1) * (uint32_t)node.richness;
  if (amount > space)
    amount = space;
  if (amount > 0) {
    uint32_t added = Multiblock_AddFluid(ctx->world, ctx->x, ctx->y, ctx->z,
                                        ctx->state, node.fluid, amount);
    if (added > 0) {
      Stats_RecordFluidProduced(node.fluid, added);
      Stats_NoteMachine(STATS_KIND_FLUID, node.fluid,
                        Machine_FindIndex(ctx->def->id), ctx->x, ctx->y, ctx->z,
                        false);
    }
  }
  MachineCtx_SetProgress(ctx, 0);
}

static MachineDef largeGasCollectorDef = {
    .id = "large_gas_collector",
    .name = "Large Gas Collector",
    .slots = largeGasCollectorSlots,
    .kind = MACHINE_KIND_EU_CONSUMER,
    .voltageTier = VOLT_LV,
    .multiblock = &largeGasCollectorSet,
    .recipeId = LARGE_GAS_COLLECTOR_RECIPE_ID,
    .defaultTime = 200,
    .tickFn = LargeGasCollectorTick,
    .onDraw = Gui_DrawMultiblockControllerInfo,
    .noRecipeOverlay = true,
};

static void LargeGasCollectorInit(void) {
  if (!MB_FROM_LAYERS(largeGasCollectorLayers, largeGasCollectorLegend,
                      &largeGasCollectorPatterns[0]))
    return;
  BlockDef b = {0};
  b.name = "Large Gas Collector";
  b.casingBlock = "Chemically Inert Casing";
  b.overlayTex = "assets/block/machines/gas_collector_overlay.png";
  b.solid = true;
  b.minTier = VOLT_LV;
  b.drop = "Large Gas Collector";
  b.onInteract = MachineInteractDefault;
  Machine_RegisterBlock(&largeGasCollectorDef, &b, NULL);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, LargeGasCollectorInit);
