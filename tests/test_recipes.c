#include "recipes.h"
#include "machines.h"
#include "items.h"
#include "stubs/test_stubs.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

int main(void) {
  Test_ResetItems();
  ItemId log = Test_AddItem("Oak Log");
  ItemId plank = Test_AddItem("Oak Planks");

  Machines_Init();
  Recipe r = {0};
  strcpy(r.machine, "crafting_table");
  r.shaped = false;
  r.inputCount = 1;
  r.inputs = calloc(1, sizeof(Ingredient));
  r.outputCount = 1;
  r.outputs = calloc(1, sizeof(Ingredient));
  r.outputChance = calloc(1, sizeof(uint8_t));
  r.inputs[0] = (Ingredient){.kind = INGREDIENT_ITEM, .item = log, .amount = 1};
  r.outputs[0] =
      (Ingredient){.kind = INGREDIENT_ITEM, .item = plank, .amount = 4};
  r.outputChance[0] = 100;
  Recipes_Register(r);

  ItemStack grid[9] = {0};
  grid[0] = (ItemStack){log, 1};
  const Recipe *m = Recipes_Match("crafting_table", grid, 9);
  assert(m != NULL);
  const Ingredient *out = Recipe_Output(m);
  assert(out->item == plank && out->amount == 4);
  Recipes_Consume(m, grid, 9);
  assert(grid[0].count == 0);
  printf("ok\n");
  return 0;
}
