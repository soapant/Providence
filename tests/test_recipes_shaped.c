#include "recipes.h"
#include "items.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>

static Item fakeItems[32];
static int fakeCount = 0;

ItemId Item_FromName(const char *name) {
  for (int i = 1; i < fakeCount; i++)
    if (fakeItems[i].name && !strcmp(fakeItems[i].name, name))
      return (ItemId)i;
  return ITEM_NONE;
}

Item *Item_Get(ItemId id) {
  return &fakeItems[id < (ItemId)fakeCount ? id : 0];
}

bool Item_HasTag(ItemId id, const char *tag) {
  (void)id;
  (void)tag;
  return false;
}
typedef struct World World;
typedef struct BlockState BlockState;

BlockState *World_EnsureBlockState(World *w, int x, int y, int z) {
  (void)w;
  (void)x;
  (void)y;
  (void)z;
  return NULL;
}

bool BlockState_EnsureSlots(BlockState *s, int n) {
  (void)s;
  (void)n;
  return false;
}

ItemStack *BlockState_Slot(BlockState *s, int i) {
  (void)s;
  (void)i;
  return NULL;
}

static ItemId addItem(const char *n) {
  ItemId id = (ItemId)fakeCount++;
  fakeItems[id].name = n;
  fakeItems[id].maxStack = 64;
  return id;
}

int main(void) {
  memset(fakeItems, 0, sizeof(fakeItems));
  fakeCount = 1;
  ItemId plank = addItem("Oak Planks"), stick = addItem("Stick");
  Recipe r = {0};
  strcpy(r.machine, "crafting_table");
  r.shaped = true;
  r.inputs[0] = (ItemStack){plank, 1};
  r.inputs[3] = (ItemStack){plank, 1};
  r.outputs[0] = (ItemStack){stick, 4};
  Recipes_Register(r);

  ItemStack grid[9] = {0};
  grid[4] = (ItemStack){plank, 1};
  grid[7] = (ItemStack){plank, 1}; // offset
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
