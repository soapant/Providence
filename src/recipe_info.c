#include "recipe_info.h"
#include "material_data.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#define RECIPE_INFO_MAX_PROVIDERS 256

static RecipeInfoProvider providers[RECIPE_INFO_MAX_PROVIDERS];
static int providerCount = 0;
static bool builtinsRegistered = false;

void RecipeInfo_Register(RecipeInfoProvider fn) {
  if (fn != NULL && providerCount < RECIPE_INFO_MAX_PROVIDERS)
    providers[providerCount++] = fn;
}

void RecipeInfo_Line(RecipeInfoPage *out, const char *fmt, ...) {
  if (out == NULL || out->lineCount >= RECIPE_INFO_MAX_LINES)
    return;
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(out->lines[out->lineCount], sizeof(out->lines[0]), fmt, ap);
  va_end(ap);
  out->lineCount++;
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

static bool OreInfo(GameState *game, ItemId item, FluidId fluid, int mode,
                    RecipeInfoPage *out) {
  (void)game;
  if (mode != 0 || item == ITEM_NONE || fluid != FLUID_NONE)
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
  RecipeInfo_Line(out, "Source: underground ore vein");
  if (mat->veinWeight > 0)
    RecipeInfo_Line(out, "Vein weight: %d", mat->veinWeight);
  if (mat->companions[0] != '\0')
    RecipeInfo_Line(out, "Companions: %s", mat->companions);
  if (mat->tooltip[0] != '\0')
    RecipeInfo_Line(out, "Notes: %s", mat->tooltip);
  return true;
}

static void RecipeInfoEnsureBuiltins(void) {
  if (!builtinsRegistered) {
    builtinsRegistered = true;
    RecipeInfo_Register(OreInfo);
  }
}

int RecipeInfo_BuildAll(GameState *game, ItemId item, FluidId fluid, int mode,
                        RecipeInfoPage *out, int max) {
  (void)game;
  RecipeInfoEnsureBuiltins();
  int n = 0;
  for (int i = 0; i < providerCount; i++) {
    if (out != NULL && n >= max)
      break;
    RecipeInfoPage page;
    memset(&page, 0, sizeof(page));
    page.iconItem = ITEM_NONE;
    if (!providers[i](game, item, fluid, mode, &page))
      continue;
    if (out != NULL && n < max)
      out[n] = page;
    n++;
  }
  return n;
}

bool RecipeInfo_HasLeadingInfo(GameState *game, ItemId item, FluidId fluid,
                               int mode) {
  RecipeInfoEnsureBuiltins();
  for (int i = 0; i < providerCount; i++) {
    RecipeInfoPage page;
    memset(&page, 0, sizeof(page));
    page.iconItem = ITEM_NONE;
    if (!providers[i](game, item, fluid, mode, &page))
      continue;
    return !page.lastTab;
  }
  return false;
}

bool RecipeInfo_Build(GameState *game, RecipeInfoPage *out) {
  if (game == NULL || out == NULL)
    return false;
  RecipeViewState *v = &game->recipeView;
  return RecipeInfo_BuildAll(game, v->item, v->fluid, v->mode, out, 1) > 0;
}
