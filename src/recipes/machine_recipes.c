#include "recipes.h"
#include "module_init.h"
#include <stdio.h>

static void MachineRecipeTier(VoltageTier tier, const char *baseName,
                              const char *inputs, bool ulvEu) {
  char buf[1024];
  if (tier == VOLT_ULV && ulvEu)
    snprintf(buf, sizeof(buf), "%s -> 1 %s %s | 2eu", inputs,
             VoltageTier_Name(tier), baseName);
  else
    snprintf(buf, sizeof(buf), "%s -> 1 %s %s", inputs, VoltageTier_Name(tier),
             baseName);
  Recipe_ParseTier(__FILE__, __LINE__, tier, buf);
}

static void MachineRecipeRange(VoltageTier minTier, const char *baseName,
                               const char *inputs, bool assembler) {
  for (VoltageTier t = minTier; t <= VOLT_MAX; t++)
    MachineRecipeTier(t, baseName, inputs, assembler);
}

static void MachineRecipeSingle(const char *output, const char *inputs) {
  char buf[1024];
  snprintf(buf, sizeof(buf), "%s -> 1 %s", inputs, output);
  recipe(buf);
}

static void BuildMachineRecipes(bool assembler) {
  MachineRecipeSingle("Chest",
                      "6 material_plate + 4 material_channel + 2 Dowel Pin");
  MachineRecipeSingle(
      "Drum", "6 material_plate + 2 material_ring + 1 Lip Seal + 1 Gasket");
  MachineRecipeSingle("Furnace", "1 Steel Furnace Shell + 1 Ceramic Tiles + 4 "
                                 "material_rod + 1 material_pipe");
  MachineRecipeSingle("Burner Generator",
                      "1 Steel Gas Tank + 2 voltage_piston + 1 voltage_motor + "
                      "1 material_busbar + 1 Gasket + 1 voltage_breaker");
  MachineRecipeSingle(
      "Electric Furnace",
      "1 Steel Furnace Shell + 1 Kanthal Coil + 1 Ceramic Tiles + 1 Ceramic "
      "Fibre Insulation + 1 voltage_contactor + 1 voltage_breaker + 1 "
      "material_busbar + 1 voltage_chip");

  MachineRecipeRange(VOLT_ULV, "Bender",
                     "2 material_channel + 1 Steel I Beam + 1 voltage_piston + "
                     "1 voltage_motor + 1 Steel Linear Guide + 1 voltage_chip",
                     assembler);
  MachineRecipeRange(
      VOLT_ULV, "Wiremill",
      "2 voltage_motor + 1 Extruder Mold Wire + 1 material_rotor + 1 "
      "material_gear + 1 Grease + 1 voltage_chip + 2 Steel Linear Guide",
      assembler);
  MachineRecipeRange(
      VOLT_ULV, "Extruder",
      "1 voltage_motor + 1 material_gear + 1 Steel Leadscrew + 1 material_pipe "
      "+ 1 material_coil + 1 Extruder Mold Plate + 1 voltage_chip",
      assembler);
  MachineRecipeRange(VOLT_ULV, "Fluid Extractor",
                     "1 voltage_piston + 1 Screens + 1 material_plate + 1 "
                     "voltage_pump + 1 voltage_motor + 1 material_sheath",
                     assembler);

  MachineRecipeRange(
      VOLT_ULV, "Extractor",
      "1 material_frame + 1 voltage_piston + 1 voltage_motor + 1 "
      "Screens + 1 voltage_pump + 1 material_pipe + 1 Steel Gas Tank + 1 "
      "Gasket",
      assembler);
  MachineRecipeRange(
      VOLT_LV, "Chemical Reactor",
      "1 Steel Gas Tank + 1 Steel Baffles + 1 Agitator + 1 material_coil + 1 "
      "voltage_pump + 1 Level Sensor + 1 Flow Meter + 1 Gasket + 1 Lip Seal",
      assembler);
  MachineRecipeRange(
      VOLT_LV, "Electrolyzer",
      "1 Steel Gas Tank + 1 Graphite Anode + 1 Copper Cathode Blank + 1 "
      "material_busbar + 1 voltage_chip + 1 Gasket + 1 Level Sensor",
      assembler);
  MachineRecipeRange(VOLT_LV, "Filter Press",
                     "2 Steel I Beam + 1 voltage_piston + 1 voltage_pump + 10 "
                     "material_plate + 1 Screens + 1 Gasket",
                     assembler);
  MachineRecipeRange(
      VOLT_LV, "Mixer",
      "1 Steel Gas Tank + 1 material_rod + 1 voltage_motor + 1 "
      "material_impeller + 1 material_gear + 1 Lip Seal + 1 Gasket",
      assembler);
  MachineRecipeRange(
      VOLT_LV, "Ore Mill",
      "1 material_pipe + 1 Steel Grinding Balls + 1 Ceramic Tiles + 2 "
      "material_gear + 1 voltage_motor + 2 Ball Bearing",
      assembler);
  MachineRecipeRange(VOLT_MV, "Acid Plant",
                     "1 Steel Furnace Shell + 2 Steel Gas Tank + 1 Steel "
                     "Baffles + 1 voltage_pump + 1 material_pipe + 1 Ceramic "
                     "Tiles + 1 Flow Meter + 1 Gasket",
                     assembler);
  MachineRecipeRange(VOLT_MV, "Centrifuge",
                     "1 voltage_motor + 2 Ball Bearing + 1 material_rotor + 1 "
                     "Lip Seal + 1 material_rod + 1 voltage_chip",
                     assembler);
  MachineRecipeRange(
      VOLT_MV, "Coke Oven",
      "1 Steel Furnace Shell + 1 Ceramic Tiles + 1 Ceramic Fibre Insulation + "
      "4 Steel I Beam + 1 Steel Gas Tank + 1 Gasket + 1 material_pipe",
      assembler);
  MachineRecipeRange(VOLT_MV, "Distillation Column",
                     "1 material_pipe + 1 Steel Baffles + 2 material_coil + 1 "
                     "voltage_pump + 1 Flow Meter + 1 Level Sensor + 1 Gasket",
                     assembler);
  MachineRecipeRange(
      VOLT_MV, "Evaporator",
      "1 Steel Gas Tank + 1 material_coil + 1 material_pipe + 1 Level Sensor + "
      "1 Ceramic Fibre Insulation + 1 voltage_pump",
      assembler);
  MachineRecipeRange(
      VOLT_MV, "Ore Washer",
      "1 Steel Gas Tank + 1 Steel Flotation Rotor + 1 Steel Froth Launder + 1 "
      "Steel Baffles + 2 voltage_pump + 1 Level Sensor + 1 Flow Meter + 1 material_washer",
      assembler);
  MachineRecipeRange(VOLT_MV, "Quenching Tower",
                     "1 material_pipe + 1 material_ring + 1 voltage_pump + 1 "
                     "Steel Baffles + 1 Steel Gas Tank + 1 Level Sensor",
                     assembler);
  MachineRecipeRange(
      VOLT_MV, "Tar Processing Unit",
      "1 Steel Gas Tank + 1 material_coil + 1 Steel Baffles + 1 voltage_pump + "
      "1 material_pipe + 1 Level Sensor + 1 Gasket",
      assembler);
  MachineRecipeRange(VOLT_HV, "Precipitation Tank",
                     "1 Steel Gas Tank + 1 material_rod + 1 voltage_motor + 1 "
                     "material_impeller + 1 voltage_pump + 1 Flow Meter + 1 "
                     "Level Sensor + 1 Gasket",
                     assembler);
  MachineRecipeRange(VOLT_HV, "Roaster",
                     "1 Steel Furnace Shell + 1 Ceramic Tiles + 1 Ceramic "
                     "Fibre Insulation + 1 material_rod + 1 material_gear + 1 "
                     "voltage_motor + 1 material_pipe + 1 material_coil",
                     assembler);
  MachineRecipeRange(VOLT_EV, "Crystallizer",
                     "1 Steel Gas Tank + 1 material_pipe + 1 material_rod + 1 "
                     "voltage_motor + 1 material_impeller + 1 Steel Baffles + "
                     "1 Level Sensor + 1 voltage_pump + 1 Gasket",
                     assembler);
  MachineRecipeRange(VOLT_EV, "Neutralizer",
                     "1 Steel Gas Tank + 1 material_rod + 1 voltage_motor + 1 "
                     "material_impeller + 2 voltage_pump + 1 Level Sensor + 1 "
                     "Flow Meter + 1 voltage_chip",
                     assembler);
  MachineRecipeRange(VOLT_EV, "Purifier",
                     "1 Steel Gas Tank + 1 voltage_pump + 1 Screens + 1 Steel "
                     "Baffles + 1 Flow Meter + 1 Level Sensor",
                     assembler);
  MachineRecipeRange(VOLT_EV, "Reduction Furnace",
                     "1 Steel Furnace Shell + 1 Ceramic Tiles + 1 Ceramic "
                     "Fibre Insulation + 1 material_coil + 1 Steel Gas Tank + "
                     "1 Flow Meter + 1 Gasket + 1 voltage_chip",
                     assembler);
  MachineRecipeRange(
      VOLT_UV, "Casting Machine",
      "1 material_channel + 1 Ingot Casting Mold + 1 Ceramic Fibre Insulation "
      "+ 1 material_pipe + 1 Level Sensor + 1 voltage_chip",
      assembler);
  MachineRecipeRange(VOLT_UV, "Smelter",
                     "1 Steel Furnace Shell + 1 Ceramic Tiles + 1 Ceramic "
                     "Fibre Insulation + 1 material_channel + 1 material_pipe "
                     "+ 1 material_coil + 1 Ball Bearing + 1 Flow Meter",
                     assembler);
  MachineRecipeRange(
      VOLT_LV, "Lathe",
      "1 Cast Iron Headstock + 1 Tailstock + 1 Steel Lathe Chuck + 1 Steel "
      "Leadscrew + 2 Steel Linear Guide + 2 material_channel + 1 voltage_motor "
      "+ 1 material_gear + 2 Ball Bearing",
      assembler);
  MachineRecipeRange(VOLT_LV, "Stamping Press",
                     "2 Steel I Beam + 1 voltage_motor + 1 material_gear + 1 "
                     "material_rod_long + 2 Steel Linear Guide + 2 "
                     "material_plate + 1 Ball Bearing + 1 Steel Spring",
                     assembler);
  MachineRecipeRange(VOLT_LV, "Winding Machine",
                     "1 voltage_motor + 1 Steel Leadscrew + 1 Steel Linear "
                     "Guide + 1 material_rod + 2 Ball Bearing + 2 "
                     "material_channel + 1 Circuit Board + 1 Steel Spring",
                     assembler);
  MachineRecipeRange(VOLT_LV, "Hydraulic Press",
                     "2 Steel I Beam + 2 material_plate + 2 voltage_piston + 1 "
                     "voltage_pump + 1 voltage_motor + 1 Steel Gas Tank + 1 "
                     "Lip Seal + 1 Pressure Sensor + 1 Circuit Board",
                     assembler);
  MachineRecipeRange(VOLT_LV, "Grinder",
                     "1 Cast Iron Housing + 1 voltage_motor + 2 Ball Bearing + "
                     "1 Steel Grinding Balls + 2 Steel Linear Guide + 1 Steel "
                     "Leadscrew + 1 voltage_pump + 1 Circuit Board",
                     assembler);
  MachineRecipeRange(VOLT_ULV, "Filter Press",
                    "2 Steel I Beam + 1 voltage_piston + 1 voltage_pump + 10 "
                    "material_plate + 1 Screens + 1 Gasket",
                    assembler);
  MachineRecipeRange(VOLT_ULV, "Chemical Reactor",
                    "1 Steel Gas Tank + 1 Steel Baffles + 1 Agitator + 1 material_coil + 1 "
                    "voltage_pump + 1 Level Sensor + 1 Flow Meter + 1 Gasket + 1 Lip Seal",
                    assembler);
  MachineRecipeRange(VOLT_ULV, "Fluid Heater",
                    "1 material_frame + 1 material_coil + 1 material_pipe + 1 "
                    "voltage_pump + 1 Ceramic Fibre Insulation + 1 voltage_chip",
                    assembler);
  MachineRecipeRange(
      VOLT_LV, "Assembler",
      "2 voltage_robot_arm + 2 voltage_conveyor + 2 material_channel + 1 Plc + "
      "1 material_busbar + 1 voltage_breaker",
      assembler);
  MachineRecipeRange(
      VOLT_LV, "Crystal Puller",
      "1 Stainless Steel Gas Tank + 2 Ceramic Fibre Insulation + 2 "
      "voltage_motor + 1 Steel Leadscrew + 1 voltage_pump + 1 Pressure Sensor "
      "+ 1 Thermocouple + 1 Flow Meter + 1 Plc",
      assembler);
  MachineRecipeRange(VOLT_LV, "Wafer Saw",
                     "2 material_channel + 2 voltage_motor + 4 "
                     "material_rollers + 1 Diamond 1x Wire + 1 voltage_pump + "
                     "2 Steel Linear Guide + 1 Level Sensor + 1 Plc",
                     assembler);
  MachineRecipeRange(
      VOLT_LV, "Lithography Machine",
      "1 Stainless Steel Gas Tank + 2 material_lens + 2 Steel Linear Guide + 2 "
      "Steel Leadscrew + 2 voltage_motor + 1 voltage_pump + 1 Circuit Board + "
      "2 voltage_contactor + 1 material_busbar",
      assembler);
  MachineRecipeRange(VOLT_ULV, "Researcher",
                     "1 voltage_sensor + 1 voltage_chip + 1 voltage_motor + "
                     "2 material_coil + 1 Catalyst + 1 material_lens + "
                     "1 material_pipe + 1 Glass + 1 Steel Gas Tank",
                     assembler);
  MachineRecipeRange(VOLT_ULV, "Chipper",
                     "1 material_frame + 1 voltage_motor + 1 material_gear + 1 "
                     "material_rotor + 2 Ball Bearing + 1 Screens + 1 voltage_chip",
                     assembler);
  MachineRecipeRange(VOLT_ULV, "Digester",
                     "1 Steel Gas Tank + 1 Steel Baffles + 1 material_coil + 1 "
                     "Ceramic Fibre Insulation + 1 voltage_pump + 1 material_pipe "
                     "+ 1 Pressure Sensor + 1 Level Sensor + 1 Gasket",
                     assembler);
  MachineRecipeRange(VOLT_ULV, "Washer",
                     "1 Steel Gas Tank + 1 voltage_pump + 1 material_pipe + 1 "
                     "Screens + 1 Steel Baffles + 1 Level Sensor + 1 Flow Meter + "
                     "1 Gasket + 1 material_washer",
                     assembler);
  MachineRecipeRange(VOLT_ULV, "Dryer",
                     "1 Steel Gas Tank + 1 material_coil + 1 Ceramic Fibre "
                     "Insulation + 1 voltage_motor + 1 material_impeller + 1 "
                     "material_pipe + 1 Flow Meter + 1 Gasket",
                     assembler);
}

RECIPE_MODULE(MachineCraftingRecipes, "crafting_table", VOLT_ULV) {
  BuildMachineRecipes(false);
}

RECIPE_MODULE(MachineAssemblerRecipes, "assembler", VOLT_LV) {
  BuildMachineRecipes(true);
}
