#include "recipes.h"
#include "module_init.h"
#include "material_data.h"
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <ctype.h>

typedef struct {
  const char *inputs;
  const char *output;
  int mode;
  double timeMult;
} VoltageRelation;

typedef struct {
  int inCount;
  int outWire;
  int outCount;
  int mode;
} WireRelation;

typedef struct {
  const char *outForm;
  int outCount;
  int mode;
  double timeMult;
} BenderRelation;

typedef struct {
  const char *outForm;
  int inCount;
  int outCount;
  int outWire;
  double timeMult;
  const char *mold;
} ExtruderRelation;

typedef struct {
  const char *inForm;
  const char *outForm;
} ShapedRelation;

static const VoltageRelation voltageRelations[] = {
    {"1 SMC Core + 6 material_winding + 1 material_cage + 1 Steel Shaft + 1 "
     "Cast Iron Housing + 2 Ball Bearing + 1 Resin",
     "1 voltage_motor", 0, 0},
    {"1 SMC Core + 6 material_winding + 2 Neodymium Magnet + 1 Steel Shaft + "
     "1 Cast Iron Housing + 2 Ball Bearing + 1 Resin",
     "1 voltage_motor", 0, 0},
    {"1 material_barrel + 1 material_piston_rod + 1 material_piston_head + 1 "
     "material_base_cap + 1 material_gland + 2 Lip Seal",
     "1 voltage_piston", 0, 0},
    {"1 material_piston_body + 3 material_piston_ring + 1 material_pin",
     "1 voltage_piston", 1, 0},
    {"1 material_casing + 1 material_impeller + 1 Steel Shaft + 1 Mechanical "
     "Seal + 2 Ball Bearing + 1 voltage_motor",
     "1 voltage_pump", 0, 0},
    {"2 material_channel + 2 material_rollers + 2 Steel Shaft + 4 Ball Bearing "
     "+ 2 material_pulley + 1 material_gear + 1 voltage_motor",
     "1 voltage_conveyor", 0, 0},
    {"1 Molded Housing + 2 Contact Tip + 2 material_busbar + 4 "
     "material_winding + 1 Solid Core + 2 material_plate + 1 Steel Spring",
     "1 voltage_contactor", 0, 0},
    {"1 material_wire + 1 Ceramic Tube + 1 Quartz Dust + 2 Brass Ring",
     "1 voltage_fuse", 0, 0},
    {"2 Contact Pin + 1 material_casing + 1 Molded Housing",
     "1 voltage_connector", 0, 0},
    {"1 Silicon Die + 1 material_frame + 1 material_wire + 1 Molding Compound "
     "+ 1 material_casing",
     "1 voltage_chip", 0, 0},
    {"1 material_probe + 1 voltage_chip + 1 voltage_connector + 1 Resin",
     "1 Level Sensor", 0, 0},
    {"1 material_flow_tube + 4 material_winding + 2 Platinum Foil + 1 "
     "voltage_chip + 1 voltage_connector",
     "1 Flow Meter", 0, 0},
    {"1 Chromel 1x Wire + 1 Alumel 1x Wire + 1 material_sheath + 1 Magnesium "
     "Oxide Dust + 1 voltage_connector",
     "1 Thermocouple", 0, 0},
    {"1 LED Die + 1 Aluminium Frame + 1 Gold 1x Wire + 1 Aluminium Lens + 1 "
     "Molding Compound + 1 voltage_chip",
     "1 voltage_emitter", 0, 0},
    {"1 Piezo Disc + 1 Molded Housing", "1 voltage_emitter", 1, 0},
    {"16 material_winding + 1 Solid Core + 2 Resin + 1 voltage_chip + 1 "
     "material_busbar",
     "1 voltage_field_generator", 0, 0},
    {"8 NbTi 1x Wire + 1 Solid Core + 2 Resin + 1 voltage_chip + 1 "
     "material_busbar + 1 Cryostat + 2 Ceramic Fibre Insulation + 200mB helium",
     "1 voltage_field_generator", 1, 0},
    {"1 material_frame + 1 material_casing + 1 material_pin + 1 "
     "material_piston_body + 1 material_piston_head + 1 material_piston_rod + "
     "1 material_winding + 2 Ball Bearing + 1 Plc",
     "1 voltage_robot_arm", 0, 0},
    {"1 material_case + 1 material_probe + 1 material_winding + 1 SMC Core + "
     "1 Rectifier + 1 Contact Pin + 1 Gasket",
     "1 voltage_sensor", 0, 0},
    {"1 material_casing + 1 material_busbar + 1 material_winding + 1 Solid "
     "Core + 1 Contact Pin + 1 Contact Tip + 1 Steel Spring + 1 Gasket",
     "1 voltage_breaker", 0, 0},
};

static const char *const genericRelations[] = {
    "1 Copper Clad Laminate + 1 material_wire + 2 Solder 1x Wire + 50mB "
    "ferric_chloride -> 1 Circuit Board",
    "6 Steel Ball + 1 Steel Retainer + 1 Grease -> 1 Ball Bearing",
    "1 Rubber + 1 Tin Case + 1 Tin Spring -> 1 Lip Seal",
};

static const WireRelation wireRelations[] = {
    {1, 1, 2, 1}, {1, 2, 1, 2},   {1, 0, 8, 3},    {2, 4, 1, 4},
    {4, 8, 1, 8}, {8, 16, 1, 16}, {16, 32, 1, 32}, {32, 64, 1, 64},
};

static const BenderRelation benderRelations[] = {
    {"plate", 1, 1, 1.0},
    {"foil", 8, 10, 0.5},
};

static const ExtruderRelation extruderRelations[] = {
    {"plate", 1, 1, 0, 1.0, "Extruder Mold Plate"},
    {"rod", 1, 2, 0, 0.5, "Extruder Mold Rod"},
    {"bolt", 1, 4, 0, 0.25, "Extruder Mold Bolt"},
    {"ring", 1, 4, 0, 0.5, "Extruder Mold Ring"},
    {"gear", 1, 1, 0, 2.0, "Extruder Mold Gear"},
    {"gear_small", 1, 2, 0, 1.0, "Extruder Mold Small Gear"},
    {"rotor", 1, 1, 0, 3.0, "Extruder Mold Rotor"},
    {"foil", 1, 4, 0, 0.25, "Extruder Mold Foil"},
    {"block", 9, 1, 0, 4.5, "Extruder Mold Block"},
    {NULL, 1, 2, 1, 0.5, "Extruder Mold Wire"},
};

static const ShapedRelation shapedRelations[] = {
    {"ingot", "block"},
    {"nugget", "ingot"},
};

static long RelationTicks(double timeMult, const MaterialData *mat) {
  double tv = mat != NULL && mat->timeValue > 0 ? mat->timeValue : 1.0;
  long t = (long)llrint(20.0 * timeMult * tv);
  return t < 1 ? 1 : t;
}

static void RelationFormName(char *buf, size_t cap, const char *form,
                             const char *color) {
  static const struct {
    const char *form;
    const char *tmpl;
  } specials[] = {
      {"raw_ore", "Raw %s Ore"},     {"gear_small", "Small %s Gear"},
      {"wire_fine", "Fine %s Wire"}, {"rod_long", "Long %s Rod"},
      {"dust_pure", "Pure %s Dust"}, {"crystal", "%s Crystal"},
  };

  for (size_t i = 0; i < sizeof(specials) / sizeof(specials[0]); i++) {
    if (strcmp(specials[i].form, form) == 0) {
      snprintf(buf, cap, specials[i].tmpl, color);
      return;
    }
  }
  char title[64];
  size_t o = 0;
  bool wordStart = true;
  for (const char *p = form; *p != '\0' && o + 1 < sizeof(title); p++) {
    if (*p == '_') {
      title[o++] = ' ';
      wordStart = true;
    } else if (wordStart) {
      title[o++] = (char)toupper((unsigned char)*p);
      wordStart = false;
    } else {
      title[o++] = *p;
    }
  }
  title[o] = '\0';
  snprintf(buf, cap, "%s %s", color, title);
}

static void RelationFurnaceMaterial(const MaterialData *mat) {
  if (!mat->hasOre)
    return;
  char inName[192], outName[192], buf[512];
  RelationFormName(inName, sizeof(inName), "raw_ore", mat->displayName);
  RelationFormName(outName, sizeof(outName), "ingot", mat->displayName);
  snprintf(buf, sizeof(buf), "6 %s -> 1 %s", inName, outName);
  recipe(buf);
}

static void RelationWiremillMaterial(const MaterialData *mat) {
  char inName[192];
  RelationFormName(inName, sizeof(inName), "ingot", mat->displayName);
  for (size_t r = 0; r < sizeof(wireRelations) / sizeof(wireRelations[0]);
       r++) {
    const WireRelation *rel = &wireRelations[r];
    char outName[192], buf[512];
    if (rel->outWire > 0)
      snprintf(outName, sizeof(outName), "%s %dx Wire", mat->displayName,
               rel->outWire);
    else
      RelationFormName(outName, sizeof(outName), "wire_fine", mat->displayName);
    snprintf(buf, sizeof(buf), "%d %s -> %d %s | mode:%d", rel->inCount, inName,
             rel->outCount, outName, rel->mode);
    recipe(buf);
  }
}

static void RelationFluidExtractorMaterial(const MaterialData *mat) {
  char inName[192], buf[512];
  RelationFormName(inName, sizeof(inName), "ingot", mat->displayName);
  snprintf(buf, sizeof(buf), "1 %s -> 144mB molten_%s", inName, mat->name);
  recipe(buf);
}

static void RelationBenderMaterial(const MaterialData *mat) {
  char inName[192];
  RelationFormName(inName, sizeof(inName), "ingot", mat->displayName);
  for (size_t r = 0; r < sizeof(benderRelations) / sizeof(benderRelations[0]);
       r++) {
    const BenderRelation *rel = &benderRelations[r];
    char outName[192], buf[512];
    RelationFormName(outName, sizeof(outName), rel->outForm, mat->displayName);
    snprintf(buf, sizeof(buf), "%d %s -> %d %s | %ldt | mode:%d", 1, inName,
             rel->outCount, outName, RelationTicks(rel->timeMult, mat),
             rel->mode);
    recipe(buf);
  }
}

static void RelationExtruderMaterial(const MaterialData *mat) {
  char inName[192];
  RelationFormName(inName, sizeof(inName), "ingot", mat->displayName);
  for (size_t r = 0;
       r < sizeof(extruderRelations) / sizeof(extruderRelations[0]); r++) {
    const ExtruderRelation *rel = &extruderRelations[r];
    char outName[192], buf[512];
    if (rel->outForm != NULL)
      RelationFormName(outName, sizeof(outName), rel->outForm,
                       mat->displayName);
    else
      snprintf(outName, sizeof(outName), "%s %dx Wire", mat->displayName,
               rel->outWire);
    snprintf(buf, sizeof(buf), "%d %s + ~1 %s -> %d %s | %ldt", rel->inCount,
             inName, rel->mold, rel->outCount, outName,
             RelationTicks(rel->timeMult, mat));
    recipe(buf);
  }  char plateName[192], pipeName[192], pipeBuf[512];
  RelationFormName(plateName, sizeof(plateName), "plate", mat->displayName);
  RelationFormName(pipeName, sizeof(pipeName), "pipe", mat->displayName);
  snprintf(pipeBuf, sizeof(pipeBuf), "1 %s + ~1 Extruder Mold Normal Pipe -> "
                                     "1 %s",
           plateName, pipeName);
  recipe(pipeBuf);

}

static void RelationShapedMaterial(const MaterialData *mat) {
  for (size_t r = 0; r < sizeof(shapedRelations) / sizeof(shapedRelations[0]);
       r++) {
    char inName[192], outName[192], outBuf[256], keyBuf[256];
    RelationFormName(inName, sizeof(inName), shapedRelations[r].inForm,
                     mat->displayName);
    RelationFormName(outName, sizeof(outName), shapedRelations[r].outForm,
                     mat->displayName);
    snprintf(outBuf, sizeof(outBuf), "1 %s", outName);
    snprintf(keyBuf, sizeof(keyBuf), "I=%s", inName);
    const char *keys[1] = {keyBuf};
    Recipe_ParseShaped(__FILE__, __LINE__, outBuf, "III", "III", "III", keys,
                       1);
  }
}

static void RelationBumpCraftingCount(char *buf) {
  char *m = strstr(buf, " material_");
  char *numStart;
  char *numEnd;
  if (m != NULL) {
    numEnd = m;
    numStart = numEnd;
    while (numStart > buf && isdigit((unsigned char)numStart[-1]))
      numStart--;
    if (numStart == numEnd)
      return;
  } else {
    numStart = buf;
    numEnd = buf;
    while (isdigit((unsigned char)*numEnd))
      numEnd++;
    if (numEnd == buf)
      return;
  }
  long v = strtol(numStart, NULL, 10) + 1;
  char tmp[1024];
  snprintf(tmp, sizeof(tmp), "%.*s%ld%s", (int)(numStart - buf), buf, v,
           numEnd);
  snprintf(buf, 1024, "%s", tmp);
}

static void RelationVoltageTierRecipes(VoltageTier firstTier, bool withEu,
                                             bool craftingTax) {
  for (VoltageTier t = firstTier; t <= VOLT_MAX; t++) {
    const VoltageTierDef *td = VoltageTier_Get(t);
    if (td == NULL || td->ingotMaterial == NULL || td->ingotMaterial[0] == '\0')
      continue;
    const MaterialData *mat = MaterialData_Find(td->ingotMaterial);
    for (size_t i = 0;
         i < sizeof(voltageRelations) / sizeof(voltageRelations[0]); i++) {
      const VoltageRelation *rel = &voltageRelations[i];
      char buf[1024];
      int n = snprintf(buf, sizeof(buf), "%s -> %s", rel->inputs, rel->output);
      if (craftingTax) {
        RelationBumpCraftingCount(buf);
        n = (int)strlen(buf);
      }
      if (rel->timeMult > 0)
        n += snprintf(buf + n, sizeof(buf) - (size_t)n, " | %ldt",
                      RelationTicks(rel->timeMult, mat));
      if (withEu)
        n += snprintf(buf + n, sizeof(buf) - (size_t)n, " | %llueu",
                      (unsigned long long)VoltageTier_EuPerTick(t));
      if (rel->mode != 0)
        snprintf(buf + n, sizeof(buf) - (size_t)n, " | mode:%d", rel->mode);
      recipe_tier(t, buf);
    }
  }
}

RECIPE_MODULE(AssemblerRelationRecipes, "assembler", VOLT_LV) {
  RelationVoltageTierRecipes(VOLT_ULV, true, false);
  for (size_t i = 0; i < sizeof(genericRelations) / sizeof(genericRelations[0]);
       i++)
    recipe_tier(VOLT_ULV, genericRelations[i]);
  for (VoltageTier t = VOLT_LV; t <= VOLT_MAX; t++) {
    recipe_tier(t, "1 material_pipe + 1 material_ring + 1 O Ring -> "
                   "1 material_flow_tube");
    recipe_tier(t, "1 material_rod + 1 material_sheath + 1 Contact Tip + 1 "
                   "Ceramic Tube -> 1 material_probe");
    recipe_tier(t, "1 material_barrel + 1 material_base_cap + 1 O Ring + 1 "
                   "Grease -> 1 material_piston_body");
  }
  recipe_tier(VOLT_ULV, "1 Steel Ingot + 1 Steel Rod -> 1 Solid Core");
  recipe_tier(VOLT_ULV, "1 Solid Core + 1 Circuit Board -> 1 SMC Core");
  recipe_tier(VOLT_ULV, "1 Resin + 1 Quartz Dust -> 2 Molding Compound");
  recipe_tier(VOLT_ULV, "1 Copper Plate + 1 Resin -> 1 Copper Clad Laminate");
  recipe_tier(VOLT_ULV, "2 Steel Rod + 1 Glass -> 1 Pressure Sensor");
  recipe_tier(VOLT_ULV, "1 Circuit Board + 1 Tin Case + 1 Steel Plate -> 1 Plc");
  recipe_tier(VOLT_ULV, "1 Silicon Die + 1 Resin -> 1 LED Die");
  recipe_tier(VOLT_ULV, "1 Steel Rod + 1 voltage_motor + 1 material_impeller "
                        "-> 1 Agitator");
}

RECIPE_MODULE(CraftingRelationRecipes, "crafting_table", VOLT_ULV) {
  RelationVoltageTierRecipes(VOLT_ULV, false, true);
  for (VoltageTier t = VOLT_LV; t <= VOLT_MAX; t++) {
    recipe_tier(t, "2 material_pipe + 1 material_ring + 2 material_plate -> "
                   "1 material_barrel");
    recipe_tier(t, "2 material_plate + 1 material_ring + 1 material_bolt -> "
                   "1 material_base_cap");
    recipe_tier(t, "2 material_plate + 1 material_foil + 1 material_bolt + "
                   "2 Resin -> 1 material_busbar");
    recipe_tier(t, "2 material_rod + 1 material_ring + 1 material_bolt -> "
                   "1 material_cage");
    recipe_tier(t, "2 material_plate + 1 material_screw + 2 Gasket -> "
                   "1 material_case");
    recipe_tier(t, "1 material_plate + 2 material_frame + 1 material_bolt + "
                   "1 Gasket -> 1 material_casing");
    recipe_tier(t, "2 material_plate + 1 material_rollers + 1 material_bolt "
                   "-> 1 material_channel");
    recipe_tier(t, "4 material_wire_fine + 1 SMC Core + 1 Resin -> "
                   "1 material_coil");
    recipe_tier(t, "2 material_pipe + 1 material_ring + 1 O Ring -> "
                   "1 material_flow_tube");
    recipe_tier(t, "2 material_rod + 1 material_plate + 1 material_bolt + 1 "
                   "Cotter Pin -> 1 material_frame");
    recipe_tier(t, "2 material_pipe + 1 Lip Seal + 1 Mechanical Seal + 1 "
                   "Grease -> 1 material_gland");
    recipe_tier(t, "2 material_rotor + 1 material_plate + 1 material_ring + "
                   "1 Ball Bearing -> 1 material_impeller");
    recipe_tier(t, "2 material_rod + 1 Grease -> 2 material_pin");
    recipe_tier(t, "2 material_plate + 1 Extruder Mold Normal Pipe -> "
                   "1 material_pipe");
    recipe_tier(t, "2 material_barrel + 1 material_base_cap + 1 O Ring + 1 "
                   "Grease -> 1 material_piston_body");
    recipe_tier(t, "2 material_plate + 1 material_ring + 1 "
                   "material_piston_ring + 1 O Ring -> 1 material_piston_head");
    recipe_tier(t, "2 material_ring + 2 material_foil + 1 Grease -> "
                   "1 material_piston_ring");
    recipe_tier(t, "2 material_rod + 1 material_pin + 1 Lip Seal + 1 Grease "
                   "-> 1 material_piston_rod");
    recipe_tier(t, "2 material_rod + 1 material_sheath + 1 Contact Tip + 1 "
                   "Ceramic Tube -> 1 material_probe");
    recipe_tier(t, "2 material_gear + 1 material_ring + 1 Ball Bearing + 1 "
                   "Grease -> 1 material_pulley");
    recipe_tier(t, "2 material_rod + 1 material_ring + 1 Ball Bearing + 1 "
                   "Grease -> 1 material_rollers");
    recipe_tier(t, "2 material_foil + 1 material_pipe + 1 Ceramic Fibre "
                   "Insulation -> 1 material_sheath");
    recipe_tier(t, "4 material_wire_fine + 2 material_foil + 1 Resin + 1 "
                   "Ceramic Fibre Insulation -> 1 material_winding");
    recipe_tier(t, "2 Glass -> 2 material_lens");
    recipe_tier(t, "2 material_ingot -> 1 material_rod_long");
    recipe_tier(t, "3 material_wire -> 1 material_spring");
  }
  for (size_t i = 0; i < sizeof(genericRelations) / sizeof(genericRelations[0]);
       i++)
    {
      char buf[1024];
      snprintf(buf, sizeof(buf), "%s", genericRelations[i]);
      RelationBumpCraftingCount(buf);
      recipe(buf);
    }
}

RECIPE_MODULE(FurnaceRelationRecipes, "furnace", VOLT_ULV) {
  MaterialData_ForEachMaterial(RelationFurnaceMaterial);
  recipe("1 Sand -> 1 Glass");
}

RECIPE_MODULE(WiremillRelationRecipes, "wiremill", VOLT_ULV) {
  MaterialData_ForEachMaterial(RelationWiremillMaterial);
}

RECIPE_MODULE(FluidExtractorRelationRecipes, "fluid_extractor", VOLT_ULV) {
  MaterialData_ForEachMaterial(RelationFluidExtractorMaterial);
  recipe("1 Oak Log -> 2 Resin");
}

RECIPE_MODULE(BenderRelationRecipes, "bender", VOLT_ULV) {
  MaterialData_ForEachMaterial(RelationBenderMaterial);
}

RECIPE_MODULE(ExtruderRelationRecipes, "extruder", VOLT_ULV) {
  MaterialData_ForEachMaterial(RelationExtruderMaterial);
}

RECIPE_MODULE(ShapedRelationRecipes, "crafting_table", VOLT_ULV) {
  MaterialData_ForEachMaterial(RelationShapedMaterial);
}

RECIPE_MODULE(LatheRelationRecipes, "lathe", VOLT_LV) {
  for (VoltageTier t = VOLT_LV; t <= VOLT_MAX; t++) {
    recipe_tier(t, "1 material_pipe + 1 material_ring + 1 material_plate -> "
                   "1 material_barrel");
    recipe_tier(t, "1 material_rod + 1 Grease -> 2 material_pin");
    recipe_tier(t, "1 material_plate + 1 material_ring + 1 "
                   "material_piston_ring + 1 O Ring -> 1 material_piston_head");
    recipe_tier(t, "1 material_rod + 1 material_pin + 1 Lip Seal + 1 Grease "
                   "-> 1 material_piston_rod");
    recipe_tier(t, "1 material_gear + 1 material_ring + 1 Ball Bearing + 1 "
                   "Grease -> 1 material_pulley");
    recipe_tier(t, "1 material_rod + 1 material_ring + 1 Ball Bearing + 1 "
                   "Grease -> 1 material_rollers");
    recipe_tier(t, "1 material_rotor + 1 material_plate + 1 material_ring + "
                   "1 Ball Bearing -> 1 material_impeller");
    recipe_tier(t, "1 material_ingot -> 1 material_rod_long");
  }
  recipe("1 Steel Rod -> 1 Steel Shaft");
  recipe("1 Steel Rod -> 1 Steel Leadscrew");
  recipe("1 Steel Rod -> 1 Steel Linear Guide");
  recipe("1 Cast Iron Ingot -> 1 Cast Iron Headstock");
  recipe("1 Cast Iron Ingot + 1 Steel Rod -> 1 Tailstock");
  recipe("1 Steel Ingot -> 1 Steel Lathe Chuck");
  recipe("1 Copper Rod -> 2 Contact Tip");
  recipe("1 Copper Rod -> 2 Contact Pin");
  recipe("1 Oak Planks -> 2 Dowel Pin");
}

RECIPE_MODULE(WindingMachineRelationRecipes, "winding_machine", VOLT_LV) {
  for (VoltageTier t = VOLT_LV; t <= VOLT_MAX; t++) {
    recipe_tier(t, "2 material_wire_fine + 1 material_foil + 1 Resin + 1 "
                   "Ceramic Fibre Insulation -> 1 material_winding");
    recipe_tier(t, "2 material_wire_fine + 1 SMC Core + 1 Resin -> "
                   "1 material_coil");
    recipe_tier(t, "2 material_wire -> 1 material_spring");
  }
  recipe("2 Steel Rod -> 1 Steel Spring");
  recipe("2 Tin 1x Wire -> 1 Tin Spring");
  recipe("1 Kanthal 1x Wire -> 1 Kanthal Coil");
}

RECIPE_MODULE(StampingPressRelationRecipes, "stamping_press", VOLT_LV) {
  for (VoltageTier t = VOLT_LV; t <= VOLT_MAX; t++) {
    recipe_tier(t, "1 material_plate + 1 material_ring + 1 material_bolt -> "
                   "1 material_base_cap");
    recipe_tier(t, "1 material_plate + 1 material_foil + 1 material_bolt + "
                   "1 Resin -> 1 material_busbar");
    recipe_tier(t, "1 material_rod + 1 material_ring + 1 material_bolt -> "
                   "1 material_cage");
    recipe_tier(t, "1 material_plate + 1 material_screw + 1 Gasket -> "
                   "1 material_case");
    recipe_tier(t, "1 material_plate + 1 material_frame + 1 material_bolt + "
                   "1 Gasket -> 1 material_casing");
    recipe_tier(t, "1 material_plate + 1 material_rollers + 1 material_bolt "
                   "-> 1 material_channel");
    recipe_tier(t, "1 material_rod + 1 material_plate + 1 material_bolt + 1 "
                   "Cotter Pin -> 1 material_frame");
    recipe_tier(t, "1 material_foil + 1 material_pipe + 1 Ceramic Fibre "
                   "Insulation -> 1 material_sheath");
  }
  recipe("1 Steel Plate -> 1 Steel Retainer");
  recipe("1 Tin Plate -> 1 Tin Case");
  recipe("1 Steel Plate -> 1 Screens");
  recipe("1 Copper Plate -> 1 Copper Cathode Blank");
  recipe("2 Steel Plate -> 1 Steel Furnace Shell");
  recipe("1 Steel Plate -> 2 Steel Baffles");
  recipe("1 Steel Ingot -> 1 Steel I Beam");
  recipe("2 Steel Plate + 1 Steel Ingot -> 1 Extruder Mold Plate");
  recipe("2 Steel Plate + 1 Steel Ingot -> 1 Extruder Mold Rod");
  recipe("2 Steel Plate + 1 Steel Ingot -> 1 Extruder Mold Bolt");
  recipe("2 Steel Plate + 1 Steel Ingot -> 1 Extruder Mold Ring");
  recipe("2 Steel Plate + 1 Steel Ingot -> 1 Extruder Mold Gear");
  recipe("2 Steel Plate + 1 Steel Ingot -> 1 Extruder Mold Small Gear");
  recipe("2 Steel Plate + 1 Steel Ingot -> 1 Extruder Mold Rotor");
  recipe("2 Steel Plate + 1 Steel Ingot -> 1 Extruder Mold Foil");
  recipe("2 Steel Plate + 1 Steel Ingot -> 1 Extruder Mold Block");
  recipe("2 Steel Plate + 1 Steel Ingot -> 1 Extruder Mold Wire");
  recipe("2 Steel Plate + 1 Steel Ingot -> 1 Ingot Casting Mold");
  recipe("2 Steel Plate + 1 Steel Ingot -> 1 Plate Casting Mold");
  recipe("2 Steel Plate + 1 Steel Ingot -> 1 Rod Casting Mold");
}

RECIPE_MODULE(GrinderRelationRecipes, "grinder", VOLT_LV) {
  for (VoltageTier t = VOLT_LV; t <= VOLT_MAX; t++) {
    recipe_tier(t, "1 material_ring + 1 material_foil + 1 Grease -> "
                   "1 material_piston_ring");
    recipe_tier(t, "1 Glass -> 2 material_lens");
  }
  recipe("1 Steel Ingot -> 2 Steel Ball");
  recipe("1 Silicon Ingot -> 2 Silicon Die");
  recipe("1 Quartz Dust -> 1 Piezo Disc");
  recipe("1 Neodymium Ingot -> 2 Neodymium Magnet");
}

RECIPE_MODULE(HydraulicPressRelationRecipes, "hydraulic_press", VOLT_LV) {
  for (VoltageTier t = VOLT_LV; t <= VOLT_MAX; t++) {
    recipe_tier(t, "1 material_pipe + 1 Lip Seal + 1 Mechanical Seal + 1 "
                   "Grease -> 1 material_gland");
  }
  recipe("1 Cast Iron Ingot -> 1 Cast Iron Housing");
  recipe("2 Steel Ingot -> 4 Steel Grinding Balls");
  recipe("2 Molding Compound -> 1 Molded Housing");
  recipe("2 Steel Ingot + 1 Ceramic Fibre Insulation -> 1 Cryostat");
  recipe("1 Rubber -> 2 O Ring");
  recipe("1 Steel Plate + 1 Steel Pipe -> 1 Steel Gas Tank");
  recipe("1 Stainless Steel Plate + 1 Stainless Steel Pipe -> "
         "1 Stainless Steel Gas Tank");
}

RECIPE_MODULE(ChemicalReactorRelationRecipes, "chemical_reactor", VOLT_LV) {
  recipe("2 Resin -> 1 Rubber");
  recipe("1 Rubber + 1 Steel Ring -> 1 Mechanical Seal");
  recipe("1 Glass + 1 Sand -> 1 Ceramic Tube");
  recipe("1 Sand + 1 Resin -> 1 Ceramic Fibre Insulation");
  recipe("2 Rubber -> 1 Gasket");
  recipe("1 Resin + 1 Coal Dust -> 1 Grease");
}
