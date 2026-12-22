#include "items.h"
#include "game.h"
#include "world.h"
#include "energy_tier.h"
#include "module_init.h"
#include "deps/raylib.h"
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
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, MysteryBoxInit);
