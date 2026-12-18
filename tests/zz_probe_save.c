#include <stdio.h>
#include <string.h>
#include "game.h"
#include "gui.h"
#include "items.h"
#include "recipes.h"

static GameState game;
static ItemStack saveMain[INV_SLOTS], saveCraft[9], saveCursor;
static int saveHotbar;

static void Snapshot(void) {
  memcpy(saveMain, game.mainInv, sizeof(saveMain));
  memcpy(saveCraft, game.craftInv, sizeof(saveCraft));
  saveCursor = game.cursorStack;
  saveHotbar = game.hotbarSlot;
}
static void Restore(void) {
  memcpy(game.mainInv, saveMain, sizeof(saveMain));
  memcpy(game.craftInv, saveCraft, sizeof(saveCraft));
  game.cursorStack = saveCursor;
  game.hotbarSlot = saveHotbar;
}

static const char *ItemName(ItemId id) {
  const Item *it = Item_Get(id);
  return it != NULL && it->name != NULL ? it->name : "?";
}

static uint64_t InvCount(ItemId id) {
  uint64_t n = 0;
  for (int i = 0; i < INV_SLOTS; i++)
    if (game.mainInv[i].id == id)
      n += game.mainInv[i].count;
  for (int i = 0; i < 9; i++)
    if (game.craftInv[i].id == id)
      n += game.craftInv[i].count;
  return n;
}

static uint64_t InvTagDurability(const char *tag) {
  uint64_t n = 0;
  for (int i = 0; i < INV_SLOTS; i++) {
    ItemStack *s = &game.mainInv[i];
    if (s->count == 0 || !Item_HasTag(s->id, tag))
      continue;
    Item *it = Item_Get(s->id);
    if (it == NULL || it->durability == 0)
      continue;
    n += s->durability != 0 ? s->durability : it->durability;
  }
  for (int i = 0; i < 9; i++) {
    ItemStack *s = &game.craftInv[i];
    if (s->count == 0 || !Item_HasTag(s->id, tag))
      continue;
    Item *it = Item_Get(s->id);
    if (it == NULL || it->durability == 0)
      continue;
    n += s->durability != 0 ? s->durability : it->durability;
  }
  return n;
}

static uint64_t InvTagCount(const char *tag) {
  uint64_t n = 0;
  for (int i = 0; i < INV_SLOTS; i++)
    if (game.mainInv[i].count > 0 && Item_HasTag(game.mainInv[i].id, tag))
      n += game.mainInv[i].count;
  for (int i = 0; i < 9; i++)
    if (game.craftInv[i].count > 0 && Item_HasTag(game.craftInv[i].id, tag))
      n += game.craftInv[i].count;
  return n;
}

static void CheckCost(const char *target, uint64_t amount) {
  ItemId id = Item_FromName(target);
  printf("\n--- cost check %s x%llu (id %u)\n", target,
         (unsigned long long)amount, id);
  ChainRawEntry raw[128];
  int n = ChainRawCost(id, amount, raw, 128);
  for (int i = 0; i < n; i++) {
    uint64_t have;
    const char *nm;
    if (raw[i].tag != NULL) {
      have = raw[i].tool ? InvTagDurability(raw[i].tag) : InvTagCount(raw[i].tag);
      nm = raw[i].tag;
    } else {
      have = InvCount(raw[i].id);
      nm = ItemName(raw[i].id);
    }
    printf("  %-28s need=%-6llu have=%-8llu %s\n", nm,
           (unsigned long long)raw[i].need, (unsigned long long)have,
           have >= raw[i].need ? "OK" : "MISSING");
  }
}

static void Try(const char *target, uint64_t amount) {
  Restore();
  ItemId id = Item_FromName(target);
  bool ok = ChainCraft(&game, id, (uint32_t)amount);
  printf("ChainCraft(%s x%llu) = %d\n", target,
         (unsigned long long)amount, (int)ok);
}

int main(void) {
  SetTraceLogLevel(LOG_NONE);
  SetConfigFlags(FLAG_WINDOW_HIDDEN);
  memset(&game, 0, sizeof(game));
  Game_Init(&game);

  printf("main inventory:\n");
  for (int i = 0; i < INV_SLOTS; i++) {
    ItemStack *s = &game.mainInv[i];
    if (s->count == 0)
      continue;
    printf("  [%2d] %-30s x%-6llu dur=%u inst=%u\n", i, ItemName(s->id),
           (unsigned long long)s->count, s->durability, s->instanceId);
  }
  printf("craft grid:\n");
  for (int i = 0; i < 9; i++) {
    ItemStack *s = &game.craftInv[i];
    if (s->count == 0)
      continue;
    printf("  [%2d] %-30s x%-6llu dur=%u\n", i, ItemName(s->id),
           (unsigned long long)s->count, s->durability);
  }
  printf("cursor: %s x%llu\n", ItemName(game.cursorStack.id),
         (unsigned long long)game.cursorStack.count);
  Snapshot();

  CheckCost("Burner Generator", 1);
  Try("Burner Generator", 1);
  Try("ULV Electric Motor", 1);
  Try("SMC Core", 1);
  Try("Circuit Board", 1);
  Try("Copper 2x Wire", 8);
  return 0;
}
