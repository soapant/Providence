#include "science.h"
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

static void TierLowerName(const char *in, char *out, size_t cap) {
  size_t i = 0;
  for (; in[i] != '\0' && i + 1 < cap; i++) {
    char c = in[i];
    if (c >= 'A' && c <= 'Z')
      c = (char)(c - 'A' + 'a');
    out[i] = c;
  }
  out[i] = '\0';
}

void Science_Init(void) {
  for (int t = VOLT_LV; t < VOLT_COUNT; t++) {
    const char *tierName = VoltageTier_Name((VoltageTier)t);
    if (tierName == NULL)
      continue;
    char lower[32];
    TierLowerName(tierName, lower, sizeof(lower));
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
