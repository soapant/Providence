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
  BlockId belowId =
      (BlockId)World_GetBlock(ctx->world, ctx->x, ctx->y - 1, ctx->z);
  BlockType *bt = Block_GetType(belowId);
  if (bt == NULL || bt->materialIndex < 0) {
    MachineCtx_SetProgress(ctx, 0);
    return;
  }
  if (bt->dropItemId == ITEM_NONE && bt->dropItemName != NULL)
    bt->dropItemId = Item_FromName(bt->dropItemName);
  ItemId out = bt->dropItemId;
  if (out == ITEM_NONE) {
    MachineCtx_SetProgress(ctx, 0);
    return;
  }
  ItemStack *slot = MachineCtx_Slot(ctx, 0);
  if (slot == NULL)
    return;
  if (slot->count > 0 &&
      (slot->id != out || slot->fluid.id != 0 || slot->fluid.amount != 0))
    return;
  uint64_t maxs = (uint64_t)ItemStack_Max(out);
  if (slot->count >= maxs)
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
  uint32_t yield = 1u + (uint32_t)tier / 4u;
  uint64_t space = maxs - slot->count;
  if (yield > space)
    yield = (uint32_t)space;
  if (slot->count == 0) {
    slot->id = out;
    slot->fluid.id = 0;
    slot->fluid.amount = 0;
    slot->durability = 0;
  }
  slot->count += yield;
  MachineCtx_SetProgress(ctx, 0);
}

static void MinerDraw(GuiScreen *screen, const MachineDef *m) {
  (void)m;
  if (screen == NULL || screen->boundWorld == NULL)
    return;
  BlockId belowId = (BlockId)World_GetBlock(
      screen->boundWorld, screen->boundX, screen->boundY - 1, screen->boundZ);
  BlockType *bt = Block_GetType(belowId);
  char text[96];
  if (bt != NULL && bt->materialIndex >= 0 && bt->name != NULL)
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
