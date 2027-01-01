#include "recipes.h"
#include "module_init.h"
#include "energy_tier.h"

typedef struct {
  const char *crafting;
  const char *assembling;
  VoltageTier tier;
  VoltageTier tech;
} CasingRecipe;

static void CasingEmit(const CasingRecipe *r) {
  if (r == NULL)
    return;
  if (r->crafting != NULL) {
    Recipes_SetContext("crafting_table", r->tier);
    if (r->tech != r->tier)
      recipe_tier_scoped(r->tier, r->tech, r->crafting);
    else
      recipe_tier(r->tier, r->crafting);
  }
  const char *assem = r->assembling != NULL ? r->assembling : r->crafting;
  if (assem != NULL) {
    Recipes_SetContext("assembler", r->tier);
    if (r->tech != r->tier)
      recipe_tier_scoped(r->tier, r->tech, assem);
    else
      recipe_tier(r->tier, assem);
  }
}

static const CasingRecipe casingRecipes[] = {
    {"2 Chemical Casing + 4 Wrought Iron Plate + 4 Lead Foil + 2 Glass + 2 "
     "Mechanical Seal + 2 Gasket -> 2 Chemically Inert Casing | 20s",
     "2 Chemical Casing + 3 Wrought Iron Plate + 2 Lead Foil + 2 Glass + 1 "
     "Mechanical Seal + 144mB molten_lead -> 2 Chemically Inert Casing | 10s",
     VOLT_LV, VOLT_LV},
    {"1 Steel Frame Block + 4 Iron Plate + 2 Copper Coil + 4 Long Iron Rod + 2 "
     "Steel Bolt + 2 Gasket -> 2 Magnetic Casing | 20s",
     "1 Steel Frame Block + 3 Iron Plate + 2 Copper Coil + 2 Long Iron Rod + "
     "72mB molten_solder -> 2 Magnetic Casing | 10s",
     VOLT_LV, VOLT_LV},
    {"1 Wrought Iron Frame Block + 4 Wrought Iron Plate + 2 Glass + 2 Ball "
     "Bearing + 2 Copper Rod + 2 Gasket -> 2 Precision Casing | 20s",
     "1 Wrought Iron Frame Block + 3 Wrought Iron Plate + 2 Glass + 1 Ball "
     "Bearing + 2 Copper Rod + 72mB molten_solder -> 2 Precision Casing | 10s",
     VOLT_LV, VOLT_LV},
    {"1 Tin Frame Block + 4 Tin Plate + 2 Copper Pipe + 2 Steel Baffles + 2 "
     "Copper Rod + 2 Gasket -> 2 Quenching Casing | 20s",
     "1 Tin Frame Block + 3 Tin Plate + 2 Copper Pipe + 2 Steel Baffles + "
     "250mB water -> 2 Quenching Casing | 10s",
     VOLT_LV, VOLT_LV},
    {"1 Copper Frame Block + 4 Copper Plate + 2 Copper Coil + 2 Ceramic Fibre "
     "Insulation + 2 Steel Rod + 2 Gasket -> 2 Dryer Casing | 20s",
     "1 Copper Frame Block + 3 Copper Plate + 2 Copper Coil + 1 Ceramic Fibre "
     "Insulation + 144mB molten_copper -> 2 Dryer Casing | 10s",
     VOLT_LV, VOLT_LV},
    {"1 Iron Frame Block + 4 Tin Plate + 3 Steel Baffles + 2 Tin Ring + 2 "
     "Steel Spring + 2 Gasket -> 2 Filter Press Casing | 20s",
     "1 Iron Frame Block + 3 Tin Plate + 2 Steel Baffles + 2 Tin Ring + 1 "
     "Steel Spring + 72mB molten_tin -> 2 Filter Press Casing | 10s",
     VOLT_LV, VOLT_LV},
    {"1 Steel Frame Block + 4 Iron Plate + 2 Long Steel Rod + 2 Ball Bearing + "
     "1 Steel Gear + 2 Gasket -> 2 Lathe Casing | 20s",
     "1 Steel Frame Block + 3 Iron Plate + 1 Long Steel Rod + 1 Ball Bearing + "
     "1 Steel Gear + 100mB lubricant -> 2 Lathe Casing | 10s",
     VOLT_LV, VOLT_LV},
    {"1 Tin Frame Block + 4 Tin Plate + 2 Glass + 2 Drum + 2 Rubber + 2 Gasket "
     "-> 2 Purifying Casing | 20s",
     "1 Tin Frame Block + 3 Tin Plate + 2 Glass + 1 Drum + 1 Rubber + 500mB "
     "water -> 2 Purifying Casing | 10s",
     VOLT_LV, VOLT_LV},
    {"1 Steel Frame Block + 4 Iron Plate + 2 Steel Rotor + 2 Long Steel Rod + "
     "2 Ball Bearing + 2 Gasket -> 2 Centrifuge Casing | 20s",
     "1 Steel Frame Block + 3 Iron Plate + 1 Steel Rotor + 1 Long Steel Rod + "
     "1 Ball Bearing + 100mB lubricant -> 2 Centrifuge Casing | 10s",
     VOLT_LV, VOLT_LV},
    {"1 Wrought Iron Frame Block + 4 Wrought Iron Plate + 2 Copper Rotor + 2 "
     "Tin Pipe + 1 Agitator + 2 Gasket -> 2 Flotation Casing | 20s",
     "1 Wrought Iron Frame Block + 3 Wrought Iron Plate + 1 Copper Rotor + 2 "
     "Tin Pipe + 1 Agitator + 500mB water -> 2 Flotation Casing | 10s",
     VOLT_LV, VOLT_LV},
    {"1 Steel Frame Block + 6 Iron Plate + 2 Steel I Beam + 2 Tin Bolt + 2 "
     "Steel Spring + 2 Gasket -> 2 Stamping Press Casing | 20s",
     "1 Steel Frame Block + 4 Iron Plate + 2 Steel I Beam + 2 Tin Bolt + 144mB "
     "molten_iron -> 2 Stamping Press Casing | 10s",
     VOLT_LV, VOLT_LV},
    {"1 Tin Frame Block + 4 Wrought Iron Plate + 2 Glass + 2 Tin Pipe + 2 "
     "Agitator + 2 Gasket -> 2 Precipitation Casing | 20s",
     "1 Tin Frame Block + 3 Wrought Iron Plate + 2 Glass + 2 Tin Pipe + 1 "
     "Agitator + 500mB water -> 2 Precipitation Casing | 10s",
     VOLT_LV, VOLT_LV},
    {"1 Copper Frame Block + 4 Copper Plate + 3 Copper Pipe + 2 Tin Foil + 2 "
     "Steel Ring + 2 Gasket -> 2 Condensing Casing | 20s",
     "1 Copper Frame Block + 3 Copper Plate + 2 Copper Pipe + 1 Tin Foil + "
     "250mB water -> 2 Condensing Casing | 10s",
     VOLT_LV, VOLT_LV},
    {"1 Steel Frame Block + 4 Tin Plate + 4 Copper Coil + 2 Long Copper Rod + "
     "2 Steel Bolt + 2 Gasket -> 2 Winding Casing | 20s",
     "1 Steel Frame Block + 3 Tin Plate + 3 Copper Coil + 1 Long Copper Rod + "
     "72mB molten_copper -> 2 Winding Casing | 10s",
     VOLT_LV, VOLT_LV},
    {"1 Tin Frame Block + 4 Tin Plate + 2 Tin Pipe + 2 Drum + 2 Rubber + 2 "
     "Gasket -> 2 Washing Casing | 20s",
     "1 Tin Frame Block + 3 Tin Plate + 2 Tin Pipe + 1 Drum + 1 Rubber + "
     "1000mB water -> 2 Washing Casing | 10s",
     VOLT_LV, VOLT_LV},
    {"1 Copper Frame Block + 4 Tin Plate + 2 Copper Pipe + 2 Glass + 1 Steel "
     "Gas Tank + 2 Gasket -> 2 Extracting Casing | 20s",
     "1 Copper Frame Block + 3 Tin Plate + 2 Copper Pipe + 1 Glass + 1 Steel "
     "Gas Tank + 144mB molten_tin -> 2 Extracting Casing | 10s",
     VOLT_LV, VOLT_LV},
    {"1 Steel Frame Block + 6 Iron Plate + 2 Steel I Beam + 1 Steel Gear + 2 "
     "Steel Rod + 2 Gasket -> 2 Extruding Casing | 20s",
     "1 Steel Frame Block + 4 Iron Plate + 2 Steel I Beam + 1 Steel Gear + "
     "144mB molten_iron -> 2 Extruding Casing | 10s",
     VOLT_LV, VOLT_LV},
    {"1 Steel Frame Block + 6 Iron Plate + 2 Copper Pipe + 2 Steel Ring + 2 "
     "Mechanical Seal + 2 Gasket -> 2 Hydraulic Casing | 20s",
     "1 Steel Frame Block + 4 Iron Plate + 2 Copper Pipe + 1 Steel Ring + 1 "
     "Mechanical Seal + 144mB lubricant -> 2 Hydraulic Casing | 10s",
     VOLT_LV, VOLT_LV},
    {"1 Iron Frame Block + 4 Iron Plate + 2 Steel Baffles + 1 Steel Gear "
     "+ 2 Steel Rod + 2 Gasket -> 2 Milling Casing | 20s",
     "1 Iron Frame Block + 3 Iron Plate + 2 Steel Baffles + 1 Steel Gear "
     "+ 72mB molten_tin -> 2 Milling Casing | 10s",
     VOLT_LV, VOLT_LV},
    {"1 Lead Frame Block + 4 Lead Plate + 4 Rubber + 2 PVC Sheet + 2 "
     "Mechanical Seal + 2 Gasket -> 2 Acidic Casing | 20s",
     "1 Lead Frame Block + 3 Lead Plate + 2 Rubber + 2 PVC Sheet + 1 "
     "Mechanical Seal + 144mB molten_lead -> 2 Acidic Casing | 10s",
     VOLT_LV, VOLT_LV},
    {"1 Wrought Iron Frame Block + 4 Wrought Iron Plate + 2 Resin + 2 PVC "
     "Sheet + 2 Drum + 2 Gasket -> 2 Neutralizing Casing | 20s",
     "1 Wrought Iron Frame Block + 3 Wrought Iron Plate + 2 Resin + 2 PVC "
     "Sheet + 1 Drum + 250mB water -> 2 Neutralizing Casing | 10s",
     VOLT_LV, VOLT_LV},
    {"1 Wrought Iron Frame Block + 4 Wrought Iron Plate + 2 Copper Coil + 2 "
     "Ceramic Fibre Insulation + 2 Copper Rod + 2 Gasket -> 2 Heated Casing | "
     "20s",
     "1 Wrought Iron Frame Block + 3 Wrought Iron Plate + 2 Copper Coil + 1 "
     "Ceramic Fibre Insulation + 144mB molten_copper -> 2 Heated Casing | 10s",
     VOLT_LV, VOLT_LV},
    {"1 Steel Frame Block + 6 Iron Plate + 2 Steel I Beam + 2 Steel Bolt + 2 "
     "Steel Plate + 2 Gasket -> 2 Compressing Casing | 20s",
     "1 Steel Frame Block + 5 Iron Plate + 2 Steel I Beam + 2 Steel Bolt + "
     "144mB molten_iron -> 2 Compressing Casing | 10s",
     VOLT_LV, VOLT_LV},
    {"1 Iron Frame Block + 4 Tin Plate + 2 Iron Rod + 1 Steel Gear + 2 Iron "
     "Foil + 2 Gasket -> 2 Chipping Casing | 20s",
     "1 Iron Frame Block + 3 Tin Plate + 2 Iron Rod + 1 Steel Gear + 72mB "
     "molten_tin -> 2 Chipping Casing | 10s",
     VOLT_LV, VOLT_LV},
    {"1 Tin Frame Block + 4 Copper Plate + 2 Glass + 2 Tin Plate + 2 Quartz "
     "Dust + 2 Gasket -> 2 Crystallizing Casing | 20s",
     "1 Tin Frame Block + 3 Copper Plate + 2 Glass + 2 Tin Plate + 1 Quartz "
     "Dust + 500mB water -> 2 Crystallizing Casing | 10s",
     VOLT_LV, VOLT_LV},
    {"1 Copper Frame Block + 4 Tin Plate + 2 Copper Plate + 2 Copper Pipe + 2 "
     "Tin Foil + 2 Gasket -> 2 Solidifing Casing | 20s",
     "1 Copper Frame Block + 3 Tin Plate + 2 Copper Plate + 2 Copper Pipe + "
     "250mB water -> 2 Solidifing Casing | 10s",
     VOLT_LV, VOLT_LV},
    {"1 Wrought Iron Frame Block + 4 Wrought Iron Plate + 2 Ceramic Fibre "
     "Insulation + 2 Steel Rod + 2 Cast Iron Housing + 2 Gasket -> 2 Smelting "
     "Casing | 20s",
     "1 Wrought Iron Frame Block + 3 Wrought Iron Plate + 2 Ceramic Fibre "
     "Insulation + 2 Steel Rod + 144mB molten_iron -> 2 Smelting Casing | 10s",
     VOLT_LV, VOLT_LV},
    {"1 Steel Frame Block + 4 Tin Plate + 1 Agitator + 2 Steel Rotor + 2 Steel "
     "Rod + 2 Gasket -> 2 Mixing Casing | 20s",
     "1 Steel Frame Block + 3 Tin Plate + 1 Agitator + 1 Steel Rotor + 72mB "
     "molten_tin -> 2 Mixing Casing | 10s",
     VOLT_LV, VOLT_LV},
    {"1 Iron Frame Block + 4 Iron Plate + 2 Wrought Iron Plate + 2 Copper Rod "
     "+ 2 SMC Core + 2 Gasket -> 2 Processing Casing | 20s",
     "1 Iron Frame Block + 3 Iron Plate + 2 Wrought Iron Plate + 2 Copper Rod "
     "+ 1 SMC Core + 72mB molten_solder -> 2 Processing Casing | 10s",
     VOLT_LV, VOLT_LV},
    {"1 Steel Frame Block + 4 Iron Plate + 2 Long Iron Rod + 2 Tin Bolt + 1 "
     "Steel Spring + 2 Gasket -> 2 Bending Casing | 20s",
     "1 Steel Frame Block + 3 Iron Plate + 1 Long Iron Rod + 2 Tin Bolt + "
     "144mB molten_iron -> 2 Bending Casing | 10s",
     VOLT_LV, VOLT_LV},
    {"1 Steel Frame Block + 4 Iron Plate + 2 Steel Baffles + 2 Steel Rotor + 2 "
     "Alumina Dust + 2 Gasket -> 2 Grinding Casing | 20s",
     "1 Steel Frame Block + 3 Iron Plate + 2 Steel Baffles + 1 Steel Rotor + 1 "
     "Alumina Dust + 100mB lubricant -> 2 Grinding Casing | 10s",
     VOLT_LV, VOLT_LV},
    {"1 Copper Frame Block + 4 Tin Plate + 2 Copper Plate + 2 Iron Rod + 1 "
     "Ceramic Tube + 2 Gasket -> 2 Casting Casing | 20s",
     "1 Copper Frame Block + 3 Tin Plate + 2 Copper Plate + 2 Iron Rod + 144mB "
     "molten_copper -> 2 Casting Casing | 10s",
     VOLT_LV, VOLT_LV},
    {"1 Wrought Iron Frame Block + 4 Wrought Iron Plate + 2 Ceramic Fibre "
     "Insulation + 2 Copper Pipe + 1 Steel Gas Tank + 2 Gasket -> 2 Roasting "
     "Casing | 20s",
     "1 Wrought Iron Frame Block + 3 Wrought Iron Plate + 2 Ceramic Fibre "
     "Insulation + 2 Copper Pipe + 144mB molten_copper -> 2 Roasting Casing | "
     "10s",
     VOLT_LV, VOLT_LV},
    {"1 Steel Frame Block + 6 Iron Plate + 4 Steel Baffles + 2 Steel Bolt + 2 "
     "Steel Rod + 2 Gasket -> 2 Crushing Casing | 20s",
     "1 Steel Frame Block + 4 Iron Plate + 3 Steel Baffles + 2 Steel Bolt + "
     "144mB molten_iron -> 2 Crushing Casing | 10s",
     VOLT_LV, VOLT_LV},
    {"1 Iron Frame Block + 4 Tin Plate + 2 Long Iron Rod + 2 Steel Ring + 2 "
     "Copper Rod + 2 Gasket -> 2 Wiremilling Casing | 20s",
     "1 Iron Frame Block + 3 Tin Plate + 1 Long Iron Rod + 2 Steel Ring + "
     "100mB lubricant -> 2 Wiremilling Casing | 10s",
     VOLT_LV, VOLT_LV},
    {"1 Copper Frame Block + 4 Copper Plate + 2 Copper Pipe + 2 Tin Plate + 2 "
     "Steel Baffles + 2 Gasket -> 2 Evaporating Casing | 20s",
     "1 Copper Frame Block + 3 Copper Plate + 2 Copper Pipe + 2 Tin Plate + 1 "
     "Steel Baffles + 500mB steam -> 2 Evaporating Casing | 10s",
     VOLT_LV, VOLT_LV},
    {"1 Steel Frame Block + 4 Wrought Iron Plate + 2 Tin Plate + 2 Copper Rod "
     "+ 2 SMC Core + 2 Gasket -> 2 Assembling Casing | 20s",
     "1 Steel Frame Block + 3 Wrought Iron Plate + 2 Tin Plate + 2 Copper Rod "
     "+ 1 SMC Core + 72mB molten_solder -> 2 Assembling Casing | 10s",
     VOLT_LV, VOLT_LV},
};

RECIPE_MODULE(CasingRecipes, "crafting_table", VOLT_LV) {
  for (size_t i = 0; i < sizeof(casingRecipes) / sizeof(casingRecipes[0]); i++)
    CasingEmit(&casingRecipes[i]);
}
