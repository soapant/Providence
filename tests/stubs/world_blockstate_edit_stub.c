#include "world.h"

bool World_BlockStateEdit(World *world, int x, int y, int z,
                          void (*fn)(BlockState *st, void *ud), void *ud) {
  (void)world;
  (void)x;
  (void)y;
  (void)z;
  (void)fn;
  (void)ud;
  return false;
}

World *World_EnsureBlockStateWorldDummy;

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
