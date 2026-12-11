#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "world.h"
#include "module_init.h"
#include "items.h"
#include "block.h"
#include "recipes.h"
#include "machines.h"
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
  const MachineDef *efDef = Machine_Find("electric_furnace");
  assert(efDef != NULL);
  assert(Machine_HasProvidenceSlot(efDef));
  assert(efDef->slotCount == 3);
  assert(efDef->slots[2].acceptTag != NULL &&
         strcmp(efDef->slots[2].acceptTag, "providence_core") == 0);
  World w; World_Init(&w, 0);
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

  BlockState *gs = World_EnsureBlockState(&w,gx,gy,gz);
  assert(gs);
  BlockState_EnsureSlots(gs,1);
  gs->slots[0] = (ItemStack){Item_FromName("Stick"), 1};

  BlockState *fs = World_EnsureBlockState(&w,fx,fy,fz);
  assert(fs);
  BlockState_EnsureSlots(fs,2);
  fs->slots[0] = (ItemStack){Item_FromName("Sand"), 1};
  fs->slots[1] = (ItemStack){0,0};

  for(int i=0;i<120;i++) World_Tick(&w);
  uint64_t ga=0,gc=0;
  assert(World_BlockStateGetEnergy(&w,gx,gy,gz,0,&ga,&gc));
  assert(ga > 0);
  assert(gc == VoltageTier_EuPerTick(VOLT_ULV) * 32ull);

  EnergyCapability gec={0}, fec={0};
  assert(World_GetEnergyCapability(&w,gx,gy,gz,&gec));
  assert(World_GetEnergyCapability(&w,fx,fy,fz,&fec));
  for(int i=0;i<200;i++) {
    EnergyCap_TransferOnSide(&gec,0,&fec,0,8,BLOCK_DIR_POS_X,BLOCK_DIR_NEG_X);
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
