#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "world.h"
#include "items.h"
#include "block.h"
#include "recipes.h"
#include "fluids.h"
#include "capability.h"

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
  int x=0,y=-20,z=0;
  BlockId drum = Block_FromName("Drum");
  assert(drum != BLOCK_AIR);
  World_SetBlock(&w,x,y,z,drum);

  FluidCapability fc={0};
  assert(World_GetFluidCapability(&w,x,y,z,&fc));
  assert(FluidCap_TankCount(&fc) >= 1);
  FluidId water = Fluid_FromName("water");
  assert(water != FLUID_NONE);
  assert(FluidCap_Ensure(&fc,1));
  assert(FluidCap_Add(&fc,0,water,500) == 500);
  FluidStack fs={0,0}; uint32_t cap=0;
  assert(FluidCap_Get(&fc,0,&fs,&cap));
  assert(fs.id==water && fs.amount==500 && cap>0);
  assert(FluidCap_Remove(&fc,0,water,200)==200);
  assert(FluidCap_Get(&fc,0,&fs,&cap) && fs.amount==300);

  /* energy cap API on non-energy block should fail */
  EnergyCapability ec={0};
  assert(!World_GetEnergyCapability(&w,x,y,z,&ec));

  const char *path="/tmp/pv_cap.save";
  assert(World_Save(&w,(Vector3){0,0,0},0,0,path,NULL,0,NULL,0,NULL,0));
  World_Unload(&w);
  World w2; World_Init(&w2);
  w2.render_distance=2;
  Vector3 pos; float yaw,pitch; int hs;
  assert(World_Load(&w2,&pos,&yaw,&pitch,path,NULL,0,NULL,0,NULL,&hs));
  for(int i=0;i<300;i++) World_Update(&w2,(Vector3){0,0,0});
  FluidCapability fc2={0};
  assert(World_GetFluidCapability(&w2,x,y,z,&fc2));
  assert(FluidCap_Get(&fc2,0,&fs,&cap));
  assert(fs.id==water && fs.amount==300 && cap>0);

  unlink(path);
  World_Unload(&w2); CloseWindow();
  printf("ok\n");
  return 0;
}
