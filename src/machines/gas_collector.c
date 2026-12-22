#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include "gas_gen.h"
#include "gui.h"
#include "recipe_info.h"
#include "stats.h"
#include "capability.h"
#include "world_internal.h"
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define GAS_COLLECTOR_RECIPE_ID "gas_collector"
#define AIR_COLLECTOR_RECIPE_ID "air_collector"

static MachineSlot slots[] = {
    MACHINE_SLOT_END,
};

static uint32_t GasCollectorRate(VoltageTier tier) {
  return 100u * (uint32_t)(tier + 1);
}

static void CollectorTickCommon(MachineContext *ctx, bool airOnly) {
  if (!ctx->state || !ctx->world || ctx->def->fluidTankCount < 1)
    return;
  GasNodeInfo node;
  if (airOnly) {
    static FluidId airId = FLUID_NONE;
    if (airId == FLUID_NONE)
      airId = Fluid_FromName("air");
    if (airId == FLUID_NONE)
      return;
    node.fluid = airId;
    node.richness = 1;
  } else if (!GasGen_NodeAt(ctx->world->seed, ChunkCoord(ctx->x),
                            ChunkCoord(ctx->z), &node)) {
    MachineCtx_SetProgress(ctx, 0);
    return;
  }
  if (ctx->state->fluidCount < 1)
    return;
  BlockFluidTank *tank = &ctx->state->fluids[0];
  uint32_t capacity =
      tank->capacity > 0 ? tank->capacity
                         : MachineTankCapacity(&ctx->def->fluidTanks[0]);
  if ((tank->id != FLUID_NONE && tank->id != node.fluid) ||
      tank->amount >= capacity)
    return;
  VoltageTier tier = Machine_EffectiveTier(ctx);
  if (!Machine_PayEu(ctx, VoltageTier_EuPerTick(tier)))
    return;
  uint32_t cycle = ctx->def->defaultTime > 0 ? ctx->def->defaultTime : 200;
  int progress = MachineCtx_GetProgress(ctx) + 1;
  if (progress < (int)cycle) {
    MachineCtx_SetProgress(ctx, progress);
    return;
  }
  uint32_t amount = GasCollectorRate(tier) * (uint32_t)node.richness;
  uint32_t space = capacity > tank->amount ? capacity - tank->amount : 0;
  if (amount > space)
    amount = space;
  if (amount > 0) {
    tank->id = node.fluid;
    tank->amount += amount;
    Stats_RecordFluidProduced(node.fluid, amount);
    Stats_NoteMachine(STATS_KIND_FLUID, node.fluid,
                      Machine_FindIndex(ctx->def->id), ctx->x, ctx->y, ctx->z,
                      false);
  }
  MachineCtx_SetProgress(ctx, 0);
}

static void GasCollectorTick(MachineContext *ctx) {
  CollectorTickCommon(ctx, false);
}

static void AirCollectorTick(MachineContext *ctx) {
  CollectorTickCommon(ctx, true);
}

static void GasCollectorDraw(GuiScreen *screen, const MachineDef *m) {
  if (screen == NULL || screen->boundWorld == NULL)
    return;
  bool airOnly =
      m->recipeId != NULL && strcmp(m->recipeId, AIR_COLLECTOR_RECIPE_ID) == 0;
  GasNodeInfo node;
  bool has = airOnly ||
             GasGen_NodeAt(screen->boundWorld->seed, ChunkCoord(screen->boundX),
                           ChunkCoord(screen->boundZ), &node);
  char text[96];
  if (airOnly) {
    snprintf(text, sizeof(text), "Air: infinite");
  } else if (has) {
    Fluid *f = Fluid_Get(node.fluid);
    snprintf(text, sizeof(text), "Gas: %s x%d",
             f != NULL && f->displayName != NULL ? f->displayName : "?",
             node.richness);
  } else {
    snprintf(text, sizeof(text), "Gas: none");
  }
  float width = MeasureTextEx(Ui_Font(), text, Ui_Scale(20), 0).x + 12.0f;
  if (width < 70.0f)
    width = 70.0f;
  Rectangle r = {
      (float)(screen->panelX + screen->panelW - GUI_SLOT_PAD - (int)width),
      (float)(screen->panelY + GUI_SLOT_PAD + 28), width, 24.0f};
  Color tint = Ui_Tint(false);
  Color bg = {(unsigned char)(39 * tint.r / 255),
              (unsigned char)(40 * tint.g / 255),
              (unsigned char)(59 * tint.b / 255), 255};
  DrawRectangleRec(r, bg);
  DrawRectangleLinesEx(r, 1, (Color){120, 120, 140, 200});
  DrawTextEx(Ui_Font(), text, (Vector2){r.x + 6.0f, r.y + 2.0f}, Ui_Scale(20),
             0, WHITE);
}

static bool GasCollectorInfo(GameState *game, ItemId item, FluidId fluid,
                             int mode, RecipeInfoPage *out) {
  (void)game;
  (void)item;
  (void)mode;
  if (fluid == FLUID_NONE || !GasGen_IsCollectedFluid(fluid))
    return false;
  Fluid *f = Fluid_Get(fluid);
  if (f == NULL)
    return false;
  bool isAir = fluid == Fluid_FromName("air");
  snprintf(out->title, sizeof(out->title), "%s",
           f->displayName ? f->displayName : f->name);
  snprintf(out->header, sizeof(out->header), "%s",
           isAir ? "Air Collector" : "Gas Collector");
  out->iconItem =
      Item_FromName(isAir ? "ULV Air Collector" : "ULV Gas Collector");
  if (isAir) {
    RecipeInfo_Line(out, "Source: the air itself (infinite supply)");
    RecipeInfo_Line(out, "Collector: Air Collector, any tier");
    RecipeInfo_Line(out, "Yield: 100 mB x (tier + 1) every 200 ticks");
    RecipeInfo_Line(out, "Richness: x1 (air has no deposits)");
  } else {
    int weight = GasGen_FluidWeight(fluid);
    int total = GasGen_TotalWeight();
    RecipeInfo_Line(out, "Source: underground deposit (gas node)");
    RecipeInfo_Line(out, "Node chance: %d%% of chunks", GasGen_ChancePercent());
    if (weight > 0 && total > 0)
      RecipeInfo_Line(out, "Deposit share: %d%% of nodes",
                      (100 * weight + total / 2) / total);
    RecipeInfo_Line(out, "Richness: x1 (75%%), x2 (20%%), x4 (5%%)");
    RecipeInfo_Line(out, "Collector: Gas Collector placed on the deposit");
    RecipeInfo_Line(out,
                    "Yield: 100 mB x (tier + 1) x richness every 200 ticks");
  }
  if (f->fuelValue > 0)
    RecipeInfo_Line(out, "Fuel value: %u EU/B", (unsigned)f->fuelValue);
  if (f->tooltip != NULL && f->tooltip[0] != '\0')
    RecipeInfo_Line(out, "Notes: %s", f->tooltip);
  return true;
}

static void GasCollectorInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Gas Collector",
      .overlayTex = "assets/block/machines/gas_collector_overlay.png",
      .recipeId = GAS_COLLECTOR_RECIPE_ID,
      .minTier = VOLT_ULV,
      .slots = slots,
      .fluidTanks =
          {
              {.output = true},
          },
      .tickFn = GasCollectorTick,
      .onDraw = GasCollectorDraw,
      .defaultTime = 200,
  };
  Machine_RegisterSimple(&def);
  static SimpleMachineDef airDef = {
      .baseName = "Air Collector",
      .overlayTex = "assets/block/machines/gas_collector_overlay.png",
      .recipeId = AIR_COLLECTOR_RECIPE_ID,
      .minTier = VOLT_ULV,
      .slots = slots,
      .fluidTanks =
          {
              {.output = true},
          },
      .tickFn = AirCollectorTick,
      .onDraw = GasCollectorDraw,
      .defaultTime = 200,
  };
  Machine_RegisterSimple(&airDef);
  RecipeInfo_Register(GasCollectorInfo);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, GasCollectorInit);
