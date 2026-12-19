#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "world.h"
#include "world_internal.h"
#include "platform.h"
#include "block.h"
#include "items.h"
#include "machines.h"

REGISTER_MACHINE(thread_target, "Thread Target",
                 (.id = "thread_target", .name = "Thread Target",
                  .slotCount = 1, .slots = MACHINE_SLOTS(MACHINE_SLOT_IN)),
                 (.name = "Thread Target",
                  .tex = BLOCK_TEX_ALL("assets/block/stone.png"), .solid = true,
                  .drop = "Thread Target"));

#define WORKERS 4
#define ITERS 1000

static World w;
static int bx, by, bz;
static BlockState *ensureResults[WORKERS];

static void CounterWorker(void *arg) {
  (void)arg;
  for (int i = 0; i < ITERS; i++) {
    WORLD_LOCK(&w);
    Chunk *c = ChunkMap_Find(&w, ChunkCoord(bx), ChunkCoord(bz));
    assert(c != NULL && c->states != NULL);
    BlockState *st = c->states[BlockStateIndex(
        LocalCoord(bx), by - WORLD_HEIGHT_BASE, LocalCoord(bz))];
    assert(st != NULL);
    int v = BlockState_GetInt(st, "counter", 0);
    BlockState_SetInt(st, "counter", v + 1);
    WORLD_UNLOCK(&w);
  }
}

static void KvWorker(void *arg) {
  int id = *(int *)arg;
  char key[16];
  snprintf(key, sizeof(key), "worker%d", id);
  for (int i = 0; i < ITERS; i++) {
    assert(World_BlockStateSetInt(&w, bx, by, bz, key, i));
    assert(World_BlockStateGetInt(&w, bx, by, bz, key, -1) == i);
  }
}

static void EnsureWorker(void *arg) {
  int id = *(int *)arg;
  for (int i = 0; i < ITERS; i++) {
    BlockState *st = World_EnsureBlockState(&w, bx + 1, by, bz);
    assert(st != NULL);
    ensureResults[id] = st;
  }
}

int main(void) {
  SetTraceLogLevel(LOG_NONE);
  SetConfigFlags(FLAG_WINDOW_HIDDEN);
  InitWindow(1, 1, "t");
  Block_LoadCoreData("core/blocks_data.json");
  Module_InitPriority(MODULE_PRIO_MACHINE_CONTENT);
  Block_InitRegistry();
  Item_LoadManifest("core/items_data.json");
  Item_InitRegistry();

  World_Init(&w, 0);
  w.render_distance = 2;
  for (int i = 0; i < 300; i++)
    World_Update(&w, (Vector3){0, 0, 0});

  bx = 0;
  by = -20;
  bz = 0;
  BlockId target = Block_FromName("Thread Target");
  assert(target != BLOCK_AIR);
  World_SetBlock(&w, bx, by, bz, target);
  World_SetBlock(&w, bx + 1, by, bz, target);
  assert(World_EnsureBlockState(&w, bx, by, bz) != NULL);

  PlatformThread threads[WORKERS];
  int ids[WORKERS];
  for (int i = 0; i < WORKERS; i++) {
    ids[i] = i;
    assert(PlatformThreadCreate(&threads[i], CounterWorker, NULL));
  }
  for (int i = 0; i < WORKERS; i++)
    PlatformThreadJoin(threads[i]);
  assert(World_BlockStateGetInt(&w, bx, by, bz, "counter", 0) ==
         WORKERS * ITERS);

  for (int i = 0; i < WORKERS; i++)
    assert(PlatformThreadCreate(&threads[i], KvWorker, &ids[i]));
  for (int i = 0; i < WORKERS; i++)
    PlatformThreadJoin(threads[i]);
  for (int i = 0; i < WORKERS; i++) {
    char key[16];
    snprintf(key, sizeof(key), "worker%d", i);
    assert(World_BlockStateGetInt(&w, bx, by, bz, key, -1) == ITERS - 1);
  }

  for (int i = 0; i < WORKERS; i++)
    assert(PlatformThreadCreate(&threads[i], EnsureWorker, &ids[i]));
  for (int i = 0; i < WORKERS; i++)
    PlatformThreadJoin(threads[i]);
  for (int i = 1; i < WORKERS; i++)
    assert(ensureResults[i] == ensureResults[0]);

  World_Unload(&w);
  CloseWindow();
  printf("ok\n");
  return 0;
}
