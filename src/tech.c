#include "tech.h"
#include "block.h"
#include "energy_tier.h"
#include "game.h"
#include "items.h"
#include "recipes.h"
#include "machines.h"
#include "world.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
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
        if (it->scienceTier > need)
          need = it->scienceTier;
        else if (it->scienceTier < need)
          it->scienceTier = need;
      }
    }
    bt->minTier = need;
  }
}

static uint8_t RecipeTier(Recipe *r) {
  uint8_t need = r->scienceTier;
  const MachineDef *m = Machine_Find(r->machine);
  if (m != NULL && m->voltageTier > need)
    need = m->voltageTier;
  return need;
}

static int TagIngredientMinTier(const Ingredient *ing) {
  if (ing->tagCount <= 0 || ing->tags == NULL)
    return 0;
  int bestCount = 0;
  const ItemId *bestItems = NULL;
  for (int t = 0; t < ing->tagCount; t++) {
    int count = 0;
    const ItemId *items = Item_TagItems(ing->tags[t], &count);
    if (items == NULL)
      return 0;
    if (bestItems == NULL || count < bestCount) {
      bestItems = items;
      bestCount = count;
    }
  }
  int best = VOLT_COUNT;
  for (int i = 0; i < bestCount && best > 0; i++) {
    ItemId id = bestItems[i];
    bool all = true;
    for (int t = 0; t < ing->tagCount && all; t++)
      all = Item_HasTag(id, ing->tags[t]);
    if (!all)
      continue;
    const Item *it = Item_Get(id);
    if (it != NULL && (int)it->scienceTier < best)
      best = it->scienceTier;
  }
  return best >= VOLT_COUNT ? 0 : best;
}

int Tech_EffectiveGate(const Recipe *r) {
  if (r == NULL)
    return 0;
  int gate = r->voltageFloor;
  if ((int)r->scienceTier > gate)
    gate = r->scienceTier;
  for (int i = 0; i < r->inputCount; i++) {
    const Ingredient *ing = &r->inputs[i];
    int it = gate;
    if (ing->kind == INGREDIENT_ITEM) {
      const Item *item = Item_Get(ing->item);
      it = item != NULL ? (int)item->scienceTier : 0;
    } else if (ing->kind == INGREDIENT_FLUID) {
      const Fluid *fl = Fluid_Get(ing->fluid);
      it = fl != NULL ? (int)fl->scienceTier : 0;
    } else if (ing->kind == INGREDIENT_TAG) {
      it = TagIngredientMinTier(ing);
    } else {
      continue;
    }
    if (it > gate)
      gate = it;
  }
  return gate;
}

static uint8_t *authoredItemTier;
static uint8_t *authoredFluidTier;
static int authoredItemCount;
static int authoredFluidCount;

uint8_t Tech_AuthoredItemTier(ItemId id) {
  if (id >= authoredItemCount || authoredItemTier == NULL)
    return 0;
  return authoredItemTier[id];
}

uint8_t Tech_AuthoredFluidTier(FluidId id) {
  if (id >= authoredFluidCount || authoredFluidTier == NULL)
    return 0;
  return authoredFluidTier[id];
}

void Tech_Init(void) {
  for (ItemId i = 1; i < Item_Count(); i++) {
    Item *it = Item_Get(i);
    int t = TierFromName(it->name);
    if (t > (int)it->scienceTier)
      it->scienceTier = (uint8_t)t;
  }
  ApplyBlockTiers();
  int icount = (int)Item_Count();
  int fcount = (int)Fluid_Count();
  free(authoredItemTier);
  free(authoredFluidTier);
  authoredItemTier =
      malloc(sizeof(uint8_t) * (size_t)(icount > 0 ? icount : 1));
  authoredFluidTier =
      malloc(sizeof(uint8_t) * (size_t)(fcount > 0 ? fcount : 1));
  authoredItemCount = icount;
  authoredFluidCount = fcount;
  if (authoredItemTier != NULL && authoredFluidTier != NULL) {
    for (int i = 0; i < icount; i++) {
      const Item *it = Item_Get((ItemId)i);
      authoredItemTier[i] = it != NULL ? it->scienceTier : 0;
    }
    for (int i = 0; i < fcount; i++) {
      const Fluid *fl = Fluid_Get((FluidId)i);
      authoredFluidTier[i] = fl != NULL ? fl->scienceTier : 0;
    }
  }
  uint8_t *minProducer =
      malloc(sizeof(uint8_t) * (size_t)(icount > 0 ? icount : 1));
  uint8_t *minFluidProducer =
      malloc(sizeof(uint8_t) * (size_t)(fcount > 0 ? fcount : 1));
  bool *worldItem = malloc(sizeof(bool) * (size_t)(icount > 0 ? icount : 1));
  if (minProducer == NULL || minFluidProducer == NULL || worldItem == NULL) {
    free(minProducer);
    free(minFluidProducer);
    free(worldItem);
    return;
  }
  for (int i = 0; i < icount; i++)
    worldItem[i] = Item_IsWorldObtainable((ItemId)i);
  for (int pass = 0; pass < VOLT_COUNT; pass++) {
    bool changed = false;
    for (int i = 0; i < icount; i++)
      minProducer[i] = (uint8_t)VOLT_COUNT;
    for (int i = 0; i < fcount; i++)
      minFluidProducer[i] = (uint8_t)VOLT_COUNT;
    for (int ri = 0; ri < Recipes_Count(); ri++) {
      Recipe *r = Recipes_GetMutable(ri);
      if (r == NULL)
        continue;
      uint8_t rt = RecipeTier(r);
      if (rt > r->scienceTier)
        r->scienceTier = rt;
      int gate = Tech_EffectiveGate(r);
      if (gate > (int)r->scienceTier) {
        r->scienceTier = (uint8_t)gate;
        changed = true;
      }
      uint8_t need = (uint8_t)gate;
      for (int o = 0; o < r->outputCount; o++) {
        const Ingredient *ing = &r->outputs[o];
        if (r->outputChance != NULL && r->outputChance[o] == 0)
          continue;
        if (ing->kind == INGREDIENT_ITEM && ing->item != ITEM_NONE &&
            ing->item < icount) {
          if (minProducer[ing->item] > need)
            minProducer[ing->item] = need;
        } else if (ing->kind == INGREDIENT_FLUID && ing->fluid != FLUID_NONE &&
                   ing->fluid < fcount) {
          if (minFluidProducer[ing->fluid] > need)
            minFluidProducer[ing->fluid] = need;
        }
      }
    }
    for (int i = 0; i < icount; i++) {
      if (minProducer[i] >= VOLT_COUNT)
        continue;
      if (worldItem[i])
        continue;
      Item *it = Item_Get((ItemId)i);
      if (it != NULL && minProducer[i] > it->scienceTier) {
        it->scienceTier = minProducer[i];
        changed = true;
      }
    }
    for (int i = 0; i < fcount; i++) {
      if (minFluidProducer[i] >= VOLT_COUNT)
        continue;
      Fluid *fl = Fluid_Get((FluidId)i);
      if (fl != NULL && minFluidProducer[i] > fl->scienceTier) {
        fl->scienceTier = minFluidProducer[i];
        changed = true;
      }
    }
    if (!changed)
      break;
  }
  free(minProducer);
  free(minFluidProducer);
  free(worldItem);
  ApplyBlockTiers();
}
