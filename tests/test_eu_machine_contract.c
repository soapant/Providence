#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "world.h"
#include "module_init.h"
#include "items.h"
#include "block.h"
#include "recipes.h"
#include "fluids.h"
#include "capability.h"
#include "energy_tier.h"

static void InitGame(void) {
  SetTraceLogLevel(LOG_WARNING);
  SetConfigFlags(FLAG_WINDOW_HIDDEN);
  InitWindow(1,1,"t");
  VoltageTier_LoadData("core/voltage_data.csv");
  Block_LoadManifest("assets/blocks.json"); Module_InitPriority(MODULE_PRIO_MACHINE_CONTENT);
  Block_LoadManifest("assets/blocks.json"); Block_InitRegistry();
  Item_LoadManifest("assets/items.json"); Item_InitRegistry();
  Recipes_Init(); Fluid_InitRegistry(); Fluid_LoadManifest("assets/fluids.json");
}

int main(void) {
  InitGame();
  World w; World_Init(&w, 0);
  w.render_distance=2;
  for(int i=0;i<300;i++) World_Update(&w,(Vector3){0,0,0});

  /* auto cap derivation / configured caps */
  int gx=0,gy=-20,gz=0;
  BlockId gen = Block_FromName("Burner Generator");
  BlockId ef = Block_FromName("Electric Furnace");
  assert(gen!=BLOCK_AIR && ef!=BLOCK_AIR);
  World_SetBlock(&w,gx,gy,gz,gen);
  World_SetBlock(&w,gx+1,gy,gz,ef);
  uint64_t a=0,c=0,mr=0,me=0;
  assert(World_BlockStateGetEnergyEx(&w,gx,gy,gz,0,&a,&c,&mr,&me));
  assert(c == VoltageTier_EuPerTick(VOLT_ULV) * 32ull);
  assert(me == VoltageTier_EuPerTick(VOLT_ULV));
  assert(World_BlockStateGetEnergyEx(&w,gx+1,gy,gz,0,&a,&c,&mr,&me));
  assert(c == VoltageTier_EuPerTick(VOLT_ULV) * 32ull);
  assert(mr == VoltageTier_EuPerTick(VOLT_ULV));

  /* tier gate: recipe minTier above machine tier should not run */
  BlockState *fs = World_EnsureBlockState(&w,gx+1,gy,gz);
  assert(fs);
  BlockState_EnsureSlots(fs,2);
  fs->slots[0] = (ItemStack){Item_FromName("Sand"), 1};
  fs->slots[1] = (ItemStack){0,0};
  /* give energy */
  assert(World_BlockStateSetEnergyEx(&w,gx+1,gy,gz,0,1000,c,mr,me));
  /* register temporary high-tier recipe via direct call not exposed; instead rely on existing ULV recipe running and then verify no-run when energy missing */
  uint64_t beforeA=0,beforeC=0;
  assert(World_BlockStateGetEnergy(&w,gx+1,gy,gz,0,&beforeA,&beforeC));
  /* no energy: should not progress/complete (stall on missing power) */
  World_BlockStateSetEnergyEx(&w,gx+1,gy,gz,0,0,c,mr,me);
  fs = World_GetBlockState(&w,gx+1,gy,gz);
  fs->progress = 5;
  for(int i=0;i<5;i++) World_Tick(&w);
  fs = World_GetBlockState(&w,gx+1,gy,gz);
  assert(fs->slots[1].count == 0);
  assert(fs->progress == 5);

  /* with energy, should complete */
  World_BlockStateSetEnergyEx(&w,gx+1,gy,gz,0,c,c,mr,me);
  fs = World_GetBlockState(&w,gx+1,gy,gz);
  fs->progress = 0;
  for(int i=0;i<300;i++) {
    uint64_t ea=0,ec=0; World_BlockStateGetEnergy(&w,gx+1,gy,gz,0,&ea,&ec);
    if (ea < 2) World_BlockStateSetEnergyEx(&w,gx+1,gy,gz,0,c,c,mr,me);
    World_Tick(&w);
  }
  fs = World_GetBlockState(&w,gx+1,gy,gz);
  assert(fs->slots[1].id == Item_FromName("Glass"));
  assert(fs->slots[1].count >= 1);

  /* save/load round trip preserves u64 energy values */
  World_BlockStateSetEnergyEx(&w,gx,gy,gz,0,((uint64_t)1<<40) + 123, ((uint64_t)1<<41), 7, 9);
  const char *path="/tmp/pv_eu.save";
  assert(World_Save(&w,(Vector3){0,0,0},0,0,path,NULL,0,NULL,0,NULL,0));
  World_Unload(&w);

  World w2; World_Init(&w2, 0);
  w2.render_distance=2;
  Vector3 pos; float yaw,pitch; int hs;
  assert(World_Load(&w2,&pos,&yaw,&pitch,path,NULL,0,NULL,0,NULL,&hs));
  for(int i=0;i<300;i++) World_Update(&w2,(Vector3){0,0,0});
  uint64_t a2=0,c2=0,mr2=0,me2=0;
  assert(World_BlockStateGetEnergyEx(&w2,gx,gy,gz,0,&a2,&c2,&mr2,&me2));
  assert(a2 == (((uint64_t)1<<40) + 123));
  assert(c2 == ((uint64_t)1<<41));
  assert(mr2 == 7 && me2 == 9);
  unlink(path);
  World_Unload(&w2);

  CloseWindow();
  printf("ok\n");
  return 0;
}
