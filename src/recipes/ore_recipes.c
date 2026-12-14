#include "recipes.h"
#include "module_init.h"
#include "material_data.h"
#include "energy_tier.h"
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

typedef struct {
  const char *id;
  const char *machine;
  const char *when;
  const char *inputs;
  const char *outputs;
} RouteStep;

typedef struct {
  const char *process;
  bool purifier;
  const char *solutionMachine;
  const char *solutionMode;
  const char *solutionInputs;
  const char *solutionOutputs;
  const RouteStep *steps;
  int stepCount;
} RouteDef;

typedef struct {
  const char *machine;
  int offset;
} StageOffset;

typedef struct {
  char key[64];
  char value[192];
} RecipeVar;

typedef struct {
  RecipeVar vars[80];
  int varCount;
} Vars;

static const RouteStep route_roast_steps[] = {
  {"roast", "roaster", "",
   "1 {concentrated} + {gas} mB oxygen", "{ymult} {impure} + {gas2_3} mB sulfur_dioxide"},
};
static const RouteStep route_reduce_steps[] = {
  {"reduce", "reduction_furnace", "",
   "1 {concentrated} + 1 Carbon Dust", "{ymult} {impure} + 1 Slag Dust + {gas_half} mB carbon_dioxide"},
};
static const RouteStep route_sinter_steps[] = {
  {"sinter", "roaster", "",
   "1 {concentrated}", "{ymult} {impure}"},
};
static const RouteStep route_crystallize_steps[] = {
  {"calcine", "roaster", "",
   "1 {crystal}", "1 {pure} + {gas_half} mB steam"},
};
static const RouteStep route_dissolve_steps[] = {
};
static const RouteStep route_cyanide_steps[] = {
  {"cyanide", "chemical_reactor", "",
   "1 {concentrated} + {gas} mB cyanide_solution + {gas_half} mB oxygen", "{ymult} {impure} + {gas} mB tailings"},
};
static const RouteStep route_chloride_steps[] = {
  {"chloride", "chemical_reactor", "",
   "1 {concentrated} + {gas} mB hydrochloric_acid + {gas_half} mB chlorine", "{ymult} {impure} + {gas} mB tailings"},
};
static const RouteStep route_clean_steps[] = {
  {"clean", "roaster", "",
   "1 {concentrated}", "{ymult} {impure}"},
};
static const RouteStep route_kroll_steps[] = {
  {"chlorinate", "chemical_reactor", "",
   "1 {concentrated} + {gas} mB chlorine + 1 Carbon Dust", "{gas} mB {tetrachloride} + {gas} mB carbon_monoxide"},
  {"purify_tetrachloride", "distillation_column", "",
   "{gas} mB {tetrachloride}", "{gas_9_10} mB {tetrachloride} + {gas_1_10} mB acid_tailings"},
  {"kroll", "chemical_reactor", "",
   "{gas} mB {tetrachloride} + {gas_half} mB molten_magnesium", "{ymult} {impure} + {gas_half} mB magnesium_chloride"},
  {"sponge_wash", "chemical_reactor", "",
   "1 {impure} + {gas_half} mB hydrochloric_acid", "1 {pure} + {gas_half} mB spent_lye"},
};
static const RouteStep route_coke_steps[] = {
  {"coke", "coke_oven", "",
   "1 {concentrated}", "{ymult} {pure} + {gas_half} mB tar"},
};
static const RouteStep route_coal_coke_steps[] = {
  {"coke", "coke_oven", "",
   "1 {concentrated}", "{ymult} Coke Dust + {gas_half} mB tar"},
};
static const RouteStep route_mercury_roast_steps[] = {
  {"roast", "roaster", "",
   "1 {concentrated} + {gas} mB oxygen", "1000 mB mercury + {gas2_3} mB sulfur_dioxide"},
};
static const RouteStep route_blast_steps[] = {
  {"blast", "smelter", "",
   "1 {concentrated} + 1 Carbon Dust", "1000 mB {molten} + 1 Slag Dust + {gas_half} mB carbon_dioxide"},
};
static const RouteStep route_zinc_leach_steps[] = {
  {"roast", "roaster", "",
   "1 {concentrated} + {gas} mB oxygen", "{ymult} {impure} + {gas2_3} mB sulfur_dioxide"},
  {"leach", "chemical_reactor", "",
   "1 {impure} + {gas} mB sulfuric_acid", "{gas} mB zinc_sulfate_solution + 1 Slag Dust"},
  {"electrowin", "electrolyzer", "",
   "{gas} mB zinc_sulfate_solution", "{ymult} {pure} + {gas_half} mB sulfuric_acid + {gas_half} mB oxygen"},
};
static const RouteStep route_copper_smelting_steps[] = {
  {"matte", "smelter", "",
   "1 {concentrated} + 1 Sand", "{ymult} {impure} + 1 Slag Dust + {gas_half} mB sulfur_dioxide"},
  {"convert", "roaster", "",
   "1 {impure} + {gas} mB oxygen", "{ymult} {pure} + {gas_half} mB sulfur_dioxide"},
  {"acid_leach", "chemical_reactor", "",
   "1 {impure} + {gas} mB sulfuric_acid + {gas_quarter} mB oxygen", "{gas} mB copper_sulfate_solution + 1 Slag Dust"},
  {"electrowin", "electrolyzer", "",
   "{gas} mB copper_sulfate_solution", "{ymult} {pure} + {gas_half} mB sulfuric_acid + {gas_quarter} mB oxygen"},
};
static const RouteStep route_nickel_smelting_steps[] = {
  {"matte", "smelter", "",
   "1 {concentrated} + 1 Sand", "{ymult} {impure} + 1 Slag Dust + {gas_half} mB sulfur_dioxide"},
  {"convert", "roaster", "",
   "1 {impure} + {gas} mB oxygen", "1 {impure} + {gas_third} mB sulfur_dioxide"},
  {"leach", "chemical_reactor", "",
   "1 {impure} + {gas} mB sulfuric_acid", "{gas} mB nickel_sulfate_solution"},
  {"electrowin", "electrolyzer", "",
   "{gas} mB nickel_sulfate_solution", "{ymult} {pure} + {gas_half} mB sulfuric_acid"},
};
static const RouteStep route_lead_smelting_steps[] = {
  {"bullion", "smelter", "",
   "1 {concentrated} + 1 Carbon Dust", "{ymult} {impure} + 1 Slag Dust + {gas_third} mB sulfur_dioxide + {gas_third} mB carbon_dioxide"},
  {"soften", "roaster", "",
   "1 {impure} + {gas_half} mB oxygen", "1 {pure} + 1 Slag Dust"},
};
static const RouteStep route_moly_roast_steps[] = {
  {"roast", "roaster", "",
   "1 {concentrated} + {gas} mB oxygen", "{ymult} {impure} + {gas2_3} mB sulfur_dioxide"},
  {"ammonia_leach", "chemical_reactor", "",
   "1 {impure} + {gas} mB ammonia", "1 {impure} + {gas_half} mB spent_lye"},
  {"apt", "crystallizer", "",
   "1 {impure} + {gas_half} mB ammonia", "1 {crystal}"},
  {"calcine", "roaster", "",
   "1 {crystal}", "{ymult} {pure} + {gas_quarter} mB ammonia"},
};
static const RouteStep route_lithium_brine_steps[] = {
  {"electrowin", "electrolyzer", "",
   "{gas} mB lithium_chloride_solution", "1000 mB {molten} + {gas_half} mB chlorine"},
};
static const RouteStep route_gold_cyanide_steps[] = {
  {"leach", "chemical_reactor", "",
   "1 {concentrated} + {gas} mB cyanide_solution + {gas_half} mB oxygen", "{gas} mB pregnant_gold_solution + {gas_half} mB tailings"},
  {"electrowin", "electrolyzer", "",
   "{gas} mB pregnant_gold_solution", "{ymult} {pure} + {gas} mB barren_cyanide_solution"},
};
static const RouteStep route_silver_cyanide_steps[] = {
  {"leach", "chemical_reactor", "",
   "1 {concentrated} + {gas} mB cyanide_solution + {gas_half} mB oxygen", "{gas} mB pregnant_silver_solution + {gas_half} mB tailings"},
  {"electrowin", "electrolyzer", "",
   "{gas} mB pregnant_silver_solution", "{ymult} {pure} + {gas} mB barren_cyanide_solution"},
};
static const RouteStep route_pgm_separation_steps[] = {
  {"leach", "chemical_reactor", "",
   "1 {concentrated} + {gas} mB hydrochloric_acid + {gas_half} mB chlorine", "{gas} mB pgm_chloride_solution + {gas_half} mB tailings"},
  {"precipitate", "chemical_reactor", "pgm_mode=ammonium",
   "{gas} mB pgm_chloride_solution + {gas_half} mB {precipitant}", "{ymult} {pure} + {gas} mB acid_tailings"},
  {"oxidize", "chemical_reactor", "pgm_mode=oxidize",
   "{gas} mB pgm_chloride_solution + {gas_half} mB oxygen + {gas_half} mB {precipitant}", "{ymult} {pure} + {gas} mB spent_lye"},
  {"precipitate", "chemical_reactor", "pgm_mode=hydroxide",
   "{gas} mB pgm_chloride_solution + {gas_half} mB {precipitant}", "{ymult} {pure} + {gas} mB spent_lye"},
};
static const RouteStep route_gem_cut_steps[] = {
  {"cut", "ore_washer", "",
   "1 {concentrated} + {gas} mB water", "{ymult} {pure} + {gas} mB tailings"},
  {"gem", "wiremill", "",
   "1 {pure}", "1 {gem}"},
};
static const RouteStep route_graphite_purify_steps[] = {
  {"purify", "chemical_reactor", "",
   "1 {concentrated} + {gas} mB {precipitant}", "{ymult} {pure} + {gas} mB acid_tailings"},
};
static const RouteStep route_redstone_roast_steps[] = {
  {"roast", "roaster", "",
   "1 {concentrated} + {gas} mB oxygen", "{ymult} {pure} + {gas2_3} mB sulfur_dioxide"},
};
static const RouteStep route_precipitate_steps[] = {
};
static const RouteStep route_aluminium_bayer_steps[] = {
  {"calcine", "roaster", "",
   "1 {crystal}", "1 {pure} + {gas_half} mB steam"},
};

static const RouteDef routes[] = {
  {"roast", true, "", "", "", "", route_roast_steps, 1},
  {"reduce", true, "", "", "", "", route_reduce_steps, 1},
  {"sinter", true, "", "", "", "", route_sinter_steps, 1},
  {"crystallize", false, "", "crystallize_or_precipitate", "", "", route_crystallize_steps, 1},
  {"dissolve", false, "", "crystallize_dissolve", "", "", route_dissolve_steps, 0},
  {"cyanide", true, "", "", "", "", route_cyanide_steps, 1},
  {"chloride", true, "", "", "", "", route_chloride_steps, 1},
  {"clean", true, "", "", "", "", route_clean_steps, 1},
  {"kroll", false, "", "", "", "", route_kroll_steps, 4},
  {"coke", true, "", "", "", "", route_coke_steps, 1},
  {"coal_coke", false, "", "", "", "", route_coal_coke_steps, 1},
  {"mercury_roast", false, "", "", "", "", route_mercury_roast_steps, 1},
  {"blast", false, "", "", "", "", route_blast_steps, 1},
  {"zinc_leach", false, "", "", "", "", route_zinc_leach_steps, 3},
  {"copper_smelting", false, "", "", "", "", route_copper_smelting_steps, 4},
  {"nickel_smelting", true, "", "", "", "", route_nickel_smelting_steps, 4},
  {"lead_smelting", true, "", "", "", "", route_lead_smelting_steps, 2},
  {"moly_roast", false, "", "", "", "", route_moly_roast_steps, 4},
  {"lithium_brine", false, "chemical_reactor", "", "{amount} mB {solution} + {amount_half} mB {precipitant}", "{amount} mB lithium_chloride_solution + {amount_half} mB spent_brine", route_lithium_brine_steps, 1},
  {"gold_cyanide", false, "", "", "", "", route_gold_cyanide_steps, 2},
  {"silver_cyanide", false, "", "", "", "", route_silver_cyanide_steps, 2},
  {"pgm_separation", false, "", "", "", "", route_pgm_separation_steps, 4},
  {"gem_cut", false, "", "", "", "", route_gem_cut_steps, 2},
  {"graphite_purify", false, "", "", "", "", route_graphite_purify_steps, 1},
  {"redstone_roast", false, "", "", "", "", route_redstone_roast_steps, 1},
  {"precipitate", true, "", "crystallize_or_precipitate", "", "", route_precipitate_steps, 0},
  {"aluminium_bayer", false, "crystallizer", "", "{amount} mB {solution}", "{ymult} {crystal} + {amount_half} mB red_mud", route_aluminium_bayer_steps, 1},
};

static const StageOffset stageOffsets[] = {
  {"ore_mill", 0}, {"ore_washer", 1}, {"filter_press", 1}, {"roaster", 1},
  {"reduction_furnace", 1}, {"purifier", 2}, {"precipitation_tank", 2},
  {"crystallizer", 2}, {"smelter", 2}, {"casting_machine", 2},
  {"chemical_reactor", 1}, {"coke_oven", 1},
};

static const double tierYield[VOLT_COUNT] = {
  1.0, 1.2, 1.4, 2.0, 2.5, 3.0, 4.0, 5.0,
  6.0, 8.0, 10.0, 12.0, 16.0, 20.0, 24.0, 32.0,
};

static const struct {
  const char *form;
  const char *fmt;
} formNames[] = {
  {"concentrated", "Concentrated {c}"}, {"crushed", "Crushed {c}"},
  {"crushed_purified", "Purified Crushed {c}"},
  {"crushed_refined", "Refined Crushed {c}"}, {"crystal", "{c} Crystal"},
  {"dust", "{c} Dust"}, {"dust_impure", "Impure {c} Dust"},
  {"dust_pure", "Pure {c} Dust"}, {"powder", "{c} Powder"},
  {"raw_ore", "Raw {c} Ore"}, {"shard", "{c} Shard"},
  {"sludge", "{c} Sludge"}, {"gear", "{c} Gear"},
  {"gear_small", "Small {c} Gear"}, {"plate", "{c} Plate"},
  {"plate_double", "Double {c} Plate"}, {"plate_dense", "Dense {c} Plate"},
  {"rod", "{c} Rod"}, {"rod_long", "Long {c} Rod"}, {"bolt", "{c} Bolt"},
  {"screw", "{c} Screw"}, {"ring", "{c} Ring"}, {"round", "{c} Round"},
  {"spring", "{c} Spring"}, {"spring_small", "Small {c} Spring"},
  {"foil", "{c} Foil"}, {"nugget", "{c} Nugget"}, {"ingot", "{c} Ingot"},
  {"ingot_double", "Double {c} Ingot"}, {"ingot_hot", "Hot {c} Ingot"},
  {"rotor", "{c} Rotor"}, {"turbine_blade", "{c} Turbine Blade"},
  {"wire_fine", "Fine {c} Wire"}, {"lens", "{c} Lens"}, {"gem", "{c} Gem"},
  {"gem_chipped", "Chipped {c} Gem"}, {"gem_flawed", "Flawed {c} Gem"},
  {"gem_flawless", "Flawless {c} Gem"},
  {"gem_exquisite", "Exquisite {c} Gem"}, {"dust_small", "Small {c} Dust"},
  {"dust_tiny", "Tiny {c} Dust"},
};

static int TierIndex(const char *name) {
  const VoltageTierDef *def = name != NULL ? VoltageTier_Find(name) : NULL;
  return def != NULL ? (int)def->tier : 0;
}

static int StageIndex(const MaterialData *mat, const char *machine) {
  int index = mat != NULL ? TierIndex(mat->maxTier) : 0;
  for (size_t i = 0; i < sizeof(stageOffsets) / sizeof(stageOffsets[0]); i++)
    if (strcmp(stageOffsets[i].machine, machine) == 0) {
      index += stageOffsets[i].offset;
      break;
    }
  if (index < 0)
    index = 0;
  if (index >= VOLT_COUNT)
    index = VOLT_COUNT - 1;
  return index;
}

static double TierYield(int index) {
  if (index < 0)
    index = 0;
  if (index >= VOLT_COUNT)
    index = VOLT_COUNT - 1;
  return tierYield[index];
}

static int StageYield(int index, double divisor) {
  int v = (int)(TierYield(index) / divisor + 0.5);
  return v > 0 ? v : 1;
}

static int FluidAmount(int base, int index, int minTier, int mult) {
  if (index < minTier)
    index = minTier;
  return base * index * mult;
}

static int BankersRound(double v) {
  double f = floor(v), frac = v - f;
  int base = (int)f;
  if (frac > 0.5)
    return base + 1;
  if (frac < 0.5)
    return base;
  return base % 2 == 0 ? base : base + 1;
}

static bool HasValue(const char *s) {
  return s != NULL && s[0] != '\0' && strcasecmp(s, "none") != 0 &&
         strcasecmp(s, "n/a") != 0 && strcmp(s, "-") != 0;
}

static void CopyBounded(char *dst, size_t cap, const char *src) {
  size_t n = strlen(src);
  if (n >= cap)
    n = cap - 1;
  memcpy(dst, src, n);
  dst[n] = '\0';
}

static void Append(char *dst, size_t cap, const char *src) {
  size_t used = strlen(dst);
  if (used + 1 >= cap)
    return;
  size_t room = cap - used - 1;
  size_t n = strlen(src);
  if (n > room)
    n = room;
  memcpy(dst + used, src, n);
  dst[used + n] = '\0';
}

static void ColorDisplay(const char *name, char *out, size_t cap) {
  if (out == NULL || cap == 0)
    return;
  out[0] = '\0';
  if (name == NULL)
    return;
  if (strcmp(name, "nbti") == 0) {
    snprintf(out, cap, "NbTi");
    return;
  }
  size_t pos = 0;
  for (const char *p = name; *p != '\0' && pos + 1 < cap;) {
    if (*p == '_') {
      p++;
      if (pos > 0 && pos + 1 < cap)
        out[pos++] = ' ';
      continue;
    }
    out[pos++] = (char)toupper((unsigned char)*p++);
    while (*p != '\0' && *p != '_' && pos + 1 < cap)
      out[pos++] = (char)tolower((unsigned char)*p++);
  }
  out[pos] = '\0';
}

static void Substitute(const char *fmt, const Vars *vars, char *out,
                       size_t cap) {
  size_t pos = 0;
  for (const char *p = fmt; *p != '\0' && pos + 1 < cap;) {
    if (*p == '{') {
      const char *end = strchr(p, '}');
      if (end != NULL) {
        char key[64];
        size_t n = (size_t)(end - p - 1);
        if (n < sizeof(key)) {
          memcpy(key, p + 1, n);
          key[n] = '\0';
          const char *value = NULL;
          for (int i = 0; i < vars->varCount; i++)
            if (strcmp(vars->vars[i].key, key) == 0) {
              value = vars->vars[i].value;
              break;
            }
          if (value != NULL) {
            for (const char *c = value; *c != '\0' && pos + 1 < cap; c++)
              out[pos++] = *c;
            p = end + 1;
            continue;
          }
        }
      }
    }
    out[pos++] = *p++;
  }
  out[pos] = '\0';
}

static void FormName(const char *form, const char *color, char *out,
                     size_t cap) {
  char display[64];
  ColorDisplay(color, display, sizeof(display));
  for (size_t i = 0; i < sizeof(formNames) / sizeof(formNames[0]); i++) {
    if (strcmp(formNames[i].form, form) == 0) {
      Vars vars = {0};
      RecipeVar *v = &vars.vars[vars.varCount++];
      snprintf(v->key, sizeof(v->key), "c");
      snprintf(v->value, sizeof(v->value), "%s", display);
      Substitute(formNames[i].fmt, &vars, out, cap);
      return;
    }
  }
  char words[128];
  size_t pos = 0;
  bool upper = true;
  for (const char *p = form; *p != '\0' && pos + 1 < sizeof(words); p++) {
    if (*p == '_') {
      words[pos++] = ' ';
      upper = true;
    } else {
      words[pos++] = upper ? (char)toupper((unsigned char)*p) : *p;
      upper = false;
    }
  }
  words[pos] = '\0';
  Append(out, cap, display);
  Append(out, cap, " ");
  Append(out, cap, words);
}

static void SetVar(Vars *vars, const char *key, const char *value) {
  for (int i = 0; i < vars->varCount; i++)
    if (strcmp(vars->vars[i].key, key) == 0) {
      snprintf(vars->vars[i].value, sizeof(vars->vars[0].value), "%s", value);
      return;
    }
  if (vars->varCount >= (int)(sizeof(vars->vars) / sizeof(vars->vars[0])))
    return;
  RecipeVar *v = &vars->vars[vars->varCount++];
  CopyBounded(v->key, sizeof(v->key), key);
  CopyBounded(v->value, sizeof(v->value), value);
}

static void SetVarInt(Vars *vars, const char *key, int value) {
  char buf[32];
  snprintf(buf, sizeof(buf), "%d", value);
  SetVar(vars, key, buf);
}

static const char *GetVar(const Vars *vars, const char *key) {
  for (int i = 0; i < vars->varCount; i++)
    if (strcmp(vars->vars[i].key, key) == 0)
      return vars->vars[i].value;
  return NULL;
}

static bool ParseExtra(const char *value, Vars *vars) {
  if (value == NULL)
    return false;
  const char *p = value;
  while (*p != '\0') {
    const char *end = strchr(p, ';');
    char part[192];
    size_t n = end != NULL ? (size_t)(end - p) : strlen(p);
    if (n >= sizeof(part))
      n = sizeof(part) - 1;
    memcpy(part, p, n);
    part[n] = '\0';
    char *s = part;
    while (isspace((unsigned char)*s))
      s++;
    char *e = s + strlen(s);
    while (e > s && isspace((unsigned char)e[-1]))
      e--;
    *e = '\0';
    if (*s != '\0') {
      char *sep = strchr(s, '=');
      if (sep == NULL)
        sep = strrchr(s, ':');
      if (sep != NULL) {
        *sep = '\0';
        SetVar(vars, s, sep + 1);
      } else {
        SetVar(vars, s, "1");
      }
    }
    if (end == NULL)
      break;
    p = end + 1;
  }
  return true;
}

static const RouteDef *FindRoute(const char *process) {
  if (process == NULL || process[0] == '\0')
    return NULL;
  for (size_t i = 0; i < sizeof(routes) / sizeof(routes[0]); i++)
    if (strcmp(routes[i].process, process) == 0)
      return &routes[i];
  return NULL;
}

static bool StepMatches(const RouteStep *step, const Vars *vars) {
  if (step->when == NULL || step->when[0] == '\0')
    return true;
  const char *sep = strchr(step->when, '=');
  if (sep == NULL)
    return true;
  char key[64];
  size_t n = (size_t)(sep - step->when);
  if (n >= sizeof(key))
    return true;
  memcpy(key, step->when, n);
  key[n] = '\0';
  const char *actual = GetVar(vars, key);
  return actual != NULL && strcmp(actual, sep + 1) == 0;
}

static void ComposeArrow(char *dst, size_t cap, const char *lhs,
                         const char *rhs) {
  dst[0] = '\0';
  Append(dst, cap, lhs);
  Append(dst, cap, " -> ");
  Append(dst, cap, rhs);
}

static void Emit(int tier, const char *body) {
  char buf[2048];
  buf[0] = '\0';
  Append(buf, sizeof(buf), body);
  Append(buf, sizeof(buf), tier == VOLT_ULV ? " | 2eu | sci:ULV"
                                            : " | sci:ULV");
  recipe_tier((VoltageTier)tier, buf);
}

static void EmitNoEnergy(const char *body) {
  char buf[2048];
  buf[0] = '\0';
  Append(buf, sizeof(buf), body);
  Append(buf, sizeof(buf), " | sci:ULV");
  recipe(buf);
}

static const char *moduleMachine = "ore_mill";

static void EmitMachineTier(const MaterialData *mat, const char *machine,
                            const char *body) {
  Recipes_SetContext(machine, VOLT_ULV);
  Emit(StageIndex(mat, machine), body);
  Recipes_SetContext(moduleMachine, VOLT_ULV);
}

static void EmitNoEnergyFor(const char *machine, const char *body) {
  Recipes_SetContext(machine, VOLT_ULV);
  EmitNoEnergy(body);
  Recipes_SetContext(moduleMachine, VOLT_ULV);
}

static void OreProcessingMaterial(const MaterialData *mat) {
  if (!mat->hasOre)
    return;
  int tier = TierIndex(mat->maxTier);
  char inForm[128], outForm[128], name[128], buf[2048], extra[512];
  static const char *stages[3][2] = {
    {"raw_ore", "crushed"},
    {"crushed", "crushed_purified"},
    {"crushed_purified", "crushed_refined"},
  };
  typedef struct {
    char name[64];
    double weight;
  } Weighted;
  Weighted chanced[16];
  int chancedCount = 0;
  const char *p = mat->crushChancedOutputs;
  while (p != NULL && *p != '\0' && chancedCount < 16) {
    const char *end = strchr(p, ';');
    char part[128];
    size_t n = end != NULL ? (size_t)(end - p) : strlen(p);
    if (n >= sizeof(part))
      n = sizeof(part) - 1;
    memcpy(part, p, n);
    part[n] = '\0';
    char *colon = strrchr(part, ':');
    if (colon != NULL) {
      *colon = '\0';
      chanced[chancedCount].weight = strtod(colon + 1, NULL);
    } else {
      chanced[chancedCount].weight = 0.0;
    }
    CopyBounded(chanced[chancedCount].name, sizeof(chanced[0].name), part);
    chancedCount++;
    if (end == NULL)
      break;
    p = end + 1;
  }
  for (int s = 0; s < 3; s++) {
    FormName(stages[s][0], mat->name, inForm, sizeof(inForm));
    FormName(stages[s][1], mat->name, outForm, sizeof(outForm));
    snprintf(buf, sizeof(buf), "1 %s", inForm);
    if (HasValue(mat->crushFluid)) {
      snprintf(extra, sizeof(extra), " + %d mB %s",
               FluidAmount(100, tier, 1, 1), mat->crushFluid);
      Append(buf, sizeof(buf), extra);
    }
    Append(buf, sizeof(buf), " -> 1 ");
    Append(buf, sizeof(buf), outForm);
    if (HasValue(mat->crushOutputFluid)) {
      snprintf(extra, sizeof(extra), " + %d mB %s",
               FluidAmount(100, tier, 1, 1), mat->crushOutputFluid);
      Append(buf, sizeof(buf), extra);
    }
    for (int j = 0; j < chancedCount; j++) {
      if (j % 3 != s)
        continue;
      int chance = BankersRound(chanced[j].weight * TierYield(tier));
      if (chance < 0)
        chance = 0;
      if (chance > 100)
        chance = 100;
      size_t n = strlen(chanced[j].name);
      if (n >= 5 && strcmp(chanced[j].name + n - 5, "_dust") == 0)
        ColorDisplay(chanced[j].name, name, sizeof(name));
      else
        FormName("dust", chanced[j].name, name, sizeof(name));
      snprintf(extra, sizeof(extra), " + 1 %s@%d%%", name, chance);
      Append(buf, sizeof(buf), extra);
    }
    EmitMachineTier(mat, "ore_mill", buf);
  }
}

RECIPE_MODULE(OreProcessingRecipes, "ore_mill", VOLT_ULV) {
  moduleMachine = "ore_mill";
  for (int i = 0; i < MaterialData_Count(); i++)
    OreProcessingMaterial(MaterialData_Get(i));
}

static void WasherMaterial(const MaterialData *mat) {
  if (!mat->hasOre || !HasValue(mat->concentration))
    return;
  int tier = TierIndex(mat->maxTier);
  int ymult = StageYield(tier, 3.0);
  bool dry = strcmp(mat->concentration, "sorting") == 0;
  bool solution = strcmp(mat->concentration, "leach") == 0 ||
                  strcmp(mat->concentration, "dissolve") == 0;
  char buf[1024], form[128], extra[256];
  FormName("crushed_refined", mat->name, form, sizeof(form));
  snprintf(buf, sizeof(buf), "1 %s", form);
  if (HasValue(mat->washFluid) && !dry) {
    snprintf(extra, sizeof(extra), " + %d mB %s",
             FluidAmount(500, tier, 1, 1), mat->washFluid);
    Append(buf, sizeof(buf), extra);
  }
  Append(buf, sizeof(buf), " -> ");
  bool any = false;
  if (!solution) {
    FormName("concentrated", mat->name, form, sizeof(form));
    snprintf(extra, sizeof(extra), "%d %s", ymult, form);
    Append(buf, sizeof(buf), extra);
    any = true;
  }
  if (HasValue(mat->washOutputFluid) && !dry) {
    int amount = FluidAmount(500, tier, 1, 1);
    if (solution)
      amount *= ymult;
    snprintf(extra, sizeof(extra), "%s%d mB %s", any ? " + " : "", amount,
             mat->washOutputFluid);
    Append(buf, sizeof(buf), extra);
    any = true;
  }
  if (!any)
    return;
  EmitMachineTier(mat, "ore_washer", buf);
}

RECIPE_MODULE(WasherRecipes, "ore_washer", VOLT_ULV) {
  moduleMachine = "ore_washer";
  for (int i = 0; i < MaterialData_Count(); i++)
    WasherMaterial(MaterialData_Get(i));
}

static void CastRecipes(const MaterialData *mat, int tier, const char *molten) {
  static const char *forms[3] = {"ingot", "plate", "rod"};
  static const char *molds[3] = {"Ingot Casting Mold", "Plate Casting Mold",
                                 "Rod Casting Mold"};
  int count = StageYield(tier, 2.0);
  char form[128], buf[512];
  for (int f = 0; f < 3; f++) {
    FormName(forms[f], mat->name, form, sizeof(form));
    snprintf(buf, sizeof(buf), "1000 mB %s + 1 %s -> %d %s", molten, molds[f],
             count, form);
    EmitMachineTier(mat, "casting_machine", buf);
  }
}

static void MetalMaterial(const MaterialData *mat) {
  if (!mat->hasOre)
    return;
  int tier = TierIndex(mat->maxTier);
  Vars vars = {0};
  ParseExtra(mat->routeExtra, &vars);
  char pure[128], ingot[128], molten[128], feed[128], buf[512];
  FormName("dust_pure", mat->name, pure, sizeof(pure));
  FormName("ingot", mat->name, ingot, sizeof(ingot));
  snprintf(molten, sizeof(molten), "molten_%s", mat->name);
  const char *route = mat->smeltRoute[0] != '\0' ? mat->smeltRoute
                                                  : "smelt_cast";
  if (strcmp(route, "gem") == 0 || strcmp(mat->process, "gem_cut") == 0)
    return;
  if (strcmp(route, "direct_cast_fluid") == 0) {
    const char *fluid = GetVar(&vars, "cast_fluid");
    snprintf(buf, sizeof(buf), "1000 mB %s + 1 Ingot Casting Mold -> %d %s",
             fluid != NULL ? fluid : mat->name, StageYield(tier, 2.0), ingot);
    EmitMachineTier(mat, "casting_machine", buf);
    return;
  }
  if (strcmp(route, "hall_heroult") == 0) {
    FormName("dust", "carbon", feed, sizeof(feed));
    snprintf(buf, sizeof(buf),
             "1 %s + 1 %s + 100 mB cryolite -> 1000 mB %s + 500 mB "
             "carbon_dioxide",
             pure, feed, molten);
    EmitMachineTier(mat, "electrolyzer", buf);
    route = "direct_cast_molten";
  }
  if (strcmp(route, "direct_cast_molten") == 0 ||
      strcmp(route, "blast_cast") == 0) {
    CastRecipes(mat, tier, molten);
    return;
  }
  if (strcmp(route, "nonmetal") == 0) {
    const char *f = GetVar(&vars, "feed");
    snprintf(buf, sizeof(buf), "1 %s -> 1 %s", f != NULL ? f : pure, ingot);
    EmitNoEnergyFor("furnace", buf);
    return;
  }
  snprintf(buf, sizeof(buf), "1 %s -> 1000 mB %s", pure, molten);
  EmitMachineTier(mat, "smelter", buf);
  CastRecipes(mat, tier, molten);
}

RECIPE_MODULE(MetalRecipes, "smelter", VOLT_ULV) {
  moduleMachine = "smelter";
  for (int i = 0; i < MaterialData_Count(); i++)
    MetalMaterial(MaterialData_Get(i));
}

static void FillRouteVars(const MaterialData *mat, Vars *vars, int tier,
                          int ymult, int gas, int amount) {
  char name[128], display[64];
  ColorDisplay(mat->name, display, sizeof(display));
  FormName("concentrated", mat->name, name, sizeof(name));
  SetVar(vars, "concentrated", name);
  FormName("dust_impure", mat->name, name, sizeof(name));
  SetVar(vars, "impure", name);
  FormName("dust_pure", mat->name, name, sizeof(name));
  SetVar(vars, "pure", name);
  FormName("crystal", mat->name, name, sizeof(name));
  SetVar(vars, "crystal", name);
  snprintf(name, sizeof(name), "molten_%s", mat->name);
  SetVar(vars, "molten", name);
  snprintf(name, sizeof(name), "%s_tetrachloride", mat->name);
  SetVar(vars, "tetrachloride", name);
  snprintf(name, sizeof(name), "%s Gem", display);
  SetVar(vars, "gem", name);
  SetVar(vars, "color", mat->name);
  SetVar(vars, "display", display);
  SetVar(vars, "precipitant", HasValue(mat->precipitant) ? mat->precipitant
                                                         : "");
  SetVar(vars, "solution", HasValue(mat->washOutputFluid)
                               ? mat->washOutputFluid
                               : "");
  SetVarInt(vars, "ymult", ymult);
  SetVarInt(vars, "gas", gas);
  SetVarInt(vars, "amount", amount);
  SetVarInt(vars, "gas_half", gas / 2 > 0 ? gas / 2 : 1);
  SetVarInt(vars, "gas_quarter", gas / 4 > 0 ? gas / 4 : 1);
  SetVarInt(vars, "gas_third", gas / 3 > 0 ? gas / 3 : 1);
  SetVarInt(vars, "gas2_3", gas * 2 / 3 > 0 ? gas * 2 / 3 : 1);
  SetVarInt(vars, "gas_9_10", gas * 9 / 10 > 0 ? gas * 9 / 10 : 1);
  SetVarInt(vars, "gas_1_10", gas / 10 > 0 ? gas / 10 : 1);
  SetVarInt(vars, "amount_half", amount / 2 > 0 ? amount / 2 : 1);
  (void)tier;
}

static void RoastMaterial(const MaterialData *mat) {
  if (!mat->hasOre)
    return;
  const RouteDef *route = FindRoute(mat->process);
  if (route == NULL || route->stepCount == 0)
    return;
  int tier = TierIndex(mat->maxTier);
  Vars vars = {0};
  FillRouteVars(mat, &vars, tier, StageYield(tier, 1.5),
                FluidAmount(500, tier, 1, 1), FluidAmount(500, tier, 1, 1));
  ParseExtra(mat->routeExtra, &vars);
  char inputs[1024], outputs[1024];
  for (int i = 0; i < route->stepCount; i++) {
    const RouteStep *step = &route->steps[i];
    if (!StepMatches(step, &vars))
      continue;
    Substitute(step->inputs, &vars, inputs, sizeof(inputs));
    Substitute(step->outputs, &vars, outputs, sizeof(outputs));
    char buf[2048];
    ComposeArrow(buf, sizeof(buf), inputs, outputs);
    EmitMachineTier(mat, step->machine, buf);
  }
}

RECIPE_MODULE(RoastRecipes, "roaster", VOLT_ULV) {
  moduleMachine = "roaster";
  for (int i = 0; i < MaterialData_Count(); i++)
    RoastMaterial(MaterialData_Get(i));
}

static const char *PurifyWaste(const char *fluid) {
  static const char *const keys[] = {
    "sulfuric_acid", "hydrochloric_acid", "hydrogen_fluoride",
    "hydrogen_cyanide", "cyanide_solution", "ammonium_chloride",
    "titanium_tetrachloride", "zirconium_tetrachloride", "water",
  };
  static const char *const vals[] = {
    "acid_tailings", "acid_tailings", "acid_tailings",
    "barren_cyanide_solution", "barren_cyanide_solution", "tailings",
    "tailings", "tailings", "spent_brine",
  };
  for (size_t i = 0; i < sizeof(keys) / sizeof(keys[0]); i++)
    if (strcmp(keys[i], fluid) == 0)
      return vals[i];
  return "acid_tailings";
}

static const char *PrecipitantWaste(const char *fluid) {
  if (strcmp(fluid, "sodium_carbonate") == 0)
    return "spent_brine";
  if (strcmp(fluid, "ammonia") == 0 ||
      strcmp(fluid, "sodium_hydroxide_solution") == 0)
    return "spent_lye";
  return "acid_tailings";
}

static void SolutionMaterial(const MaterialData *mat) {
  if (!mat->hasOre)
    return;
  int tier = TierIndex(mat->maxTier);
  const RouteDef *route = FindRoute(mat->process);
  int ymult = StageYield(tier, 1.5);
  int amount = FluidAmount(500, tier, 1, 1);
  char form[128], buf[1024];
  if ((route == NULL || route->purifier) && !mat->hasCrystal) {
    FormName("dust_impure", mat->name, form, sizeof(form));
    snprintf(buf, sizeof(buf), "1 %s", form);
    if (HasValue(mat->purifyFluid)) {
      snprintf(form, sizeof(form), " + 1000 mB %s", mat->purifyFluid);
      Append(buf, sizeof(buf), form);
    }
    Append(buf, sizeof(buf), " -> ");
    FormName("dust_pure", mat->name, form, sizeof(form));
    char out[256];
    snprintf(out, sizeof(out), "%d %s", ymult, form);
    Append(buf, sizeof(buf), out);
    if (HasValue(mat->purifyFluid)) {
      snprintf(out, sizeof(out), " + 1000 mB %s",
               PurifyWaste(mat->purifyFluid));
      Append(buf, sizeof(buf), out);
    }
    EmitMachineTier(mat, "purifier", buf);
  }
  if (!HasValue(mat->washOutputFluid))
    return;
  Vars vars = {0};
  FillRouteVars(mat, &vars, tier, ymult, amount, amount);
  if (route != NULL && route->solutionMachine[0] != '\0') {
    char inputs[1024], outputs[1024];
    Substitute(route->solutionInputs, &vars, inputs, sizeof(inputs));
    Substitute(route->solutionOutputs, &vars, outputs, sizeof(outputs));
    ComposeArrow(buf, sizeof(buf), inputs, outputs);
    EmitMachineTier(mat, route->solutionMachine, buf);
    return;
  }
  const char *mode = route != NULL ? route->solutionMode : "";
  if (strcmp(mode, "crystallize_or_precipitate") == 0) {
    if (HasValue(mat->precipitant)) {
      FormName("crystal", mat->name, form, sizeof(form));
      const char *solid = mat->hasCrystal ? form : NULL;
      if (solid == NULL) {
        FormName("dust_impure", mat->name, form, sizeof(form));
        solid = form;
      }
      snprintf(buf, sizeof(buf),
               "%d mB %s + %d mB %s -> %d %s + %d mB %s", amount,
               mat->washOutputFluid, amount / 2, mat->precipitant, ymult,
               solid, amount, PrecipitantWaste(mat->precipitant));
      EmitMachineTier(mat, "precipitation_tank", buf);
    } else {
      FormName("crystal", mat->name, form, sizeof(form));
      const char *solid = mat->hasCrystal ? form : NULL;
      if (solid == NULL) {
        FormName("dust_pure", mat->name, form, sizeof(form));
        solid = form;
      }
      snprintf(buf, sizeof(buf), "%d mB %s -> %d %s + %d mB spent_lye",
               amount, mat->washOutputFluid, ymult, solid, amount);
      EmitMachineTier(mat, "crystallizer", buf);
    }
    if (mat->hasCrystal) {
      FormName("crystal", mat->name, form, sizeof(form));
      char pureForm[128];
      FormName("dust_pure", mat->name, pureForm, sizeof(pureForm));
      char calcine[1024];
      snprintf(calcine, sizeof(calcine),
               "1 %s -> %d %s + %d mB steam", form, ymult, pureForm,
               amount / 2 > 0 ? amount / 2 : 1);
      EmitMachineTier(mat, "roaster", calcine);
    }
  } else if (strcmp(mode, "crystallize_dissolve") == 0) {
    FormName("dust_pure", mat->name, form, sizeof(form));
    snprintf(buf, sizeof(buf), "%d mB %s -> %d %s + %d mB spent_brine",
             amount, mat->washOutputFluid, ymult, form, amount);
    EmitMachineTier(mat, "crystallizer", buf);
  }
}

RECIPE_MODULE(SolutionRecipes, "purifier", VOLT_ULV) {
  moduleMachine = "purifier";
  for (int i = 0; i < MaterialData_Count(); i++)
    SolutionMaterial(MaterialData_Get(i));
}
