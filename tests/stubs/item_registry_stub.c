#include "test_stubs.h"
#include "fluids.h"
#include "block.h"
#include <string.h>

#define TEST_MAX_ITEMS 64

static Item testItems[TEST_MAX_ITEMS];
static int testItemCount = 0;

void Test_ResetItems(void) {
  memset(testItems, 0, sizeof(testItems));
  testItemCount = 1;
}

ItemId Test_AddItem(const char *name) {
  ItemId id = (ItemId)testItemCount++;
  testItems[id].name = name;
  testItems[id].maxStack = 64;
  return id;
}

ItemId Item_FromName(const char *name) {
  for (int i = 1; i < testItemCount; i++)
    if (testItems[i].name != NULL && strcmp(testItems[i].name, name) == 0)
      return (ItemId)i;
  return ITEM_NONE;
}

Item *Item_Get(ItemId id) {
  return &testItems[id < (ItemId)testItemCount ? id : 0];
}

bool Item_HasTag(ItemId id, const char *tag) {
  (void)id;
  (void)tag;
  return false;
}

bool RegistryCook_IsActive(void) { return false; }

const ItemId *Item_TagItems(const char *tag, int *count) {
  (void)tag;
  if (count != NULL)
    *count = 0;
  return NULL;
}

ItemId Item_Count(void) { return (ItemId)testItemCount; }

bool ItemStack_Wear(ItemStack *stack) {
  (void)stack;
  return false;
}

FluidId Fluid_FromName(const char *name) {
  (void)name;
  return FLUID_NONE;
}

Fluid *Fluid_Get(FluidId id) {
  (void)id;
  return NULL;
}

Color Fluid_Color(FluidId id) {
  (void)id;
  return (Color){0, 0, 0, 255};
}

BlockId Block_Count(void) { return 0; }

BlockId Block_FromName(const char *name) {
  (void)name;
  return BLOCK_AIR;
}

BlockType *Block_GetType(BlockId id) {
  (void)id;
  return NULL;
}
