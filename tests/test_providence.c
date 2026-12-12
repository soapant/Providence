#include "providence.h"
#include "recipes.h"
#include <assert.h>
#include <stdio.h>

int main(void) {
  assert(Providence_Get(1) == NULL);
  assert(Providence_LoadData("core/providence_data.json"));
  for (int t = 1; t <= 12; t++) {
    const ProvidenceTier *pt = Providence_Get(t);
    assert(pt != NULL && pt->tier == t);
  }
  assert(Providence_Get(0) == NULL);
  assert(Providence_Get(999) == NULL);
  assert(Providence_GradeFromName("Providence 3 Core") == 3);
  assert(Providence_GradeFromName("Providence 12 Core") == 12);
  assert(Providence_GradeFromName("Providence 3 Ingot") == 0);
  assert(Providence_GradeFromName("Providence Core") == 0);
  assert(Providence_GradeFromName(NULL) == 0);

  Ingredient in = {.kind = INGREDIENT_ITEM, .item = 1, .amount = 1};
  Recipe r = {0};
  r.inputs = &in;
  r.inputCount = 1;
  ItemStack slots[1] = {{.id = 1, .count = 10}};
  int32_t carry = 0;
  for (int i = 0; i < 4; i++)
    Recipes_ConsumeProvidence(&r, slots, 1, 500, &carry);
  assert(slots[0].count == 8);
  assert(carry == 0);

  printf("ok\n");
  return 0;
}
