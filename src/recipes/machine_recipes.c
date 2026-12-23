#include "recipes.h"
#include "machines.h"
#include "module_init.h"
#include <stdio.h>
#include <string.h>

static void MachineRecipeTier(VoltageTier tier, const char *baseName,
                              const char *inputs, bool ulvEu) {
  char buf[1024];
  char fullInputs[768];
  snprintf(fullInputs, sizeof(fullInputs),
           "%s + 1 voltage_circuit + 1 voltage_machine_hull", inputs);
  if (tier == VOLT_ULV && ulvEu)
    snprintf(buf, sizeof(buf), "%s -> 1 %s %s | 2eu", fullInputs,
             VoltageTier_Name(tier), baseName);
  else
    snprintf(buf, sizeof(buf), "%s -> 1 %s %s", fullInputs,
             VoltageTier_Name(tier), baseName);
  Recipe_ParseTier(__FILE__, __LINE__, tier, buf);
}

static void MachineRecipeRange(const char *baseName, const char *inputs,
                               bool assembler) {
  for (VoltageTier t = VOLT_ULV; t <= VOLT_MAX; t++) {
    const char *tierName = VoltageTier_Name(t);
    if (tierName == NULL)
      continue;
    char name[RECIPE_MACHINE_NAME_MAX];
    snprintf(name, sizeof(name), "%s %s", tierName, baseName);
    bool exists = false;
    for (int i = 0; i < Machine_Count() && !exists; i++) {
      const MachineDef *m = Machine_Get(i);
      exists = m != NULL && strcmp(m->name, name) == 0;
    }
    if (exists)
      MachineRecipeTier(t, baseName, inputs, assembler);
  }
}

static void MachineRecipeSingle(const char *output, const char *inputs) {
  char buf[1024];
  snprintf(buf, sizeof(buf), "%s -> 1 %s", inputs, output);
  recipe(buf);
}

static void BusRecipes(void) {
  static const struct {
    const char *suffix;
    const char *container;
    char key;
  } variants[] = {
      {"Input Bus", "Chest", 'C'},
      {"Output Bus", "Chest", 'C'},
      {"Input Hatch", "Drum", 'D'},
      {"Output Hatch", "Drum", 'D'},
  };

  for (VoltageTier t = VOLT_LV; t <= VOLT_MAX; t++) {
    const char *tierName = VoltageTier_Name(t);
    if (tierName == NULL)
      continue;
    Recipes_SetContext("crafting_table", t);
    for (size_t i = 0; i < sizeof(variants) / sizeof(variants[0]); i++) {
      char out[128];
      char mid[4];
      char key[64];
      snprintf(out, sizeof(out), "1 %s %s", tierName, variants[i].suffix);
      snprintf(mid, sizeof(mid), ".%c.", variants[i].key);
      snprintf(key, sizeof(key), "%c=%s", variants[i].key,
               variants[i].container);
      shaped(out, "PHP", mid, "...", "P=material_plate",
             "H=voltage_machine_hull", key);
    }
    Recipes_SetContext("crafting_table", VOLT_ULV);
  }
}

static void BusAssemblerRecipes(void) {
  static const struct {
    const char *suffix;
    const char *container;
    int mode;
  } variants[] = {
      {"Input Bus", "Chest", 1},
      {"Output Bus", "Chest", 2},
      {"Input Hatch", "Drum", 1},
      {"Output Hatch", "Drum", 2},
  };

  for (VoltageTier t = VOLT_LV; t <= VOLT_MAX; t++) {
    const char *tierName = VoltageTier_Name(t);
    if (tierName == NULL)
      continue;
    for (size_t i = 0; i < sizeof(variants) / sizeof(variants[0]); i++) {
      char buf[512];
      snprintf(buf, sizeof(buf),
               "2 material_plate + 1 voltage_machine_hull + 1 %s -> "
               "1 %s %s | mode:%d",
               variants[i].container, tierName, variants[i].suffix,
               variants[i].mode);
      recipe_tier(t, buf);
    }
  }
}

static void BuildMachineRecipes(bool assembler) {
  MachineRecipeSingle(
      "Drum", "6 material_plate + 2 material_ring + 1 Lip Seal + 1 Gasket");

  MachineRecipeRange("Dye Vat",
                     "4 Steel Plate + 2 Glass + 1 Agitator + 1 Gasket",
                     assembler);
  MachineRecipeSingle("Fluid Cell Buffer",
                      "2 Steel Plate + 2 Glass + 1 Fluid Cell + 1 ULV Circuit");

  MachineRecipeSingle("Burner Generator",
                      "1 Steel Gas Tank + 1 voltage_motor + "
                      "1 material_busbar + 1 Gasket + 1 voltage_breaker + 1 "
                      "voltage_circuit + 1 voltage_machine_hull + 1 ULV Fuse + "
                      "1 ULV Contactor");

  MachineRecipeSingle(
      "Burner Miner",
      "4 Iron Plate + 4 Cobblestone + 1 Furnace + 1 Iron Pipe + "
      "2 Iron Rod + 2 Iron Gear + 2 Plain Bushing + "
      "1 Cotter Pin + ULV Circuit");
  MachineRecipeSingle(
      "Electric Furnace",
      "1 Steel Furnace Shell + 1 Graphite Coil + 1 Ceramic Tiles + 1 Ceramic "
      "Fibre Insulation + 1 voltage_contactor + 1 material_busbar + 1 "
      "voltage_circuit + 1 voltage_machine_hull + 1 ULV Fuse");

  MachineRecipeRange("Bender",
                     "2 material_channel + 1 Steel I Beam + 1 voltage_piston + "
                     "1 voltage_motor + 1 Steel Linear Guide",
                     assembler);

  MachineRecipeSingle("Water Reservoir",
                      "4 Steel Plate + 2 Steel I Beam + 2 Tin Gear + "
                      "1 Tin Flow Tube + 2 Steel Linear Guide + 2 Gasket + "
                      "1 O Ring + 4 Tin Bolt + 1 Glass");

  MachineRecipeSingle("Item Conduit",
                      "2 Tin Channel + 4 Steel Rod + 2 Tin Gear + "
                      "1 Steel Plate + 2 Dowel Pin");

  MachineRecipeSingle("Fluid Conduit",
                      "2 Steel Pipe + 2 Steel Ring + 2 Gasket + "
                      "2 Dowel Pin");

  MachineRecipeRange("Gas Collector",
                     "4 material_pipe + 1 Steel Gas Tank + 1 Steel Baffles + 1 "
                     "voltage_pump + 1 voltage_motor "
                     "+ 1 Flow Meter",
                     assembler);

  MachineRecipeRange("Gas Burner",
                     "2 material_pipe + 1 Steel Gas Tank + 1 Steel Baffles + 1 "
                     "voltage_pump + 1 voltage_motor + 1 Ceramic Fibre "
                     "Insulation + 1 Gasket",
                     assembler);

  MachineRecipeRange("Air Collector",
                     "2 material_pipe + 1 Steel Gas Tank + 1 Steel Baffles + 1 "
                     "voltage_pump + 1 voltage_motor",
                     assembler);
  MachineRecipeRange(
      "Miner",
      "2 material_pipe + 1 Steel Baffles + 1 voltage_pump + 2 voltage_motor "
      "+ 1 Pressure Sensor",
      assembler);
  MachineRecipeRange("Wiremill",
                     "2 voltage_motor + 1 material_rotor + 1 "
                     "material_gear + 1 Grease + 2 Steel Linear Guide",
                     assembler);
  MachineRecipeRange(
      "Extruder",
      "1 voltage_motor + 1 material_gear + 1 Steel Leadscrew + 1 material_pipe "
      "+ 1 material_coil",
      assembler);
  MachineRecipeRange("Fluid Extractor",
                     "1 voltage_piston + 1 Screens + 1 material_plate + 1 "
                     "voltage_pump + 1 voltage_motor + 1 material_sheath",
                     assembler);

  MachineRecipeRange(
      "Extractor",
      "1 material_frame + 1 voltage_piston + 1 voltage_motor + 1 Screens +"
      "1 voltage_pump + 1 material_pipe + 1 Steel Gas Tank",
      assembler);
  MachineRecipeRange(
      "Electrolyzer",
      "1 Steel Gas Tank + 1 Graphite Anode + 1 Copper Cathode Blank + 1 "
      "material_busbar + 1 Gasket + 1 Level Sensor + 1 voltage_field_generator",
      assembler);

  MachineRecipeRange(
      "Fluid Solidifier",
      "1 Steel Gas Tank + 1 material_pipe + 1 voltage_pump + "
      "1 Ingot Casting Mold + 1 voltage_piston + 1 material_coil "
      "+ 1 Gasket",
      assembler);
  MachineRecipeRange("Flotation Cell",
                     "1 Steel Gas Tank + 1 Agitator + 1 material_rotor + "
                     "1 voltage_motor + 1 voltage_pump + 1 Steel Baffles + "
                     "1 Level Sensor",
                     assembler);

  MachineRecipeRange(
      "Mixer",
      "1 Steel Gas Tank + 1 material_rod + 1 voltage_motor + 1 "
      "material_impeller + 1 material_gear + 1 Lip Seal + 1 Gasket",
      assembler);
  MachineRecipeRange("Ore Mill",
                     "1 material_pipe + 1 Steel Grinding Balls + 2 "
                     "material_gear + 1 voltage_motor + 2 Ball Bearing",
                     assembler);
  MachineRecipeRange(
      "Crusher",
      "1 Steel Grinding Balls + 2 "
      "material_gear + 1 voltage_motor + 2 voltage_piston + 1 Gasket",
      assembler);
  MachineRecipeRange(
      "Acid Plant",
      "1 Steel Furnace Shell + 2 Steel Gas Tank + 1 Steel Baffles +"
      "1 voltage_pump + 1 material_pipe + 1 Ceramic Tiles + "
      "1 voltage_fuse",
      assembler);
  MachineRecipeRange("Centrifuge",
                     "1 voltage_motor + 2 Ball Bearing + 1 material_rotor + 1 "
                     "Lip Seal + 1 material_rod + 1 voltage_field_generator",
                     assembler);
  MachineRecipeRange("Magnetic Separator",
                     "2 material_coil + 1 voltage_field_generator + 1 "
                     "voltage_motor + 1 material_rotor + 2 Ball Bearing + 1 "
                     "Gasket",
                     assembler);
  MachineRecipeRange(
      "Coke Oven",
      "1 Steel Furnace Shell + 1 Ceramic Tiles + 1 Ceramic Fibre Insulation + "
      "4 Steel I Beam + 1 Steel Gas Tank + 1 Gasket + 1 material_pipe",
      assembler);
  MachineRecipeRange("Distillation Column",
                     "1 material_pipe + 1 Steel Baffles + 2 material_coil + 1 "
                     "voltage_pump + 1 Flow Meter + 1 Level Sensor + 1 Gasket",
                     assembler);
  MachineRecipeRange(
      "Evaporator",
      "1 Steel Gas Tank + 1 material_coil + 1 material_pipe + 1 Level Sensor + "
      "1 Ceramic Fibre Insulation + 1 voltage_pump",
      assembler);
  MachineRecipeRange("Condenser",
                     "1 Steel Gas Tank + 1 material_coil + 1 material_pipe + "
                     "1 Level Sensor + 1 voltage_pump",
                     assembler);
  MachineRecipeRange(
      "Ore Washer",
      "1 Steel Gas Tank + 1 Steel Flotation Rotor + 1 Steel Froth Launder +"
      "1 Steel Baffles + 2 voltage_pump + 1 Level Sensor + 1 material_washer",
      assembler);
  MachineRecipeRange("Quenching Tower",
                     "1 material_pipe + 1 material_ring + 1 voltage_pump + 1 "
                     "Steel Baffles + 1 Steel Gas Tank + 1 Level Sensor",
                     assembler);
  MachineRecipeRange(
      "Tar Processing Unit",
      "1 Steel Gas Tank + 1 material_coil + 1 Steel Baffles + 1 voltage_pump + "
      "1 material_pipe + 1 Level Sensor + 1 Gasket",
      assembler);
  MachineRecipeRange("Precipitation Tank",
                     "1 material_rod + 1 voltage_motor +"
                     "1 material_impeller + 3 voltage_pump + 1 Flow Meter",
                     assembler);
  MachineRecipeRange(
      "Roaster",
      "1 Steel Furnace Shell + 1 Ceramic Tiles + 1 Ceramic Fibre Insulation +"
      "1 material_rod + 1 voltage_motor + 1 material_pipe + 1 material_coil",
      assembler);
  MachineRecipeRange(
      "Crystallizer",
      "1 Steel Gas Tank + 1 material_pipe + 1 material_rod + 1 voltage_motor +"
      "1 material_impeller + 1 Steel Baffles + 1 voltage_pump",
      assembler);
  MachineRecipeRange("Neutralizer",
                     "1 Steel Gas Tank + 1 material_rod + 1 voltage_motor + 1 "
                     "material_impeller + 2 voltage_pump + 1 Level Sensor + 1 "
                     "Flow Meter",
                     assembler);
  MachineRecipeRange("Purifier",
                     "1 Steel Gas Tank + 1 voltage_pump + 1 Screens + 1 Steel "
                     "Baffles + 1 Flow Meter + 1 Level Sensor",
                     assembler);
  MachineRecipeRange("Reduction Furnace",
                     "1 Steel Furnace Shell + 1 Ceramic Tiles + 1 Ceramic "
                     "Fibre Insulation + 1 material_coil + 1 Steel Gas Tank + "
                     "1 Gasket + 1 voltage_fuse",
                     assembler);
  MachineRecipeRange(
      "Casting Machine",
      "1 material_channel + 1 Ingot Casting Mold + 1 Ceramic Fibre Insulation "
      "+ 1 material_pipe + 1 Level Sensor",
      assembler);
  MachineRecipeRange(
      "Smelter",
      "1 Steel Furnace Shell + 1 Ceramic Tiles + 1 Ceramic Fibre Insulation +"
      "1 material_channel + 1 material_pipe + 1 material_coil + "
      "1 voltage_contactor",
      assembler);
  MachineRecipeRange(
      "Lathe",
      "1 Cast Iron Headstock + 1 Tailstock + 1 Steel Lathe Chuck +"
      "1 Steel Leadscrew + 2 Steel Linear Guide + 2 material_channel +"
      "1 voltage_motor",
      assembler);
  MachineRecipeRange("Kiln",
                     "2 material_plate + 1 material_frame + 1 Graphite Coil + "
                     "1 voltage_motor",
                     assembler);
  MachineRecipeRange("Alloy Smelter",
                     "2 material_plate + 1 material_frame + "
                     "1 Steel Furnace Shell + 1 material_coil + "
                     "1 voltage_motor + 1 voltage_contactor + 1 voltage_fuse",
                     assembler);
  MachineRecipeRange("Stamping Press",
                     "2 Steel I Beam + 1 voltage_motor + 1 material_gear + 1 "
                     "material_rod_long +"
                     "2 Steel Linear Guide + 2 material_plate + 1 Ball Bearing",
                     assembler);
  MachineRecipeRange("Winding Machine",
                     "1 voltage_motor + 1 Steel Leadscrew + 1 Steel Linear "
                     "Guide + 1 material_rod + 2 Ball Bearing + 2 "
                     "material_channel + 1 Steel Spring",
                     assembler);
  MachineRecipeRange(
      "Hydraulic Press",
      "2 Steel I Beam + 2 material_plate + 2 voltage_piston + 1 voltage_pump +"
      "1 voltage_motor + 1 Steel Gas Tank + 1 Lip Seal",
      assembler);
  MachineRecipeRange("Grinder",
                     "1 Cast Iron Housing + 1 voltage_motor + 2 Ball Bearing + "
                     "1 Steel Grinding Balls + 2 Steel Linear Guide + 1 Steel "
                     "Leadscrew + 1 voltage_pump",
                     assembler);
  MachineRecipeRange("Filter Press",
                     "2 Steel I Beam + 1 voltage_piston + 1 voltage_pump + 10 "
                     "material_plate + 1 Screens + 1 Gasket",
                     assembler);
  MachineRecipeRange(
      "Chemical Reactor",
      "1 Steel Gas Tank + 1 Steel Baffles + 1 Agitator + 1 material_coil +"
      "1 voltage_pump + 1 Level Sensor + 1 Lip Seal",
      assembler);
  MachineRecipeRange("Fluid Heater",
                     "1 material_frame + 1 material_coil + 1 material_pipe + 1 "
                     "voltage_pump + 1 Ceramic Fibre Insulation",
                     assembler);
  MachineRecipeRange(
      "Assembler",
      "2 voltage_robot_arm + 2 voltage_conveyor + 2 material_channel + 1 Plc + "
      "1 material_busbar + 1 voltage_breaker",
      assembler);
  MachineRecipeRange("Crystal Puller",
                     "1 Steel Gas Tank + 2 Ceramic Fibre Insulation +"
                     "2 voltage_motor + 1 Steel Leadscrew + 1 voltage_pump +"
                     "1 Plc + 1 voltage_field_generator",
                     assembler);
  MachineRecipeRange(
      "Wafer Saw",
      "2 material_channel + 2 voltage_motor + 4 material_rollers +"
      "4 material_wire_fine + 1 voltage_pump + 2 Steel Linear Guide + 1 Plc",
      assembler);
  MachineRecipeRange(
      "Lithography Machine",
      "1 Steel Gas Tank + 2 material_lens + 2 Steel Linear Guide +"
      "2 Steel Leadscrew + 2 voltage_motor +"
      "2 voltage_contactor + 2 voltage_emitter",
      assembler);
  MachineRecipeRange("Researcher",
                     "1 voltage_sensor + 1 voltage_motor + 2 material_coil + "
                     "1 material_lens + 1 material_pipe + 1 Steel Gas Tank + "
                     "1 voltage_emitter",
                     assembler);
  MachineRecipeRange("Chipper",
                     "1 material_frame + 1 voltage_motor + 1 material_gear + 1 "
                     "material_rotor + 2 Ball Bearing + 1 Screens",
                     assembler);
  MachineRecipeRange(
      "Digester",
      "1 Steel Gas Tank + 1 Steel Baffles + 1 material_coil +"
      "1 Ceramic Fibre Insulation + 1 voltage_pump + 1 material_pipe +"
      "1 Pressure Sensor",
      assembler);
  MachineRecipeRange(
      "Washer",
      "1 Steel Gas Tank + 1 voltage_pump + 1 material_pipe + 1 Screens +"
      "1 Steel Baffles + 1 Level Sensor + 1 material_washer",
      assembler);
  MachineRecipeRange(
      "Dryer",
      "1 Steel Gas Tank + 1 material_coil + 1 Ceramic Fibre Insulation +"
      "1 voltage_motor + 1 material_impeller + 1 material_pipe + 1 Flow Meter",
      assembler);
}

RECIPE_MODULE(MachineCraftingRecipes, "crafting_table", VOLT_ULV) {
  BuildMachineRecipes(false);
  BusRecipes();
}

RECIPE_MODULE(MachineAssemblerRecipes, "assembler", VOLT_ULV) {
  BuildMachineRecipes(true);
  BusAssemblerRecipes();
}
