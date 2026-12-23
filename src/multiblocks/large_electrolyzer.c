#include "block.h"
#include "energy_tier.h"
#include "gui.h"
#include "machines.h"
#include "module_init.h"
#include "multiblock.h"
#include <stdint.h>

#define LARGE_ELECTROLYZER_RECIPE_ID "electrolyzer"

static MachineSlot largeElectrolyzerSlots[] = {
    MACHINE_SLOT_IN,
    MACHINE_SLOT_IN,
    MACHINE_SLOT_OUT,
    MACHINE_SLOT_END,
};

static const char *const largeElectrolyzerLayers[][3] = {
    {"CCC", "CCC", "CCC"},
    {"CCC", "C C", "CMC"},
    {"CCC", "CCC", "CCC"},
};

static const MbLegendEntry largeElectrolyzerLegend[] = {
    MB_MAP('C', .name = "Electrolyzer Casing"),
    MB_MAP('M', .name = "Large Electrolyzer", .controller = true),
};

static Multiblock largeElectrolyzerPatterns[1];
static MultiblockSet largeElectrolyzerSet = {largeElectrolyzerPatterns, 1};

static void LargeElectrolyzerTick(MachineContext *ctx) {
  Machine_ProcessRecipe(ctx, -1, NULL, 400);
}

static MachineDef largeElectrolyzerDef = {
    .id = "large_electrolyzer",
    .name = "Large Electrolyzer",
    .inputSlots = 2,
    .outputSlots = 1,
    .slotCount = 3,
    .slots = largeElectrolyzerSlots,
    .kind = MACHINE_KIND_EU_CONSUMER,
    .voltageTier = VOLT_LV,
    .multiblock = &largeElectrolyzerSet,
    .recipeId = LARGE_ELECTROLYZER_RECIPE_ID,
    .defaultTime = 400,
    .tickFn = LargeElectrolyzerTick,
    .onDraw = Gui_DrawMultiblockControllerInfo,
    .noRecipeOverlay = true,
};

static void LargeElectrolyzerInit(void) {
  if (!MB_FROM_LAYERS(largeElectrolyzerLayers, largeElectrolyzerLegend,
                      &largeElectrolyzerPatterns[0]))
    return;
  BlockDef b = {0};
  b.name = "Large Electrolyzer";
  b.casingBlock = "Electrolyzer Casing";
  b.overlayTex = "assets/block/machines/electrolyzer_overlay.png";
  b.solid = true;
  b.minTier = VOLT_LV;
  b.drop = "Large Electrolyzer";
  b.onInteract = MachineInteractDefault;
  Machine_RegisterBlock(&largeElectrolyzerDef, &b, NULL);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, LargeElectrolyzerInit);
