#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include "block.h"
#include "world.h"
#include "items.h"
#include "gui.h"
#include "world_internal.h"
#include "recipe_info.h"
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define MINER_RECIPE_ID "miner"

static MachineSlot slots[] = {
    MACHINE_SLOT_OUT,
    MACHINE_SLOT_END,
};

static void MinerTick(MachineContext *ctx) {
  if (!ctx->state || !ctx->world || ctx->def->slotCount < 1)
    return;
  ItemId out = ITEM_NONE;
  if (Block_MinerGatherableBelow(ctx->world, ctx->x, ctx->y, ctx->z, &out) ==
      NULL) {
    MachineCtx_SetProgress(ctx, 0);
    return;
  }
  ItemStack *slot = Machine_OutputSlot(ctx, 0, out);
  if (slot == NULL)
    return;
  VoltageTier tier = Machine_EffectiveTier(ctx);
  if (!Machine_TickPowered(ctx, 200, MACHINE_POWER_EU))
    return;
  Machine_ProduceItem(
      ctx, 0, out,
      Machine_ApplyProvidence(ctx, 1u + (uint32_t)tier / 4u,
                              MACHINE_PROV_OUTPUT));
}

static void MinerDraw(GuiScreen *screen, const MachineDef *m) {
  (void)m;
  if (screen == NULL || screen->boundWorld == NULL)
    return;
  BlockType *bt = Block_MinerGatherableBelow(
      screen->boundWorld, screen->boundX, screen->boundY, screen->boundZ, NULL);
  char text[96];
  if (bt != NULL && bt->name != NULL)
    snprintf(text, sizeof(text), "Block below: %s", bt->name);
  else
    snprintf(text, sizeof(text), "Block below: none");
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

static bool MinerInfo(GameState *game, ItemId item, FluidId fluid, int mode,
                      RecipeInfoPage *out) {
  (void)game;
  if (mode != 0 || item == ITEM_NONE || fluid != FLUID_NONE)
    return false;
  const char *source = NULL;
  for (BlockId b = 1; b < Block_Count() && source == NULL; b++) {
    ItemId drop = ITEM_NONE;
    BlockType *bt = Block_MinerGatherable(b, &drop);
    if (bt != NULL && drop == item)
      source = bt->name;
  }
  if (source == NULL)
    return false;
  Item *it = Item_Get(item);
  snprintf(out->title, sizeof(out->title), "%s",
           it != NULL && it->displayName != NULL ? it->displayName
                                                : "Miner output");
  snprintf(out->header, sizeof(out->header), "Miner");
  out->iconItem = Item_FromName("ULV Miner");
  RecipeInfo_Line(out, "Mined from: %s", source);
  RecipeInfo_Line(out, "Place the Miner above the vein");
  RecipeInfo_Line(out, "Any tier, 200 ticks per ore");
  RecipeInfo_Line(out, "Output scales with tier");
  return true;
}

static void MinerInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Miner",
      .overlayTex = "assets/block/machines/miner_overlay.png",
      .recipeId = MINER_RECIPE_ID,
      .minTier = VOLT_ULV,
      .slots = slots,
      .tickFn = MinerTick,
      .onDraw = MinerDraw,
      .defaultTime = 200,
  };
  Machine_RegisterSimple(&def);
  RecipeInfo_Register(MinerInfo);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, MinerInit);

#define BURNER_MINER_FUEL_SLOT 0
#define BURNER_MINER_OUT_SLOT 1
#define BURNER_MINER_FUEL_TAG "fuel"
#define BURNER_MINER_BURN_KEY "burner_miner_burn"
#define BURNER_MINER_DEFAULT_BURN 150

static void BurnerMinerTick(MachineContext *ctx) {
  if (!ctx->state || !ctx->world || ctx->def->slotCount < 2)
    return;
  ItemId out = ITEM_NONE;
  if (Block_MinerGatherableBelow(ctx->world, ctx->x, ctx->y, ctx->z, &out) ==
      NULL) {
    MachineCtx_SetProgress(ctx, 0);
    return;
  }
  ItemStack *outSlot = Machine_OutputSlot(ctx, BURNER_MINER_OUT_SLOT, out);
  if (outSlot == NULL)
    return;
  if (!Machine_TickPowered(ctx, 300,
                           MACHINE_POWER_BURNER(BURNER_MINER_FUEL_SLOT,
                                                BURNER_MINER_FUEL_TAG,
                                                BURNER_MINER_BURN_KEY,
                                                BURNER_MINER_DEFAULT_BURN)))
    return;
  Machine_ProduceItem(ctx, BURNER_MINER_OUT_SLOT, out,
                      Machine_ApplyProvidence(ctx, 1, MACHINE_PROV_OUTPUT));
}

static void BurnerMinerInit(void) {
  static MachineSlot burnerSlots[] = {
      {.role = MACHINE_SLOT_AUX, .acceptTag = BURNER_MINER_FUEL_TAG},
      MACHINE_SLOT_OUT,
      MACHINE_SLOT_END,
  };
  static MachineDef def = {
      .id = "burner_miner",
      .name = "Burner Miner",
      .slots = burnerSlots,
      .kind = MACHINE_KIND_PRIMITIVE,
      .voltageTier = VOLT_ULV,
      .onDraw = MinerDraw,
      .tickFn = BurnerMinerTick,
      .defaultTime = 300,
  };
  static BlockDef block = {
      .name = "Burner Miner",
      .overlayTex = "assets/block/machines/miner_overlay.png",
      .casingBlock = "ULV Machine Casing",
      .solid = true,
      .drop = "Burner Miner",
      .onInteract = MachineInteractDefault,
  };
  Machine_RegisterBlock(&def, &block, NULL);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, BurnerMinerInit);
