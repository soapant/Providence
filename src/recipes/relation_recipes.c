#include "recipes.h"
#include "module_init.h"
#include "material_data.h"
#include "strbuf.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <ctype.h>

typedef struct {
  const char *inputs;
  const char *output;
  int mode;
  double timeMult;
} VoltageRelation;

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
    {"1 material_flow_tube + 4 material_winding + 2 material_foil + 1 "
     "voltage_chip + 1 voltage_connector",
     "1 Flow Meter", 0, 0},
    {"1 Chromel 1x Wire + 1 Alumel 1x Wire + 1 material_sheath + 1 Magnesium "
     "Oxide Dust + 1 voltage_connector",
     "1 Thermocouple", 0, 0},
    {"1 LED Die + 1 Aluminium Frame + 1 material_wire + 1 Aluminium Lens + 1 "
     "Molding Compound + 1 voltage_chip",
     "1 voltage_emitter", 0, 0},
    {"1 Piezo Disc + 1 Molded Housing", "1 voltage_emitter", 1, 0},
    {"16 material_winding + 1 Solid Core + 2 Resin + 1 voltage_chip + 1 "
     "material_busbar",
     "1 voltage_field_generator", 0, 0},
    {"8 NbTi 1x Wire + 1 Solid Core + 2 Resin + 1 voltage_chip + 1 "
     "material_busbar + 1 Cryostat + 2 Ceramic Fibre Insulation",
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
    "6 Steel Ball + 1 Steel Retainer + 1 Grease -> 1 Ball Bearing",
    "1 Rubber + 1 Tin Case + 1 Tin Spring -> 1 Lip Seal",
    "2 Carbon Dust + 2 Copper 1x Wire -> 1 Resistor",
    "2 Tin Foil + 1 Resin -> 1 Capacitor",
    "1 Silicon Die + 2 Copper 1x Wire -> 1 Transistor",
    "1 Silicon Die + 1 material_wire -> 1 Diode",
    "8 Copper 1x Wire + 1 Steel Rod -> 1 Inductor",
    "4 Graphite Dust + 1 Resin -> 1 Graphite Anode",
    "2 Steel Plate + 1 Steel Rod -> 1 Steel Flotation Rotor",
    "1 Steel Pipe + 2 Steel Plate -> 1 Steel Froth Launder",
    "1 Rubber -> 1 Gasket",
    "1 Steel Ring + 2 Graphite Dust + 1 Rubber -> 1 Mechanical Seal",
    "4 Diode + 2 Copper 1x Wire -> 1 Rectifier",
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

static void RelationBumpCraftingCount(StrBuf *buf) {
  if (buf == NULL || buf->data == NULL)
    return;
  const char *text = buf->data;
  const char *material = strstr(text, " material_");
  size_t numStart;
  size_t numEnd;
  if (material != NULL) {
    numEnd = (size_t)(material - text);
    numStart = numEnd;
    while (numStart > 0 && isdigit((unsigned char)text[numStart - 1]))
      numStart--;
    if (numStart == numEnd)
      return;
  } else {
    numStart = 0;
    numEnd = 0;
    while (isdigit((unsigned char)text[numEnd]))
      numEnd++;
    if (numEnd == 0)
      return;
  }
  long value = strtol(text + numStart, NULL, 10) + 1;
  StrBuf updated;
  SB_Init(&updated);
  SB_AppendN(&updated, text, numStart);
  SB_Printf(&updated, "%ld", value);
  SB_Append(&updated, text + numEnd);
  SB_Clear(buf);
  SB_Append(buf, updated.data);
  SB_Free(&updated);
}

static void RelationVoltageTierRecipes(VoltageTier firstTier, bool withEu,
                                       bool craftingTax) {
  StrBuf buf;
  StrBuf sub;
  SB_Init(&buf);
  SB_Init(&sub);
  for (VoltageTier t = firstTier; t <= VOLT_MAX; t++) {
    const VoltageTierDef *td = VoltageTier_Get(t);
    if (td == NULL || td->ingotMaterial == NULL || td->ingotMaterial[0] == '\0')
      continue;
    const MaterialData *mat = MaterialData_Find(td->ingotMaterial);
    for (size_t i = 0;
         i < sizeof(voltageRelations) / sizeof(voltageRelations[0]); i++) {
      const VoltageRelation *rel = &voltageRelations[i];
      const char *inputs = rel->inputs;
      if (t == VOLT_ULV && strstr(rel->output, "voltage_chip") != NULL) {
        const char *die = strstr(rel->inputs, "Silicon Die");
        if (die != NULL) {
          SB_Clear(&sub);
          SB_AppendN(&sub, rel->inputs, (size_t)(die - rel->inputs));
          SB_Append(&sub, "Tin Coil");
          SB_Append(&sub, die + strlen("Silicon Die"));
          inputs = sub.data;
        }
      }
      SB_Clear(&buf);
      SB_Printf(&buf, "%s -> %s", inputs, rel->output);
      if (craftingTax)
        RelationBumpCraftingCount(&buf);
      if (rel->timeMult > 0)
        SB_Printf(&buf, " | %ldt", RelationTicks(rel->timeMult, mat));
      if (withEu)
        SB_Printf(&buf, " | %llueu",
                  (unsigned long long)VoltageTier_EuPerTick(t));
      if (rel->mode != 0)
        SB_Printf(&buf, " | mode:%d", rel->mode);
      recipe_tier(t, buf.data);
    }
  }
  SB_Free(&buf);
  SB_Free(&sub);
}

RECIPE_MODULE(AssemblerRelationRecipes, "assembler", VOLT_ULV) {
  RelationVoltageTierRecipes(VOLT_ULV, true, false);
  for (size_t i = 0; i < sizeof(genericRelations) / sizeof(genericRelations[0]);
       i++)
    recipe_tier(VOLT_ULV, genericRelations[i]);
  VOLTAGES_FOR_EACH(td) {
    recipe_tier(td->tier, "1 material_pipe + 1 material_ring + 1 O Ring -> "
                          "1 material_flow_tube");
    recipe_tier(td->tier,
                "1 material_rod + 1 material_sheath + 1 Contact Tip + 1 "
                "Ceramic Tube -> 1 material_probe");
    recipe_tier(td->tier,
                "1 material_barrel + 1 material_base_cap + 1 O Ring + 1 "
                "Grease -> 1 material_piston_body");
    recipe_tier(td->tier,
                "1 material_pipe + 1 material_ring + 1 material_plate -> "
                "1 material_barrel");
    recipe_tier(td->tier,
                "1 material_plate + 1 material_ring + 1 "
                "material_piston_ring + 1 O Ring -> 1 material_piston_head");
    recipe_tier(td->tier,
                "1 material_rod + 1 material_pin + 1 Lip Seal + 1 Grease "
                "-> 1 material_piston_rod");
    recipe_tier(td->tier,
                "1 material_gear + 1 material_ring + 1 Ball Bearing + 1 "
                "Grease -> 1 material_pulley");
    recipe_tier(td->tier,
                "1 material_rod + 1 material_ring + 1 Ball Bearing + 1 "
                "Grease -> 1 material_rollers");
    recipe_tier(td->tier,
                "1 material_rotor + 1 material_plate + 1 material_ring + "
                "1 Ball Bearing -> 1 material_impeller");
  }
  recipe_tier(VOLT_ULV, "1 Steel Ingot + 1 Steel Rod -> 1 Solid Core");
  recipe_tier(VOLT_ULV, "1 Solid Core + 1 Circuit Board -> 1 SMC Core");
  recipe_tier(VOLT_ULV, "1 Resin + 1 Silica Dust -> 2 Molding Compound");
  recipe_tier(VOLT_ULV, "1 Copper Plate + 1 Resin -> 1 Copper Clad Laminate");
  recipe_tier(VOLT_ULV, "2 Steel Rod + 1 Glass -> 1 Pressure Sensor");
  recipe_tier(VOLT_ULV,
              "1 Circuit Board + 1 Tin Case + 1 Steel Plate -> 1 Plc");
  recipe_tier(VOLT_ULV, "1 Silicon Die + 1 Resin -> 1 LED Die");
  recipe_tier(VOLT_ULV, "1 Steel Rod + 1 voltage_motor + 1 material_impeller "
                        "-> 1 Agitator");
}

RECIPE_MODULE(CraftingRelationRecipes, "crafting_table", VOLT_ULV) {
  RelationVoltageTierRecipes(VOLT_ULV, false, true);
  VOLTAGES_FOR_EACH(td) {
    recipe_tier(td->tier,
                "2 material_pipe + 1 material_ring + 2 material_plate -> "
                "1 material_barrel");
    recipe_tier(td->tier,
                "2 material_plate + 1 material_ring + 1 material_bolt -> "
                "1 material_base_cap");
    recipe_tier(td->tier,
                "2 material_plate + 1 material_foil + 1 material_bolt + "
                "2 Resin -> 1 material_busbar");
    recipe_tier(td->tier,
                "2 material_rod + 1 material_ring + 1 material_bolt -> "
                "1 material_cage");
    recipe_tier(td->tier, "2 material_plate + 1 material_screw + 2 Gasket -> "
                          "1 material_case");
    recipe_tier(td->tier,
                "1 material_plate + 2 material_frame + 1 material_bolt + "
                "1 Gasket -> 1 material_casing");
    recipe_tier(td->tier,
                "2 material_plate + 1 material_rollers + 1 material_bolt "
                "-> 1 material_channel");
    recipe_tier(td->tier, "4 material_wire_fine + 1 SMC Core + 1 Resin -> "
                          "1 material_coil");
    recipe_tier(td->tier, "2 material_pipe + 1 material_ring + 1 O Ring -> "
                          "1 material_flow_tube");
    recipe_tier(td->tier,
                "2 material_rod + 1 material_plate + 1 material_bolt + 1 "
                "Cotter Pin -> 1 material_frame");
    recipe_tier(td->tier,
                "2 material_pipe + 1 Lip Seal + 1 Mechanical Seal + 1 "
                "Grease -> 1 material_gland");
    recipe_tier(td->tier,
                "2 material_rotor + 1 material_plate + 1 material_ring + "
                "1 Ball Bearing -> 1 material_impeller");
    recipe_tier(td->tier, "2 material_rod + 1 Grease -> 2 material_pin");
    recipe_tier(td->tier,
                "2 material_barrel + 1 material_base_cap + 1 O Ring + 1 "
                "Grease -> 1 material_piston_body");
    recipe_tier(td->tier,
                "2 material_plate + 1 material_ring + 1 "
                "material_piston_ring + 1 O Ring -> 1 material_piston_head");
    recipe_tier(td->tier, "2 material_ring + 2 material_foil + 1 Grease -> "
                          "1 material_piston_ring");
    recipe_tier(td->tier,
                "2 material_rod + 1 material_pin + 1 Lip Seal + 1 Grease "
                "-> 1 material_piston_rod");
    recipe_tier(td->tier,
                "2 material_rod + 1 material_sheath + 1 Contact Tip + 1 "
                "Ceramic Tube -> 1 material_probe");
    recipe_tier(td->tier,
                "2 material_gear + 1 material_ring + 1 Ball Bearing + 1 "
                "Grease -> 1 material_pulley");
    recipe_tier(td->tier,
                "2 material_rod + 1 material_ring + 1 Ball Bearing + 1 "
                "Grease -> 1 material_rollers");
    recipe_tier(td->tier, "2 material_foil + 1 material_pipe + 1 Ceramic Fibre "
                          "Insulation -> 1 material_sheath");
    recipe_tier(td->tier,
                "4 material_wire_fine + 2 material_foil -> 1 material_winding");
    recipe_tier(td->tier, "2 material_ingot -> 1 material_rod_long");
    recipe_tier(td->tier, "3 material_wire -> 1 material_spring");
  }
  {
    StrBuf buf;
    SB_Init(&buf);
    for (size_t i = 0;
         i < sizeof(genericRelations) / sizeof(genericRelations[0]); i++) {
      SB_Clear(&buf);
      SB_Append(&buf, genericRelations[i]);
      RelationBumpCraftingCount(&buf);
      recipe(buf.data);
    }
    SB_Free(&buf);
  }
}

RECIPE_MODULE(ShapedRelationRecipes, "crafting_table", VOLT_ULV) {
  MATERIALS_FOR_EACH(mat) {
    for (size_t r = 0; r < sizeof(shapedRelations) / sizeof(shapedRelations[0]);
         r++) {
      char inName[192], outName[192];
      Material_FormName(inName, sizeof(inName), shapedRelations[r].inForm,
                        mat->name);
      Material_FormName(outName, sizeof(outName), shapedRelations[r].outForm,
                        mat->name);
      char outBuf[256], keyBuf[256];
      snprintf(outBuf, sizeof(outBuf), "1 %s", outName);
      snprintf(keyBuf, sizeof(keyBuf), "I=%s", inName);
      const char *keys[1] = {keyBuf};
      Recipe_ParseShaped(__FILE__, __LINE__, outBuf, "III", "III", "III", keys,
                         1);
    }
  }
}

RECIPE_MODULE(NuggetRecipes, "crafting_table", VOLT_ULV) {
  Recipes_ForEachMaterial(MAT_FILTER_ALL, VOLT_ULV,
                          "1 %{ingot} -> 9 %{nugget}");
}
