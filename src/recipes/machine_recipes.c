#include "recipes.h"
#include "machines.h"
#include "module_init.h"
#include <ctype.h>
#include <stdio.h>
#include <string.h>

typedef struct {
  uint8_t mechanical, structural, precision;
} MachineCompExtra;

static const MachineCompExtra kMachineCompExtra[VOLT_COUNT] = {
    [VOLT_ULV] = {0, 0, 0},  [VOLT_LV] = {1, 1, 0},   [VOLT_MV] = {2, 1, 1},
    [VOLT_HV] = {3, 2, 1},   [VOLT_EV] = {4, 2, 2},   [VOLT_IV] = {5, 3, 2},
    [VOLT_LUV] = {6, 3, 3},  [VOLT_ZPM] = {7, 4, 3},  [VOLT_UV] = {8, 4, 4},
    [VOLT_UHV] = {9, 5, 4},  [VOLT_UEV] = {10, 5, 5}, [VOLT_UIV] = {11, 6, 5},
    [VOLT_UMV] = {12, 6, 6}, [VOLT_UXV] = {13, 7, 6}, [VOLT_OPV] = {14, 7, 7},
    [VOLT_MAX] = {15, 8, 7},
};

typedef enum {
  COMP_BUCKET_NONE = 0,
  COMP_BUCKET_MECHANICAL,
  COMP_BUCKET_STRUCTURAL,
  COMP_BUCKET_PRECISION,
} CompBucket;

static CompBucket MachineCompBucket(const char *token) {
  if (token == NULL)
    return COMP_BUCKET_NONE;
  static const char *const mechanical[] = {
      "voltage_motor", "voltage_pump", "voltage_piston", "voltage_robot_arm",
      "voltage_conveyor"};
  static const char *const precision[] = {"voltage_sensor", "voltage_emitter",
                                          "voltage_breaker",
                                          "voltage_contactor", "voltage_fuse"};
  static const char *const structural[] = {"material_plate",   "material_frame",
                                           "material_channel", "material_gear",
                                           "material_rod",     "material_pipe"};
  for (size_t i = 0; i < sizeof(mechanical) / sizeof(mechanical[0]); i++)
    if (strcmp(token, mechanical[i]) == 0)
      return COMP_BUCKET_MECHANICAL;
  for (size_t i = 0; i < sizeof(precision) / sizeof(precision[0]); i++)
    if (strcmp(token, precision[i]) == 0)
      return COMP_BUCKET_PRECISION;
  for (size_t i = 0; i < sizeof(structural) / sizeof(structural[0]); i++)
    if (strcmp(token, structural[i]) == 0)
      return COMP_BUCKET_STRUCTURAL;
  return COMP_BUCKET_NONE;
}

typedef struct {
  char part[64];
  int add;
} MachinePartExtra;

static void MachineCollectBucketParts(const char *inputs, CompBucket bucket,
                                      MachinePartExtra *parts, int *count,
                                      int maxCount) {
  const char *p = inputs;
  while (*p != '\0') {
    if (strncmp(p, "voltage_", 8) == 0 || strncmp(p, "material_", 9) == 0) {
      const char *start = p;
      while (*p != '\0' && (isalnum((unsigned char)*p) || *p == '_'))
        p++;
      size_t len = (size_t)(p - start);
      if (len < 64) {
        char token[64];
        memcpy(token, start, len);
        token[len] = '\0';
        if (MachineCompBucket(token) == bucket) {
          bool seen = false;
          for (int i = 0; i < *count; i++)
            if (strcmp(parts[i].part, token) == 0)
              seen = true;
          if (!seen && *count < maxCount) {
            snprintf(parts[*count].part, sizeof(parts[*count].part), "%s",
                     token);
            parts[*count].add = 0;
            (*count)++;
          }
        }
      }
    } else {
      p++;
    }
  }
}

static void MachineAssignBucketExtras(MachinePartExtra *parts, int count,
                                      int extra) {
  if (count <= 0)
    return;
  int base = extra / count;
  int rem = extra % count;
  for (int i = 0; i < count; i++)
    parts[i].add = base + (i < rem ? 1 : 0);
}

static bool MachineTermToken(const char *term, char *out, size_t cap) {
  const char *p = strstr(term, "voltage_");
  const char *q = strstr(term, "material_");
  if (p == NULL || (q != NULL && q < p))
    p = q;
  if (p == NULL)
    return false;
  size_t n = 0;
  while (p[n] != '\0' && n + 1 < cap &&
         (isalnum((unsigned char)p[n]) || p[n] == '_')) {
    out[n] = p[n];
    n++;
  }
  out[n] = '\0';
  return n > 0;
}

static int MachinePartExtraFor(MachinePartExtra extras[3][32],
                               const int counts[3], const char *token) {
  for (int b = 0; b < 3; b++)
    for (int i = 0; i < counts[b]; i++)
      if (strcmp(extras[b][i].part, token) == 0)
        return extras[b][i].add;
  return 0;
}

static bool MachineTermBody(const char *term, char *out, size_t cap) {
  if (term == NULL || out == NULL || cap == 0)
    return false;
  const char *p = term;
  if (*p == '~')
    return false;
  if (isdigit((unsigned char)*p))
    strtol(p, (char **)&p, 10);
  while (*p == ' ')
    p++;
  if (*p == '\0')
    return false;
  snprintf(out, cap, "%.*s", (int)(cap - 1), p);
  return true;
}

static void MachineCollectOtherParts(const char *inputs,
                                     MachinePartExtra *parts, int *count,
                                     int maxCount) {
  const char *p = inputs;
  while (*p != '\0') {
    const char *end = strchr(p, '+');
    const char *start = p;
    const char *stop = end != NULL ? end : p + strlen(p);
    while (start < stop && isspace((unsigned char)*start))
      start++;
    while (stop > start && isspace((unsigned char)stop[-1]))
      stop--;
    char term[512];
    size_t len = (size_t)(stop - start);
    size_t n = len < sizeof(term) - 1 ? len : sizeof(term) - 1;
    memcpy(term, start, n);
    term[n] = '\0';
    if (strstr(term, "mB") == NULL && strstr(term, "mb") == NULL) {
      char body[128];
      if (MachineTermBody(term, body, sizeof(body)) &&
          strncmp(body, "voltage_", 8) != 0 && body[0] != '#' &&
          strncmp(body, "tool:", 5) != 0) {
        bool seen = false;
        for (int i = 0; i < *count; i++)
          if (strcmp(parts[i].part, body) == 0)
            seen = true;
        if (!seen && *count < maxCount) {
          snprintf(parts[*count].part, sizeof(parts[*count].part), "%.63s",
                   body);
          parts[*count].add = 0;
          (*count)++;
        }
      }
    }
    if (end == NULL)
      break;
    p = end + 1;
  }
}

static int MachineOtherExtraFor(const MachinePartExtra *parts, int count,
                                const char *body) {
  for (int i = 0; i < count; i++)
    if (parts[i].add > 0 && strcmp(parts[i].part, body) == 0)
      return parts[i].add;
  return 0;
}

static void MachineTermAddCount(const char *term, int add, char *out,
                                size_t cap) {
  if (add <= 0) {
    snprintf(out, cap, "%s", term);
    return;
  }
  const char *p = term;
  bool tilde = false;
  if (*p == '~') {
    tilde = true;
    p++;
  }
  long count = 1;
  if (isdigit((unsigned char)*p))
    count = strtol(p, (char **)&p, 10);
  while (*p == ' ')
    p++;
  char rest[512];
  snprintf(rest, sizeof(rest), "%s", p);
  snprintf(out, cap, "%s%ld %.200s", tilde ? "~" : "", count + add, rest);
}

static void MachineRecipeTierInputs(const char *inputs, VoltageTier tier,
                                    char *out, size_t cap) {
  snprintf(out, cap, "%s", inputs);
  if (tier <= VOLT_ULV || tier >= VOLT_COUNT)
    return;
  const MachineCompExtra *extra = &kMachineCompExtra[tier];
  MachinePartExtra parts[3][32];
  int counts[3] = {0};
  memset(parts, 0, sizeof(parts));
  MachineCollectBucketParts(inputs, COMP_BUCKET_MECHANICAL, parts[0],
                            &counts[0], 32);
  MachineCollectBucketParts(inputs, COMP_BUCKET_STRUCTURAL, parts[1],
                            &counts[1], 32);
  MachineCollectBucketParts(inputs, COMP_BUCKET_PRECISION, parts[2], &counts[2],
                            32);
  MachineAssignBucketExtras(parts[0], counts[0], extra->mechanical);
  MachineAssignBucketExtras(parts[1], counts[1], extra->structural);
  MachineAssignBucketExtras(parts[2], counts[2], extra->precision);

  MachinePartExtra other[32];
  int otherCount = 0;
  memset(other, 0, sizeof(other));
  MachineCollectOtherParts(inputs, other, &otherCount, 32);
  int kept = 0;
  for (int i = 0; i < otherCount; i++)
    if (MachinePartExtraFor(parts, counts, other[i].part) == 0)
      other[kept++] = other[i];
  otherCount = kept;
  int otherUsed = otherCount < 2 ? otherCount : 2;
  if (otherUsed > 0) {
    int base = extra->mechanical / otherUsed;
    int rem = extra->mechanical % otherUsed;
    for (int i = 0; i < otherUsed; i++)
      other[i].add = base + (i < rem ? 1 : 0);
  }

  size_t used = 0;
  out[0] = '\0';
  const char *p = inputs;
  while (*p != '\0') {
    const char *end = strchr(p, '+');
    const char *start = p;
    const char *stop = end != NULL ? end : p + strlen(p);
    while (start < stop && isspace((unsigned char)*start))
      start++;
    while (stop > start && isspace((unsigned char)stop[-1]))
      stop--;
    size_t len = (size_t)(stop - start);
    char term[512];
    size_t n = len < sizeof(term) - 1 ? len : sizeof(term) - 1;
    memcpy(term, start, n);
    term[n] = '\0';
    int add = 0;
    char token[64];
    if (MachineTermToken(term, token, sizeof(token)))
      add += MachinePartExtraFor(parts, counts, token);
    char body[128];
    if (MachineTermBody(term, body, sizeof(body)))
      add += MachineOtherExtraFor(other, otherCount, body);
    if (add > 0) {
      char rewritten[512];
      MachineTermAddCount(term, add, rewritten, sizeof(rewritten));
      snprintf(term, sizeof(term), "%s", rewritten);
    }
    int written =
        snprintf(out + used, cap - used, "%s%s", used > 0 ? " + " : "", term);
    if (written > 0) {
      used += (size_t)written;
      if (used >= cap)
        used = cap - 1;
    }
    if (end == NULL)
      break;
    p = end + 1;
  }
}

static void MachineRecipeTier(VoltageTier tier, const char *baseName,
                              const char *inputs, bool ulvEu) {
  char buf[8192];
  char tierInputs[2048];
  char fullInputs[4096];
  MachineRecipeTierInputs(inputs, tier, tierInputs, sizeof(tierInputs));
  snprintf(fullInputs, sizeof(fullInputs),
           "%s + 1 voltage_circuit + 1 voltage_machine_hull", tierInputs);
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
      {"Input Bus", "Crate", 'C'},
      {"Output Bus", "Crate", 'C'},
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
      {"Input Bus", "Crate", 1},
      {"Output Bus", "Crate", 2},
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

  MachineRecipeRange(
      "Dye Vat", "4 Steel Plate + 2 Glass + 1 Agitator + 1 Gasket", assembler);
  MachineRecipeSingle("Fluid Cell Buffer",
                      "2 Steel Plate + 2 Glass + 1 Fluid Cell + 1 ULV Circuit");

  MachineRecipeSingle("Burner Generator",
                      "1 Steel Gas Tank + 1 voltage_motor + "
                      "1 material_busbar + 1 Gasket + 1 voltage_breaker + 1 "
                      "voltage_circuit + 1 voltage_machine_hull + 1 ULV Fuse + "
                      "1 ULV Contactor");

  MachineRecipeSingle("Burner Miner",
                      "4 Iron Plate + 1 Iron Pipe + "
                      "2 Iron Rod + 2 Iron Gear + 2 Plain Bushing + "
                      "1 Cotter Pin + 1 ULV Circuit");
  MachineRecipeRange(
      "Electric Furnace",
      "1 Steel Furnace Shell + 1 Graphite Coil + 1 Ceramic Tiles + 1 Ceramic "
      "Fibre Insulation + 1 voltage_contactor + 1 material_busbar + 1 ULV Fuse",
      assembler);

  MachineRecipeRange("Bender",
                     "2 material_channel + 1 Steel I Beam + 1 voltage_piston + "
                     "1 voltage_motor + 1 Steel Linear Guide + "
                     "1 voltage_robot_arm",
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

  MachineRecipeSingle("Void Conduit",
                      "2 Tin Channel + 2 Steel Pipe + 2 Gasket + "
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
                     "material_gear + 1 Grease + 2 Steel Linear Guide + "
                     "1 voltage_robot_arm",
                     assembler);
  MachineRecipeRange(
      "Extruder",
      "1 voltage_motor + 1 material_gear + 1 Steel Leadscrew + 1 material_pipe "
      "+ 1 material_coil + 1 voltage_robot_arm",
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
      "material_busbar + 1 Gasket + 1 Level Sensor + 1 voltage_robot_arm",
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
                     "Lip Seal + 1 material_rod + 1 voltage_robot_arm",
                     assembler);
  MachineRecipeRange("Magnetic Separator",
                     "2 material_coil + 1 voltage_robot_arm + 1 "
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
      "1 Steel Gas Tank + 1 Steel Baffles + 1 Agitator + 1 voltage_robot_arm +"
      "1 voltage_pump + 1 Level Sensor + 1 Lip Seal",
      assembler);
  MachineRecipeRange("Fluid Heater",
                     "1 material_frame + 1 material_coil + 1 material_pipe + 1 "
                     "voltage_pump + 1 Ceramic Fibre Insulation",
                     assembler);
  MachineRecipeRange(
      "Assembler",
      "3 voltage_robot_arm + 2 voltage_conveyor + 2 material_channel + 1 Plc + "
      "5 material_busbar + 2 voltage_breaker",
      assembler);
  MachineRecipeRange("Crystal Puller",
                     "1 Steel Gas Tank + 2 Ceramic Fibre Insulation +"
                     "2 voltage_motor + 1 Steel Leadscrew + 1 voltage_pump +"
                     "1 Plc + 1 voltage_robot_arm",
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
