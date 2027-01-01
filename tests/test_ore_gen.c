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
  for (int x = -64; x < 64; x++) {
    for (int y = -32; y < 64; y++) {
      for (int z = -64; z < 64; z++) {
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

static void CollectNamed(World *w, const char *name, OreFound **out,
                         int *outCount) {
  int count = 0;
  int cap = 0;
  OreFound *arr = NULL;
  for (int x = -64; x < 64; x++) {
    for (int y = -32; y < 64; y++) {
      for (int z = -64; z < 64; z++) {
        BlockId id = (BlockId)World_GetBlock(w, x, y, z);
        if (id == BLOCK_AIR)
          continue;
        BlockType *bt = Block_GetType(id);
        if (bt == NULL || bt->name == NULL || strcmp(bt->name, name) != 0)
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
  *out = arr;
  *outCount = count;
}

static void AssertFlatPlane(World *w) {
  BlockId stone = Block_FromName("Stone");
  int bottomY = WORLD_FLAT_Y - WORLD_FLAT_THICKNESS + 1;
  assert(stone != BLOCK_AIR);

  for (int x = -32; x < 32; x++) {
    for (int z = -32; z < 32; z++) {
      for (int y = WORLD_HEIGHT_BASE; y < bottomY; y++) {
        BlockId id = (BlockId)World_GetBlock(w, x, y, z);
        assert(id == BLOCK_AIR);
      }

      for (int y = bottomY; y < WORLD_FLAT_Y; y++) {
        BlockId id = (BlockId)World_GetBlock(w, x, y, z);
        assert(id == stone);
      }

      BlockId plane = (BlockId)World_GetBlock(w, x, WORLD_FLAT_Y, z);
      assert(plane != BLOCK_AIR);
      if (plane != stone) {
        OreGenDepositInfo info;
        assert(OreGen_FindDepositForBlock(plane, &info));
      }

      for (int y = WORLD_FLAT_Y + 1; y <= WORLD_FLAT_Y + 32; y++) {
        BlockId id = (BlockId)World_GetBlock(w, x, y, z);
        if (id != BLOCK_AIR) {
          OreGenDepositInfo info;
          assert(OreGen_FindDepositForBlock(id, &info));
        }
      }
    }
  }
}

static int FloorChunkCoord(int v) {
  return v >= 0 ? v / 16 : -((-v + 15) / 16);
}

static bool ChunkSetsEqual(const OreFound *a, int aCount, const OreFound *b,
                           int bCount) {
  for (int i = 0; i < aCount; i++) {
    bool found = false;
    for (int j = 0; j < bCount && !found; j++)
      found = FloorChunkCoord(a[i].x) == FloorChunkCoord(b[j].x) &&
              FloorChunkCoord(a[i].z) == FloorChunkCoord(b[j].z);
    if (!found)
      return false;
  }
  for (int i = 0; i < bCount; i++) {
    bool found = false;
    for (int j = 0; j < aCount && !found; j++)
      found = FloorChunkCoord(b[i].x) == FloorChunkCoord(a[j].x) &&
              FloorChunkCoord(b[i].z) == FloorChunkCoord(a[j].z);
    if (!found)
      return false;
  }
  return true;
}

static void WriteModifiedWorldgen(const char *path) {
  FILE *f = fopen("core/worldgen.json", "rb");
  assert(f != NULL);
  assert(fseek(f, 0, SEEK_END) == 0);
  long size = ftell(f);
  assert(size > 0);
  assert(fseek(f, 0, SEEK_SET) == 0);
  char *buf = malloc((size_t)size + 1);
  assert(buf != NULL);
  assert(fread(buf, 1, (size_t)size, f) == (size_t)size);
  fclose(f);
  buf[size] = '\0';
  char *depth = strstr(buf, "\"depth\": 3");
  assert(depth != NULL);
  memcpy(depth, "\"depth\": 1", 10);
  char *ymax = strstr(buf, "\"yMax\": 8");
  assert(ymax != NULL);
  const char *ins = "\"depth\": 7, \"yMax\": 8";
  size_t pre = (size_t)(ymax - buf);
  size_t suffixLen = (size_t)size - pre - 9;
  char *grown = malloc(pre + strlen(ins) + suffixLen + 1);
  assert(grown != NULL);
  memcpy(grown, buf, pre);
  memcpy(grown + pre, ins, strlen(ins));
  memcpy(grown + pre + strlen(ins), ymax + 9, suffixLen);
  grown[pre + strlen(ins) + suffixLen] = '\0';
  free(buf);
  buf = grown;
  size = (long)(pre + strlen(ins) + suffixLen);
  f = fopen(path, "wb");
  assert(f != NULL);
  assert(fwrite(buf, 1, (size_t)size, f) == (size_t)size);
  fclose(f);
  free(buf);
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
  World_Init(&w1, 31337);
  PumpWorld(&w1);
  AssertFlatPlane(&w1);
  OreFound *a = NULL;
  int countA = CollectOres(&w1, &a);
  assert(countA > 50);
  World_Unload(&w1);

  World w2;
  World_Init(&w2, 31337);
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

  World w5;
  World_Init(&w5, 999);
  PumpWorld(&w5);
  uint32_t defaultScale = OreGen_DefaultDepositScale();
  assert(defaultScale != 0);
  w5.worldgenVersion = 0;
  w5.depositScale = 0;
  assert(World_Save(&w5, (Vector3){0, 0, 0}, 0, 0, path, NULL, 0, NULL, 0, NULL,
                    0));
  World_Unload(&w5);

  World w6;
  World_InitDeferred(&w6, 0);
  w6.render_distance = 2;
  assert(
      World_Load(&w6, &pos, &yaw, &pitch, path, NULL, 0, NULL, 0, NULL, &hs));
  assert(w6.worldgenVersion == WORLDGEN_VERSION);
  assert(w6.depositScale == defaultScale);
  PumpWorld(&w6);
  OreFound *e = NULL;
  int countE = CollectOres(&w6, &e);
  assert(countE == countC);
  assert(OreFoundArraysEqual(c, e, countC));
  free(e);
  World_Unload(&w6);

  const char *modPath = "/tmp/pv_worldgen_depth.json";
  WriteModifiedWorldgen(modPath);
  assert(Block_FromName("Sand") != BLOCK_AIR);
  assert(Block_FromName("Limestone") != BLOCK_AIR);

  World w7;
  World_Init(&w7, 12345);
  PumpWorld(&w7);
  OreFound *sandA = NULL, *limeA = NULL;
  int sandCountA = 0, limeCountA = 0;
  CollectNamed(&w7, "Sand", &sandA, &sandCountA);
  CollectNamed(&w7, "Limestone", &limeA, &limeCountA);
  World_Unload(&w7);
  assert(sandCountA > 0);
  assert(limeCountA > 0);

  OreGen_LoadDataFrom(modPath);
  World w8;
  World_Init(&w8, 12345);
  PumpWorld(&w8);
  OreFound *sandB = NULL, *limeB = NULL;
  int sandCountB = 0, limeCountB = 0;
  CollectNamed(&w8, "Sand", &sandB, &sandCountB);
  CollectNamed(&w8, "Limestone", &limeB, &limeCountB);
  World_Unload(&w8);
  OreGen_LoadDataFrom("core/worldgen.json");

  assert(sandCountB > 0);
  assert(limeCountB > 0);
  assert(ChunkSetsEqual(sandA, sandCountA, sandB, sandCountB));
  assert(limeCountA == limeCountB);
  assert(OreFoundArraysEqual(limeA, limeB, limeCountA));
  free(sandA);
  free(sandB);
  free(limeA);
  free(limeB);
  remove(modPath);

  free(a);
  free(b);
  free(c);
  free(d);
  remove(path);
  CloseWindow();
  printf("ok\n");
  return 0;
}
