#include "recipe_info.h"
#include "gas_gen.h"
#include "material_data.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#define RECIPE_INFO_MAX_PROVIDERS 16

static RecipeInfoProvider providers[RECIPE_INFO_MAX_PROVIDERS];
static int providerCount = 0;
static bool builtinsRegistered = false;

void RecipeInfo_Register(RecipeInfoProvider fn) {
  if (fn != NULL && providerCount < RECIPE_INFO_MAX_PROVIDERS)
    providers[providerCount++] = fn;
}

static void InfoLine(RecipeInfoPage *out, const char *fmt, ...) {
  if (out->lineCount >= RECIPE_INFO_MAX_LINES)
    return;
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(out->lines[out->lineCount], sizeof(out->lines[0]), fmt, ap);
  va_end(ap);
  out->lineCount++;
}

static bool GasFluidInfo(GameState *game, RecipeInfoPage *out) {
  FluidId fluid = game->recipeView.fluid;
  if (fluid == FLUID_NONE || !GasGen_IsCollectedFluid(fluid))
    return false;
  Fluid *f = Fluid_Get(fluid);
  if (f == NULL)
    return false;
  bool isAir = fluid == Fluid_FromName("air");
  snprintf(out->title, sizeof(out->title), "%s",
           f->displayName ? f->displayName : f->name);
  snprintf(out->header, sizeof(out->header), "%s",
           isAir ? "Air Collector" : "Gas Collector");
  out->iconItem =
      Item_FromName(isAir ? "ULV Air Collector" : "ULV Gas Collector");
  if (isAir) {
    InfoLine(out, "Source: the air itself (infinite supply)");
    InfoLine(out, "Collector: Air Collector, any tier");
    InfoLine(out, "Yield: 100 mB x (tier + 1) every 200 ticks");
    InfoLine(out, "Richness: x1 (air has no deposits)");
  } else {
    int weight = GasGen_FluidWeight(fluid);
    int total = GasGen_TotalWeight();
    InfoLine(out, "Source: underground deposit (gas node)");
    InfoLine(out, "Node chance: %d%% of chunks", GasGen_ChancePercent());
    if (weight > 0 && total > 0)
      InfoLine(out, "Deposit share: %d%% of nodes",
               (100 * weight + total / 2) / total);
    InfoLine(out, "Richness: x1 (75%%), x2 (20%%), x4 (5%%)");
    InfoLine(out, "Collector: Gas Collector placed on the deposit");
    InfoLine(out, "Yield: 100 mB x (tier + 1) x richness every 200 ticks");
  }
  if (f->tooltip != NULL && f->tooltip[0] != '\0')
    InfoLine(out, "Notes: %s", f->tooltip);
  return true;
}

static const MaterialData *OreMaterialForItem(const Item *it) {
  char base[64];
  const char *disp = it->displayName ? it->displayName : it->name;
  size_t len = strlen(disp);
  if (len <= 4 || strcmp(disp + len - 4, " Ore") != 0)
    return NULL;
  snprintf(base, sizeof(base), "%.*s", (int)(len - 4), disp);
  char *name = base;
  if (strncmp(name, "Enriched ", 9) == 0)
    name += 9;
  else if (strncmp(name, "Concentrated ", 13) == 0)
    name += 13;
  else if (strncmp(name, "Raw ", 4) == 0)
    name += 4;
  for (int i = 0; i < MaterialData_Count(); i++) {
    const MaterialData *mat = MaterialData_Get(i);
    if (mat->hasOre && strcmp(mat->displayName, name) == 0)
      return mat;
  }
  return NULL;
}

static bool OreInfo(GameState *game, RecipeInfoPage *out) {
  ItemId item = game->recipeView.item;
  if (item == ITEM_NONE)
    return false;
  Item *it = Item_Get(item);
  if (it == NULL)
    return false;
  const MaterialData *mat = OreMaterialForItem(it);
  if (mat == NULL)
    return false;
  snprintf(out->title, sizeof(out->title), "%s",
           it->displayName ? it->displayName : it->name);
  snprintf(out->header, sizeof(out->header), "Ore Vein");
  out->iconItem = item;
  InfoLine(out, "Source: underground ore vein");
  if (mat->veinWeight > 0)
    InfoLine(out, "Vein weight: %d", mat->veinWeight);
  if (mat->companions[0] != '\0')
    InfoLine(out, "Companions: %s", mat->companions);
  if (mat->tooltip[0] != '\0')
    InfoLine(out, "Notes: %s", mat->tooltip);
  return true;
}

bool RecipeInfo_Build(GameState *game, RecipeInfoPage *out) {
  if (!builtinsRegistered) {
    builtinsRegistered = true;
    RecipeInfo_Register(GasFluidInfo);
    RecipeInfo_Register(OreInfo);
  }
  memset(out, 0, sizeof(*out));
  out->iconItem = ITEM_NONE;
  for (int i = 0; i < providerCount; i++) {
    RecipeInfoPage page;
    memset(&page, 0, sizeof(page));
    page.iconItem = ITEM_NONE;
    if (providers[i](game, &page)) {
      *out = page;
      return true;
    }
  }
  return false;
}
