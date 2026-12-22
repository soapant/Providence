#include "game.h"
#include "machines.h"
#include "quests.h"
#include "recipes.h"
#include "energy_tier.h"
#include <stdio.h>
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
      fprintf(
          f, "{\"capacity\": %u, \"input\": %s, \"output\": %s, \"fluidTag\": ",
          tank->capacity, tank->input ? "true" : "false",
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
