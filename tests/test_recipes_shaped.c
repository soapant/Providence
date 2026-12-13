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
  ItemId plank = Test_AddItem("Oak Planks"), stick = Test_AddItem("Stick");
  Machines_Init();
  Recipe r = {0};
  strcpy(r.machine, "crafting_table");
  r.shaped = true;
  r.inputCount = 9;
  r.inputs = calloc(9, sizeof(Ingredient));
  r.outputCount = 1;
  r.outputs = calloc(1, sizeof(Ingredient));
  r.outputChance = calloc(1, sizeof(uint8_t));
  r.inputs[0] =
      (Ingredient){.kind = INGREDIENT_ITEM, .item = plank, .amount = 1};
  r.inputs[3] =
      (Ingredient){.kind = INGREDIENT_ITEM, .item = plank, .amount = 1};
  r.outputs[0] =
      (Ingredient){.kind = INGREDIENT_ITEM, .item = stick, .amount = 4};
  r.outputChance[0] = 100;
  Recipes_Register(r);

  ItemStack grid[9] = {0};
  grid[4] = (ItemStack){plank, 1};
  grid[7] = (ItemStack){plank, 1};
  const Recipe *m = Recipes_Match("crafting_table", grid, 9);
  assert(m != NULL);
  Recipes_Consume(m, grid, 9);
  assert(grid[4].count == 0 && grid[7].count == 0);

  ItemStack bad[9] = {0};
  bad[0] = (ItemStack){plank, 1};
  bad[1] = (ItemStack){plank, 1};
  assert(Recipes_Match("crafting_table", bad, 9) == NULL);
  printf("ok\n");
  return 0;
}
