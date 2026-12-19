#include "science.h"
#include "strbuf.h"
#include "energy_tier.h"
#include "game.h"
#include "items.h"
#include "module_init.h"
#include "world.h"
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static bool ScienceUse(Item *item, ItemStack *stack, struct GameState *game,
                       int button, bool holding) {
  (void)holding;
  if (item == NULL || stack == NULL || game == NULL)
    return false;
  if (button != ITEM_USE_RIGHT)
    return false;
  if (item->scienceTier > World_GetTechTier(&game->world) &&
      !World_RaiseTechTier(&game->world, item->scienceTier))
    return false;
  if (stack->count > 0)
    stack->count--;
  return true;
}

void Science_AttachHandlers(void) {
  ItemId n = Item_Count();
  for (ItemId i = 1; i < n; i++) {
    Item *it = Item_Get(i);
    if (it != NULL && it->onUse == NULL && it->name != NULL &&
        strstr(it->name, "Science") != NULL && it->scienceTier > 0) {
      it->onUse = ScienceUse;
    }
  }
}

void Science_Init(void) {
  for (int t = VOLT_LV; t < VOLT_COUNT; t++) {
    const char *tierName = VoltageTier_Name((VoltageTier)t);
    if (tierName == NULL)
      continue;
    char lower[32];
    Str_ToLower(lower, sizeof(lower), tierName);
    char name[32];
    char icon[96];
    snprintf(name, sizeof(name), "%s Science", tierName);
    snprintf(icon, sizeof(icon), "assets/item/sciences/%s_science.png", lower);
    ItemDef def = {0};
    def.name = name;
    def.displayName = name;
    def.icon = icon;
    def.maxStack = 64;
    def.type = ITEM_TYPE_MATERIAL;
    def.scienceTier = (uint8_t)t;
    def.tags = "science";
    def.onUse = ScienceUse;
    Item_Register(def);
  }
}

REGISTER_MODULE(130, Science_Init);
