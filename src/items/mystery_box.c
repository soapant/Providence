#include "items.h"
#include "game.h"
#include "world.h"
#include "energy_tier.h"
#include "recipe_info.h"
#include "module_init.h"
#include "deps/raylib.h"
#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef struct MysteryEntry {
  const char *item;
  int chance;
} MysteryEntry;

static const MysteryEntry ulvTable[] = {
    {"Tin Dust", 10},     {"Copper Dust", 10}, {"Iron Dust", 10},
    {"Lead Dust", 10},    {"Coal Dust", 10},   {"Stone Dust", 5},
    {"Sand", 5},          {"Clay", 5},         {"Kaolin Dust", 5},
    {"Rubber", 5},        {"Resin", 5},        {"Circuit Board", 5},
    {"ULV Circuit", 5},   {"Gasket", 5},       {"Steel Plate", 5},
};

static const MysteryEntry *tierTables[VOLT_COUNT];
static int tierTableCount[VOLT_COUNT];
static char boxNames[VOLT_COUNT][64];
static ItemId boxIds[VOLT_COUNT];
static bool boxIdsReady;

static bool TableValid(const MysteryEntry *table, int count) {
  int total = 0;
  for (int i = 0; i < count; i++) {
    if (table[i].item == NULL || table[i].item[0] == '\0' ||
        table[i].chance <= 0 || table[i].chance % 5 != 0)
      return false;
    for (int j = 0; j < i; j++)
      if (strcmp(table[i].item, table[j].item) == 0)
        return false;
    total += table[i].chance;
  }
  return total == 100;
}

static int MysteryBoxPick(const MysteryEntry *table, int count, int roll) {
  if (table == NULL || count <= 0 || roll < 0)
    return -1;
  int cumulative = 0;
  for (int i = 0; i < count; i++) {
    cumulative += table[i].chance;
    if (roll < cumulative)
      return i;
  }
  return -1;
}

static void EnsureBoxIds(void) {
  if (boxIdsReady)
    return;
  for (int t = 0; t < VOLT_COUNT; t++)
    boxIds[t] = boxNames[t][0] != '\0' ? Item_FromName(boxNames[t]) : ITEM_NONE;
  boxIdsReady = true;
}

static int TierForBoxItem(ItemId id) {
  EnsureBoxIds();
  for (int t = 0; t < VOLT_COUNT; t++)
    if (boxIds[t] != ITEM_NONE && boxIds[t] == id)
      return t;
  return -1;
}

static bool MysteryBoxUse(Item *item, ItemStack *stack, GameState *game,
                          int button, bool holding) {
  (void)item;
  if (button != ITEM_USE_RIGHT || holding || stack == NULL || game == NULL ||
      stack->count == 0)
    return false;
  int tier = TierForBoxItem(stack->id);
  if (tier < 0)
    return false;

  stack->count = U128_Sub(stack->count, 1);
  if (stack->count == 0)
    ItemStack_Clear(stack);

  int count = tierTableCount[tier];
  if (count <= 0)
    return true;
  int total = 0;
  for (int i = 0; i < count; i++)
    total += tierTables[tier][i].chance;
  if (total <= 0)
    return true;
  int picked = MysteryBoxPick(tierTables[tier], count, GetRandomValue(0, total - 1));
  if (picked < 0)
    return true;
  ItemId reward = Item_FromName(tierTables[tier][picked].item);
  if (reward == ITEM_NONE) {
    TraceLog(LOG_WARNING, "[mystery_box] unknown reward item '%s'",
             tierTables[tier][picked].item);
    return true;
  }
  ItemStack add = {reward, 1, {0, 0}};
  Inv_Add(game->mainInv, INV_SLOTS, add);
  if (add.count > 0)
    World_SpawnDrop(&game->world, game->player.camera.position, reward,
                    U128_ToInt(add.count));
  return true;
}

#define MYSTERY_INFO_MAX 64
static ItemStack infoStacks[MYSTERY_INFO_MAX];
static int infoDrawn;

static void MysteryBoxInfoBuild(GuiScreen *scr, GuiLayout *l, GameState *game,
                                void *user) {
  (void)game;
  int tier = (int)(intptr_t)user;
  infoDrawn = 0;
  if (tier < 0 || tier >= VOLT_COUNT)
    return;
  const MysteryEntry *table = tierTables[tier];
  int count = tierTableCount[tier];
  int cols = 8;
  float slot = Ui_Scale(48);
  float gap = Ui_Scale(8);
  float rowH = slot + Ui_Scale(20);
  float gridW = (float)cols * slot + (float)(cols - 1) * gap;
  float x0 = (float)l->panelX + ((float)l->panelW - gridW) * 0.5f;
  float y0 = (float)l->contentY + Ui_Scale(36);
  for (int i = 0; i < count && infoDrawn < MYSTERY_INFO_MAX; i++) {
    ItemId id = Item_FromName(table[i].item);
    if (id == ITEM_NONE)
      continue;
    infoStacks[infoDrawn] = (ItemStack){id, 1, {0, 0}};
    int col = infoDrawn % cols;
    int row = infoDrawn / cols;
    Rectangle r = {x0 + (float)col * (slot + gap),
                   y0 + (float)row * rowH, slot, slot};
    Gui_AddSlotEx(scr, r, &infoStacks[infoDrawn],
                  GUI_SLOT_FLAG_TAKE_ONLY | GUI_SLOT_FLAG_NO_QUICK |
                      GUI_SLOT_FLAG_INFO,
                  i, NULL);
    infoDrawn++;
  }
}

static void MysteryBoxInfoDraw(GuiScreen *scr, GameState *game, void *user) {
  int tier = (int)(intptr_t)user;
  if (tier < 0 || tier >= VOLT_COUNT)
    return;
  const char *tierName = VoltageTier_Name((VoltageTier)tier);
  float fs = Ui_Scale(20);
  char header[96];
  snprintf(header, sizeof(header), "%s rewards",
           tierName != NULL ? tierName : "Mystery Box");
  float hw = MeasureTextEx(Ui_Font(), header, fs, 0).x;
  DrawTextEx(Ui_Font(), header,
             (Vector2){(float)scr->panelX +
                           ((float)scr->panelW - hw) * 0.5f,
                       (float)scr->contentY + Ui_Scale(8)},
             fs, 0, WHITE);

  int count = tierTableCount[tier];
  if (count <= 0 || infoDrawn == 0) {
    const char *empty = "No rewards configured for this tier";
    float ew = MeasureTextEx(Ui_Font(), empty, fs, 0).x;
    DrawTextEx(Ui_Font(), empty,
               (Vector2){(float)scr->panelX +
                             ((float)scr->panelW - ew) * 0.5f,
                         (float)scr->contentY + Ui_Scale(52)},
               fs, 0, LIGHTGRAY);
    return;
  }

  Vector2 mouse = GetMousePosition();
  bool shift = Input_ModDown(INPUT_MOD_SHIFT);
  for (int i = 0; i < scr->slotCount; i++) {
    GuiSlot *slot = &scr->slots[i];
    if (slot->index < 0 || slot->index >= count)
      continue;
    const MysteryEntry *e = &tierTables[tier][slot->index];
    char pct[16];
    snprintf(pct, sizeof(pct), "%d%%", e->chance);
    float pfs = Ui_Scale(16);
    float pw = MeasureTextEx(Ui_Font(), pct, pfs, 0).x;
    Color col = e->chance >= 20   ? (Color){255, 210, 90, 255}
                : e->chance >= 10 ? WHITE
                                  : LIGHTGRAY;
    DrawTextEx(Ui_Font(), pct,
               (Vector2){slot->rect.x + (slot->rect.width - pw) * 0.5f,
                         slot->rect.y + slot->rect.height + 2.0f},
               pfs, 0, col);
    if (!CheckCollisionPointRec(mouse, slot->rect))
      continue;
    DrawRectangleLinesEx(slot->rect, 2, YELLOW);
    if (shift)
      continue;
    if (Input_ActionPressed(INPUT_RECIPE)) {
      RecipeView_OpenTarget(game, slot->stack->id, FLUID_NONE, 0);
      return;
    }
    if (Input_ActionPressed(INPUT_USES)) {
      RecipeView_OpenTarget(game, slot->stack->id, FLUID_NONE, 1);
      return;
    }
  }
  if (infoDrawn < count) {
    char more[64];
    snprintf(more, sizeof(more), "+%d more", count - infoDrawn);
    DrawTextEx(Ui_Font(), more,
               (Vector2){(float)scr->panelX + Ui_Scale(16),
                         (float)scr->mainY - Ui_Scale(28)},
               fs, 0, LIGHTGRAY);
  }
}

static bool MysteryBoxSourceInfo(GameState *game, ItemId item, FluidId fluid,
                                 int mode, RecipeInfoPage *out) {
  (void)game;
  if (out == NULL || mode != 0 || fluid != FLUID_NONE || item == ITEM_NONE)
    return false;
  if (TierForBoxItem(item) >= 0)
    return false;
  const Item *it = Item_Get(item);
  if (it == NULL || it->name == NULL)
    return false;
  int sourceTier = -1;
  for (int t = 0; t < VOLT_COUNT && sourceTier < 0; t++) {
    const MysteryEntry *table = tierTables[t];
    int count = tierTableCount[t];
    for (int i = 0; i < count; i++) {
      if (strcmp(table[i].item, it->name) == 0) {
        sourceTier = t;
        break;
      }
    }
  }
  if (sourceTier < 0)
    return false;
  EnsureBoxIds();
  const char *tierName = VoltageTier_Name((VoltageTier)sourceTier);
  snprintf(out->header, sizeof(out->header), "Mystery Box");
  snprintf(out->title, sizeof(out->title), "%s Mystery Box",
           tierName != NULL ? tierName : "Tier");
  out->iconItem = boxIds[sourceTier];
  out->buildContent = MysteryBoxInfoBuild;
  out->drawOverride = MysteryBoxInfoDraw;
  out->user = (void *)(intptr_t)sourceTier;
  return true;
}

static bool MysteryBoxInfo(GameState *game, ItemId item, FluidId fluid,
                           int mode, RecipeInfoPage *out) {
  (void)game;
  if (out == NULL || mode != 1 || fluid != FLUID_NONE || item == ITEM_NONE)
    return false;
  int tier = TierForBoxItem(item);
  if (tier < 0)
    return false;
  snprintf(out->header, sizeof(out->header), "Mystery Box");
  const char *tierName = VoltageTier_Name((VoltageTier)tier);
  snprintf(out->title, sizeof(out->title), "%s Mystery Box",
           tierName != NULL ? tierName : "Tier");
  out->iconItem = item;
  out->buildContent = MysteryBoxInfoBuild;
  out->drawOverride = MysteryBoxInfoDraw;
  out->user = (void *)(intptr_t)tier;
  return true;
}

static void MysteryBoxInit(void) {
  tierTables[VOLT_ULV] = ulvTable;
  tierTableCount[VOLT_ULV] =
      (int)(sizeof(ulvTable) / sizeof(ulvTable[0]));
  for (int t = 0; t < VOLT_COUNT; t++) {
    if (tierTableCount[t] > 0 && !TableValid(tierTables[t], tierTableCount[t])) {
      TraceLog(LOG_WARNING, "[mystery_box] invalid table for tier %d", t);
      tierTableCount[t] = 0;
    }
  }

  for (VoltageTier t = VOLT_ULV; t <= VOLT_MAX; t++) {
    const char *tierName = VoltageTier_Name(t);
    if (tierName == NULL)
      continue;
    snprintf(boxNames[t], sizeof(boxNames[t]), "%s Mystery Box", tierName);
    Item_RegisterUseRuleNamed(boxNames[t], MysteryBoxUse);
  }
  RecipeInfo_Register(MysteryBoxInfo);
  RecipeInfo_Register(MysteryBoxSourceInfo);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, MysteryBoxInit);
