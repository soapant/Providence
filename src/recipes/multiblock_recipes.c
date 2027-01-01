#include "recipes.h"
#include "module_init.h"
#include "energy_tier.h"

typedef struct {
  const char *recipe;
  VoltageTier tier;
  VoltageTier tech;
} MultiblockRecipe;

static void MultiblockEmit(const char *recipe, VoltageTier tier,
                           VoltageTier tech) {
  if (recipe == NULL)
    return;
  char buf[1024];
  snprintf(buf, sizeof(buf), "%s", recipe);
  Recipes_SetContext("crafting_table", tier);
  if (tech != tier)
    recipe_tier_scoped(tier, tech, buf);
  else
    recipe_tier(tier, buf);
  Recipes_SetContext("assembler", tier);
  if (tech != tier)
    recipe_tier_scoped(tier, tech, buf);
  else
    recipe_tier(tier, buf);
}

static const MultiblockRecipe multiblockRecipes[] = {
    {"4 Acidic Casing + 2 PVC Pipe + 2 LV Electric Pump + 2 Lead Anode + 1 LV "
     "Acid Plant + 1 LV Circuit -> 1 Large Acid Plant | 120s",
     VOLT_LV, VOLT_LV},
    {"4 Smelting Casing + 4 Copper Coil + 2 LV Electric Motor + 2 Ceramic "
     "Fibre Insulation + 1 LV Alloy Smelter + 1 LV Circuit -> 1 Large Alloy "
     "Smelter | 120s",
     VOLT_LV, VOLT_LV},
    {"4 Assembling Casing + 2 LV Robot Arm + 2 LV Conveyor Module + 2 Steel "
     "Baffles + 1 LV Assembler + 1 LV Circuit -> 1 Large Assembler | 120s",
     VOLT_LV, VOLT_LV},
    {"4 Bending Casing + 2 LV Electric Piston + 2 LV Electric Motor + 2 Steel "
     "I Beam + 1 LV Bender + 1 LV Circuit -> 1 Large Bender | 120s",
     VOLT_LV, VOLT_LV},
    {"4 Casting Casing + 2 LV Electric Pump + 2 Copper Pipe + 2 Ceramic Fibre "
     "Insulation + 1 MV Casting Machine + 1 LV Circuit -> 1 Large Casting "
     "Machine | 120s",
     VOLT_MV, VOLT_MV},
    {"4 Centrifuge Casing + 2 LV Electric Motor + 2 Steel Rotor + 2 Steel Pipe "
     "+ 1 LV Centrifuge + 1 LV Circuit -> 1 Large Centrifuge | 120s",
     VOLT_LV, VOLT_LV},
    {"4 Chipping Casing + 2 LV Electric Motor + 2 Steel Gear + 2 Steel Baffles "
     "+ 1 LV Chipper + 1 LV Circuit -> 1 Large Chipper | 120s",
     VOLT_LV, VOLT_LV},
    {"4 Smelting Casing + 2 Steel Pipe + 2 Steel Baffles + 2 Ceramic Fibre "
     "Insulation + 1 LV Coke Oven + 1 LV Circuit -> 1 Large Coke Oven | 120s",
     VOLT_LV, VOLT_LV},
    {"4 Compressing Casing + 2 LV Electric Piston + 2 Steel I Beam + 2 Steel "
     "Pipe + 1 LV Compressor + 1 LV Circuit -> 1 Large Compressor | 120s",
     VOLT_LV, VOLT_LV},
    {"4 Condensing Casing + 2 LV Electric Pump + 2 Copper Pipe + 2 Steel "
     "Baffles + 1 LV Condenser + 1 LV Circuit -> 1 Large Condenser | 120s",
     VOLT_LV, VOLT_LV},
    {"4 Crushing Casing + 2 LV Electric Motor + 4 Steel Baffles + 2 Steel Rod "
     "+ 1 LV Crusher + 1 LV Circuit -> 1 Large Crusher | 120s",
     VOLT_LV, VOLT_LV},
    {"4 Crystallizing Casing + 2 LV Electric Motor + 2 Glass + 2 Copper Coil + "
     "1 LV Crystal Puller + 1 LV Circuit -> 1 Large Crystal Puller | 120s",
     VOLT_LV, VOLT_LV},
    {"4 Crystallizing Casing + 2 LV Electric Pump + 2 Glass + 2 Steel Pipe + 1 "
     "MV Crystallizer + 1 LV Circuit -> 1 Large Crystallizer | 120s",
     VOLT_MV, VOLT_MV},
    {"4 Chemical Casing + 2 LV Electric Pump + 2 PVC Pipe + 2 Agitator + 1 LV "
     "Digester + 1 LV Circuit -> 1 Large Digester | 120s",
     VOLT_LV, VOLT_LV},
    {"4 Dryer Casing + 2 LV Electric Motor + 2 Copper Coil + 2 Steel Baffles + "
     "1 LV Dryer + 1 LV Circuit -> 1 Large Dryer | 120s",
     VOLT_LV, VOLT_LV},
    {"4 Chemical Casing + 2 LV Electric Pump + 2 Steel Pipe + 2 Agitator + 1 "
     "LV Dye Vat + 1 LV Circuit -> 1 Large Dye Vat | 120s",
     VOLT_LV, VOLT_LV},
    {"4 Evaporating Casing + 2 LV Electric Pump + 2 Copper Pipe + 2 Steel Gas "
     "Tank + 1 LV Evaporator + 1 LV Circuit -> 1 Large Evaporator | 120s",
     VOLT_LV, VOLT_LV},
    {"4 Extracting Casing + 2 LV Electric Piston + 2 Steel Pipe + 2 Steel "
     "Baffles + 1 LV Extractor + 1 LV Circuit -> 1 Large Extractor | 120s",
     VOLT_LV, VOLT_LV},
    {"4 Extruding Casing + 2 LV Electric Motor + 2 Steel I Beam + 2 Steel Rod "
     "+ 1 LV Extruder + 1 LV Circuit -> 1 Large Extruder | 120s",
     VOLT_LV, VOLT_LV},
    {"4 Filter Press Casing + 2 LV Electric Piston + 2 Steel Pipe + 2 Steel "
     "Baffles + 1 LV Filter Press + 1 LV Circuit -> 1 Large Filter Press | "
     "120s",
     VOLT_LV, VOLT_LV},
    {"4 Flotation Casing + 2 LV Electric Motor + 2 Copper Rotor + 2 Steel Pipe "
     "+ 1 LV Flotation Cell + 1 LV Circuit -> 1 Large Flotation Cell | 120s",
     VOLT_LV, VOLT_LV},
    {"4 Extracting Casing + 2 LV Electric Pump + 2 Copper Pipe + 2 Ceramic "
     "Fibre Insulation + 1 LV Fluid Extractor + 1 LV Circuit -> 1 Large Fluid "
     "Extractor | 120s",
     VOLT_LV, VOLT_LV},
    {"4 Heated Casing + 2 LV Electric Pump + 2 Copper Coil + 2 Copper Pipe + 1 "
     "LV Fluid Heater + 1 LV Circuit -> 1 Large Fluid Heater | 120s",
     VOLT_LV, VOLT_LV},
    {"4 Solidifing Casing + 2 LV Electric Pump + 2 Copper Pipe + 2 Steel "
     "Baffles + 1 LV Fluid Solidifier + 1 LV Circuit -> 1 Large Fluid "
     "Solidifier | 120s",
     VOLT_LV, VOLT_LV},
    {"4 Grinding Casing + 2 LV Electric Motor + 2 Steel Rotor + 2 Steel "
     "Baffles + 1 LV Grinder + 1 LV Circuit -> 1 Large Grinder | 120s",
     VOLT_LV, VOLT_LV},
    {"4 Hydraulic Casing + 2 LV Electric Piston + 2 Steel Pipe + 2 Mechanical "
     "Seal + 1 LV Hydraulic Press + 1 LV Circuit -> 1 Large Hydraulic Press | "
     "120s",
     VOLT_LV, VOLT_LV},
    {"4 Roasting Casing + 2 LV Electric Motor + 2 Ceramic Fibre Insulation + 2 "
     "Steel Gas Tank + 1 LV Kiln + 1 LV Circuit -> 1 Large Kiln | 120s",
     VOLT_LV, VOLT_LV},
    {"4 Lathe Casing + 2 LV Electric Motor + 2 Steel Rod + 2 Ball Bearing + 1 "
     "LV Lathe + 1 LV Circuit -> 1 Large Lathe | 120s",
     VOLT_LV, VOLT_LV},
    {"4 Precision Casing + 2 LV Robot Arm + 2 Glass + 2 LV Sensor + 1 LV "
     "Lithography Machine + 1 LV Circuit -> 1 Large Lithography Machine | 120s",
     VOLT_LV, VOLT_LV},
    {"4 Magnetic Casing + 2 LV Electric Motor + 2 Copper Coil + 2 Steel Rod + "
     "1 LV Magnetic Separator + 1 LV Circuit -> 1 Large Magnetic Separator | "
     "120s",
     VOLT_LV, VOLT_LV},
    {"4 Mixing Casing + 2 LV Electric Motor + 2 Steel Rotor + 1 Agitator + 1 "
     "LV Mixer + 1 LV Circuit -> 1 Large Mixer | 120s",
     VOLT_LV, VOLT_LV},
    {"4 Neutralizing Casing + 2 LV Electric Pump + 2 PVC Pipe + 2 Drum + 1 EV "
     "Neutralizer + 1 LV Circuit -> 1 Large Neutralizer | 120s",
     VOLT_EV, VOLT_EV},
    {"4 Milling Casing + 2 LV Electric Motor + 2 Steel Gear + 2 Steel Baffles "
     "+ 1 LV Ore Mill + 1 LV Circuit -> 1 Large Ore Mill | 120s",
     VOLT_LV, VOLT_LV},
    {"4 Washing Casing + 2 LV Electric Pump + 2 Tin Pipe + 2 Drum + 1 LV Ore "
     "Washer + 1 LV Circuit -> 1 Large Ore Washer | 120s",
     VOLT_LV, VOLT_LV},
    {"4 Precipitation Casing + 2 LV Electric Pump + 2 Glass + 2 Agitator + 1 "
     "MV Precipitation Tank + 1 LV Circuit -> 1 Large Precipitation Tank | "
     "120s",
     VOLT_MV, VOLT_MV},
    {"4 Purifying Casing + 2 LV Electric Pump + 2 Glass + 2 Steel Baffles + 1 "
     "MV Purifier + 1 LV Circuit -> 1 Large Purifier | 120s",
     VOLT_MV, VOLT_MV},
    {"4 Quenching Casing + 2 LV Electric Pump + 2 Copper Pipe + 2 Steel Gas "
     "Tank + 1 MV Quenching Tower + 1 LV Circuit -> 1 Large Quenching Tower | "
     "120s",
     VOLT_MV, VOLT_MV},
    {"4 Smelting Casing + 2 LV Electric Motor + 2 Copper Coil + 2 Steel "
     "Baffles + 1 LV Reduction Furnace + 1 LV Circuit -> 1 Large Reduction "
     "Furnace | 120s",
     VOLT_LV, VOLT_LV},
    {"4 Precision Casing + 2 LV Robot Arm + 2 LV Sensor + 2 Glass + 1 LV "
     "Researcher + 1 LV Circuit -> 1 Large Researcher | 120s",
     VOLT_LV, VOLT_LV},
    {"4 Roasting Casing + 2 LV Electric Motor + 2 Steel Baffles + 2 Steel Gas "
     "Tank + 1 LV Roaster + 1 LV Circuit -> 1 Large Roaster | 120s",
     VOLT_LV, VOLT_LV},
    {"4 Smelting Casing + 4 Ceramic Fibre Insulation + 2 Copper Coil + 2 Steel "
     "Pipe + 1 MV Smelter + 1 LV Circuit -> 1 Large Smelter | 120s",
     VOLT_MV, VOLT_MV},
    {"4 Stamping Press Casing + 2 LV Electric Piston + 2 Steel I Beam + 2 "
     "Steel Bolt + 1 LV Stamping Press + 1 LV Circuit -> 1 Large Stamping "
     "Press | 120s",
     VOLT_LV, VOLT_LV},
    {"4 Chemical Casing + 2 LV Electric Pump + 2 Steel Pipe + 2 Steel Gas Tank "
     "+ 1 LV Tar Processing Unit + 1 LV Circuit -> 1 Large Tar Processing Unit "
     "| 120s",
     VOLT_LV, VOLT_LV},
    {"4 Precision Casing + 2 LV Electric Motor + 2 Steel Rod + 2 Ball Bearing "
     "+ 1 LV Wafer Saw + 1 LV Circuit -> 1 Large Wafer Saw | 120s",
     VOLT_LV, VOLT_LV},
    {"4 Washing Casing + 2 LV Electric Pump + 2 Copper Pipe + 2 Drum + 1 LV "
     "Washer + 1 LV Circuit -> 1 Large Washer | 120s",
     VOLT_LV, VOLT_LV},
    {"4 Winding Casing + 2 LV Electric Motor + 4 Copper Coil + 2 Copper Rod + "
     "1 LV Winding Machine + 1 LV Circuit -> 1 Large Winding Machine | 120s",
     VOLT_LV, VOLT_LV},
    {"4 Wiremilling Casing + 2 LV Electric Motor + 2 Steel Rod + 2 Steel Rod + "
     "1 LV Wiremill + 1 LV Circuit -> 1 Large Wiremill | 120s",
     VOLT_LV, VOLT_LV},
};

RECIPE_MODULE(MultiblockControllerRecipes, "crafting_table", VOLT_ULV) {
  for (size_t i = 0;
       i < sizeof(multiblockRecipes) / sizeof(multiblockRecipes[0]); i++)
    MultiblockEmit(multiblockRecipes[i].recipe, multiblockRecipes[i].tier,
                   multiblockRecipes[i].tech);
}
