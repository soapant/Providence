#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include "block.h"
#include "world.h"
#include "items.h"
#include "gui.h"
#include "world_internal.h"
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
  if (Block_OreBelow(ctx->world, ctx->x, ctx->y, ctx->z, &out) == NULL) {
    MachineCtx_SetProgress(ctx, 0);
    return;
  }
  ItemStack *slot = Machine_OutputSlot(ctx, 0, out);
  if (slot == NULL)
    return;
  VoltageTier tier = Machine_EffectiveTier(ctx);
  if (!Machine_TickCycle(ctx, 200, true))
    return;
  Machine_ProduceItem(slot, out, 1u + (uint32_t)tier / 4u);
}

static void MinerDraw(GuiScreen *screen, const MachineDef *m) {
  (void)m;
  if (screen == NULL || screen->boundWorld == NULL)
    return;
  BlockType *bt = Block_OreBelow(screen->boundWorld, screen->boundX,
                                 screen->boundY, screen->boundZ, NULL);
  char text[96];
  if (bt != NULL && bt->name != NULL)
    snprintf(text, sizeof(text), "Ore below: %s", bt->name);
  else
    snprintf(text, sizeof(text), "Ore below: none");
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
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, MinerInit);

#define BURNER_MINER_FUEL_SLOT 0
#define BURNER_MINER_OUT_SLOT 1
#define BURNER_MINER_FUEL_TAG "fuel"
#define BURNER_MINER_BURN_KEY "burner_miner_burn"
#define BURNER_MINER_DEFAULT_BURN 200

static void BurnerMinerTick(MachineContext *ctx) {
  if (!ctx->state || !ctx->world || ctx->def->slotCount < 2)
    return;
  ItemId out = ITEM_NONE;
  if (Block_OreBelow(ctx->world, ctx->x, ctx->y, ctx->z, &out) == NULL) {
    MachineCtx_SetProgress(ctx, 0);
    return;
  }
  ItemStack *outSlot = Machine_OutputSlot(ctx, BURNER_MINER_OUT_SLOT, out);
  if (outSlot == NULL)
    return;
  int burnLeft = BlockState_GetInt(ctx->state, BURNER_MINER_BURN_KEY, 0);
  if (burnLeft <= 0) {
    ItemStack *fuel = MachineCtx_Slot(ctx, BURNER_MINER_FUEL_SLOT);
    if (fuel == NULL || ItemStack_IsEmpty(fuel) ||
        !Item_HasTag(fuel->id, BURNER_MINER_FUEL_TAG)) {
      MachineCtx_SetProgress(ctx, 0);
      return;
    }
    uint32_t fv = Item_Get(fuel->id)->fuelValue;
    if (--fuel->count == 0)
      ItemStack_Clear(fuel);
    burnLeft = (int)(fv > 0 ? fv : BURNER_MINER_DEFAULT_BURN);
  }
  burnLeft--;
  BlockState_SetInt(ctx->state, BURNER_MINER_BURN_KEY, burnLeft);
  if (!Machine_TickCycle(ctx, 300, false))
    return;
  Machine_ProduceItem(outSlot, out, 1);
}

static void BurnerMinerInit(void) {
  static MachineSlot slots[] = {
      {.role = MACHINE_SLOT_AUX, .acceptTag = BURNER_MINER_FUEL_TAG},
      MACHINE_SLOT_OUT,
      MACHINE_SLOT_END,
  };
  static MachineDef def = {
      .id = "burner_miner",
      .name = "Burner Miner",
      .slots = slots,
      .kind = MACHINE_KIND_PRIMITIVE,
      .voltageTier = VOLT_ULV,
      .tickFn = BurnerMinerTick,
      .defaultTime = 600,
  };
  static BlockDef block = {
      .name = "Burner Miner",
      .tex = BLOCK_TEX_TBF("assets/block/furnace_top.png",
                           "assets/block/furnace_side.png",
                           "assets/block/furnace_front.png"),
      .solid = true,
      .drop = "Burner Miner",
      .onInteract = MachineInteractDefault,
  };
  Machine_RegisterBlock(&def, &block, NULL);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, BurnerMinerInit);
