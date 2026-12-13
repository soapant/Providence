#include "recipes.h"
#include "module_init.h"
#include "material_data.h"
#include <stdio.h>
#include <math.h>
#include <ctype.h>

typedef struct {
  const char *inputs;
  const char *output;
  int mode;
  double timeMult;
} GenVoltageRelation;

static const GenVoltageRelation genVoltageRelations[] = {
    {"1 SMC Core + 6 material_winding + 1 material_cage + 1 Steel Shaft + 1 Cast Iron Housing + 2 Ball Bearing + 1 Resin", "1 voltage_motor", 0, 0},
    {"1 material_barrel + 1 material_piston_rod + 1 material_piston_head + 1 material_base_cap + 1 material_gland + 2 Lip Seal", "1 voltage_piston", 0, 0},
    {"1 material_piston_body + 3 material_piston_ring + 1 material_pin", "1 voltage_piston", 1, 0},
    {"1 material_casing + 1 material_impeller + 1 Steel Shaft + 1 Mechanical Seal + 2 Ball Bearing + 1 voltage_motor", "1 voltage_pump", 0, 0},
    {"2 material_channel + 2 material_rollers + 2 Steel Shaft + 4 Ball Bearing + 2 material_pulley + 1 material_gear + 1 voltage_motor", "1 voltage_conveyor", 0, 0},
    {"1 Molded Housing + 2 Contact Tip + 2 material_busbar + 4 material_winding + 1 Solid Core + 2 material_plate + 1 Steel Spring", "1 voltage_contactor", 0, 0},
    {"1 material_wire + 1 Ceramic Tube + 1 Quartz Dust + 2 Brass Ring", "1 voltage_fuse", 0, 0},
    {"2 Contact Pin + 1 material_casing + 1 Molded Housing", "1 voltage_connector", 0, 0},
    {"1 Silicon Die + 1 material_frame + 1 material_wire + 1 Molding Compound + 1 material_casing", "1 voltage_chip", 0, 0},
    {"1 material_probe + 1 voltage_chip + 1 voltage_connector + 1 Resin", "1 Level Sensor", 0, 0},
    {"1 material_flow_tube + 4 material_winding + 2 Platinum Foil + 1 voltage_chip + 1 voltage_connector", "1 Flow Meter", 0, 0},
    {"1 Chromel 1x Wire + 1 Alumel 1x Wire + 1 material_sheath + 1 Magnesium Oxide Dust + 1 voltage_connector", "1 Thermocouple", 0, 0},
    {"1 LED Die + 1 Aluminium Frame + 1 Gold 1x Wire + 1 Aluminium Lens + 1 Molding Compound + 1 voltage_chip", "1 voltage_emitter", 0, 0},
    {"1 Piezo Disc + 1 Molded Housing", "1 voltage_emitter", 1, 0},
    {"16 material_winding + 1 Solid Core + 2 Resin + 1 voltage_chip + 1 material_busbar", "1 voltage_field_generator", 0, 0},
    {"8 NbTi 1x Wire + 1 Solid Core + 2 Resin + 1 voltage_chip + 1 material_busbar + 1 Cryostat + 2 Ceramic Fibre Insulation + 200mB helium", "1 voltage_field_generator", 1, 0},
};

static const char *const genGenericRelations[] = {
    "1 Copper Clad Laminate + 1 material_wire + 2 Solder 1x Wire + 50mB ferric_chloride -> 1 Circuit Board",
    "6 Steel Ball + 1 Steel Retainer + 1 Grease -> 1 Ball Bearing",
    "1 Rubber + 1 Tin Case + 1 Tin Spring -> 1 Lip Seal",
};

static long GenRelationTicks(double timeMult, const MaterialData *mat) {
  double tv = mat != NULL && mat->timeValue > 0 ? mat->timeValue : 1.0;
  long t = (long)llrint(20.0 * timeMult * tv);
  return t < 1 ? 1 : t;
}

RECIPE_MODULE(GenAssemblerRecipes, "assembler", VOLT_LV) {
  MaterialData_Load("core/material_data.json");
  for (VoltageTier t = VOLT_ULV; t <= VOLT_MAX; t++) {
    const VoltageTierDef *td = VoltageTier_Get(t);
    if (td == NULL || td->ingotMaterial == NULL ||
        td->ingotMaterial[0] == '\0')
      continue;
    const MaterialData *mat = MaterialData_Find(td->ingotMaterial);
    for (size_t i = 0; i < sizeof(genVoltageRelations) /
                               sizeof(genVoltageRelations[0]);
         i++) {
      const GenVoltageRelation *rel = &genVoltageRelations[i];
      char buf[1024];
      int n = snprintf(buf, sizeof(buf), "%s -> %s", rel->inputs, rel->output);
      if (rel->timeMult > 0)
        n += snprintf(buf + n, sizeof(buf) - (size_t)n, " | %ldt",
                      GenRelationTicks(rel->timeMult, mat));
      n += snprintf(buf + n, sizeof(buf) - (size_t)n, " | %llueu",
                    (unsigned long long)VoltageTier_EuPerTick(t));
      if (rel->mode != 0)
        snprintf(buf + n, sizeof(buf) - (size_t)n, " | mode:%d", rel->mode);
      recipe_tier(t, buf);
    }
  }
  for (size_t i = 0; i < sizeof(genGenericRelations) /
                             sizeof(genGenericRelations[0]);
       i++)
    recipe_tier(VOLT_ULV, genGenericRelations[i]);
}

RECIPE_MODULE(GenCraftingRecipes, "crafting_table", VOLT_ULV) {
  recipe("1 SMC Core + 6 Tin Winding + 1 Tin Cage + 1 Steel Shaft + 1 Cast Iron Housing + 2 Ball Bearing + 1 Resin -> 1 ULV Electric Motor");
  recipe("1 SMC Core + 6 Tin Winding + 2 Neodymium Magnet + 1 Steel Shaft + 1 Cast Iron Housing + 2 Ball Bearing + 1 Resin -> 1 ULV Electric Motor");
  recipe("1 Tin Barrel + 1 Tin Piston Rod + 1 Tin Piston Head + 1 Tin Base Cap + 1 Tin Gland + 2 Lip Seal -> 1 ULV Electric Piston");
  recipe("1 Tin Piston Body + 3 Tin Piston Ring + 1 Tin Pin -> 1 ULV Electric Piston");
  recipe("1 Tin Casing + 1 Tin Impeller + 1 Steel Shaft + 1 Mechanical Seal + 2 Ball Bearing + 1 ULV Electric Motor -> 1 ULV Electric Pump");
  recipe("2 Tin Channel + 2 Tin Rollers + 2 Steel Shaft + 4 Ball Bearing + 2 Tin Pulley + 1 Tin Gear + 1 ULV Electric Motor -> 1 ULV Conveyor Module");
  recipe("1 Molded Housing + 2 Contact Tip + 2 Tin Busbar + 4 Tin Winding + 1 Solid Core + 2 Tin Plate + 1 Steel Spring -> 1 ULV Contactor");
  recipe("1 Tin 1x Wire + 1 Ceramic Tube + 1 Quartz Dust + 2 Brass Ring -> 1 ULV Fuse");
  recipe("2 Contact Pin + 1 Tin Casing + 1 Molded Housing -> 1 ULV Connector");
  recipe("1 Silicon Die + 1 Tin Frame + 1 Tin 1x Wire + 1 Molding Compound + 1 Tin Casing -> 1 ULV Chip");
  recipe("1 Tin Probe + 1 ULV Chip + 1 ULV Connector + 1 Resin -> 1 Level Sensor");
  recipe("1 Tin Flow Tube + 4 Tin Winding + 2 Platinum Foil + 1 ULV Chip + 1 ULV Connector -> 1 Flow Meter");
  recipe("1 Chromel 1x Wire + 1 Alumel 1x Wire + 1 Tin Sheath + 1 Magnesium Oxide Dust + 1 ULV Connector -> 1 Thermocouple");
  recipe("1 LED Die + 1 Aluminium Frame + 1 Gold 1x Wire + 1 Aluminium Lens + 1 Molding Compound + 1 ULV Chip -> 1 ULV Emitter");
  recipe("1 Piezo Disc + 1 Molded Housing -> 1 ULV Emitter");
  recipe("16 Tin Winding + 1 Solid Core + 2 Resin + 1 ULV Chip + 1 Tin Busbar -> 1 ULV Field Generator");
  recipe("8 NbTi 1x Wire + 1 Solid Core + 2 Resin + 1 ULV Chip + 1 Tin Busbar + 1 Cryostat + 2 Ceramic Fibre Insulation + 200mB helium -> 1 ULV Field Generator");
  for (size_t i = 0; i < sizeof(genGenericRelations) /
                             sizeof(genGenericRelations[0]);
       i++)
    recipe(genGenericRelations[i]);
}

static void GenFormName(char *buf, size_t cap, const char *form,
                        const char *color) {
  static const struct {
    const char *form;
    const char *tmpl;
  } specials[] = {
      {"raw_ore", "Raw %s Ore"},
      {"gear_small", "Small %s Gear"},
      {"wire_fine", "Fine %s Wire"},
      {"rod_long", "Long %s Rod"},
      {"dust_pure", "Pure %s Dust"},
      {"crystal", "%s Crystal"},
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

RECIPE_MODULE(GenFurnaceRecipes, "furnace", VOLT_ULV) {
  MaterialData_Load("core/material_data.json");
  for (int i = 0; i < MaterialData_Count(); i++) {
    const MaterialData *mat = MaterialData_Get(i);
    if (mat == NULL || !mat->hasOre)
      continue;
    char inName[192], outName[192], buf[512];
    GenFormName(inName, sizeof(inName), "raw_ore", mat->displayName);
    GenFormName(outName, sizeof(outName), "ingot", mat->displayName);
    snprintf(buf, sizeof(buf), "6 %s -> 1 %s", inName, outName);
    recipe(buf);
  }
}

typedef struct {
  int inCount;
  int outWire;
  int outCount;
  int mode;
} GenWireRelation;

static const GenWireRelation genWireRelations[] = {
    {1, 1, 2, 1},  {1, 2, 1, 2}, {1, 0, 8, 3},   {2, 4, 1, 4},
    {4, 8, 1, 8},  {8, 16, 1, 16}, {16, 32, 1, 32}, {32, 64, 1, 64},
};

RECIPE_MODULE(GenWiremillRecipes, "wiremill", VOLT_ULV) {
  MaterialData_Load("core/material_data.json");
  for (int i = 0; i < MaterialData_Count(); i++) {
    const MaterialData *mat = MaterialData_Get(i);
    if (mat == NULL)
      continue;
    char inName[192];
    GenFormName(inName, sizeof(inName), "ingot", mat->displayName);
    for (size_t r = 0; r < sizeof(genWireRelations) /
                                  sizeof(genWireRelations[0]);
         r++) {
      const GenWireRelation *rel = &genWireRelations[r];
      char outName[192], buf[512];
      if (rel->outWire > 0)
        snprintf(outName, sizeof(outName), "%s %dx Wire", mat->displayName,
                 rel->outWire);
      else
        GenFormName(outName, sizeof(outName), "wire_fine", mat->displayName);
      snprintf(buf, sizeof(buf), "%d %s -> %d %s | mode:%d", rel->inCount,
               inName, rel->outCount, outName, rel->mode);
      recipe(buf);
    }
  }
}

RECIPE_MODULE(GenFluidExtractorRecipes, "fluid_extractor", VOLT_ULV) {
  MaterialData_Load("core/material_data.json");
  for (int i = 0; i < MaterialData_Count(); i++) {
    const MaterialData *mat = MaterialData_Get(i);
    if (mat == NULL)
      continue;
    char inName[192], buf[512];
    GenFormName(inName, sizeof(inName), "ingot", mat->displayName);
    snprintf(buf, sizeof(buf), "1 %s -> 144mB molten_%s", inName, mat->name);
    recipe(buf);
  }
}

typedef struct {
  const char *outForm;
  int outCount;
  int mode;
  double timeMult;
} GenBenderRelation;

static const GenBenderRelation genBenderRelations[] = {
    {"plate", 1, 1, 1.0},
    {"foil", 8, 10, 0.5},
};

RECIPE_MODULE(GenBenderRecipes, "bender", VOLT_ULV) {
  MaterialData_Load("core/material_data.json");
  for (int i = 0; i < MaterialData_Count(); i++) {
    const MaterialData *mat = MaterialData_Get(i);
    if (mat == NULL)
      continue;
    char inName[192];
    GenFormName(inName, sizeof(inName), "ingot", mat->displayName);
    for (size_t r = 0; r < sizeof(genBenderRelations) /
                                  sizeof(genBenderRelations[0]);
         r++) {
      const GenBenderRelation *rel = &genBenderRelations[r];
      char outName[192], buf[512];
      GenFormName(outName, sizeof(outName), rel->outForm, mat->displayName);
      snprintf(buf, sizeof(buf), "%d %s -> %d %s | %ldt | mode:%d", 1,
               inName, rel->outCount, outName,
               GenRelationTicks(rel->timeMult, mat), rel->mode);
      recipe(buf);
    }
  }
}

typedef struct {
  const char *outForm;
  int inCount;
  int outCount;
  int outWire;
  double timeMult;
  const char *mold;
} GenExtruderRelation;

static const GenExtruderRelation genExtruderRelations[] = {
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

RECIPE_MODULE(GenExtruderRecipes, "extruder", VOLT_ULV) {
  MaterialData_Load("core/material_data.json");
  for (int i = 0; i < MaterialData_Count(); i++) {
    const MaterialData *mat = MaterialData_Get(i);
    if (mat == NULL)
      continue;
    char inName[192];
    GenFormName(inName, sizeof(inName), "ingot", mat->displayName);
    for (size_t r = 0; r < sizeof(genExtruderRelations) /
                                  sizeof(genExtruderRelations[0]);
         r++) {
      const GenExtruderRelation *rel = &genExtruderRelations[r];
      char outName[192], buf[512];
      if (rel->outForm != NULL)
        GenFormName(outName, sizeof(outName), rel->outForm, mat->displayName);
      else
        snprintf(outName, sizeof(outName), "%s %dx Wire", mat->displayName,
                 rel->outWire);
      snprintf(buf, sizeof(buf), "%d %s + ~1 %s -> %d %s | %ldt",
               rel->inCount, inName, rel->mold, rel->outCount, outName,
               GenRelationTicks(rel->timeMult, mat));
      recipe(buf);
    }
  }
}

typedef struct {
  const char *inForm;
  const char *outForm;
} GenShapedRelation;

static const GenShapedRelation genShapedRelations[] = {
    {"ingot", "block"},
    {"nugget", "ingot"},
};

RECIPE_MODULE(GenShapedRecipes, "crafting_table", VOLT_ULV) {
  MaterialData_Load("core/material_data.json");
  for (int i = 0; i < MaterialData_Count(); i++) {
    const MaterialData *mat = MaterialData_Get(i);
    if (mat == NULL)
      continue;
    for (size_t r = 0; r < sizeof(genShapedRelations) /
                                  sizeof(genShapedRelations[0]);
         r++) {
      char inName[192], outName[192], outBuf[256], keyBuf[256];
      GenFormName(inName, sizeof(inName), genShapedRelations[r].inForm,
                  mat->displayName);
      GenFormName(outName, sizeof(outName), genShapedRelations[r].outForm,
                  mat->displayName);
      snprintf(outBuf, sizeof(outBuf), "1 %s", outName);
      snprintf(keyBuf, sizeof(keyBuf), "I=%s", inName);
      const char *keys[1] = {keyBuf};
      Recipe_ParseShaped(__FILE__, __LINE__, outBuf, "III", "III", "III",
                         keys, 1);
    }
  }
}
