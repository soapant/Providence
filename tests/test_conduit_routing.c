#include "game.h"
#include "block.h"
#include "fluids.h"
#include "items.h"
#include "registry_cook.h"
#include "world.h"
#include <assert.h>
#include <stdio.h>

static World w;

static BlockId Place(int x, int y, int z, const char *name) {
  BlockId id = Block_FromName(name);
  assert(id != BLOCK_AIR);
  World_SetBlock(&w, x, y, z, id);
  World_EnsureBlockRuntimeState(&w, x, y, z, id);
  return id;
}

static void InitWorld(void) {
  World_Init(&w, 0);
  w.render_distance = 2;
  for (int i = 0; i < 300; i++)
    World_Update(&w, (Vector3){0, 0, 0});
}

int main(void) {
  SetTraceLogLevel(LOG_NONE);
  SetConfigFlags(FLAG_WINDOW_HIDDEN);
  GameState game = {0};
  RegistryCook_Disable();
  Game_Init(&game);
  InitWorld();

  FluidId water = Fluid_FromName("water");
  FluidId lava = Fluid_FromName("lava");
  assert(water != FLUID_NONE && lava != FLUID_NONE);

  {
    Place(0, -20, 0, "Drum");
    Place(0, -19, 0, "Fluid Conduit");
    Place(1, -19, 0, "Fluid Conduit");
    Place(2, -19, 0, "Fluid Conduit");
    Place(3, -19, 0, "Drum");
    Place(1, -18, 0, "Drum");
    assert(World_BlockStateSetFluid(&w, 0, -20, 0, 0, water, 4000, 8000));
    assert(World_FilterSet(&w, 1, -19, 0, true, 0, (uint32_t)lava));
    assert(World_FilterSet(&w, 2, -19, 0, true, 0, (uint32_t)water));
    assert(World_SetFaceMode(&w, 2, -19, 0, 1 << BLOCK_DIR_POS_X, 0));
    assert(World_SetFaceMode(&w, 1, -19, 0, 1 << BLOCK_DIR_POS_Y, 0));
    for (int i = 0; i < 4000; i++)
      World_Tick(&w);
    FluidStack fs = {0};
    U128 cap = 0;
    assert(World_BlockStateGetFluid(&w, 3, -19, 0, 0, &fs, &cap));
    assert(fs.id == water && fs.amount > 0);
    FluidStack decoy = {0};
    assert(World_BlockStateGetFluid(&w, 1, -18, 0, 0, &decoy, &cap));
    assert(decoy.id != water);
  }

  {
    Place(10, -20, 0, "Drum");
    Place(10, -19, 0, "Fluid Conduit");
    Place(11, -19, 0, "Fluid Conduit");
    Place(12, -19, 0, "Fluid Conduit");
    Place(13, -19, 0, "Drum");
    assert(World_BlockStateSetFluid(&w, 10, -20, 0, 0, water, 4000, 8000));
    assert(World_FilterSet(&w, 11, -19, 0, true, 0, (uint32_t)lava));
    assert(World_FilterSet(&w, 12, -19, 0, true, 0, (uint32_t)lava));
    assert(World_SetFaceMode(&w, 12, -19, 0, 1 << BLOCK_DIR_POS_X, 0));
    for (int i = 0; i < 1000; i++)
      World_Tick(&w);
    FluidStack src = {0};
    U128 cap = 0;
    assert(World_BlockStateGetFluid(&w, 10, -20, 0, 0, &src, &cap));
    assert(src.id == water && src.amount == 4000);
    FluidStack buf = {0};
    assert(World_BlockStateGetFluid(&w, 10, -19, 0, 0, &buf, &cap));
    assert(buf.amount == 0);
    FluidStack dst = {0};
    assert(World_BlockStateGetFluid(&w, 13, -19, 0, 0, &dst, &cap));
    assert(dst.amount == 0);
  }

  World_Unload(&w);
  printf("ok\n");
  return 0;
}
