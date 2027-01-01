#include "colorful.h"
#include "module_init.h"
#include "recipes.h"
#include <stdio.h>

static void ColorfulFamilyRecipe(const char *display, const char *from,
                                 const char *center, int slot) {
  if (from == NULL || from[0] == '\0')
    return;
  if (slot < 0 || slot > 8)
    slot = 4;
  char rows[3][4];
  for (int cell = 0; cell < 9; cell++) {
    rows[cell / 3][cell % 3] = cell == slot ? 'C' : 'B';
  }
  for (int r = 0; r < 3; r++)
    rows[r][3] = '\0';
  char bulkKey[128];
  snprintf(bulkKey, sizeof(bulkKey), "B=%s", from);
  char centerKey[128];
  snprintf(centerKey, sizeof(centerKey), "C=%s", center);
  char out[128];
  snprintf(out, sizeof(out), "8 %s", display);
  shaped(out, rows[0], rows[1], rows[2], bulkKey, centerKey);
}

RECIPE_MODULE(DyeBaseRecipes, "chemical_reactor", VOLT_ULV) {
  recipe("500 mB Tar + 1 Soda Ash Dust -> 1 Dye Base | 10s");
  recipe("1 Alumina Dust + 1 Slaked Lime Dust -> 1 Mordant | 10s");
}

RECIPE_MODULE(DyeVatRecipes, "dye_vat", VOLT_ULV) {
  for (int c = 0; c < Colorful_ColorCount(); c++) {
    const ColorfulColor *color = Colorful_ColorAt(c);
    if (color == NULL || color->pigment[0] == '\0')
      continue;
    char line[256];
    snprintf(line, sizeof(line),
             "1 %s + 1 Dye Base + 1 Mordant -> 1 %s Dye | 5s", color->pigment,
             color->name);
    recipe(line);
  }
}

RECIPE_MODULE(ColorfulBaseShortcuts, RECIPE_MACHINE_CRAFTING_TABLE, VOLT_ULV) {
  shaped("8 White Wool", "CC", "CC", "...", "C=Cellulose Dust");
  shaped("8 Nu", "III", "IGI", "III", "I=Iron Dust", "G=Graphite Dust");
  shaped("8 Omega", "LLL", "LGL", "LLL", "L=Lead Dust", "G=Graphite Dust");
  shaped("8 Phi", "TTT", "TGT", "TTT", "T=Tin Dust", "G=Graphite Dust");
  shaped("8 Qoppa", "CCC", "CGC", "CCC", "C=Copper Dust", "G=Graphite Dust");
}

RECIPE_MODULE(ColorfulRecipes, RECIPE_MACHINE_CRAFTING_TABLE, VOLT_ULV) {
  int colorCount = Colorful_ColorCount();
  if (colorCount == 0)
    return;
  for (int i = 0; i < Colorful_FamilyCount(); i++) {
    const char *family = Colorful_FamilyName(i);
    const char *display = Colorful_FamilyDisplay(i);
    const char *center = Colorful_FamilyCenter(i);
    if (family == NULL || display == NULL)
      continue;
    if (center != NULL && center[0] != '\0')
      ColorfulFamilyRecipe(display, Colorful_FamilyFrom(i), center,
                           Colorful_FamilyCenterSlot(i));
    for (int c = 0; c < colorCount; c++) {
      const ColorfulColor *color = Colorful_ColorAt(c);
      if (color == NULL || color->name[0] == '\0')
        continue;
      char line[256];
      snprintf(line, sizeof(line), "8 #colorful:%s + 1 %s Dye -> 8 %s %s",
               family, color->name, color->name, display);
      recipe(line);
    }
  }
}
