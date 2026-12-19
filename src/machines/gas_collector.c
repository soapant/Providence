#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include "gas_gen.h"
#include "gui.h"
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
  FluidCapability cap = {0};
  if (!World_GetFluidCapability(ctx->world, ctx->x, ctx->y, ctx->z, &cap))
    return;
  FluidCap_Ensure(&cap, 1);
  FluidStack cur = {0};
  uint32_t storedCap = 0;
  FluidCap_Get(&cap, 0, &cur, &storedCap);
  uint32_t capacity = MachineTankCapacity(&ctx->def->fluidTanks[0]);
  bool tankOk = (cur.id == FLUID_NONE || cur.id == node.fluid) &&
                cur.amount < capacity;
  if (!tankOk)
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
  uint32_t space = capacity - cur.amount;
  if (amount > space)
    amount = space;
  uint32_t moved = FluidCap_Add(&cap, 0, node.fluid, amount);
  if (moved > 0) {
    Stats_RecordFluidProduced(node.fluid, moved);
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
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, GasCollectorInit);
