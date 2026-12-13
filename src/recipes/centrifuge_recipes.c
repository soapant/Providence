#include "recipes.h"
#include "module_init.h"

RECIPES("centrifuge",
    R(.tier = VOLT_MV, IN(RI("Tailings Dust", 15)), OUT(RI("Coal Dust", 5), RI("Raw Titanium Ore", 1), RI("Raw Tin Ore", 1))),
    R(.tier = VOLT_MV, IN(RI("Tailings Dust", 15)), OUT(RI("Coal Dust", 5), RI("Rich Dust", 2))),
    R(.tier = VOLT_MV, IN(RI("Rich Dust", 25)), OUT(RI("Iron Oxide Dust", 2), RI("Chromite Sand Dust", 3))),
    R(.tier = VOLT_MV, .time = SEC(60), IN(RI("Soot Dust", 2)), OUT(RIO("Raw Iron Ore", 1, 20), RIO("Raw Copper Ore", 1, 20), RIO("Ash Dust", 1, 30), RIO("Raw Aluminium Ore", 1, 10), RIO("Raw Zinc Ore", 1, 10), RIO("Raw Lead Ore", 1, 10))),
    R(.tier = VOLT_MV, IN(RI("Coke Dust", 4)), OUT(RI("Carbon Dust", 2), RI("Ash Dust", 1))),
);

static const struct { const char *item; int count; int chance; uint32_t time; } soot[] = {
  { "Raw Iron Ore", 10, 0, SEC(30) },
  { "Raw Copper Ore", 8, 0, SEC(30) },
  { "Raw Zinc Ore", 8, 0, SEC(30) },
  { "Raw Lead Ore", 8, 0, SEC(30) },
  { "Raw Aluminium Ore", 10, 0, SEC(30) },
  { "Gold Dust", 1, 5, SEC(30) },
  { "Silver Dust", 1, 3, SEC(30) },
};
static void SootRecipes(void) {
  for (int i = 0; i < (int)(sizeof(soot) / sizeof(soot[0])); i++) {
    RecipeBuilder *r = Recipe_Begin("centrifuge", VOLT_MV);
    Recipe_In(r, "Soot Dust", 10);
    if (soot[i].chance > 0)
      Recipe_OutChance(r, soot[i].item, soot[i].count, soot[i].chance);
    else
      Recipe_Out(r, soot[i].item, soot[i].count);
    Recipe_Time(r, soot[i].time);
    Recipe_Commit(r);
  }
}
REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, SootRecipes);
