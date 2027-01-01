#include "recipes.h"
#include "module_init.h"
#include "material_data.h"
#include "energy_tier.h"
#include <stdio.h>
#include <string.h>

typedef struct {
  const char *recipe;
  VoltageTier tier;
  VoltageTier tech;
} SharedRecipe;

static void SharedEmitOne(const char *recipe, VoltageTier tier,
                          VoltageTier tech, bool assembler) {
  if (recipe == NULL)
    return;
  char buf[1024];
  snprintf(buf, sizeof(buf), "%s", recipe);
  if (!assembler) {
    char *bar = strchr(buf, '|');
    if (bar != NULL)
      *bar = '\0';
    size_t len = strlen(buf);
    while (len > 0 && buf[len - 1] == ' ')
      buf[--len] = '\0';
  }
  Recipes_SetContext(assembler ? "assembler" : "crafting_table", tier);
  if (tech != tier)
    recipe_tier_scoped(tier, tech, buf);
  else
    recipe_tier(tier, buf);
}

static void SharedEmitPair(const char *crafting, const char *assembling,
                           VoltageTier tier, VoltageTier tech) {
  SharedEmitOne(crafting, tier, tech, false);
  SharedEmitOne(assembling, tier, tech, true);
}

static const SharedRecipe sharedRecipes[] = {
    {"1 Advanced Circuit Board + 4 SMD Resistor + 1 SMD Capacitor + 2 SMD "
     "Inductor + 6 Bismuth Fine Wire -> 1 LV Circuit | 15s",
     VOLT_ULV, VOLT_LV},
    {"1 HDI Board + 1 Microcontroller + 4 Tantalum Resistor + 1 Tantalum "
     "Capacitor + 2 Tantalum "
     "Inductor + 6 Tantalum Fine Wire -> 1 MV Circuit | 35s",
     VOLT_LV, VOLT_MV},
    {"1 Advanced Circuit Board + 2 SMD Resistor + 2 SMD Capacitor + 1 SMD "
     "Inductor + 1 SMD Transistor + 1 SMD Diode -> 2 LV Circuit | 5s",
     VOLT_ULV, VOLT_LV},
    {"1 HDI Board + 1 Microcontroller + 2 Tantalum Resistor + 2 Tantalum "
     "Capacitor + 1 Tantalum "
     "Inductor + 1 Tantalum Transistor + 1 Tantalum Diode -> 2 MV Circuit | "
     "10s",
     VOLT_LV, VOLT_MV},
    {"2 Steel Plate + 2 PVC Sheet + 1 Gasket -> 2 Chemical Casing | 20s",
     VOLT_LV, VOLT_LV},
    {"4 Chemical Casing + 2 PVC Pipe + 2 LV Robot Arm + 1 LV Electric Pump + 1 "
     "Level Sensor + 2 Steel Baffles + 1 LV Chemical Reactor -> 1 Large "
     "Chemical Reactor | 120s",
     VOLT_LV, VOLT_LV},
    {"4 ULV Machine Casing + 2 Steel Pipe + 2 LV Electric Pump + 1 LV Miner + "
     "2 Steel Baffles + 2 LV Electric Motor-> 1 Large Miner | 90s",
     VOLT_LV, VOLT_LV},
    {"4 Steel Plate + 2 Steel Rod + 2 Steel I Beam + 1 Gasket + "
     "1 Ceramic Fibre Insulation -> 2 Solid Steel Machine Casing | 20s",
     VOLT_LV, VOLT_LV},
    {"2 Chemical Casing + 2 Glass + 1 Graphite Anode + "
     "1 Copper Cathode Blank + 1 Gasket -> 2 Electrolyzer Casing | 20s",
     VOLT_LV, VOLT_LV},
    {"4 Electrolyzer Casing + 4 Graphite Anode + 2 Copper Cathode Blank + "
     "2 Glass + 2 LV Electric Pump + 1 LV Electrolyzer + 2 Gasket + "
     "1 LV Circuit -> 1 Large Electrolyzer | 120s",
     VOLT_LV, VOLT_LV},
    {"4 Solid Steel Machine Casing + 3 Steel Baffles + 2 Steel Pipe + "
     "2 LV Electric Pump + 1 Steel Gas Tank + 1 LV Distillation Column + "
     "2 Steel Ring + 1 LV Circuit -> 1 Distillation Tower | 120s",
     VOLT_LV, VOLT_LV},
    {"4 Solid Steel Machine Casing + 2 Steel Gas Tank + "
     "2 LV Electric Pump + 2 Gasket + 1 LV Gas Burner + 1 Steel Baffles + "
     "1 Ceramic Fibre Insulation + 1 LV Circuit -> 1 Large Gas Burner | 90s",
     VOLT_LV, VOLT_LV},
    {"4 Tin 2x Wire + 4 Tin Coil + 2 Tin Frame + 1 LV Machine Hull + 1 "
     "Graphite Anode -> 1 LV Energy Input Hatch | 20s",
     VOLT_LV, VOLT_LV},
    {"4 Tin 2x Wire + 4 Tin Coil + 2 Tin Frame + 1 LV Machine Hull + 1 Copper "
     "Cathode Blank -> 1 LV Energy Output Hatch | 20s",
     VOLT_LV, VOLT_LV},
    {"2 LV Energy Input Hatch + 2 LV Energy Output Hatch + 2 LV Input Bus + 2 "
     "LV Input Hatch + 2 LV Output Bus + 2 LV Output Hatch -> 1 LV Parallel "
     "Hatch | 60s",
     VOLT_LV, VOLT_LV},
};

RECIPE_MODULE(SharedOneOffRecipes, "crafting_table", VOLT_ULV) {
  for (size_t i = 0; i < sizeof(sharedRecipes) / sizeof(sharedRecipes[0]); i++)
    SharedEmitPair(sharedRecipes[i].recipe, sharedRecipes[i].recipe,
                   sharedRecipes[i].tier, sharedRecipes[i].tech);
}

static void SharedCoilRecipe(const MaterialData *mat, void *user) {
  (void)user;
  char wire[128];
  char coil[128];
  snprintf(wire, sizeof(wire), "%s", Material_FormName("wire_1x", mat->name));
  snprintf(coil, sizeof(coil), "%s", Material_FormName("coil", mat->name));
  char crafting[512];
  char assembling[512];
  snprintf(crafting, sizeof(crafting), "8 %s + ~1 tool:hammer -> 1 %s", wire,
           coil);
  snprintf(assembling, sizeof(assembling), "8 %s -> 1 %s | mode:8", wire, coil);
  SharedEmitPair(crafting, assembling, VOLT_ULV, VOLT_ULV);
}

RECIPE_MODULE(SharedCoilRecipes, "crafting_table", VOLT_ULV) {
  Recipes_ForEachMaterialDo(MAT_FILTER_ALL, SharedCoilRecipe, NULL);
}

RECIPE_MODULE(SharedMachineHullRecipes, "crafting_table", VOLT_ULV) {
  VOLTAGES_FOR_EACH(td) {
    const char *base =
        "1 voltage_machine_casing + 4 material_bolt + 2 material_plate + "
        "4 material_screw -> 1 voltage_machine_hull | 5s";
    SharedEmitPair(base, base, td->tier, td->tier);
  }
}
