#define _POSIX_C_SOURCE 200809L
#include "recipes.h"
#include "module_init.h"
#include "items.h"
#include "block.h"
#include "energy_tier.h"
#include "deps/raylib.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static void writeFile(const char *path, const char *text) {
  FILE *f = fopen(path, "wb");
  assert(f);
  fputs(text, f);
  fclose(f);
}

int main(void) {
  SetTraceLogLevel(LOG_NONE);
  SetConfigFlags(FLAG_WINDOW_HIDDEN);
  InitWindow(1, 1, "t");
  VoltageTier_LoadData("core/voltage_data.json");
  Block_LoadCoreData("core/blocks_data.json");
  Module_InitPriority(MODULE_PRIO_MACHINE_CONTENT);
  Block_LoadCoreData("core/blocks_data.json");
  Block_InitRegistry();
  Item_LoadManifest("core/items_data.json");
  Item_InitRegistry();
  Recipes_Init();

  const char *p = "/tmp/pv_recipes_energy.json";
  writeFile(p, "{\"recipes\":["
               "{\"machine\":\"crafting_table\",\"inputs\":[{\"item\":\"Oak "
               "Log\",\"count\":1}],\"outputs\":[{\"item\":\"Oak "
               "Planks\",\"count\":1}]},"
               "{\"machine\":\"crafting_table\",\"inputs\":[{\"item\":\"Oak "
               "Log\",\"count\":1}],\"outputs\":[{\"item\":\"Oak "
               "Planks\",\"count\":1}],\"energy\":{\"type\":\"eu\","
               "\"euPerTick\":32,\"minTier\":\"MV\"}},"
               "{\"machine\":\"crafting_table\",\"inputs\":[{\"item\":\"Oak "
               "Log\",\"count\":1}],\"outputs\":[{\"item\":\"Oak "
               "Planks\",\"count\":1}],\"energy\":{\"type\":\"eu\","
               "\"euPerTick\":8,\"minTier\":1}}"
               "]}");
  Recipes_LoadFile(p);
  assert(Recipes_Count() == 3);
  const Recipe *r0 = Recipes_Get(0);
  const Recipe *r1 = Recipes_Get(1);
  const Recipe *r2 = Recipes_Get(2);
  assert(r0 && r0->energyType == RECIPE_ENERGY_NONE && r0->euPerTick == 0 &&
         r0->voltageFloor == 0);
  assert(r1 && r1->energyType == RECIPE_ENERGY_EU && r1->euPerTick == 32 &&
         r1->voltageFloor == VOLT_MV);
  assert(r2 && r2->energyType == RECIPE_ENERGY_EU && r2->euPerTick == 8 &&
         r2->voltageFloor == VOLT_LV);

  writeFile(
      p,
      "{\"recipes\":["
      "{\"machine\":\"crafting_table\",\"inputs\":[{\"item\":\"Oak "
      "Log\",\"count\":1}],\"outputs\":[{\"item\":\"Oak "
      "Planks\",\"count\":1}],\"energy\":{\"type\":\"eu\",\"euPerTick\":0,"
      "\"minTier\":\"LV\"}},"
      "{\"machine\":\"crafting_table\",\"inputs\":[{\"item\":\"Oak "
      "Log\",\"count\":1}],\"outputs\":[{\"item\":\"Oak "
      "Planks\",\"count\":1}],\"energy\":{\"type\":\"steam\",\"euPerTick\":8,"
      "\"minTier\":\"LV\"}},"
      "{\"machine\":\"crafting_table\",\"inputs\":[{\"item\":\"Oak "
      "Log\",\"count\":1}],\"outputs\":[{\"item\":\"Oak "
      "Planks\",\"count\":1}],\"energy\":{\"type\":\"eu\",\"euPerTick\":8,"
      "\"minTier\":\"NOPE\"}},"
      "{\"machine\":\"crafting_table\",\"inputs\":[{\"item\":\"Oak "
      "Log\",\"count\":1}],\"outputs\":[{\"item\":\"Oak Planks\",\"count\":1}]}"
      "]}");
  Recipes_LoadFile(p);
  assert(Recipes_Count() == 1);
  const Recipe *ok = Recipes_Get(0);
  assert(ok && ok->energyType == RECIPE_ENERGY_NONE);

  unlink(p);
  CloseWindow();
  printf("ok\n");
  return 0;
}
