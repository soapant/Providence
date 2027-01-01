#include "items.h"
#include "game.h"
#include "world.h"
#include "energy_tier.h"
#include "recipe_info.h"
#include "module_init.h"
#include "deps/raylib.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct MysteryEntry {
  const char *item;
  int chance;
  int count;
} MysteryEntry;

typedef struct MysteryBoxTable {
  const MysteryEntry *entries;
  int count;
} MysteryBoxTable;

#define MYSTERY_BOX_REGISTER_TABLE(tier_, ...)                                 \
  do {                                                                         \
    static const MysteryEntry entries_##tier_[] = {__VA_ARGS__};               \
    RegisterTable(                                                             \
        (tier_), entries_##tier_,                                              \
        (int)(sizeof(entries_##tier_) / sizeof(entries_##tier_[0])));          \
  } while (0)

static MysteryBoxTable tables[VOLT_COUNT];
static char boxNames[VOLT_COUNT][64];
static ItemId boxIds[VOLT_COUNT];
static bool boxIdsReady;

static bool TableValid(const MysteryEntry *table, int count) {
  int total = 0;
  for (int i = 0; i < count; i++) {
    if (table[i].item == NULL || table[i].item[0] == '\0' ||
        table[i].chance <= 0)
      return false;
    for (int j = 0; j < i; j++)
      if (strcmp(table[i].item, table[j].item) == 0)
        return false;
    total += table[i].chance;
  }
  return total > 0;
}

static void RegisterTable(VoltageTier tier, const MysteryEntry *entries,
                          int count) {
  if ((int)tier < 0 || tier >= VOLT_COUNT || entries == NULL || count <= 0)
    return;
  if (!TableValid(entries, count)) {
    TraceLog(LOG_WARNING, "[mystery_box] invalid table for tier %d", (int)tier);
    return;
  }
  tables[tier] = (MysteryBoxTable){entries, count};
}

static const MysteryBoxTable *Table(VoltageTier tier) {
  if ((int)tier < 0 || tier >= VOLT_COUNT)
    return NULL;
  return &tables[tier];
}

static int ChanceFor(VoltageTier tier, const char *itemName) {
  const MysteryBoxTable *table = Table(tier);
  if (table == NULL || itemName == NULL)
    return 0;
  for (int i = 0; i < table->count; i++)
    if (strcmp(table->entries[i].item, itemName) == 0)
      return table->entries[i].chance;
  return 0;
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

  const MysteryBoxTable *table = Table((VoltageTier)tier);
  int count = table != NULL ? table->count : 0;
  if (count <= 0)
    return true;
  int total = 0;
  for (int i = 0; i < count; i++)
    total += table->entries[i].chance;
  if (total <= 0)
    return true;
  int picked =
      MysteryBoxPick(table->entries, count, GetRandomValue(0, total - 1));
  if (picked < 0)
    return true;
  ItemId reward = Item_FromName(table->entries[picked].item);
  if (reward == ITEM_NONE) {
    TraceLog(LOG_WARNING, "[mystery_box] unknown reward item '%s'",
             table->entries[picked].item);
    return true;
  }
  int rewardCount =
      table->entries[picked].count > 0 ? table->entries[picked].count : 1;
  ItemStack add = {reward, (U128)rewardCount, {0, 0}};
  Inv_Add(game->mainInv, INV_SLOTS, add);
  if (add.count > 0)
    World_SpawnDrop(&game->world, game->player.camera.position, reward,
                    U128_ToInt(add.count));
  return true;
}

static ItemStack *infoStacks;
static int infoCap;
static int infoDrawn;

static void MysteryBoxInfoBuild(GuiScreen *scr, GuiLayout *l, GameState *game,
                                void *user) {
  (void)game;
  int tier = (int)(intptr_t)user;
  infoDrawn = 0;
  if (tier < 0 || tier >= VOLT_COUNT)
    return;
  const MysteryBoxTable *table = Table((VoltageTier)tier);
  int count = table != NULL ? table->count : 0;
  if (count > infoCap) {
    ItemStack *grown = realloc(infoStacks, (size_t)count * sizeof(*grown));
    if (grown == NULL)
      return;
    infoStacks = grown;
    infoCap = count;
  }
  int availW = l->panelW - 2 * l->pad;
  int availH = l->panelY + l->panelH - l->contentY - (int)Ui_Scale(12);
  int gap = (int)Ui_Scale(4);
  int labelH = (int)Ui_Scale(14);
  int minSlot = (int)Ui_Scale(20);
  int maxSlot = (int)Ui_Scale(60);
  int step = (int)Ui_Scale(2);
  if (step < 1)
    step = 1;
  int slotPx = minSlot;
  int cols = (availW + gap) / (slotPx + gap);
  if (cols < 1)
    cols = 1;
  for (int cand = maxSlot; cand >= minSlot; cand -= step) {
    int c = (availW + gap) / (cand + gap);
    int r = availH / (cand + labelH);
    if (c > 0 && r > 0 && c * r >= count) {
      slotPx = cand;
      cols = c;
      break;
    }
  }
  float slot = (float)slotPx;
  float gapF = (float)gap;
  float rowH = (float)(slotPx + labelH);
  float gridW = (float)cols * slot + (float)(cols - 1) * gapF;
  float x0 = (float)l->panelX + ((float)l->panelW - gridW) * 0.5f;
  float y0 = (float)l->contentY + Ui_Scale(8);
  int rows = availH / (slotPx + labelH);
  if (rows < 1)
    rows = 1;
  int capacity = cols * rows;
  for (int i = 0; i < count && infoDrawn < capacity; i++) {
    ItemId id = Item_FromName(table->entries[i].item);
    if (id == ITEM_NONE)
      continue;
    int rewardCount = table->entries[i].count > 0 ? table->entries[i].count : 1;
    infoStacks[infoDrawn] = (ItemStack){id, (U128)rewardCount, {0, 0}};
    int col = infoDrawn % cols;
    int row = infoDrawn / cols;
    Rectangle r = {x0 + (float)col * (slot + gapF), y0 + (float)row * rowH,
                   slot, slot};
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
  float fs = Ui_Scale(20);
  const MysteryBoxTable *table = Table((VoltageTier)tier);
  int count = table != NULL ? table->count : 0;
  if (count <= 0 || infoDrawn == 0) {
    const char *empty = "No rewards configured for this tier";
    float ew = MeasureTextEx(Ui_Font(), empty, fs, 0).x;
    DrawTextEx(Ui_Font(), empty,
               (Vector2){(float)scr->panelX + ((float)scr->panelW - ew) * 0.5f,
                         (float)scr->contentY + Ui_Scale(24)},
               fs, 0, LIGHTGRAY);
    return;
  }

  int total = 0;
  for (int i = 0; i < count; i++)
    total += table->entries[i].chance;
  Vector2 mouse = GetMousePosition();
  bool shift = Input_ModDown(INPUT_MOD_SHIFT);
  for (int i = 0; i < scr->slotCount; i++) {
    GuiSlot *slot = &scr->slots[i];
    if (slot->index < 0 || slot->index >= count)
      continue;
    const MysteryEntry *e = &table->entries[slot->index];
    double chance = total > 0 ? 100.0 * (double)e->chance / (double)total : 0.0;
    char pct[16];
    if (chance >= 10.0)
      snprintf(pct, sizeof(pct), "%.0f%%", chance);
    else
      snprintf(pct, sizeof(pct), "%.1f%%", chance);
    float pfs = Ui_Scale(14);
    float pw = MeasureTextEx(Ui_Font(), pct, pfs, 0).x;
    Color col = chance >= 20.0   ? (Color){255, 210, 90, 255}
                : chance >= 10.0 ? WHITE
                                 : LIGHTGRAY;
    DrawTextEx(Ui_Font(), pct,
               (Vector2){slot->rect.x + (slot->rect.width - pw) * 0.5f,
                         slot->rect.y + slot->rect.height + 1.0f},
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
  for (int t = 0; t < VOLT_COUNT && sourceTier < 0; t++)
    if (ChanceFor((VoltageTier)t, it->name) > 0)
      sourceTier = t;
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
  out->lastTab = true;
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
  MYSTERY_BOX_REGISTER_TABLE(
      VOLT_ULV, {"Tin Dust", 10, 8}, {"Copper Dust", 10, 8},
      {"Iron Dust", 10, 8}, {"Lead Dust", 8, 6}, {"Coal Dust", 10, 10},
      {"Charcoal Dust", 6, 4}, {"Stone Dust", 6, 8}, {"Sand", 4, 8},
      {"Clay", 4, 8}, {"Kaolin Dust", 4, 4}, {"Silica Dust", 5, 4},
      {"Limestone Dust", 4, 4}, {"Carbon Dust", 4, 4}, {"Glass", 4, 8},
      {"Oak Log", 6, 16}, {"Rubber", 5, 3}, {"Resin", 5, 3}, {"Gasket", 5, 2},
      {"O Ring", 4, 2}, {"Ball Bearing", 3, 1}, {"Molding Compound", 4, 2},
      {"Ceramic Tube", 3, 1}, {"Solder Ingot", 3, 1}, {"Tin Foil", 4, 8},
      {"Tin Plate", 4, 4}, {"Tin Fine Wire", 4, 8}, {"Copper Fine Wire", 4, 8},
      {"Copper 1x Wire", 4, 8}, {"Tin 1x Wire", 3, 8},
      {"Solder Fine Wire", 3, 8}, {"Iron Fine Wire", 2, 8},
      {"Carbon Fine Wire", 2, 8}, {"Graphite Dust", 3, 1}, {"Iron Ingot", 3, 2},
      {"Tin Ingot", 3, 2}, {"Copper Ingot", 3, 2}, {"Lead Ingot", 3, 2},
      {"Steel Plate", 2, 1}, {"Steel Ingot", 2, 1}, {"Cast Iron Ingot", 2, 1},
      {"Coke Dust", 2, 2}, {"Circuit Board", 3, 2}, {"ULV Circuit", 2, 2},
      {"ULV Electric Motor", 2, 1}, {"Tin Rotor", 2, 1},
      {"ULV Electric Piston", 2, 1}, {"ULV Conveyor Module", 2, 1},
      {"ULV Electric Pump", 2, 1}, {"ULV Chip", 1, 1}, {"ULV Connector", 1, 1},
      {"Tin Winding", 1, 1}, {"Tin Cage", 1, 1}, {"SMC Core", 1, 1},
      {"Molded Housing", 1, 1}, {"Contact Pin", 1, 2}, {"Contact Tip", 1, 2},
      {"Tin Probe", 1, 1}, {"Tin Sheath", 1, 1}, {"Tin Spring", 1, 1},
      {"Steel Shaft", 1, 1}, {"Mechanical Seal", 1, 1}, {"Level Sensor", 1, 1},
      {"Agitator", 1, 1}, {"ULV Breaker", 1, 1}, {"ULV Contactor", 1, 1},
      {"ULV Fuse", 1, 1}, {"ULV Sensor", 1, 1}, {"ULV Emitter", 1, 1},
      {"ULV Robot Arm", 1, 1}, {"ULV Voltage Coil", 1, 1},
      {"Burner Miner", 1, 1}, {"Burner Generator", 1, 1},
      {"ULV Wiremill", 1, 1}, {"ULV Assembler", 1, 1}, {"ULV Bender", 1, 1},
      {"ULV Alloy Smelter", 1, 1}, {"ULV Chemical Reactor", 1, 1},
      {"ULV Grinder", 1, 1}, {"ULV Extractor", 1, 1}, {"ULV Mixer", 1, 1},
      {"ULV Kiln", 1, 1}, {"ULV Lathe", 1, 1}, {"ULV Winding Machine", 1, 1},
      {"ULV Stamping Press", 1, 1}, {"ULV Hydraulic Press", 1, 1},
      {"ULV Fluid Extractor", 1, 1}, {"ULV Electrolyzer", 1, 1},
      {"ULV Distillation Column", 1, 1}, {"ULV Crusher", 1, 1},
      {"ULV Ore Mill", 1, 1}, {"ULV Washer", 1, 1}, {"ULV Filter Press", 1, 1},
      {"ULV Roaster", 1, 1}, {"White Wool", 4, 8}, {"Alpha", 3, 6},
      {"Beta", 3, 6}, {"Gamma", 3, 6}, {"Delta", 2, 6}, {"Epsilon", 2, 6},
      {"Zeta", 2, 6}, {"Eta", 2, 6}, {"Theta", 2, 6}, {"Iota", 1, 4},
      {"Kappa", 1, 4}, {"Lambda", 1, 4}, {"Mu", 1, 4}, {"Nu", 1, 4},
      {"Xi", 1, 4}, {"Omicron", 1, 4}, {"Rho", 1, 4}, {"Sigma", 1, 4},
      {"Tau", 1, 4}, {"Upsilon", 1, 4}, {"Phi", 1, 4}, {"Chi", 1, 4},
      {"Psi", 1, 4}, {"Omega", 1, 4});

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
