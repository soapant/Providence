#include "tech.h"
#include "block.h"
#include "energy_tier.h"
#include "game.h"
#include "items.h"
#include "recipes.h"
#include "world.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

static bool TierNameMatches(const char *name, const char *tierName,
                            size_t len) {
  for (size_t i = 0; i < len; i++) {
    char a = name[i];
    char b = tierName[i];
    if (a >= 'A' && a <= 'Z')
      a = (char)(a - 'A' + 'a');
    if (b >= 'A' && b <= 'Z')
      b = (char)(b - 'A' + 'a');
    if (a != b)
      return false;
  }
  return true;
}

static int TierFromName(const char *name) {
  if (name == NULL)
    return -1;
  int best = -1;
  size_t bestLen = 0;
  for (int t = 0; t < VOLT_COUNT; t++) {
    const char *tn = VoltageTier_Name((VoltageTier)t);
    if (tn == NULL)
      continue;
    size_t len = strlen(tn);
    if (len <= bestLen || !TierNameMatches(name, tn, len))
      continue;
    char next = name[len];
    if (next != 0 && next != ' ' && next != '_')
      continue;
    best = t;
    bestLen = len;
  }
  return best;
}

static bool ScienceUse(Item *item, ItemStack *stack, struct GameState *game,
                       int button, bool holding) {
  (void)holding;
  if (item == NULL || stack == NULL || game == NULL)
    return false;
  if (button != ITEM_USE_RIGHT)
    return false;
  if (!World_RaiseTechTier(&game->world, item->tier))
    return false;
  if (stack->count > 0)
    stack->count--;
  return true;
}

static void ApplyBlockTiers(void) {
  for (BlockId b = 1; b < Block_Count(); b++) {
    BlockType *bt = Block_GetType(b);
    if (bt == NULL || bt->name == NULL)
      continue;
    uint8_t need = bt->minTier;
    int nt = TierFromName(bt->name);
    if (nt > (int)need)
      need = (uint8_t)nt;
    if (bt->cableMaxTier > need)
      need = bt->cableMaxTier;
    ItemId item = Item_ForBlock(b);
    if (item == ITEM_NONE && bt->drop != BLOCK_AIR)
      item = Item_ForBlock(bt->drop);
    if (item != ITEM_NONE) {
      Item *it = Item_Get(item);
      if (it != NULL) {
        if (it->tier > need)
          need = it->tier;
        else if (it->tier < need)
          it->tier = need;
      }
    }
    bt->minTier = need;
  }
}

static uint8_t RecipeTier(Recipe *r) {
  uint8_t need = r->techTier;
  const MachineDef *m = Machine_Find(r->machine);
  if (m != NULL && m->voltageTier > need)
    need = m->voltageTier;
  for (int j = 0; j < r->inputCount; j++) {
    const Ingredient *ing = &r->inputs[j];
    if (ing->kind != INGREDIENT_ITEM || ing->item == ITEM_NONE)
      continue;
    Item *in = Item_Get(ing->item);
    if (in != NULL && in->tier > need)
      need = in->tier;
  }
  return need;
}

void Tech_Init(void) {
  for (ItemId i = 1; i < Item_Count(); i++) {
    Item *it = Item_Get(i);
    int t = TierFromName(it->name);
    if (t > (int)it->tier)
      it->tier = (uint8_t)t;
  }
  ApplyBlockTiers();
  for (int pass = 0; pass < VOLT_COUNT; pass++) {
    bool changed = false;
    for (int ri = 0; ri < Recipes_Count(); ri++) {
      Recipe *r = Recipes_GetMutable(ri);
      if (r == NULL)
        continue;
      uint8_t need = RecipeTier(r);
      if (need > r->techTier) {
        r->techTier = need;
        changed = true;
      }
      for (int o = 0; o < r->outputCount; o++) {
        const Ingredient *ing = &r->outputs[o];
        if (ing->kind != INGREDIENT_ITEM || ing->item == ITEM_NONE)
          continue;
        Item *out = Item_Get(ing->item);
        if (out != NULL && out->tier < need) {
          out->tier = need;
          changed = true;
        }
      }
    }
    if (!changed)
      break;
  }
  ApplyBlockTiers();
  for (ItemId i = 1; i < Item_Count(); i++) {
    Item *it = Item_Get(i);
    if (it->onUse == NULL && Item_HasTag(i, "science"))
      it->onUse = ScienceUse;
  }
}
