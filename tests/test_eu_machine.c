#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "world.h"
#include "items.h"
#include "block.h"
#include "recipes.h"
#include "fluids.h"
#include "capability.h"
#include "energy_tier.h"

static void InitGame(void) {
  SetConfigFlags(FLAG_WINDOW_HIDDEN);
  InitWindow(1,1,"t"); SetTraceLogLevel(LOG_NONE);
  Block_LoadManifest("assets/blocks.json"); Block_InitRegistry();
  Item_LoadManifest("assets/items.json"); Item_InitRegistry();
  Recipes_Init(); Fluid_InitRegistry(); Fluid_LoadManifest("assets/fluids.json");
}

int main(void) {
  InitGame();
  World w; World_Init(&w);
  w.render_distance=2;
  for(int i=0;i<300;i++) World_Update(&w,(Vector3){0,0,0});

  int gx=0,gy=-20,gz=0;
  int fx=1,fy=-20,fz=0;
  BlockId gen = Block_FromName("Burner Generator");
  BlockId ef = Block_FromName("Electric Furnace");
  assert(gen != BLOCK_AIR && ef != BLOCK_AIR);
  World_SetBlock(&w,gx,gy,gz,gen);
  World_SetBlock(&w,fx,fy,fz,ef);
  World_SetBlockFacing(&w,gx,gy,gz,BLOCK_FACING_NEG_Z);
  World_SetBlockFacing(&w,fx,fy,fz,BLOCK_FACING_NEG_Z);

  /* fuel burner */
  BlockState *gs = World_EnsureBlockState(&w,gx,gy,gz);
  assert(gs);
  BlockState_EnsureSlots(gs,1);
  gs->slots[0] = (ItemStack){Item_FromName("Stick"), 1};

  /* input sand into electric furnace */
  BlockState *fs = World_EnsureBlockState(&w,fx,fy,fz);
  assert(fs);
  BlockState_EnsureSlots(fs,2);
  fs->slots[0] = (ItemStack){Item_FromName("Sand"), 1};
  fs->slots[1] = (ItemStack){0,0};

  /* run generator to produce energy */
  for(int i=0;i<120;i++) World_Tick(&w);
  uint64_t ga=0,gc=0;
  assert(World_BlockStateGetEnergy(&w,gx,gy,gz,0,&ga,&gc));
  assert(ga > 0);
  assert(gc == (uint32_t)VoltageTier_EuPerTick(VOLT_ULV) * 32u);

  /* transfer energy manually per tick (no conduit yet); rates are enforced */
  for(int i=0;i<200;i++) {
    World_BlockStateTransferEnergy(&w,gx,gy,gz,0,fx,fy,fz,0, 8);
    World_Tick(&w);
  }
  fs = World_GetBlockState(&w,fx,fy,fz);
  assert(fs);
  assert(fs->slots[1].id == Item_FromName("Glass"));
  assert(fs->slots[1].count >= 1);

  World_Unload(&w);
  CloseWindow();
  printf("ok\n");
  return 0;
}
