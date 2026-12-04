#include "world.h"
void World_BlockStateEdit(World *world, int x, int y, int z,
                          void (*fn)(BlockState *st, void *ud), void *ud) {
  (void)world; (void)x; (void)y; (void)z; (void)fn; (void)ud;
}
