#include "recipes.h"
#include "module_init.h"
#include "material_data.h"
#include "energy_tier.h"
#include "items.h"
#include "strbuf.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

typedef struct {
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
    {"roaster", "", "1 {concentrated} + {gas} mB Oxygen",
     "{ymult} {impure} + {gas2_3} mB Sulfur Dioxide"},
    {NULL, NULL, NULL, NULL},
};
static const RouteStep route_reduce_steps[] = {
    {"reduction_furnace", "", "1 {concentrated} + 1 Carbon Dust",
     "{ymult} {impure} + 1 Slag Dust + {gas_half} mB Carbon Dioxide"},
    {NULL, NULL, NULL, NULL},
};
static const RouteStep route_sinter_steps[] = {
    {"roaster", "", "1 {concentrated}", "{ymult} {impure}"},
    {NULL, NULL, NULL, NULL},
};
static const RouteStep route_crystallize_steps[] = {
    {"roaster", "", "1 {crystal}", "1 {pure} + {gas_half} mB Steam"},
    {NULL, NULL, NULL, NULL},
};
static const RouteStep route_dissolve_steps[] = {
    {NULL, NULL, NULL, NULL},
};
static const RouteStep route_cyanide_steps[] = {
    {"chemical_reactor", "",
     "1 {concentrated} + {gas} mB Cyanide Solution + {gas_half} mB Oxygen",
     "{ymult} {impure} + {gas} mB Tailings"},
    {NULL, NULL, NULL, NULL},
};
static const RouteStep route_chloride_steps[] = {
    {"chemical_reactor", "",
     "1 {concentrated} + {gas} mB Hydrochloric Acid + {gas_half} mB Chlorine",
     "{ymult} {impure} + {gas} mB Tailings"},
    {NULL, NULL, NULL, NULL},
};
static const RouteStep route_kroll_steps[] = {
    {"chemical_reactor", "",
     "1 {concentrated} + {gas} mB Chlorine + 1 Carbon Dust",
     "{gas} mB {tetrachloride} + {gas} mB Carbon Monoxide"},
    {"distillation_column", "", "{gas} mB {tetrachloride}",
     "{gas_9_10} mB {tetrachloride} + {gas_1_10} mB Acid Tailings"},
    {"chemical_reactor", "",
     "{gas} mB {tetrachloride} + {gas_half} mB Molten Magnesium",
     "{ymult} {impure} + {gas_half} mB Magnesium Chloride"},
    {"chemical_reactor", "", "1 {impure} + {gas_half} mB Hydrochloric Acid",
     "1 {pure} + {gas_half} mB Spent Lye"},
    {NULL, NULL, NULL, NULL},
};
static const RouteStep route_coke_steps[] = {
    {"coke_oven", "", "1 {concentrated}",
     "{ymult} {pure} + {gas_half} mB Tar + 1 Soot Dust@10%"},
    {NULL, NULL, NULL, NULL},
};
static const RouteStep route_coal_coke_steps[] = {
    {"coke_oven", "", "1 {concentrated}",
     "{ymult} Coke Dust + {gas_half} mB Tar + 1 Soot Dust@10%"},
    {NULL, NULL, NULL, NULL},
};
static const RouteStep route_mercury_roast_steps[] = {
    {"roaster", "", "1 {concentrated} + {gas} mB Oxygen",
     "1000 mB Mercury + {gas2_3} mB Sulfur Dioxide"},
    {NULL, NULL, NULL, NULL},
};
static const RouteStep route_blast_steps[] = {
    {"smelter", "", "1 {concentrated} + 1 Carbon Dust",
     "1000 mB {molten} + 1 Slag Dust + {gas_half} mB Carbon Dioxide"},
    {NULL, NULL, NULL, NULL},
};
static const RouteStep route_zinc_leach_steps[] = {
    {"roaster", "", "1 {concentrated} + {gas} mB Oxygen",
     "{ymult} {impure} + {gas2_3} mB Sulfur Dioxide"},
    {"chemical_reactor", "", "1 {impure} + {gas} mB Sulfuric Acid",
     "{gas} mB Zinc Sulfate Solution + 1 Slag Dust"},
    {"electrolyzer", "", "{gas} mB Zinc Sulfate Solution",
     "{ymult} {pure} + {gas_half} mB Sulfuric Acid + {gas_half} mB Oxygen"},
    {NULL, NULL, NULL, NULL},
};
static const RouteStep route_copper_smelting_steps[] = {
    {"smelter", "", "1 {concentrated} + 1 Sand",
     "{ymult} {impure} + 1 Slag Dust + {gas_half} mB Sulfur Dioxide"},
    {"roaster", "", "1 {impure} + {gas} mB Oxygen",
     "{ymult} {pure} + {gas_half} mB Sulfur Dioxide"},
    {"chemical_reactor", "",
     "1 {impure} + {gas} mB Sulfuric Acid + {gas_quarter} mB Oxygen",
     "{gas} mB Copper Sulfate Solution + 1 Slag Dust"},
    {"electrolyzer", "", "{gas} mB Copper Sulfate Solution",
     "{ymult} {pure} + {gas_half} mB Sulfuric Acid + {gas_quarter} mB Oxygen"},
    {NULL, NULL, NULL, NULL},
};
static const RouteStep route_nickel_smelting_steps[] = {
    {"smelter", "", "1 {concentrated} + 1 Sand",
     "{ymult} {impure} + 1 Slag Dust + {gas_half} mB Sulfur Dioxide"},
    {"roaster", "", "1 {impure} + {gas} mB Oxygen",
     "1 {impure} + {gas_third} mB Sulfur Dioxide"},
    {"chemical_reactor", "", "1 {impure} + {gas} mB Sulfuric Acid",
     "{gas} mB Nickel Sulfate Solution"},
    {"electrolyzer", "", "{gas} mB Nickel Sulfate Solution",
     "{ymult} {pure} + {gas_half} mB Sulfuric Acid"},
    {NULL, NULL, NULL, NULL},
};
static const RouteStep route_lead_smelting_steps[] = {
    {"smelter", "", "1 {concentrated} + 1 Carbon Dust",
     "{ymult} {impure} + 1 Slag Dust + {gas_third} mB Sulfur Dioxide + "
     "{gas_third} mB Carbon Dioxide"},
    {"roaster", "", "1 {impure} + {gas_half} mB Oxygen",
     "1 {pure} + 1 Slag Dust"},
    {NULL, NULL, NULL, NULL},
};
static const RouteStep route_moly_roast_steps[] = {
    {"roaster", "", "1 {concentrated} + {gas} mB Oxygen",
     "{ymult} {impure} + {gas2_3} mB Sulfur Dioxide"},
    {"chemical_reactor", "", "1 {impure} + {gas} mB Ammonia",
     "1 {impure} + {gas_half} mB Spent Lye"},
    {"crystallizer", "", "1 {impure} + {gas_half} mB Ammonia", "1 {crystal}"},
    {"roaster", "", "1 {crystal}", "{ymult} {pure} + {gas_quarter} mB Ammonia"},
    {NULL, NULL, NULL, NULL},
};
static const RouteStep route_lithium_brine_steps[] = {
    {"electrolyzer", "", "{gas} mB Lithium Chloride Solution",
     "1000 mB {molten} + {gas_half} mB Chlorine"},
    {NULL, NULL, NULL, NULL},
};
static const RouteStep route_gold_cyanide_steps[] = {
    {"chemical_reactor", "",
     "1 {concentrated} + {gas} mB Cyanide Solution + {gas_half} mB Oxygen",
     "{gas} mB Pregnant Gold Solution + {gas_half} mB Tailings"},
    {"electrolyzer", "", "{gas} mB Pregnant Gold Solution",
     "{ymult} {pure} + {gas} mB Barren Cyanide Solution"},
    {NULL, NULL, NULL, NULL},
};
static const RouteStep route_silver_cyanide_steps[] = {
    {"chemical_reactor", "",
     "1 {concentrated} + {gas} mB Cyanide Solution + {gas_half} mB Oxygen",
     "{gas} mB Pregnant Silver Solution + {gas_half} mB Tailings"},
    {"electrolyzer", "", "{gas} mB Pregnant Silver Solution",
     "{ymult} {pure} + {gas} mB Barren Cyanide Solution"},
    {NULL, NULL, NULL, NULL},
};
static const RouteStep route_pgm_separation_steps[] = {
    {"chemical_reactor", "",
     "1 {concentrated} + {gas} mB Hydrochloric Acid + {gas_half} mB Chlorine",
     "{gas} mB PGM Chloride Solution + {gas_half} mB Tailings"},
    {"chemical_reactor", "pgm_mode=ammonium",
     "{gas} mB PGM Chloride Solution + {gas_half} mB {precipitant}",
     "{ymult} {pure} + {gas} mB Acid Tailings"},
    {"chemical_reactor", "pgm_mode=oxidize",
     "{gas} mB PGM Chloride Solution + {gas_half} mB Oxygen + {gas_half} mB "
     "{precipitant}",
     "{ymult} {pure} + {gas} mB Spent Lye"},
    {"chemical_reactor", "pgm_mode=hydroxide",
     "{gas} mB PGM Chloride Solution + {gas_half} mB {precipitant}",
     "{ymult} {pure} + {gas} mB Spent Lye"},
    {NULL, NULL, NULL, NULL},
};
static const RouteStep route_lens_cut_steps[] = {
    {"ore_washer", "", "1 {concentrated} + {gas} mB Water",
     "{ymult} {pure} + {gas} mB Tailings"},
    {"wiremill", "", "1 {pure}", "1 {lens}"},
    {NULL, NULL, NULL, NULL},
};
static const RouteStep route_graphite_purify_steps[] = {
    {"chemical_reactor", "", "1 {concentrated} + {gas} mB {precipitant}",
     "{ymult} {pure} + {gas} mB Acid Tailings"},
    {NULL, NULL, NULL, NULL},
};
static const RouteStep route_redstone_roast_steps[] = {
    {"roaster", "", "1 {concentrated} + {gas} mB Oxygen",
     "{ymult} {pure} + {gas2_3} mB Sulfur Dioxide"},
    {NULL, NULL, NULL, NULL},
};

static const RouteDef routes[] = {
    {"roast", true, "", "", "", "", route_roast_steps},
    {"reduce", true, "", "", "", "", route_reduce_steps},
    {"sinter", true, "", "", "", "", route_sinter_steps},
    {"crystallize", false, "", "crystallize_or_precipitate", "", "",
     route_crystallize_steps},
    {"dissolve", false, "", "crystallize_dissolve", "", "",
     route_dissolve_steps},
    {"cyanide", true, "", "", "", "", route_cyanide_steps},
    {"chloride", true, "", "", "", "", route_chloride_steps},
    {"clean", true, "", "", "", "", route_sinter_steps},
    {"kroll", false, "", "", "", "", route_kroll_steps},
    {"coke", true, "", "", "", "", route_coke_steps},
    {"coal_coke", false, "", "", "", "", route_coal_coke_steps},
    {"mercury_roast", false, "", "", "", "", route_mercury_roast_steps},
    {"blast", false, "", "", "", "", route_blast_steps},
    {"zinc_leach", false, "", "", "", "", route_zinc_leach_steps},
    {"copper_smelting", false, "", "", "", "", route_copper_smelting_steps},
    {"nickel_smelting", true, "", "", "", "", route_nickel_smelting_steps},
    {"lead_smelting", true, "", "", "", "", route_lead_smelting_steps},
    {"moly_roast", false, "", "", "", "", route_moly_roast_steps},
    {"lithium_brine", false, "chemical_reactor", "",
     "{amount} mB {solution} + {amount_half} mB {precipitant}",
     "{amount} mB Lithium Chloride Solution + {amount_half} mB Spent Brine",
     route_lithium_brine_steps},
    {"gold_cyanide", false, "", "", "", "", route_gold_cyanide_steps},
    {"silver_cyanide", false, "", "", "", "", route_silver_cyanide_steps},
    {"pgm_separation", false, "", "", "", "", route_pgm_separation_steps},
    {"lens_cut", false, "", "", "", "", route_lens_cut_steps},
    {"graphite_purify", false, "", "", "", "", route_graphite_purify_steps},
    {"redstone_roast", false, "", "", "", "", route_redstone_roast_steps},
    {"precipitate", true, "", "crystallize_or_precipitate", "", "",
     route_dissolve_steps},
    {"aluminium_bayer", false, "crystallizer", "", "{amount} mB {solution}",
     "{ymult} {crystal} + {amount_half} mB Red Mud", route_crystallize_steps},
};

static const StageOffset stageOffsets[] = {
    {"ore_mill", 0},          {"ore_washer", 1}, {"roaster", 1},
    {"reduction_furnace", 1}, {"purifier", 2},   {"precipitation_tank", 2},
    {"crystallizer", 2},      {"smelter", 2},    {"casting_machine", 2},
    {"chemical_reactor", 1},  {"coke_oven", 1},
};

static const double tierYield[VOLT_COUNT] = {
    2.0, 2.5, 3.0, 3.5, 4.0,  4.5,  5.0,  5.5,
    6.0, 6.5, 7.0, 7.5, 10.0, 11.0, 13.0, 14.0,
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

static int FluidAmount(int base, int tier) {
  return base * (tier < 1 ? 1 : tier);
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

static void Substitute(StrBuf *sb, const char *fmt, const Vars *vars) {
  const char *keys[80], *vals[80];
  for (int i = 0; i < vars->varCount; i++) {
    keys[i] = vars->vars[i].key;
    vals[i] = vars->vars[i].value;
  }
  SB_Replace(sb, fmt, keys, vals, vars->varCount);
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
  snprintf(v->key, sizeof(v->key), "%s", key);
  snprintf(v->value, sizeof(v->value), "%s", value);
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

static bool NextField(const char **cursor, char *out, size_t cap) {
  const char *p = *cursor;
  if (p == NULL || *p == '\0')
    return false;
  const char *end = strchr(p, ';');
  size_t n = end != NULL ? (size_t)(end - p) : strlen(p);
  if (n >= cap)
    n = cap - 1;
  memcpy(out, p, n);
  out[n] = '\0';
  *cursor = end != NULL ? end + 1 : p + strlen(p);
  return true;
}

static void ParseExtra(const char *value, Vars *vars) {
  const char *p = value;
  char part[192];
  while (NextField(&p, part, sizeof(part))) {
    char *s = part;
    while (*s == ' ' || *s == '\t')
      s++;
    char *e = s + strlen(s);
    while (e > s && (e[-1] == ' ' || e[-1] == '\t'))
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
  }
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

static int ChainTierFor(const MaterialData *mat, const char *machine,
                        const char *body);

static void EmitMachineTier(const MaterialData *mat, const char *machine,
                            const char *body) {
  int stage = ChainTierFor(mat, machine, body);
  Recipes_SetContext(machine, VOLT_ULV);
  recipe_tier_scoped((VoltageTier)stage, (VoltageTier)stage, body);
}

static void EmitNoEnergyFor(const MaterialData *mat, const char *body) {
  int stage = ChainTierFor(mat, "furnace", body);
  Recipes_SetContext("furnace", VOLT_ULV);
  recipe_tech((VoltageTier)stage, body);
}

static void OreProcessingMaterial(const MaterialData *mat) {
  if (!mat->hasOre)
    return;
  int tier = TierIndex(mat->maxTier);
  char *inForm, *outForm;
  char name[128];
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
  char part[128];
  while (chancedCount < 16 && NextField(&p, part, sizeof(part))) {
    char *colon = strrchr(part, ':');
    if (colon != NULL) {
      *colon = '\0';
      chanced[chancedCount].weight = strtod(colon + 1, NULL);
    } else {
      chanced[chancedCount].weight = 0.0;
    }
    {
      size_t nameLen = strlen(part);
      if (nameLen >= sizeof(chanced[0].name))
        nameLen = sizeof(chanced[0].name) - 1;
      memcpy(chanced[chancedCount].name, part, nameLen);
      chanced[chancedCount].name[nameLen] = '\0';
    }
    chancedCount++;
  }
  for (int s = 0; s < 3; s++) {
    inForm = Material_FormName(stages[s][0], mat->name);
    outForm = Material_FormName(stages[s][1], mat->name);
    StrBuf sb;
    SB_Init(&sb);
    SB_Printf(&sb, "1 %s", inForm);
    if (HasValue(mat->crushFluid))
      SB_Printf(&sb, " + %d mB %s", FluidAmount(100, tier), mat->crushFluid);
    SB_Append(&sb, " -> 1 ");
    SB_Append(&sb, outForm);
    if (HasValue(mat->crushOutputFluid))
      SB_Printf(&sb, " + %d mB %s", FluidAmount(100, tier),
                mat->crushOutputFluid);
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
        Material_ColorDisplay(chanced[j].name, name, sizeof(name));
      else
        snprintf(name, sizeof(name), "%s",
                 Material_FormName("dust", chanced[j].name));
      SB_Printf(&sb, " + 1 %s@%d%%", name, chance);
    }
    EmitMachineTier(mat, "ore_mill", sb.data);
    SB_Free(&sb);
  }
}

static void RefinedOreSmeltMaterial(const MaterialData *mat, void *user) {
  (void)user;
  if (mat == NULL || !mat->hasOre)
    return;
  char refined[128];
  char ingot[128];
  char recipe[320];
  snprintf(refined, sizeof(refined), "%s",
           Material_FormName("crushed_refined", mat->name));
  snprintf(ingot, sizeof(ingot), "%s", Material_FormName("ingot", mat->name));
  snprintf(recipe, sizeof(recipe), "1 %s -> 1 %s", refined, ingot);
  Recipes_SetContext("furnace", VOLT_ULV);
  recipe_tech(VOLT_ULV, recipe);
}

RECIPE_MODULE(OreProcessingRecipes, "ore_mill", VOLT_ULV) {
  for (int i = 0; i < MaterialData_Count(); i++)
    OreProcessingMaterial(MaterialData_Get(i));
  Recipes_ForEachMaterialDo(MAT_FILTER_ALL, RefinedOreSmeltMaterial, NULL);
}

static void WasherMaterial(const MaterialData *mat) {
  if (!mat->hasOre || !HasValue(mat->concentration))
    return;
  int tier = TierIndex(mat->maxTier);
  int ymult = StageYield(tier, 3.0);
  bool dry = strcmp(mat->concentration, "sorting") == 0;
  bool solution = strcmp(mat->concentration, "leach") == 0 ||
                  strcmp(mat->concentration, "dissolve") == 0;
  char *form;
  StrBuf sb;
  SB_Init(&sb);
  form = Material_FormName("crushed_refined", mat->name);
  SB_Printf(&sb, "1 %s", form);
  if (HasValue(mat->washFluid) && !dry)
    SB_Printf(&sb, " + %d mB %s", FluidAmount(500, tier), mat->washFluid);
  SB_Append(&sb, " -> ");
  bool any = false;
  if (!solution) {
    form = Material_FormName("concentrated", mat->name);
    SB_Printf(&sb, "%d %s", ymult, form);
    any = true;
  }
  if (HasValue(mat->washOutputFluid) && !dry) {
    int amount = FluidAmount(500, tier);
    if (solution)
      amount *= ymult;
    SB_Printf(&sb, "%s%d mB %s", any ? " + " : "", amount,
              mat->washOutputFluid);
    any = true;
  }
  if (any)
    EmitMachineTier(mat, "ore_washer", sb.data);
  SB_Free(&sb);
}

RECIPE_MODULE(WasherRecipes, "ore_washer", VOLT_ULV) {
  for (int i = 0; i < MaterialData_Count(); i++)
    WasherMaterial(MaterialData_Get(i));
}

static void CastRecipes(const MaterialData *mat, int tier, const char *molten) {
  static const char *forms[3] = {"ingot", "plate", "rod"};
  static const char *molds[3] = {"Ingot Casting Mold", "Plate Casting Mold",
                                 "Rod Casting Mold"};
  int count = StageYield(tier, 2.0);
  char *form;
  StrBuf sb;
  SB_Init(&sb);
  for (int f = 0; f < 3; f++) {
    form = Material_FormName(forms[f], mat->name);
    SB_Clear(&sb);
    SB_Printf(&sb, "1000 mB %s + 1 %s -> %d %s", molten, molds[f], count, form);
    EmitMachineTier(mat, "casting_machine", sb.data);
  }
  SB_Free(&sb);
}

static void MetalMaterial(const MaterialData *mat) {
  if (!mat->hasOre)
    return;
  int tier = TierIndex(mat->maxTier);
  Vars vars = {0};
  ParseExtra(mat->routeExtra, &vars);
  char *pure, *ingot, *feed;
  char molten[128];
  pure = Material_FormName("dust_pure", mat->name);
  ingot = Material_FormName("ingot", mat->name);
  snprintf(molten, sizeof(molten), "molten_%s", mat->name);
  const char *route =
      mat->smeltRoute[0] != '\0' ? mat->smeltRoute : "smelt_cast";
  if (strcmp(route, "lens") == 0 || strcmp(mat->process, "lens_cut") == 0)
    return;
  StrBuf sb;
  SB_Init(&sb);
  if (strcmp(route, "direct_cast_fluid") == 0) {
    const char *fluid = GetVar(&vars, "cast_fluid");
    SB_Printf(&sb, "1000 mB %s + 1 Ingot Casting Mold -> %d %s",
              fluid != NULL ? fluid : mat->name, StageYield(tier, 2.0), ingot);
    EmitMachineTier(mat, "casting_machine", sb.data);
  } else {
    if (strcmp(route, "hall_heroult") == 0) {
      feed = Material_FormName("dust", "carbon");
      SB_Printf(&sb,
                "1 %s + 1 %s + 100 mB Cryolite -> 1000 mB %s + 500 mB "
                "carbon_dioxide",
                pure, feed, molten);
      EmitMachineTier(mat, "electrolyzer", sb.data);
      route = "direct_cast_molten";
    }
    if (strcmp(route, "direct_cast_molten") == 0 ||
        strcmp(route, "blast_cast") == 0) {
      CastRecipes(mat, tier, molten);
    } else if (strcmp(route, "nonmetal") == 0) {
      const char *f = GetVar(&vars, "feed");
      SB_Printf(&sb, "1 %s -> 1 %s", f != NULL ? f : pure, ingot);
      EmitNoEnergyFor(mat, sb.data);
    } else {
      SB_Printf(&sb, "1 %s -> 1000 mB %s", pure, molten);
      EmitMachineTier(mat, "smelter", sb.data);
      CastRecipes(mat, tier, molten);
    }
  }
  SB_Free(&sb);
}

RECIPE_MODULE(MetalRecipes, "smelter", VOLT_ULV) {
  for (int i = 0; i < MaterialData_Count(); i++)
    MetalMaterial(MaterialData_Get(i));
}

static void FillRouteVars(const MaterialData *mat, Vars *vars, int ymult,
                          int gas) {
  char name[128], display[64];
  Material_ColorDisplay(mat->name, display, sizeof(display));
  SetVar(vars, "concentrated", Material_FormName("concentrated", mat->name));
  SetVar(vars, "impure", Material_FormName("dust_impure", mat->name));
  SetVar(vars, "pure", Material_FormName("dust_pure", mat->name));
  SetVar(vars, "crystal", Material_FormName("crystal", mat->name));
  snprintf(name, sizeof(name), "molten_%s", mat->name);
  SetVar(vars, "molten", name);
  snprintf(name, sizeof(name), "%s_tetrachloride", mat->name);
  SetVar(vars, "tetrachloride", name);
  snprintf(name, sizeof(name), "%s Lens", display);
  SetVar(vars, "lens", name);
  SetVar(vars, "color", mat->name);
  SetVar(vars, "display", display);
  SetVar(vars, "precipitant",
         HasValue(mat->precipitant) ? mat->precipitant : "");
  SetVar(vars, "solution",
         HasValue(mat->washOutputFluid) ? mat->washOutputFluid : "");
  SetVarInt(vars, "ymult", ymult);
  SetVarInt(vars, "gas", gas);
  SetVarInt(vars, "amount", gas);

  static const struct {
    const char *key;
    int num;
    int den;
  } gasParts[] = {
      {"gas_half", 1, 2}, {"gas_quarter", 1, 4}, {"gas_third", 1, 3},
      {"gas2_3", 2, 3},   {"gas_9_10", 9, 10},   {"gas_1_10", 1, 10},
  };

  for (size_t i = 0; i < sizeof(gasParts) / sizeof(gasParts[0]); i++) {
    int v = gas * gasParts[i].num / gasParts[i].den;
    SetVarInt(vars, gasParts[i].key, v > 0 ? v : 1);
  }
  SetVarInt(vars, "amount_half", gas / 2 > 0 ? gas / 2 : 1);
}

typedef struct {
  char machine[40];
  char input[128];
  int tier;
} ChainStage;

static ChainStage chainStages[96];
static int chainStageCount = 0;
static const MaterialData *chainMat = NULL;
static int chainFloor = 0;

static void PrimaryInputOf(const char *body, char *out, size_t cap) {
  const char *p = body;
  while (*p >= '0' && *p <= '9')
    p++;
  if (strncmp(p, " mB ", 4) == 0)
    p += 4;
  else if (*p == ' ')
    p++;
  const char *end = strstr(p, " + ");
  const char *arrow = strstr(p, " -> ");
  if (arrow != NULL && (end == NULL || arrow < end))
    end = arrow;
  size_t n = end != NULL ? (size_t)(end - p) : strlen(p);
  if (n >= cap)
    n = cap - 1;
  memcpy(out, p, n);
  out[n] = '\0';
}

static void ChainAdd(const MaterialData *mat, const char *machine,
                     const char *input) {
  int t = StageIndex(mat, machine);
  if (t < chainFloor)
    t = chainFloor;
  ItemId produced = Item_FromName(input);
  const Item *producedItem = produced != ITEM_NONE ? Item_Get(produced) : NULL;
  if (producedItem != NULL && t > (int)producedItem->scienceTier)
    t = (int)producedItem->scienceTier;
  if (chainStageCount < (int)(sizeof(chainStages) / sizeof(chainStages[0]))) {
    ChainStage *s = &chainStages[chainStageCount++];
    snprintf(s->machine, sizeof(s->machine), "%s", machine);
    snprintf(s->input, sizeof(s->input), "%s", input);
    s->tier = t;
  }
  if (t > chainFloor)
    chainFloor = t;
}

static void BuildChain(const MaterialData *mat) {
  chainMat = mat;
  chainStageCount = 0;
  chainFloor = 0;
  if (!mat->hasOre)
    return;
  int tier = TierIndex(mat->maxTier);
  const char *form;
  static const char *millIns[3] = {"raw_ore", "crushed", "crushed_purified"};
  for (int s = 0; s < 3; s++) {
    form = Material_FormName(millIns[s], mat->name);
    ChainAdd(mat, "ore_mill", form);
  }
  if (HasValue(mat->concentration)) {
    bool dry = strcmp(mat->concentration, "sorting") == 0;
    bool solution = strcmp(mat->concentration, "leach") == 0 ||
                    strcmp(mat->concentration, "dissolve") == 0;
    bool any = !solution || (HasValue(mat->washOutputFluid) && !dry);
    if (any) {
      form = Material_FormName("crushed_refined", mat->name);
      ChainAdd(mat, "ore_washer", form);
    }
  }
  const RouteDef *route = FindRoute(mat->process);
  Vars vars = {0};
  FillRouteVars(mat, &vars, StageYield(tier, 1.5), FluidAmount(500, tier));
  ParseExtra(mat->routeExtra, &vars);
  StrBuf sb;
  SB_Init(&sb);
  char input[128];
  bool hasSolMachine = route != NULL && route->solutionMachine[0] != '\0';
  bool precipMode = route != NULL && strcmp(route->solutionMode,
                                            "crystallize_or_precipitate") == 0;
  bool dissolveMode =
      route != NULL && strcmp(route->solutionMode, "crystallize_dissolve") == 0;
  if (hasSolMachine) {
    SB_Clear(&sb);
    Substitute(&sb, route->solutionInputs, &vars);
    PrimaryInputOf(sb.data, input, sizeof(input));
    ChainAdd(mat, route->solutionMachine, input);
  } else if (precipMode) {
    if (HasValue(mat->precipitant))
      ChainAdd(mat, "precipitation_tank", mat->washOutputFluid);
    else
      ChainAdd(mat, "crystallizer", mat->washOutputFluid);
    if (!mat->hasCrystal && route->purifier) {
      form = Material_FormName("dust_impure", mat->name);
      ChainAdd(mat, "purifier", form);
    }
    if (mat->hasCrystal) {
      form = Material_FormName("crystal", mat->name);
      ChainAdd(mat, "roaster", form);
    }
  } else if (dissolveMode) {
    ChainAdd(mat, "crystallizer", mat->washOutputFluid);
  }
  if (!hasSolMachine && !precipMode && !dissolveMode) {
    if (route != NULL) {
      for (const RouteStep *step = route->steps; step->machine != NULL;
           step++) {
        if (!StepMatches(step, &vars))
          continue;
        SB_Clear(&sb);
        Substitute(&sb, step->inputs, &vars);
        PrimaryInputOf(sb.data, input, sizeof(input));
        ChainAdd(mat, step->machine, input);
      }
    }
    if (!mat->hasCrystal && (route == NULL || route->purifier)) {
      form = Material_FormName("dust_impure", mat->name);
      ChainAdd(mat, "purifier", form);
    }
  } else if (route != NULL) {
    for (const RouteStep *step = route->steps; step->machine != NULL; step++) {
      if (!StepMatches(step, &vars))
        continue;
      SB_Clear(&sb);
      Substitute(&sb, step->inputs, &vars);
      PrimaryInputOf(sb.data, input, sizeof(input));
      ChainAdd(mat, step->machine, input);
    }
  }
  SB_Free(&sb);
  const char *mroute =
      mat->smeltRoute[0] != '\0' ? mat->smeltRoute : "smelt_cast";
  bool lens = strcmp(mroute, "lens") == 0 ||
              (mat->process[0] != '\0' && strcmp(mat->process, "lens_cut") == 0);
  if (!lens) {
    char molten[128];
    snprintf(molten, sizeof(molten), "molten_%s", mat->name);
    if (strcmp(mroute, "direct_cast_fluid") == 0) {
      const char *fluid = GetVar(&vars, "cast_fluid");
      ChainAdd(mat, "casting_machine", fluid != NULL ? fluid : mat->name);
    } else {
      if (strcmp(mroute, "hall_heroult") == 0) {
        form = Material_FormName("dust_pure", mat->name);
        ChainAdd(mat, "electrolyzer", form);
        mroute = "direct_cast_molten";
      }
      if (strcmp(mroute, "direct_cast_molten") == 0 ||
          strcmp(mroute, "blast_cast") == 0) {
        ChainAdd(mat, "casting_machine", molten);
      } else if (strcmp(mroute, "nonmetal") == 0) {
        const char *f = GetVar(&vars, "feed");
        if (f != NULL)
          form = f;
        else
          form = Material_FormName("dust_pure", mat->name);
        ChainAdd(mat, "furnace", form);
      } else {
        form = Material_FormName("dust_pure", mat->name);
        ChainAdd(mat, "smelter", form);
        ChainAdd(mat, "casting_machine", molten);
      }
    }
  }
}

static int ChainTierFor(const MaterialData *mat, const char *machine,
                        const char *body) {
  if (chainMat != mat)
    BuildChain(mat);
  char input[128];
  PrimaryInputOf(body, input, sizeof(input));
  for (int i = 0; i < chainStageCount; i++)
    if (strcmp(chainStages[i].machine, machine) == 0 &&
        strcmp(chainStages[i].input, input) == 0)
      return chainStages[i].tier;
  return StageIndex(mat, machine);
}

static void RoastMaterial(const MaterialData *mat) {
  if (!mat->hasOre)
    return;
  const RouteDef *route = FindRoute(mat->process);
  if (route == NULL)
    return;
  int tier = TierIndex(mat->maxTier);
  Vars vars = {0};
  FillRouteVars(mat, &vars, StageYield(tier, 1.5), FluidAmount(500, tier));
  ParseExtra(mat->routeExtra, &vars);
  StrBuf body;
  SB_Init(&body);
  for (const RouteStep *step = route->steps; step->machine != NULL; step++) {
    if (!StepMatches(step, &vars))
      continue;
    SB_Clear(&body);
    Substitute(&body, step->inputs, &vars);
    SB_Append(&body, " -> ");
    Substitute(&body, step->outputs, &vars);
    EmitMachineTier(mat, step->machine, body.data);
  }
  SB_Free(&body);
}

RECIPE_MODULE(RoastRecipes, "roaster", VOLT_ULV) {
  for (int i = 0; i < MaterialData_Count(); i++)
    RoastMaterial(MaterialData_Get(i));
}

typedef struct {
  const char *fluid;
  const char *waste;
} WasteRule;

static const WasteRule purifyWasteRules[] = {
    {"sulfuric_acid", "acid_tailings"},
    {"hydrochloric_acid", "acid_tailings"},
    {"hydrogen_fluoride", "acid_tailings"},
    {"hydrogen_cyanide", "barren_cyanide_solution"},
    {"cyanide_solution", "barren_cyanide_solution"},
    {"ammonium_chloride_solution", "tailings"},
    {"titanium_tetrachloride", "tailings"},
    {"zirconium_tetrachloride", "tailings"},
    {"water", "spent_brine"},
};
static const WasteRule precipitantWasteRules[] = {
    {"sodium_carbonate", "spent_brine"},
    {"ammonia", "spent_lye"},
    {"sodium_hydroxide_solution", "spent_lye"},
};

static const char *WasteFor(const WasteRule *rules, int count,
                            const char *fluid) {
  for (int i = 0; i < count; i++)
    if (strcmp(rules[i].fluid, fluid) == 0)
      return rules[i].waste;
  return "acid_tailings";
}

static const char *PurifyWaste(const char *fluid) {
  return WasteFor(purifyWasteRules,
                  (int)(sizeof(purifyWasteRules) / sizeof(purifyWasteRules[0])),
                  fluid);
}

static const char *PrecipitantWaste(const char *fluid) {
  return WasteFor(
      precipitantWasteRules,
      (int)(sizeof(precipitantWasteRules) / sizeof(precipitantWasteRules[0])),
      fluid);
}

static void SolutionMaterial(const MaterialData *mat) {
  if (!mat->hasOre)
    return;
  int tier = TierIndex(mat->maxTier);
  const RouteDef *route = FindRoute(mat->process);
  int ymult = StageYield(tier, 1.5);
  int amount = FluidAmount(500, tier);
  char *form;
  StrBuf sb;
  SB_Init(&sb);
  if ((route == NULL || route->purifier) && !mat->hasCrystal) {
    form = Material_FormName("dust_impure", mat->name);
    SB_Printf(&sb, "1 %s", form);
    if (HasValue(mat->purifyFluid))
      SB_Printf(&sb, " + 1000 mB %s", mat->purifyFluid);
    SB_Append(&sb, " -> ");
    form = Material_FormName("dust_pure", mat->name);
    SB_Printf(&sb, "%d %s", ymult, form);
    if (HasValue(mat->purifyFluid))
      SB_Printf(&sb, " + 1000 mB %s", PurifyWaste(mat->purifyFluid));
    EmitMachineTier(mat, "purifier", sb.data);
  }
  if (!HasValue(mat->washOutputFluid)) {
    SB_Free(&sb);
    return;
  }
  Vars vars = {0};
  FillRouteVars(mat, &vars, ymult, amount);
  if (route != NULL && route->solutionMachine[0] != '\0') {
    SB_Clear(&sb);
    Substitute(&sb, route->solutionInputs, &vars);
    SB_Append(&sb, " -> ");
    Substitute(&sb, route->solutionOutputs, &vars);
    EmitMachineTier(mat, route->solutionMachine, sb.data);
    SB_Free(&sb);
    return;
  }
  const char *mode = route != NULL ? route->solutionMode : "";
  if (strcmp(mode, "crystallize_or_precipitate") == 0) {
    SB_Clear(&sb);
    if (HasValue(mat->precipitant)) {
      form = Material_FormName("crystal", mat->name);
      const char *solid = mat->hasCrystal ? form : NULL;
      if (solid == NULL) {
        form = Material_FormName("dust_impure", mat->name);
        solid = form;
      }
      SB_Printf(&sb, "%d mB %s + %d mB %s -> %d %s + %d mB %s", amount,
                mat->washOutputFluid, amount / 2, mat->precipitant, ymult,
                solid, amount, PrecipitantWaste(mat->precipitant));
      EmitMachineTier(mat, "precipitation_tank", sb.data);
    } else {
      form = Material_FormName("crystal", mat->name);
      const char *solid = mat->hasCrystal ? form : NULL;
      if (solid == NULL) {
        form = Material_FormName("dust_pure", mat->name);
        solid = form;
      }
      SB_Printf(&sb, "%d mB %s -> %d %s + %d mB Spent Lye", amount,
                mat->washOutputFluid, ymult, solid, amount);
      EmitMachineTier(mat, "crystallizer", sb.data);
    }
    if (mat->hasCrystal) {
      char *crystal = Material_FormName("crystal", mat->name);
      char *pure = Material_FormName("dust_pure", mat->name);
      SB_Clear(&sb);
      SB_Printf(&sb, "1 %s -> %d %s + %d mB Steam", crystal, ymult, pure,
                amount / 2 > 0 ? amount / 2 : 1);
      EmitMachineTier(mat, "roaster", sb.data);
    }
  } else if (strcmp(mode, "crystallize_dissolve") == 0) {
    SB_Clear(&sb);
    form = Material_FormName("dust_pure", mat->name);
    SB_Printf(&sb, "%d mB %s -> %d %s + %d mB Spent Brine", amount,
              mat->washOutputFluid, ymult, form, amount);
    EmitMachineTier(mat, "crystallizer", sb.data);
  }
  SB_Free(&sb);
}

RECIPE_MODULE(SolutionRecipes, "purifier", VOLT_ULV) {
  for (int i = 0; i < MaterialData_Count(); i++)
    SolutionMaterial(MaterialData_Get(i));
}
