#include "game.h"
#include "machines.h"
#include "quests.h"
#include "recipes.h"
#include "energy_tier.h"
#include "gas_gen.h"
#include <ctype.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void Indent(FILE *f, int n) {
  for (int i = 0; i < n; i++)
    fputs("  ", f);
}

static void JStr(FILE *f, const char *s) {
  fputc('"', f);
  if (s != NULL) {
    for (const unsigned char *p = (const unsigned char *)s; *p; p++) {
      switch (*p) {
      case '"':
        fputs("\\\"", f);
        break;
      case '\\':
        fputs("\\\\", f);
        break;
      case '\n':
        fputs("\\n", f);
        break;
      case '\r':
        fputs("\\r", f);
        break;
      case '\t':
        fputs("\\t", f);
        break;
      default:
        if (*p < 0x20)
          fprintf(f, "\\u%04x", *p);
        else
          fputc(*p, f);
      }
    }
  }
  fputc('"', f);
}

static const char *TierName(uint8_t tier) {
  if (tier >= VOLT_COUNT)
    return NULL;
  return VoltageTier_Name((VoltageTier)tier);
}

static const char *SlotRoleName(MachineSlotRole role) {
  switch (role) {
  case MACHINE_SLOT_INPUT:
    return "input";
  case MACHINE_SLOT_OUTPUT:
    return "output";
  case MACHINE_SLOT_AUX:
    return "aux";
  case MACHINE_SLOT_NONCONSUMABLE:
    return "nonconsumable";
  case MACHINE_SLOT_NONE:
    return "none";
  }
  return "unknown";
}

static const char *ItemTypeName(ItemType type) {
  switch (type) {
  case ITEM_TYPE_NONE:
    return "none";
  case ITEM_TYPE_BLOCK:
    return "block";
  case ITEM_TYPE_TOOL:
    return "tool";
  case ITEM_TYPE_MATERIAL:
    return "material";
  case ITEM_TYPE_CONSUMABLE:
    return "consumable";
  }
  return "unknown";
}

static void DumpTiers(FILE *f) {
  fputs("  \"tiers\": [\n", f);
  for (int t = 0; t < VOLT_COUNT; t++) {
    const VoltageTierDef *def = VoltageTier_Get((VoltageTier)t);
    Indent(f, 2);
    fputs("{\"index\": ", f);
    fprintf(f, "%d", t);
    fputs(", \"name\": ", f);
    JStr(f, def != NULL ? def->name : TierName((uint8_t)t));
    fputs(", \"euPerTick\": ", f);
    fprintf(f, "%llu", (unsigned long long)(def != NULL ? def->euPerTick : 0));
    fputs(", \"canOverclock\": ", f);
    fputs((def != NULL && def->canOverclock) ? "true" : "false", f);
    fputs("}", f);
    if (t + 1 < VOLT_COUNT)
      fputc(',', f);
    fputc('\n', f);
  }
  fputs("  ],\n", f);
}

static void DumpMachines(FILE *f) {
  fputs("  \"machines\": [\n", f);
  int count = Machine_Count();
  for (int i = 0; i < count; i++) {
    const MachineDef *m = Machine_Get(i);
    Indent(f, 2);
    fputs("{\n", f);
    Indent(f, 3);
    fputs("\"id\": ", f);
    JStr(f, m->id);
    fputs(",\n", f);
    Indent(f, 3);
    fputs("\"name\": ", f);
    JStr(f, m->name);
    fputs(",\n", f);
    Indent(f, 3);
    fputs("\"voltageTierIndex\": ", f);
    fprintf(f, "%d,\n", (int)m->voltageTier);
    Indent(f, 3);
    fputs("\"voltageTier\": ", f);
    JStr(f, TierName(m->voltageTier));
    fputs(",\n", f);
    Indent(f, 3);
    fputs("\"recipeId\": ", f);
    JStr(f, m->recipeId);
    fputs(",\n", f);
    Indent(f, 3);
    fputs("\"extraRecipeIds\": [", f);
    int extraCount = m->extraRecipeIdCount < MACHINE_RECIPE_IDS_MAX
                         ? m->extraRecipeIdCount
                         : MACHINE_RECIPE_IDS_MAX;
    for (int ri = 0; ri < extraCount; ri++) {
      if (ri > 0)
        fputs(", ", f);
      JStr(f, m->extraRecipeIds[ri]);
    }
    fputs("],\n", f);
    Indent(f, 3);
    fputs("\"defaultTime\": ", f);
    fprintf(f, "%u,\n", m->defaultTime);
    Indent(f, 3);
    fputs("\"inputSlots\": ", f);
    fprintf(f, "%d,\n", m->inputSlots);
    Indent(f, 3);
    fputs("\"outputSlots\": ", f);
    fprintf(f, "%d,\n", m->outputSlots);
    Indent(f, 3);
    fputs("\"slotCount\": ", f);
    fprintf(f, "%d,\n", m->slotCount);
    Indent(f, 3);
    fputs("\"providenceSlot\": ", f);
    fprintf(f, "%d,\n", (int)m->providenceSlot);

    Indent(f, 3);
    fputs("\"slots\": [", f);
    for (int s = 0; s < m->slotCount; s++) {
      const MachineSlot *sl = &m->slots[s];
      if (s > 0)
        fputc(',', f);
      fputs("{\"role\": ", f);
      JStr(f, SlotRoleName(sl->role));
      fputs(", \"acceptTag\": ", f);
      JStr(f, sl->acceptTag);
      fputs(", \"hasAcceptFn\": ", f);
      fputs(sl->accept != NULL ? "true" : "false", f);
      fprintf(f, ", \"max\": %d, \"takeOnly\": %s, \"sides\": %u}", sl->max,
              sl->takeOnly ? "true" : "false", (unsigned)sl->sides);
    }
    fputs("],\n", f);

    Indent(f, 3);
    fputs("\"fluidTanks\": [", f);
    for (int t = 0; t < m->fluidTankCount; t++) {
      const MachineFluidTankDef *tank = &m->fluidTanks[t];
      if (t > 0)
        fputc(',', f);
      char capbuf[48];
      U128_Format(capbuf, sizeof(capbuf), tank->capacity);
      fprintf(
          f, "{\"capacity\": %s, \"input\": %s, \"output\": %s, \"fluidTag\": ",
          capbuf, tank->input ? "true" : "false",
          tank->output ? "true" : "false");
      JStr(f, tank->fluidTag);
      fprintf(f, ", \"sides\": %u}", (unsigned)tank->sides);
    }
    fputs("],\n", f);

    Indent(f, 3);
    fputs("\"energyStorages\": [", f);
    for (int e = 0; e < m->energyStorageCount; e++) {
      const MachineEnergyStorageDef *es = &m->energyStorages[e];
      if (e > 0)
        fputc(',', f);
      fprintf(
          f,
          "{\"capacity\": %llu, \"maxReceive\": %llu, \"maxExtract\": %llu, "
          "\"input\": %s, \"output\": %s, \"sides\": %u, \"tier\": ",
          (unsigned long long)es->capacity, (unsigned long long)es->maxReceive,
          (unsigned long long)es->maxExtract, es->input ? "true" : "false",
          es->output ? "true" : "false", (unsigned)es->sides);
      if (es->hasTier)
        JStr(f, TierName((uint8_t)es->tier));
      else
        fputs("null", f);
      fputc('}', f);
    }
    fputs("]\n", f);

    Indent(f, 2);
    fputs("}", f);
    if (i + 1 < count)
      fputc(',', f);
    fputc('\n', f);
  }
  fputs("  ],\n", f);
}

static void DumpIngredient(FILE *f, const Ingredient *ing, int chance,
                           bool isOutput) {
  if (ing == NULL || ing->amount == 0) {
    fputs("null", f);
    return;
  }
  fputc('{', f);
  if (ing->kind == INGREDIENT_ITEM) {
    const Item *it = Item_Get(ing->item);
    fputs("\"item\": ", f);
    JStr(f, it != NULL ? it->name : NULL);
    fprintf(f, ", \"count\": %llu", (unsigned long long)ing->amount);
  } else if (ing->kind == INGREDIENT_FLUID) {
    const Fluid *fl = Fluid_Get(ing->fluid);
    fputs("\"fluid\": ", f);
    JStr(f, fl != NULL ? fl->name : NULL);
    fprintf(f, ", \"amount\": %llu", (unsigned long long)ing->amount);
  } else if (ing->kind == INGREDIENT_TAG) {
    fputs("\"tags\": [", f);
    for (int t = 0; t < ing->tagCount; t++) {
      if (t > 0)
        fputs(", ", f);
      JStr(f, ing->tags[t]);
    }
    fprintf(f, "], \"count\": %llu", (unsigned long long)ing->amount);
  }
  if (isOutput)
    fprintf(f, ", \"chance\": %d", chance);
  fputc('}', f);
}

static void DumpRecipes(FILE *f) {
  fputs("  \"recipes\": [\n", f);
  int count = Recipes_Count();
  for (int i = 0; i < count; i++) {
    const Recipe *r = Recipes_Get(i);
    Indent(f, 2);
    fputs("{\n", f);
    Indent(f, 3);
    fprintf(f, "\"index\": %d,\n", i);
    Indent(f, 3);
    fputs("\"machine\": ", f);
    JStr(f, r->machine);
    fputs(",\n", f);
    Indent(f, 3);
    fputs("\"source\": ", f);
    JStr(f, r->file);
    fprintf(f, ",\n");
    Indent(f, 3);
    fprintf(f, "\"line\": %d,\n", (int)r->line);
    Indent(f, 3);
    fprintf(f, "\"shaped\": %s,\n", r->shaped ? "true" : "false");
    Indent(f, 3);
    fprintf(f, "\"time\": %u,\n", r->time);
    Indent(f, 3);
    fprintf(f, "\"mode\": %u,\n", (unsigned)r->mode);
    Indent(f, 3);
    fputs("\"energy\": {\"type\": ", f);
    JStr(f, r->energyType == RECIPE_ENERGY_EU ? "eu" : "none");
    fprintf(f, ", \"euPerTick\": %llu, \"minTierIndex\": %u, \"minTier\": ",
            (unsigned long long)r->euPerTick, (unsigned)r->voltageFloor);
    JStr(f, TierName(r->voltageFloor));
    fprintf(f, ", \"scienceTierIndex\": %u, \"scienceTier\": ",
            (unsigned)r->scienceTier);
    JStr(f, TierName(r->scienceTier));
    fputs("},\n", f);

    Indent(f, 3);
    fputs("\"inputs\": [", f);
    for (int c = 0; c < r->inputCount; c++) {
      if (c > 0)
        fputs(", ", f);
      DumpIngredient(f, &r->inputs[c], 100, false);
    }
    fputs("],\n", f);

    Indent(f, 3);
    fputs("\"outputs\": [", f);
    for (int c = 0; c < r->outputCount; c++) {
      if (c > 0)
        fputs(", ", f);
      DumpIngredient(f, &r->outputs[c],
                     r->outputChance != NULL ? r->outputChance[c] : 100, true);
    }
    fputs("]\n", f);

    Indent(f, 2);
    fputs("}", f);
    if (i + 1 < count)
      fputc(',', f);
    fputc('\n', f);
  }
  fputs("  ],\n", f);
}

static void DumpItems(FILE *f) {
  fputs("  \"items\": [\n", f);
  int count = (int)Item_Count();
  bool first = true;
  for (int i = 1; i < count; i++) {
    const Item *it = Item_Get((ItemId)i);
    if (it == NULL)
      continue;
    if (!first)
      fputs(",\n", f);
    first = false;
    Indent(f, 2);
    fputs("{\"id\": ", f);
    fprintf(f, "%d", i);
    fputs(", \"name\": ", f);
    JStr(f, it->name);
    fputs(", \"displayName\": ", f);
    JStr(f, it->displayName);
    fputs(", \"type\": ", f);
    JStr(f, ItemTypeName(it->type));
    fputs(", \"tags\": ", f);
    JStr(f, it->tags);
    fprintf(f, ", \"tierIndex\": %u, \"tier\": ", (unsigned)it->scienceTier);
    JStr(f, TierName(it->scienceTier));
    fprintf(f, ", \"durability\": %u", (unsigned)it->durability);
    fputs(", \"tooltip\": ", f);
    JStr(f, it->tooltip);
    fputs("}", f);
  }
  fputs("\n  ],\n", f);
}

static void DumpFluids(FILE *f) {
  fputs("  \"fluids\": [\n", f);
  int count = (int)Fluid_Count();
  bool first = true;
  for (int i = 1; i < count; i++) {
    const Fluid *fl = Fluid_Get((FluidId)i);
    if (fl == NULL)
      continue;
    if (!first)
      fputs(",\n", f);
    first = false;
    Indent(f, 2);
    fputs("{\"id\": ", f);
    fprintf(f, "%d", i);
    fputs(", \"name\": ", f);
    JStr(f, fl->name);
    fputs(", \"displayName\": ", f);
    JStr(f, fl->displayName);
    fprintf(f, ", \"tierIndex\": %u, \"tier\": ", (unsigned)fl->scienceTier);
    JStr(f, TierName(fl->scienceTier));
    fprintf(f, ", \"fuelValue\": %u", (unsigned)fl->fuelValue);
    fputs("}", f);
  }
  fputs("\n  ],\n", f);
}

static void DumpQuests(FILE *f) {
  fputs("  \"quests\": [\n", f);
  bool first = true;
  for (int i = 0; i < Quests_Count(); i++) {
    const Quest *q = Quests_ByIndex(i);
    if (!first)
      fputs(",\n", f);
    first = false;
    Indent(f, 2);
    fputs("{\"id\": ", f);
    JStr(f, q->id);
    fputs(", \"name\": ", f);
    JStr(f, q->name);
    const QuestChapter *ch = Quests_ChapterByIndex(q->chapter);
    fputs(", \"chapter\": ", f);
    JStr(f, ch != NULL ? ch->id : "");
    fprintf(f, ", \"tier\": \"%s\", \"tasks\": [", TierName(q->minTier));
    for (int t = 0; t < q->taskCount; t++) {
      if (q->tasks[t].type == QUEST_TASK_CHECKBOX) {
        fprintf(f, "%s{\"type\": \"check\"}", t > 0 ? ", " : "");
        continue;
      }
      fprintf(f, "%s{\"type\": \"%s\", \"item\": ", t > 0 ? ", " : "",
              q->tasks[t].type == QUEST_TASK_CONSUME ? "consume" : "have");
      JStr(f, Item_Get(q->tasks[t].item)->name);
      fprintf(f, ", \"count\": %llu}", (unsigned long long)q->tasks[t].count);
    }
    fputs("], \"rewards\": [", f);
    for (int r = 0; r < q->rewardCount; r++) {
      const QuestReward *rw = &q->rewards[r];
      fprintf(f, "%s{\"type\": \"%s\", \"options\": [", r > 0 ? ", " : "",
              rw->type == QUEST_REWARD_CHOICE ? "choice" : "item");
      for (int o = 0; o < rw->optionCount; o++) {
        fprintf(f, "%s[", o > 0 ? ", " : "");
        JStr(f, Item_Get(rw->options[o])->name);
        fprintf(f, ", %llu]", (unsigned long long)rw->optionCounts[o]);
      }
      fputs("]}", f);
    }
    fputs("]}", f);
  }
  fputs("\n  ],\n", f);
}

static void DumpBlocks(FILE *f) {
  fputs("  \"blocks\": [\n", f);
  int count = (int)Block_Count();
  bool first = true;
  for (int i = 1; i < count; i++) {
    const BlockType *bt = Block_GetType((BlockId)i);
    if (bt == NULL)
      continue;
    if (!first)
      fputs(",\n", f);
    first = false;
    Indent(f, 2);
    fputs("{\"id\": ", f);
    fprintf(f, "%d", i);
    fputs(", \"name\": ", f);
    JStr(f, bt->name);
    fprintf(f, ", \"solid\": %s, \"transparent\": %s",
            bt->solid ? "true" : "false", bt->transparent ? "true" : "false");
    fprintf(f, ", \"shape\": %d, \"hardness\": %g, \"light\": %u",
            (int)bt->shape, (double)bt->hardness, (unsigned)bt->light);
    fprintf(f, ", \"drop\": %d, \"dropItem\": ", (int)bt->drop);
    const char *din = bt->dropItemName;
    if (din == NULL && bt->dropItemId != ITEM_NONE) {
      const Item *dit = Item_Get(bt->dropItemId);
      din = dit != NULL ? dit->name : NULL;
    }
    JStr(f, din);
    fputs(", \"tiles\": [", f);
    for (int t = 0; t < 6; t++)
      fprintf(f, "%s%u", t > 0 ? ", " : "", (unsigned)bt->tiles[t]);
    fputs("]}", f);
  }
  fputs("\n  ]\n", f);
}

typedef struct {
  int producerRecipes;
  int consumerRecipes;
  int usesRecipes;
  bool exempt;
} DumpUseStats;

static bool DumpStrEqI(const char *a, const char *b) {
  if (a == NULL || b == NULL)
    return false;
  while (*a && *b) {
    if (tolower((unsigned char)*a) != tolower((unsigned char)*b))
      return false;
    a++;
    b++;
  }
  return *a == '\0' && *b == '\0';
}

static bool DumpContainsI(const char *hay, const char *needle) {
  if (hay == NULL || needle == NULL)
    return false;
  size_t nlen = strlen(needle);
  if (nlen == 0)
    return true;
  for (const char *p = hay; *p; p++) {
    size_t i = 0;
    while (i < nlen && p[i] &&
           tolower((unsigned char)p[i]) == tolower((unsigned char)needle[i]))
      i++;
    if (i == nlen)
      return true;
  }
  return false;
}

static bool DumpHasOnly(const GameDumpOptions *opts, const char *name) {
  if (opts == NULL || opts->only == NULL || opts->only[0] == '\0')
    return false;
  const char *p = opts->only;
  while (*p) {
    while (*p == ',' || *p == ' ' || *p == '|')
      p++;
    while (*p == '-')
      p++;
    if (*p == '\0')
      break;
    const char *e = p;
    while (*e && *e != ',' && *e != ' ' && *e != '|')
      e++;
    size_t n = (size_t)(e - p);
    if (strlen(name) == n && strncasecmp(p, name, n) == 0)
      return true;
    p = e;
  }
  return false;
}

static int DumpTierIndex(const char *name) {
  if (name == NULL || name[0] == '\0')
    return -1;
  char *end = NULL;
  long v = strtol(name, &end, 10);
  if (end != name && *end == '\0')
    return (int)v;
  const VoltageTierDef *def = VoltageTier_Find(name);
  if (def != NULL)
    return (int)def->tier;
  return -1;
}

static bool DumpMatchTier(int tierIndex, const char *filter) {
  int want = DumpTierIndex(filter);
  if (want < 0)
    return filter == NULL || filter[0] == '\0';
  return tierIndex == want;
}

static bool DumpRecipeMentionsMachine(const Recipe *r, const char *machine) {
  if (r == NULL || machine == NULL || machine[0] == '\0')
    return true;
  if (DumpContainsI(r->machine, machine))
    return true;
  const MachineDef *m = Machine_Find(machine);
  if (m == NULL)
    return false;
  if (strcmp(r->machine, m->id) == 0)
    return true;
  for (int i = 0; i < m->extraRecipeIdCount && i < MACHINE_RECIPE_IDS_MAX;
       i++) {
    if (m->extraRecipeIds[i] != NULL &&
        strcmp(r->machine, m->extraRecipeIds[i]) == 0)
      return true;
  }
  return false;
}

static bool DumpItemProducedByMachine(ItemId id, const char *machine) {
  if (machine == NULL || machine[0] == '\0')
    return true;
  int count = Recipes_Count();
  for (int i = 0; i < count; i++) {
    const Recipe *r = Recipes_Get(i);
    if (!DumpRecipeMentionsMachine(r, machine))
      continue;
    for (int k = 0; k < r->outputCount; k++) {
      const Ingredient *ing = &r->outputs[k];
      if (ing->kind == INGREDIENT_ITEM && ing->amount > 0 && ing->item == id)
        return true;
    }
  }
  return false;
}

static bool DumpItemConsumedByMachine(ItemId id, const char *machine) {
  if (machine == NULL || machine[0] == '\0')
    return true;
  int count = Recipes_Count();
  for (int i = 0; i < count; i++) {
    const Recipe *r = Recipes_Get(i);
    if (!DumpRecipeMentionsMachine(r, machine))
      continue;
    for (int k = 0; k < r->inputCount; k++) {
      const Ingredient *ing = &r->inputs[k];
      if (ing->kind == INGREDIENT_ITEM && ing->amount > 0 && ing->item == id)
        return true;
      if (ing->kind == INGREDIENT_TAG && ing->amount > 0) {
        for (int t = 0; t < ing->tagCount; t++) {
          int n = 0;
          const ItemId *ids = Item_TagItems(ing->tags[t], &n);
          for (int j = 0; j < n; j++)
            if (ids[j] == id)
              return true;
        }
      }
    }
  }
  return false;
}

static bool DumpFluidProducedByMachine(FluidId id, const char *machine) {
  if (machine == NULL || machine[0] == '\0')
    return true;
  int count = Recipes_Count();
  for (int i = 0; i < count; i++) {
    const Recipe *r = Recipes_Get(i);
    if (!DumpRecipeMentionsMachine(r, machine))
      continue;
    for (int k = 0; k < r->outputCount; k++) {
      const Ingredient *ing = &r->outputs[k];
      if (ing->kind == INGREDIENT_FLUID && ing->amount > 0 && ing->fluid == id)
        return true;
    }
  }
  return false;
}

static bool DumpFluidConsumedByMachine(FluidId id, const char *machine) {
  if (machine == NULL || machine[0] == '\0')
    return true;
  int count = Recipes_Count();
  for (int i = 0; i < count; i++) {
    const Recipe *r = Recipes_Get(i);
    if (!DumpRecipeMentionsMachine(r, machine))
      continue;
    for (int k = 0; k < r->inputCount; k++) {
      const Ingredient *ing = &r->inputs[k];
      if (ing->kind == INGREDIENT_FLUID && ing->amount > 0 && ing->fluid == id)
        return true;
    }
  }
  return false;
}

static void DumpBuildItemStats(DumpUseStats *stats, int itemCount) {
  for (int i = 0; i < itemCount; i++) {
    stats[i].producerRecipes = 0;
    stats[i].consumerRecipes = 0;
    stats[i].usesRecipes = 0;
    stats[i].exempt = false;
  }
  static const char *const exemptTags[] = {"worldgen", "raw", "raw_ore",
                                           "voltage_part:circuit",
                                           "voltage_part:mystery_box"};
  for (size_t e = 0; e < sizeof(exemptTags) / sizeof(exemptTags[0]); e++) {
    int n = 0;
    const ItemId *ids = Item_TagItems(exemptTags[e], &n);
    for (int k = 0; k < n; k++)
      if ((int)ids[k] < itemCount)
        stats[ids[k]].exempt = true;
  }
  int rcount = Recipes_Count();
  unsigned char *seenP = calloc((size_t)itemCount, 1);
  unsigned char *seenC = calloc((size_t)itemCount, 1);
  unsigned char *seenU = calloc((size_t)itemCount, 1);
  if (seenP == NULL || seenC == NULL || seenU == NULL) {
    free(seenP);
    free(seenC);
    free(seenU);
    return;
  }
  for (int i = 0; i < rcount; i++) {
    const Recipe *r = Recipes_Get(i);
    int pN = 0, cN = 0, uN = 0;
    int pIds[64], cIds[64], uIds[128];
    for (int k = 0; k < r->inputCount; k++) {
      const Ingredient *ing = &r->inputs[k];
      if (ing->amount == 0)
        continue;
      if (ing->kind == INGREDIENT_ITEM) {
        int id = (int)ing->item;
        if (id > 0 && id < itemCount) {
          if (!seenC[id] && cN < 64) {
            seenC[id] = 1;
            cIds[cN++] = id;
          }
          if (!seenU[id] && uN < 128) {
            seenU[id] = 1;
            uIds[uN++] = id;
          }
        }
      } else if (ing->kind == INGREDIENT_TAG) {
        for (int t = 0; t < ing->tagCount; t++) {
          int n = 0;
          const ItemId *ids = Item_TagItems(ing->tags[t], &n);
          for (int j = 0; j < n; j++) {
            int id = (int)ids[j];
            if (id > 0 && id < itemCount) {
              if (!seenC[id] && cN < 64) {
                seenC[id] = 1;
                cIds[cN++] = id;
              }
              if (!seenU[id] && uN < 128) {
                seenU[id] = 1;
                uIds[uN++] = id;
              }
            }
          }
        }
      }
    }
    for (int k = 0; k < r->outputCount; k++) {
      const Ingredient *ing = &r->outputs[k];
      if (ing->amount == 0 ||
          (r->outputChance != NULL && r->outputChance[k] == 0))
        continue;
      if (ing->kind == INGREDIENT_ITEM) {
        int id = (int)ing->item;
        if (id > 0 && id < itemCount) {
          if (!seenP[id] && pN < 64) {
            seenP[id] = 1;
            pIds[pN++] = id;
          }
          if (!seenU[id] && uN < 128) {
            seenU[id] = 1;
            uIds[uN++] = id;
          }
        }
      }
    }
    for (int j = 0; j < pN; j++) {
      stats[pIds[j]].producerRecipes++;
      seenP[pIds[j]] = 0;
    }
    for (int j = 0; j < cN; j++) {
      stats[cIds[j]].consumerRecipes++;
      seenC[cIds[j]] = 0;
    }
    for (int j = 0; j < uN; j++) {
      stats[uIds[j]].usesRecipes++;
      seenU[uIds[j]] = 0;
    }
  }
  free(seenP);
  free(seenC);
  free(seenU);
}

static void DumpBuildFluidStats(DumpUseStats *stats, int fluidCount) {
  for (int i = 0; i < fluidCount; i++) {
    stats[i].producerRecipes = 0;
    stats[i].consumerRecipes = 0;
    stats[i].usesRecipes = 0;
    stats[i].exempt = GasGen_IsCollectedFluid((FluidId)i);
  }
  int rcount = Recipes_Count();
  unsigned char *seenP = calloc((size_t)fluidCount, 1);
  unsigned char *seenC = calloc((size_t)fluidCount, 1);
  unsigned char *seenU = calloc((size_t)fluidCount, 1);
  if (seenP == NULL || seenC == NULL || seenU == NULL) {
    free(seenP);
    free(seenC);
    free(seenU);
    return;
  }
  for (int i = 0; i < rcount; i++) {
    const Recipe *r = Recipes_Get(i);
    int pN = 0, cN = 0, uN = 0;
    int pIds[64], cIds[64], uIds[128];
    for (int k = 0; k < r->inputCount; k++) {
      const Ingredient *ing = &r->inputs[k];
      if (ing->kind != INGREDIENT_FLUID || ing->amount == 0)
        continue;
      int id = (int)ing->fluid;
      if (id > 0 && id < fluidCount) {
        if (!seenC[id] && cN < 64) {
          seenC[id] = 1;
          cIds[cN++] = id;
        }
        if (!seenU[id] && uN < 128) {
          seenU[id] = 1;
          uIds[uN++] = id;
        }
      }
    }
    for (int k = 0; k < r->outputCount; k++) {
      const Ingredient *ing = &r->outputs[k];
      if (ing->kind != INGREDIENT_FLUID || ing->amount == 0 ||
          (r->outputChance != NULL && r->outputChance[k] == 0))
        continue;
      int id = (int)ing->fluid;
      if (id > 0 && id < fluidCount) {
        if (!seenP[id] && pN < 64) {
          seenP[id] = 1;
          pIds[pN++] = id;
        }
        if (!seenU[id] && uN < 128) {
          seenU[id] = 1;
          uIds[uN++] = id;
        }
      }
    }
    for (int j = 0; j < pN; j++) {
      stats[pIds[j]].producerRecipes++;
      seenP[pIds[j]] = 0;
    }
    for (int j = 0; j < cN; j++) {
      stats[cIds[j]].consumerRecipes++;
      seenC[cIds[j]] = 0;
    }
    for (int j = 0; j < uN; j++) {
      stats[uIds[j]].usesRecipes++;
      seenU[uIds[j]] = 0;
    }
  }
  free(seenP);
  free(seenC);
  free(seenU);
}

static bool DumpItemPass(const GameDumpOptions *opts, ItemId id, const Item *it,
                         const DumpUseStats *st) {
  if (opts == NULL || it == NULL || st == NULL)
    return false;
  if (opts->tier != NULL && opts->tier[0] != '\0' &&
      !DumpMatchTier((int)it->scienceTier, opts->tier))
    return false;
  if (opts->name != NULL && opts->name[0] != '\0' &&
      !DumpContainsI(it->name, opts->name) &&
      !DumpContainsI(it->displayName, opts->name))
    return false;
  if (opts->tag != NULL && opts->tag[0] != '\0' && !Item_HasTag(id, opts->tag))
    return false;
  bool missing = !st->exempt || opts->includeExempt;
  if (DumpHasOnly(opts, "no-recipe") || DumpHasOnly(opts, "orphan")) {
    if (!(st->usesRecipes == 0 && missing))
      return false;
  }
  if (DumpHasOnly(opts, "no-producer")) {
    if (!(st->producerRecipes == 0 && missing))
      return false;
  }
  if (DumpHasOnly(opts, "no-consumer")) {
    if (!(st->consumerRecipes == 0 && missing))
      return false;
  }
  if (DumpHasOnly(opts, "has-recipe")) {
    if (!(st->usesRecipes > 0))
      return false;
  }
  if (DumpHasOnly(opts, "has-producer")) {
    if (!(st->producerRecipes > 0))
      return false;
  }
  if (DumpHasOnly(opts, "has-consumer")) {
    if (!(st->consumerRecipes > 0))
      return false;
  }
  if (opts->usesRecipes >= 0 && st->usesRecipes != opts->usesRecipes)
    return false;
  if (opts->producerRecipes >= 0 &&
      st->producerRecipes != opts->producerRecipes)
    return false;
  if (opts->consumerRecipes >= 0 &&
      st->consumerRecipes != opts->consumerRecipes)
    return false;
  if (opts->minUses >= 0 && st->usesRecipes < opts->minUses)
    return false;
  if (opts->maxUses >= 0 && st->usesRecipes > opts->maxUses)
    return false;
  if (opts->producedBy != NULL && opts->producedBy[0] != '\0' &&
      !DumpItemProducedByMachine(id, opts->producedBy))
    return false;
  if (opts->consumedBy != NULL && opts->consumedBy[0] != '\0' &&
      !DumpItemConsumedByMachine(id, opts->consumedBy))
    return false;
  if (opts->machine != NULL && opts->machine[0] != '\0' &&
      !DumpItemProducedByMachine(id, opts->machine) &&
      !DumpItemConsumedByMachine(id, opts->machine))
    return false;
  return true;
}

static bool DumpFluidPass(const GameDumpOptions *opts, FluidId id,
                          const Fluid *fl, const DumpUseStats *st) {
  if (opts == NULL || fl == NULL || st == NULL)
    return false;
  if (opts->tier != NULL && opts->tier[0] != '\0' &&
      !DumpMatchTier((int)fl->scienceTier, opts->tier))
    return false;
  if (opts->name != NULL && opts->name[0] != '\0' &&
      !DumpContainsI(fl->name, opts->name) &&
      !DumpContainsI(fl->displayName, opts->name))
    return false;
  bool missing = !st->exempt || opts->includeExempt;
  if (DumpHasOnly(opts, "no-recipe") || DumpHasOnly(opts, "orphan")) {
    if (!(st->usesRecipes == 0 && missing))
      return false;
  }
  if (DumpHasOnly(opts, "no-producer")) {
    if (!(st->producerRecipes == 0 && missing))
      return false;
  }
  if (DumpHasOnly(opts, "no-consumer")) {
    if (!(st->consumerRecipes == 0 && missing))
      return false;
  }
  if (DumpHasOnly(opts, "has-recipe")) {
    if (!(st->usesRecipes > 0))
      return false;
  }
  if (DumpHasOnly(opts, "has-producer")) {
    if (!(st->producerRecipes > 0))
      return false;
  }
  if (DumpHasOnly(opts, "has-consumer")) {
    if (!(st->consumerRecipes > 0))
      return false;
  }
  if (opts->usesRecipes >= 0 && st->usesRecipes != opts->usesRecipes)
    return false;
  if (opts->producerRecipes >= 0 &&
      st->producerRecipes != opts->producerRecipes)
    return false;
  if (opts->consumerRecipes >= 0 &&
      st->consumerRecipes != opts->consumerRecipes)
    return false;
  if (opts->minUses >= 0 && st->usesRecipes < opts->minUses)
    return false;
  if (opts->maxUses >= 0 && st->usesRecipes > opts->maxUses)
    return false;
  if (opts->producedBy != NULL && opts->producedBy[0] != '\0' &&
      !DumpFluidProducedByMachine(id, opts->producedBy))
    return false;
  if (opts->consumedBy != NULL && opts->consumedBy[0] != '\0' &&
      !DumpFluidConsumedByMachine(id, opts->consumedBy))
    return false;
  if (opts->machine != NULL && opts->machine[0] != '\0' &&
      !DumpFluidProducedByMachine(id, opts->machine) &&
      !DumpFluidConsumedByMachine(id, opts->machine))
    return false;
  return true;
}

static bool DumpOptsWantsItems(const GameDumpOptions *opts) {
  if (opts == NULL || opts->kind == NULL || opts->kind[0] == '\0')
    return true;
  return DumpStrEqI(opts->kind, "item") || DumpStrEqI(opts->kind, "both") ||
         DumpStrEqI(opts->kind, "items");
}

static bool DumpOptsWantsFluids(const GameDumpOptions *opts) {
  if (opts == NULL || opts->kind == NULL || opts->kind[0] == '\0')
    return true;
  return DumpStrEqI(opts->kind, "fluid") || DumpStrEqI(opts->kind, "both") ||
         DumpStrEqI(opts->kind, "fluids");
}

static void DumpItemJSON(FILE *f, ItemId id, const Item *it,
                         const DumpUseStats *st) {
  Indent(f, 2);
  fputs("{\"id\": ", f);
  fprintf(f, "%d", (int)id);
  fputs(", \"name\": ", f);
  JStr(f, it->name);
  fputs(", \"displayName\": ", f);
  JStr(f, it->displayName);
  fputs(", \"type\": ", f);
  JStr(f, ItemTypeName(it->type));
  fputs(", \"tags\": ", f);
  JStr(f, it->tags);
  fprintf(f, ", \"tierIndex\": %u, \"tier\": ", (unsigned)it->scienceTier);
  JStr(f, TierName(it->scienceTier));
  fprintf(f, ", \"durability\": %u", (unsigned)it->durability);
  fputs(", \"tooltip\": ", f);
  JStr(f, it->tooltip);
  fprintf(f,
          ", \"producerRecipes\": %d, \"consumerRecipes\": %d, "
          "\"usesRecipes\": %d, \"exempt\": %s, \"hasProducer\": %s, "
          "\"hasConsumer\": %s, \"orphan\": %s}",
          st->producerRecipes, st->consumerRecipes, st->usesRecipes,
          st->exempt ? "true" : "false",
          st->producerRecipes > 0 ? "true" : "false",
          st->consumerRecipes > 0 ? "true" : "false",
          (st->producerRecipes == 0 && st->consumerRecipes == 0) ? "true"
                                                                 : "false");
}

static void DumpFluidJSON(FILE *f, FluidId id, const Fluid *fl,
                          const DumpUseStats *st) {
  Indent(f, 2);
  fputs("{\"id\": ", f);
  fprintf(f, "%d", (int)id);
  fputs(", \"name\": ", f);
  JStr(f, fl->name);
  fputs(", \"displayName\": ", f);
  JStr(f, fl->displayName);
  fprintf(f, ", \"tierIndex\": %u, \"tier\": ", (unsigned)fl->scienceTier);
  JStr(f, TierName(fl->scienceTier));
  fprintf(f, ", \"fuelValue\": %u", (unsigned)fl->fuelValue);
  fprintf(f,
          ", \"producerRecipes\": %d, \"consumerRecipes\": %d, "
          "\"usesRecipes\": %d, \"exempt\": %s, \"hasProducer\": %s, "
          "\"hasConsumer\": %s, \"orphan\": %s}",
          st->producerRecipes, st->consumerRecipes, st->usesRecipes,
          st->exempt ? "true" : "false",
          st->producerRecipes > 0 ? "true" : "false",
          st->consumerRecipes > 0 ? "true" : "false",
          (st->producerRecipes == 0 && st->consumerRecipes == 0) ? "true"
                                                                 : "false");
}

static bool DumpFiltered(const GameDumpOptions *opts) {
  const char *path = (opts && opts->path) ? opts->path : "build/game_dump.json";
  FILE *f = fopen(path, "wb");
  if (f == NULL)
    return false;
  int itemCount = (int)Item_Count();
  int fluidCount = (int)Fluid_Count();
  DumpUseStats *itemStats =
      calloc((size_t)(itemCount > 0 ? itemCount : 1), sizeof(DumpUseStats));
  DumpUseStats *fluidStats =
      calloc((size_t)(fluidCount > 0 ? fluidCount : 1), sizeof(DumpUseStats));
  if (!itemStats || !fluidStats) {
    free(itemStats);
    free(fluidStats);
    fclose(f);
    return false;
  }
  DumpBuildItemStats(itemStats, itemCount);
  DumpBuildFluidStats(fluidStats, fluidCount);

  bool text = opts && opts->format && DumpStrEqI(opts->format, "txt");
  bool wantItems = DumpOptsWantsItems(opts);
  bool wantFluids = DumpOptsWantsFluids(opts);

  if (text) {
    if (wantItems) {
      int printed = 0;
      for (int i = 1; i < itemCount; i++) {
        const Item *it = Item_Get((ItemId)i);
        if (!it)
          continue;
        if (!DumpItemPass(opts, (ItemId)i, it, &itemStats[i]))
          continue;
        if (opts->limit > 0 && printed >= opts->limit)
          break;
        fprintf(f, "item\t%s\t%s\tprod=%d\tcons=%d\tuses=%d%s\n", it->name,
                TierName(it->scienceTier) ? TierName(it->scienceTier) : "",
                itemStats[i].producerRecipes, itemStats[i].consumerRecipes,
                itemStats[i].usesRecipes,
                itemStats[i].exempt ? "\texempt" : "");
        printed++;
      }
    }
    if (wantFluids) {
      int printed = 0;
      for (int i = 1; i < fluidCount; i++) {
        const Fluid *fl = Fluid_Get((FluidId)i);
        if (!fl)
          continue;
        if (!DumpFluidPass(opts, (FluidId)i, fl, &fluidStats[i]))
          continue;
        if (opts->limit > 0 && printed >= opts->limit)
          break;
        fprintf(f, "fluid\t%s\t%s\tprod=%d\tcons=%d\tuses=%d%s\n", fl->name,
                TierName(fl->scienceTier) ? TierName(fl->scienceTier) : "",
                fluidStats[i].producerRecipes, fluidStats[i].consumerRecipes,
                fluidStats[i].usesRecipes,
                fluidStats[i].exempt ? "\texempt" : "");
        printed++;
      }
    }
  } else {
    fputs("{\n", f);
    fputs("  \"filters\": {", f);
    fputs("\"kind\": ", f);
    JStr(f, opts && opts->kind ? opts->kind : "both");
    fputs(", \"tier\": ", f);
    JStr(f, opts ? opts->tier : NULL);
    fputs(", \"only\": ", f);
    JStr(f, opts ? opts->only : NULL);
    fputs(", \"name\": ", f);
    JStr(f, opts ? opts->name : NULL);
    fputs(", \"tag\": ", f);
    JStr(f, opts ? opts->tag : NULL);
    fputs(", \"machine\": ", f);
    JStr(f, opts ? opts->machine : NULL);
    fprintf(
        f,
        ", \"usesRecipes\": %d, \"producerRecipes\": %d, \"consumerRecipes\": "
        "%d, \"minUses\": %d, \"maxUses\": %d, \"includeExempt\": %s}",
        opts ? opts->usesRecipes : -1, opts ? opts->producerRecipes : -1,
        opts ? opts->consumerRecipes : -1, opts ? opts->minUses : -1,
        opts ? opts->maxUses : -1,
        (opts && opts->includeExempt) ? "true" : "false");
    fputs(",\n", f);
    bool sectionFirst = true;
    if (wantItems) {
      fputs("  \"items\": [\n", f);
      bool first = true;
      int printed = 0;
      for (int i = 1; i < itemCount; i++) {
        const Item *it = Item_Get((ItemId)i);
        if (!it)
          continue;
        if (!DumpItemPass(opts, (ItemId)i, it, &itemStats[i]))
          continue;
        if (opts->limit > 0 && printed >= opts->limit)
          break;
        if (!first)
          fputs(",\n", f);
        first = false;
        DumpItemJSON(f, (ItemId)i, it, &itemStats[i]);
        printed++;
      }
      fputs("\n  ]", f);
      sectionFirst = false;
      (void)sectionFirst;
    }
    if (wantFluids) {
      if (wantItems)
        fputs(",\n", f);
      fputs("  \"fluids\": [\n", f);
      bool first = true;
      int printed = 0;
      for (int i = 1; i < fluidCount; i++) {
        const Fluid *fl = Fluid_Get((FluidId)i);
        if (!fl)
          continue;
        if (!DumpFluidPass(opts, (FluidId)i, fl, &fluidStats[i]))
          continue;
        if (opts->limit > 0 && printed >= opts->limit)
          break;
        if (!first)
          fputs(",\n", f);
        first = false;
        DumpFluidJSON(f, (FluidId)i, fl, &fluidStats[i]);
        printed++;
      }
      fputs("\n  ]", f);
    }
    fputs("\n}\n", f);
  }

  bool ok = ferror(f) == 0;
  if (fclose(f) != 0)
    ok = false;
  free(itemStats);
  free(fluidStats);
  return ok;
}

static bool DumpOptsIsDefault(const GameDumpOptions *opts) {
  if (opts == NULL)
    return true;
  if (opts->mode && !DumpStrEqI(opts->mode, "full"))
    return false;
  if (opts->kind && !DumpStrEqI(opts->kind, "both"))
    return false;
  if (opts->format && !DumpStrEqI(opts->format, "json"))
    return false;
  if (opts->tier && opts->tier[0])
    return false;
  if (opts->only && opts->only[0])
    return false;
  if (opts->name && opts->name[0])
    return false;
  if (opts->tag && opts->tag[0])
    return false;
  if (opts->machine && opts->machine[0])
    return false;
  if (opts->producedBy && opts->producedBy[0])
    return false;
  if (opts->consumedBy && opts->consumedBy[0])
    return false;
  if (opts->summary || opts->desc || opts->includeExempt || opts->recipeIds)
    return false;
  if (opts->usesRecipes >= 0 || opts->producerRecipes >= 0 ||
      opts->consumerRecipes >= 0)
    return false;
  if (opts->minUses >= 0 || opts->maxUses >= 0 || opts->limit > 0)
    return false;
  if (opts->sort && opts->sort[0] && !DumpStrEqI(opts->sort, "name"))
    return false;
  return true;
}

bool Game_DumpDataFiltered(const GameDumpOptions *opts) {
  if (DumpOptsIsDefault(opts)) {
    return Game_DumpData(opts ? opts->path : NULL);
  }
  return DumpFiltered(opts);
}

bool Game_DumpData(const char *path) {
  if (path == NULL)
    path = "build/game_dump.json";
  FILE *f = fopen(path, "wb");
  if (f == NULL)
    return false;
  fputs("{\n", f);
  DumpTiers(f);
  DumpMachines(f);
  DumpRecipes(f);
  DumpItems(f);
  DumpFluids(f);
  DumpQuests(f);
  DumpBlocks(f);
  fputs("}\n", f);
  bool ok = ferror(f) == 0;
  if (fclose(f) != 0)
    ok = false;
  return ok;
}
