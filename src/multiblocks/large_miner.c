#include "block.h"
#include "energy_tier.h"
#include "gui.h"
#include "machines.h"
#include "module_init.h"
#include "multiblock.h"
#include <stdint.h>

#define LARGE_MINER_RADIUS 1
#define LARGE_MINER_DEPTH 4
#define LARGE_MINER_SPAN (LARGE_MINER_RADIUS * 2 + 1)
#define LARGE_MINER_AREA                                                       \
  (LARGE_MINER_SPAN * LARGE_MINER_SPAN * LARGE_MINER_DEPTH)
#define LARGE_MINER_CURSOR_KEY "large_miner_cursor"

static MachineSlot largeMinerSlots[] = {
    MACHINE_SLOT_OUT,
    MACHINE_SLOT_END,
};

static const char *const largeMinerLayers[][3] = {
    {"CCC", "CCC", "CCC"},
    {"CCC", "C C", "CMC"},
    {"CCC", "CCC", "CCC"},
};

static const MbLegendEntry largeMinerLegend[] = {
    MB_MAP('C', .name = "ULV Machine Casing"),
    MB_MAP('M', .name = "Large Miner", .controller = true),
};

static Multiblock largeMinerPatterns[1];
static MultiblockSet largeMinerSet = {largeMinerPatterns, 1};
static int largeMinerBottom;

static void LargeMinerTick(MachineContext *ctx) {
  if (ctx->state == NULL || ctx->world == NULL)
    return;
  int cursor = BlockState_GetInt(ctx->state, LARGE_MINER_CURSOR_KEY, 0);
  int found = -1;
  ItemId out = ITEM_NONE;
  for (int offset = 0; offset < LARGE_MINER_AREA && found < 0; offset++) {
    int index = (cursor + offset) % LARGE_MINER_AREA;
    int depth = index / (LARGE_MINER_SPAN * LARGE_MINER_SPAN);
    int spot = index % (LARGE_MINER_SPAN * LARGE_MINER_SPAN);
    int dx = spot % LARGE_MINER_SPAN - LARGE_MINER_RADIUS;
    int dz = spot / LARGE_MINER_SPAN - LARGE_MINER_RADIUS;
    BlockId here = (BlockId)World_GetBlock(
        ctx->world, ctx->x + dx, ctx->y + largeMinerBottom - 1 - depth,
        ctx->z + dz);
    if (Block_MinerGatherable(here, &out) != NULL)
      found = index;
  }
  if (found < 0 || out == ITEM_NONE) {
    MachineCtx_SetProgress(ctx, 0);
    return;
  }
  if (Machine_OutputSlot(ctx, 0, out) == NULL)
    return;
  VoltageTier tier = Machine_EffectiveTier(ctx);
  if (!Machine_TickPowered(ctx, 200, MACHINE_POWER_EU))
    return;
  int parallel = BlockState_GetInt(ctx->state, MACHINE_PARALLEL_KEY, 0);
  if (parallel < 1)
    parallel = 1;
  for (int mined = 0; mined < parallel; mined++) {
    found = -1;
    out = ITEM_NONE;
    for (int offset = 0; offset < LARGE_MINER_AREA && found < 0; offset++) {
      int index = (cursor + offset) % LARGE_MINER_AREA;
      int depth = index / (LARGE_MINER_SPAN * LARGE_MINER_SPAN);
      int spot = index % (LARGE_MINER_SPAN * LARGE_MINER_SPAN);
      int dx = spot % LARGE_MINER_SPAN - LARGE_MINER_RADIUS;
      int dz = spot / LARGE_MINER_SPAN - LARGE_MINER_RADIUS;
      BlockId here = (BlockId)World_GetBlock(
          ctx->world, ctx->x + dx, ctx->y + largeMinerBottom - 1 - depth,
          ctx->z + dz);
      if (Block_MinerGatherable(here, &out) != NULL)
        found = index;
    }
    if (found < 0 || out == ITEM_NONE || Machine_OutputSlot(ctx, 0, out) == NULL)
      break;
    Machine_ProduceItem(ctx, 0, out,
                        Machine_ApplyProvidence(ctx, 1u + (uint32_t)tier / 4u,
                                                MACHINE_PROV_OUTPUT));
    cursor = (found + 1) % LARGE_MINER_AREA;
  }
  BlockState_SetInt(ctx->state, LARGE_MINER_CURSOR_KEY, cursor);
}

static MachineDef largeMinerDef = {
    .id = "large_miner",
    .name = "Large Miner",
    .inputSlots = 0,
    .outputSlots = 1,
    .slotCount = 1,
    .slots = largeMinerSlots,
    .energyStorageCount = 1,
    .energyStorages[0].input = true,
    .kind = MACHINE_KIND_EU_CONSUMER,
    .voltageTier = VOLT_LV,
    .multiblock = &largeMinerSet,
    .defaultTime = 40,
    .tickFn = LargeMinerTick,
    .onDraw = Gui_DrawMultiblockControllerInfo,
    .noRecipeOverlay = true,
};

static void LargeMinerInit(void) {
  if (!MB_FROM_LAYERS(largeMinerLayers, largeMinerLegend,
                      &largeMinerPatterns[0]))
    return;

  largeMinerPatterns[0].parallelLimit = 8;
  largeMinerBottom = 0;
  for (int i = 0; i < largeMinerPatterns[0].cellCount; i++)
    if (largeMinerPatterns[0].cells[i].dy < largeMinerBottom)
      largeMinerBottom = largeMinerPatterns[0].cells[i].dy;
  BlockDef b = {0};
  b.name = "Large Miner";
  b.casingBlock = "ULV Machine Casing";
  b.overlayTex = "assets/block/machines/miner_overlay.png";
  b.solid = true;
  b.minTier = VOLT_LV;
  b.drop = "Large Miner";
  b.onInteract = MachineInteractDefault;
  Machine_RegisterBlock(&largeMinerDef, &b, NULL);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, LargeMinerInit);
