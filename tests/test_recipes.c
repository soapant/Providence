#include "recipes.h"
#include "items.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>

static Item fakeItems[16];
static int fakeCount = 0;

ItemId Item_FromName(const char *name) {
  for (int i = 1; i < fakeCount; i++)
    if (fakeItems[i].name != NULL && strcmp(fakeItems[i].name, name) == 0)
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

static ItemId addItem(const char *name) {
  ItemId id = (ItemId)fakeCount++;
  fakeItems[id].name = name;
  fakeItems[id].maxStack = 64;
  return id;
}

int main(void) {
  memset(fakeItems, 0, sizeof(fakeItems));
  fakeCount = 1;
  ItemId log = addItem("Oak Log");
  ItemId plank = addItem("Oak Planks");

  Recipe r = {0};
  strcpy(r.machine, "crafting_table");
  r.shaped = false;
  r.inputs[0] = (ItemStack){log, 1};
  r.outputs[0] = (ItemStack){plank, 4};
  Recipes_Register(r);

  ItemStack grid[9] = {0};
  grid[0] = (ItemStack){log, 1};
  const Recipe *m = Recipes_Match("crafting_table", grid, 9);
  assert(m != NULL);
  const ItemStack *out = Recipe_Output(m);
  assert(out->id == plank && out->count == 4);
  Recipes_Consume(m, grid, 9);
  assert(grid[0].count == 0);
  printf("ok\n");
  return 0;
}
