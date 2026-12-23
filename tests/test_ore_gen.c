#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "world.h"
#include "module_init.h"
#include "items.h"
#include "block.h"
#include "material_data.h"
#include "recipes.h"
#include "fluids.h"
#include "ore_gen.h"

static void InitGame(void) {
  SetTraceLogLevel(LOG_NONE);
  SetConfigFlags(FLAG_WINDOW_HIDDEN);
  InitWindow(1, 1, "t");

  Block_LoadCoreData("core/blocks_data.json");
  Module_InitPriority(MODULE_PRIO_MACHINE_CONTENT);
  Block_InitRegistry();
  MaterialData_Load("core/material_data.json");
  OreGen_LoadData();
  Item_LoadOres("assets/item/ores");
  Item_LoadMisc("assets/item/misc");
  Item_LoadManifest("core/items_data.json");
  Item_InitRegistry();
  Recipes_Init();
  Fluid_InitRegistry();
  Fluid_LoadCoreData("core/fluid_data.json", "core/material_data.json");
}

typedef struct OreFound {
  int x, y, z;
  BlockId id;
} OreFound;

static int OreFoundCmp(const void *a, const void *b) {
  const OreFound *ia = (const OreFound *)a;
  const OreFound *ib = (const OreFound *)b;
  if (ia->x != ib->x)
    return ia->x < ib->x ? -1 : 1;
  if (ia->y != ib->y)
    return ia->y < ib->y ? -1 : 1;
  if (ia->z != ib->z)
    return ia->z < ib->z ? -1 : 1;
  if (ia->id != ib->id)
    return ia->id < ib->id ? -1 : 1;
  return 0;
}

static bool OreFoundArraysEqual(OreFound *a, OreFound *b, int n) {
  for (int i = 0; i < n; i++)
    if (OreFoundCmp(&a[i], &b[i]) != 0)
      return false;
  return true;
}

static int CollectOres(World *w, OreFound **out) {
  int count = 0;
  int cap = 0;
  OreFound *arr = NULL;
  for (int x = -32; x < 32; x++) {
    for (int y = -32; y < 3; y++) {
      for (int z = -32; z < 32; z++) {
        BlockId id = (BlockId)World_GetBlock(w, x, y, z);
        if (id == BLOCK_AIR)
          continue;
        BlockType *bt = Block_GetType(id);
        if (bt == NULL || bt->name == NULL)
          continue;
        size_t len = strlen(bt->name);
        if (len < 4 || strcmp(bt->name + len - 4, " Ore") != 0)
          continue;
        if (count == cap) {
          cap = cap == 0 ? 256 : cap * 2;
          arr = realloc(arr, (size_t)cap * sizeof(OreFound));
          assert(arr != NULL);
        }
        arr[count++] = (OreFound){x, y, z, id};
      }
    }
  }
  qsort(arr, (size_t)count, sizeof(OreFound), OreFoundCmp);
  *out = arr;
  return count;
}

static void PumpWorld(World *w) {
  w->render_distance = 2;
  for (int i = 0; i < 400; i++) {
    World_Update(w, (Vector3){0, 0, 0});
    WaitTime(0.002);
  }
}

int main(void) {
  InitGame();

  World w1;
  World_Init(&w1, 12345);
  PumpWorld(&w1);
  OreFound *a = NULL;
  int countA = CollectOres(&w1, &a);
  assert(countA > 50);
  World_Unload(&w1);

  World w2;
  World_Init(&w2, 12345);
  PumpWorld(&w2);
  OreFound *b = NULL;
  int countB = CollectOres(&w2, &b);
  assert(countB == countA);
  assert(OreFoundArraysEqual(a, b, countA));
  World_Unload(&w2);

  World w3;
  World_Init(&w3, 999);
  PumpWorld(&w3);
  OreFound *c = NULL;
  int countC = CollectOres(&w3, &c);
  bool differs = countC != countA ||
                 !OreFoundArraysEqual(a, c, countC < countA ? countC : countA);
  assert(differs);

  const char *path = "/tmp/pv_ore_seed.save";
  uint32_t savedScale = w3.depositScale;
  assert(World_Save(&w3, (Vector3){0, 0, 0}, 0, 0, path, NULL, 0, NULL, 0, NULL,
                    0));
  World_Unload(&w3);

  World w4;
  World_InitDeferred(&w4, 0);
  w4.render_distance = 2;
  Vector3 pos;
  float yaw, pitch;
  int hs;
  assert(
      World_Load(&w4, &pos, &yaw, &pitch, path, NULL, 0, NULL, 0, NULL, &hs));
  assert(w4.seed == 999);
  assert(w4.worldgenVersion == WORLDGEN_VERSION);
  assert(w4.depositScale == savedScale);
  PumpWorld(&w4);
  OreFound *d = NULL;
  int countD = CollectOres(&w4, &d);
  assert(countD == countC);
  assert(OreFoundArraysEqual(c, d, countC));
  World_Unload(&w4);

  free(a);
  free(b);
  free(c);
  free(d);
  remove(path);
  CloseWindow();
  printf("ok\n");
  return 0;
}
