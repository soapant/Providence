#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "world.h"
#include "items.h"
#include "block.h"
#include "recipes.h"
#include "fluids.h"
#include "cable.h"

static void InitGame(void) {
  SetConfigFlags(FLAG_WINDOW_HIDDEN);
  InitWindow(1, 1, "t");
  SetTraceLogLevel(LOG_NONE);
  Block_LoadManifest("assets/blocks.json");
  Cable_RegisterMaterials("core/material_data.csv");
  Block_InitRegistry();
  Item_LoadManifest("assets/ores.json");
  Item_LoadManifest("assets/misc.json");
  Item_LoadManifest("assets/items.json");
  Item_InitRegistry();
  Recipes_Init();
  Fluid_InitRegistry();
  Fluid_LoadManifest("assets/fluids.json");
}

static int CountInNetwork(World *w, int idx) {
  int n = 0;
  World_EnergyNetworkNodes(w, idx, &n);
  return n;
}

static bool NetworkHasCableFlag(World *w, int idx, int x, int y, int z,
                                bool *isConnectable) {
  int n = 0;
  const EnergyNode *nodes = World_EnergyNetworkNodes(w, idx, &n);
  for (int i = 0; i < n; i++) {
    if (nodes[i].x == x && nodes[i].y == y && nodes[i].z == z) {
      if (isConnectable != NULL)
        *isConnectable = nodes[i].isConnectable;
      return true;
    }
  }
  return false;
}

int main(void) {
  InitGame();
  World w;
  World_Init(&w, 0);
  w.render_distance = 2;
  for (int i = 0; i < 120; i++)
    World_Update(&w, (Vector3){0, 0, 0});

  BlockId cable = Block_FromName("Copper Cable 8A");
  BlockId burner = Block_FromName("Burner Generator");
  assert(cable != BLOCK_AIR && burner != BLOCK_AIR);
  int y = -20, z = 0;

  World_SetBlock(&w, 0, y, z, cable);
  World_SetBlock(&w, 1, y, z, cable);
  World_SetBlock(&w, 3, y, z, cable);
  World_SetBlock(&w, 4, y, z, cable);

  int left = World_EnergyNetworkAt(&w, 0, y, z);
  int right = World_EnergyNetworkAt(&w, 3, y, z);
  assert(left >= 0 && right >= 0 && left != right);
  assert(World_EnergyNetworkAt(&w, 1, y, z) == left);
  assert(World_EnergyNetworkAt(&w, 4, y, z) == right);
  assert(CountInNetwork(&w, left) == 2);
  assert(CountInNetwork(&w, right) == 2);

  World_SetBlock(&w, 2, y, z, cable);
  int merged = World_EnergyNetworkAt(&w, 0, y, z);
  assert(merged >= 0);
  assert(World_EnergyNetworkAt(&w, 4, y, z) == merged);
  assert(CountInNetwork(&w, merged) == 5);

  World_SetBlock(&w, 5, y, z, burner);
  assert(World_EnergyNetworkAt(&w, 5, y, z) == merged);
  assert(CountInNetwork(&w, merged) == 6);
  bool burnerCable = true;
  assert(NetworkHasCableFlag(&w, merged, 5, y, z, &burnerCable));
  assert(!burnerCable);
  bool cableFlag = false;
  assert(NetworkHasCableFlag(&w, merged, 2, y, z, &cableFlag));
  assert(cableFlag);

  World_SetBlock(&w, 2, y, z, BLOCK_AIR);
  int leftAfter = World_EnergyNetworkAt(&w, 0, y, z);
  int rightAfter = World_EnergyNetworkAt(&w, 3, y, z);
  assert(leftAfter >= 0 && rightAfter >= 0 && leftAfter != rightAfter);
  assert(World_EnergyNetworkAt(&w, 5, y, z) == rightAfter);
  assert(World_EnergyNetworkAt(&w, 2, y, z) == -1);
  assert(CountInNetwork(&w, leftAfter) == 2);
  assert(CountInNetwork(&w, rightAfter) == 3);

  World_Unload(&w);
  CloseWindow();
  printf("ok\n");
  return 0;
}
