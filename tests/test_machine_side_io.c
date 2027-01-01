#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "game.h"
#include "items.h"
#include "block.h"
#include "machines.h"
#include "world.h"
#include "platform.h"

static GameState game;

static void WaitForState(int x, int y, int z) {
  for (int spin = 0; spin < 5000; spin++) {
    if (World_EnsureBlockState(&game.world, x, y, z) != NULL)
      return;
    World_Update(&game.world, game.player.camera.position);
    Platform_Sleep(2);
  }
  assert(0 && "block state never became available");
}

int main(void) {
  SetTraceLogLevel(LOG_NONE);
  SetConfigFlags(FLAG_WINDOW_HIDDEN);
  memset(&game, 0, sizeof(game));
  Game_Init(&game);

  Vector3 pp = game.player.camera.position;
  int mx = (int)pp.x + 2, my = (int)pp.y, mz = (int)pp.z;
  int cx = mx - 1, cy = my, cz = mz;
  BlockId machineBlock = Block_FromName("Electric Furnace");
  BlockId crateBlock = Block_FromName("Crate");
  assert(machineBlock != BLOCK_AIR && crateBlock != BLOCK_AIR);
  World_SetBlock(&game.world, mx, my, mz, machineBlock);
  World_SetBlock(&game.world, cx, cy, cz, crateBlock);
  WaitForState(mx, my, mz);
  WaitForState(cx, cy, cz);

  const MachineDef *m = Block_GetMachineDef(machineBlock);
  assert(m != NULL && m->slotCount >= 2);
  BlockState *mst = World_EnsureBlockState(&game.world, mx, my, mz);
  assert(mst != NULL);
  assert(BlockState_EnsureSlots(mst, m->slotCount));

  BlockDir side = BLOCK_DIR_NEG_X;
  assert(Machine_SideIoMode(&game.world, mx, my, mz, side) == 0);
  assert(Machine_CycleSideIo(&game.world, mx, my, mz, side));
  assert(Machine_SideIoMode(&game.world, mx, my, mz, side) == 1);
  assert(Machine_CycleSideIo(&game.world, mx, my, mz, side));
  assert(Machine_SideIoMode(&game.world, mx, my, mz, side) == 2);
  assert(Machine_CycleSideIo(&game.world, mx, my, mz, side));
  assert(Machine_SideIoMode(&game.world, mx, my, mz, side) == 0);
  assert(Machine_CycleSideIo(&game.world, mx, my, mz, side));

  ItemId sand = Item_FromName("Sand");
  assert(sand != ITEM_NONE);
  assert(World_BlockStateSetSlot(&game.world, cx, cy, cz, 0,
                                 (ItemStack){sand, 10, {0, 0}}));

  Machine_AutoIo(&game.world, mx, my, mz, m);

  ItemStack got = {0};
  assert(World_BlockStateGetSlot(&game.world, mx, my, mz, 0, &got));
  assert(got.id == sand && got.count == 10);
  assert(World_BlockStateGetSlot(&game.world, cx, cy, cz, 0, &got));
  assert(got.count == 0);

  assert(Machine_CycleSideIo(&game.world, mx, my, mz, side));
  assert(Machine_SideIoMode(&game.world, mx, my, mz, side) == 2);
  assert(World_BlockStateSetSlot(&game.world, mx, my, mz, 1,
                                 (ItemStack){sand, 7, {0, 0}}));
  Machine_AutoIo(&game.world, mx, my, mz, m);
  assert(World_BlockStateGetSlot(&game.world, mx, my, mz, 1, &got));
  assert(got.count == 0);
  assert(World_BlockStateGetSlot(&game.world, cx, cy, cz, 0, &got));
  assert(got.id == sand && got.count == 7);

  int gx = mx + 1, gy = my, gz = mz;
  BlockId genBlock = Block_FromName("Burner Generator");
  assert(genBlock != BLOCK_AIR);
  World_SetBlock(&game.world, gx, gy, gz, genBlock);
  WaitForState(gx, gy, gz);
  assert(World_BlockStateEnsureEnergy(&game.world, gx, gy, gz, 1));
  assert(World_BlockStateEnsureEnergy(&game.world, mx, my, mz, 1));
  assert(
      World_BlockStateSetEnergyEx(&game.world, gx, gy, gz, 0, 500, 1000, 0, 0));
  assert(
      World_BlockStateSetEnergyEx(&game.world, mx, my, mz, 0, 0, 1000, 0, 0));
  while (Machine_SideIoMode(&game.world, mx, my, mz, BLOCK_DIR_POS_X) != 1)
    assert(Machine_CycleSideIo(&game.world, mx, my, mz, BLOCK_DIR_POS_X));
  Machine_AutoIo(&game.world, mx, my, mz, m);
  U128 ma = 0, mc = 0, ga = 0, gc = 0;
  assert(World_BlockStateGetEnergy(&game.world, mx, my, mz, 0, &ma, &mc));
  assert(World_BlockStateGetEnergy(&game.world, gx, gy, gz, 0, &ga, &gc));
  assert(ma > 0 && ga == 500 - ma);

  assert(
      World_BlockStateSetEnergyEx(&game.world, gx, gy, gz, 0, 500, 1000, 0, 0));
  assert(
      World_BlockStateSetEnergyEx(&game.world, mx, my, mz, 0, 0, 1000, 0, 0));
  while (Machine_SideIoMode(&game.world, gx, gy, gz, BLOCK_DIR_NEG_X) != 2)
    assert(Machine_CycleSideIo(&game.world, gx, gy, gz, BLOCK_DIR_NEG_X));
  const MachineDef *gm = Block_GetMachineDef(genBlock);
  assert(gm != NULL);
  Machine_AutoIo(&game.world, gx, gy, gz, gm);
  assert(World_BlockStateGetEnergy(&game.world, mx, my, mz, 0, &ma, &mc));
  assert(World_BlockStateGetEnergy(&game.world, gx, gy, gz, 0, &ga, &gc));
  assert(ma > 0 && ga == 500 - ma);

  printf("ok\n");
  return 0;
}
