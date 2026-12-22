#define _POSIX_C_SOURCE 200809L
#include "stats.h"
#include "world.h"
#include "module_init.h"
#include "items.h"
#include "block.h"
#include "recipes.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

int main(void) {
  Stats_Init();
  assert(Stats_SeriesCount(STATS_KIND_ITEM) == 0);
  assert(Stats_SeriesCount(STATS_KIND_FLUID) == 0);

  assert(Stats_WindowMinutes(STATS_WINDOW_1M) == 1.0);
  assert(Stats_WindowTicks(STATS_WINDOW_1S) == TICK_HZ);

  Stats_RecordItemProduced(10, 5);
  Stats_RecordItemProduced(10, 3);
  Stats_RecordItemConsumed(10, 2);
  assert(Stats_SeriesCount(STATS_KIND_ITEM) == 1);
  int idx = Stats_FindSeries(STATS_KIND_ITEM, 10);
  assert(idx == 0);
  assert(Stats_SeriesId(STATS_KIND_ITEM, 0) == 10);
  assert(Stats_SeriesTotal(STATS_KIND_ITEM, idx, false) == 8);
  assert(Stats_SeriesTotal(STATS_KIND_ITEM, idx, true) == 2);
  assert(Stats_SeriesWindow(STATS_KIND_ITEM, idx, STATS_WINDOW_5S, false) == 8);
  assert(Stats_SeriesWindow(STATS_KIND_ITEM, idx, STATS_WINDOW_ALL, true) == 2);

  for (int b = 0; b < Stats_WindowBuckets(STATS_WINDOW_5S); b++)
    for (int t = 0; t < STATS_TICKS_PER_BUCKET; t++)
      Stats_PostTick(NULL, 0, NULL);
  assert(Stats_SeriesWindow(STATS_KIND_ITEM, idx, STATS_WINDOW_5S, false) == 0);
  assert(Stats_SeriesWindow(STATS_KIND_ITEM, idx, STATS_WINDOW_1M, false) == 8);
  assert(Stats_SeriesTotal(STATS_KIND_ITEM, idx, false) == 8);

  Stats_RecordItemProduced(11, 5);
  int cidx = Stats_FindSeries(STATS_KIND_ITEM, 11);
  assert(cidx >= 0);
  assert(Stats_SeriesPace(STATS_KIND_ITEM, cidx, STATS_WINDOW_5S, false) ==
         60.0);
  for (int t = 0; t < 100; t++)
    Stats_PostTick(NULL, 0, NULL);
  assert(Stats_SeriesPace(STATS_KIND_ITEM, cidx, STATS_WINDOW_1M, false) ==
         30.0);
  assert(Stats_SeriesWindow(STATS_KIND_ITEM, cidx, STATS_WINDOW_1H, false) ==
         5);
  for (int t = 0; t < 3600 * TICK_HZ - 100; t++)
    Stats_PostTick(NULL, 0, NULL);
  assert(Stats_SeriesWindow(STATS_KIND_ITEM, cidx, STATS_WINDOW_1H, false) ==
         0);
  assert(Stats_SeriesWindow(STATS_KIND_ITEM, cidx, STATS_WINDOW_10H, false) ==
         5);
  assert(Stats_SeriesWindow(STATS_KIND_ITEM, cidx, STATS_WINDOW_24H, false) ==
         5);
  for (int t = 0; t < 9 * 3600 * TICK_HZ; t++)
    Stats_PostTick(NULL, 0, NULL);
  assert(Stats_SeriesWindow(STATS_KIND_ITEM, cidx, STATS_WINDOW_10H, false) ==
         0);
  assert(Stats_SeriesWindow(STATS_KIND_ITEM, cidx, STATS_WINDOW_24H, false) ==
         5);
  for (int t = 0; t < 14 * 3600 * TICK_HZ; t++)
    Stats_PostTick(NULL, 0, NULL);
  assert(Stats_SeriesWindow(STATS_KIND_ITEM, cidx, STATS_WINDOW_24H, false) ==
         0);
  assert(Stats_SeriesTotal(STATS_KIND_ITEM, cidx, false) == 5);

  static World fake;
  memset(&fake, 0, sizeof(fake));
  fake.tickHz = 10.0f;
  Stats_PostTick(&fake, 0, NULL);
  Stats_RecordItemProduced(13, 1);
  int tidx = Stats_FindSeries(STATS_KIND_ITEM, 13);
  assert(tidx >= 0);
  assert(Stats_WindowTicks(STATS_WINDOW_5S) == 50);
  assert(Stats_WindowMinutes(STATS_WINDOW_5S) == 50.0 / 10.0 / 60.0);
  assert(Stats_SeriesPace(STATS_KIND_ITEM, tidx, STATS_WINDOW_5S, false) ==
         12.0);

  Stats_RecordFluidProduced(3, 100);
  assert(Stats_SeriesCount(STATS_KIND_FLUID) == 1);
  int fidx = Stats_FindSeries(STATS_KIND_FLUID, 3);
  assert(fidx == 0);
  assert(Stats_SeriesTotal(STATS_KIND_FLUID, fidx, false) == 100);

  SetTraceLogLevel(LOG_NONE);
  SetConfigFlags(FLAG_WINDOW_HIDDEN);
  InitWindow(1, 1, "t");
  Block_LoadCoreData("core/blocks_data.json");
  Module_InitPriority(MODULE_PRIO_MACHINE_CONTENT);
  Block_InitRegistry();
  Item_LoadManifest("core/items_data.json");
  Item_InitRegistry();
  Recipes_Init();

  World w;
  World_Init(&w, 0);
  Stats_RecordItemProduced(42, 7);
  ItemStack mainInv[36];
  memset(mainInv, 0, sizeof(mainInv));
  ItemStack craftInv[9];
  memset(craftInv, 0, sizeof(craftInv));
  ItemStack cursor = {0};
  assert(World_Save(&w, (Vector3){0}, 0, 0, "/tmp/pv_stats.save", mainInv, 36,
                    craftInv, 9, &cursor, 0));

  Stats_Shutdown();
  Stats_Init();
  assert(Stats_SeriesCount(STATS_KIND_ITEM) == 0);
  Vector3 pos;
  float yaw, pitch;
  int hotbar = 0;
  assert(World_Load(&w, &pos, &yaw, &pitch, "/tmp/pv_stats.save", mainInv, 36,
                    craftInv, 9, &cursor, &hotbar));
  int saved = Stats_FindSeries(STATS_KIND_ITEM, 42);
  assert(saved >= 0);
  assert(Stats_SeriesTotal(STATS_KIND_ITEM, saved, false) == 7);
  unlink("/tmp/pv_stats.save");

  World_Unload(&w);
  Stats_Shutdown();
  CloseWindow();
  printf("ok\n");
  return 0;
}
