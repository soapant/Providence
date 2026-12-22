#include "block.h"
#include "energy_tier.h"
#include "gui.h"
#include "machines.h"
#include "module_init.h"
#include "multiblock.h"
#include <stdint.h>

#define LCR_RECIPE_ID "chemical_reactor"

static MachineSlot lcrSlots[] = {
    MACHINE_SLOT_IN,  MACHINE_SLOT_IN,  MACHINE_SLOT_OUT,
    MACHINE_SLOT_OUT, MACHINE_SLOT_END,
};

static const char *const lcrLayers[][3] = {
    {"CCC", "CCC", "CCC"},
    {"CCC", "C C", "CMC"},
    {"CCC", "CCC", "CCC"},
};

static const MbLegendEntry lcrLegend[] = {
    MB_MAP('C', .name = "Chemical Casing"),
    MB_MAP('M', .name = "Large Chemical Reactor", .controller = true),
};

static Multiblock lcrPatterns[1];
static MultiblockSet lcrSet = {lcrPatterns, 1};

static void LcrControllerGuiSlots(GuiScreen *scr, GuiLayout *l,
                                  struct GameState *game, const MachineDef *m,
                                  ItemStack *previewSlots, bool bound) {
  (void)scr;
  (void)l;
  (void)game;
  (void)m;
  (void)previewSlots;
  (void)bound;
}

static void LargeChemicalReactorTick(MachineContext *ctx) {
  uint32_t time = ctx->def != NULL && ctx->def->defaultTime > 0
                      ? ctx->def->defaultTime
                      : 200;
  Machine_ProcessRecipe(ctx, -1, NULL, time);
}

static MachineDef lcrDef = {
    .id = "large_chemical_reactor",
    .name = "Large Chemical Reactor",
    .inputSlots = 2,
    .outputSlots = 2,
    .slotCount = 4,
    .slots = lcrSlots,
    .fluidTankCount = 6,
    .fluidTanks =
        {
            {.input = true},
            {.input = true},
            {.input = true},
            {.output = true},
            {.output = true},
            {.output = true},
        },
    .energyStorageCount = 1,
    .energyStorages[0].input = true,
    .kind = MACHINE_KIND_EU_CONSUMER,
    .voltageTier = VOLT_LV,
    .multiblock = &lcrSet,
    .recipeId = LCR_RECIPE_ID,
    .defaultTime = 200,
    .tickFn = LargeChemicalReactorTick,
    .buildGuiSlots = LcrControllerGuiSlots,
    .onDraw = Gui_DrawMultiblockControllerInfo,
    .noRecipeOverlay = true,
};

static void LargeChemicalReactorInit(void) {
  if (!MB_FROM_LAYERS(lcrLayers, lcrLegend, &lcrPatterns[0]))
    return;
  lcrPatterns[0].parallelLimit = 16;
  lcrPatterns[0].perfectOverclock = true;
  BlockDef b = {0};
  b.name = "Large Chemical Reactor";
  b.casingBlock = "Chemical Casing";
  b.overlayTex = "assets/block/machines/chemical_reactor_overlay.png";
  b.solid = true;
  b.minTier = VOLT_LV;
  b.drop = "Large Chemical Reactor";
  b.onInteract = MachineInteractDefault;
  Machine_RegisterBlock(&lcrDef, &b, NULL);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, LargeChemicalReactorInit);
