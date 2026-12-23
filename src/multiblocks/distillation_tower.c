#include "block.h"
#include "energy_tier.h"
#include "gui.h"
#include "machines.h"
#include "module_init.h"
#include "multiblock.h"
#include <stdint.h>

#define DISTILLATION_TOWER_RECIPE_ID "distillation_column"

static MachineSlot distillationTowerSlots[] = {
    MACHINE_SLOT_IN,  MACHINE_SLOT_IN,  MACHINE_SLOT_OUT,
    MACHINE_SLOT_OUT, MACHINE_SLOT_END,
};

static const char *const distillationTowerLayers[][3] = {
    {"CCC", "CCC", "CCC"},
    {"CCC", "C C", "CMC"},
    {"CCC", "CCC", "CCC"},
};

static const MbLegendEntry distillationTowerLegend[] = {
    MB_MAP('C', .name = "Chemically Inert Casing"),
    MB_MAP('M', .name = "Distillation Tower", .controller = true),
};

static Multiblock distillationTowerPatterns[1];
static MultiblockSet distillationTowerSet = {distillationTowerPatterns, 1};

static void DistillationTowerTick(MachineContext *ctx) {
  Machine_ProcessRecipe(ctx, -1, NULL, 400);
}

static MachineDef distillationTowerDef = {
    .id = "distillation_tower",
    .name = "Distillation Tower",
    .inputSlots = 2,
    .outputSlots = 2,
    .slotCount = 4,
    .slots = distillationTowerSlots,
    .kind = MACHINE_KIND_EU_CONSUMER,
    .voltageTier = VOLT_LV,
    .multiblock = &distillationTowerSet,
    .recipeId = DISTILLATION_TOWER_RECIPE_ID,
    .defaultTime = 400,
    .tickFn = DistillationTowerTick,
    .onDraw = Gui_DrawMultiblockControllerInfo,
    .noRecipeOverlay = true,
};

static void DistillationTowerInit(void) {
  if (!MB_FROM_LAYERS(distillationTowerLayers, distillationTowerLegend,
                      &distillationTowerPatterns[0]))
    return;
  BlockDef b = {0};
  b.name = "Distillation Tower";
  b.casingBlock = "Solid Steel Machine Casing";
  b.overlayTex = "assets/block/machines/distillery_overlay.png";
  b.solid = true;
  b.minTier = VOLT_LV;
  b.drop = "Distillation Tower";
  b.onInteract = MachineInteractDefault;
  Machine_RegisterBlock(&distillationTowerDef, &b, NULL);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, DistillationTowerInit);
