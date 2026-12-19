#pragma once
#include <stdbool.h>
#include <stdint.h>

struct World;

#define STATS_BUCKETS 600
#define STATS_TICKS_PER_BUCKET 20
#define STATS_INDEX_NONE (-1)

typedef enum StatsKind {
  STATS_KIND_ITEM = 0,
  STATS_KIND_FLUID = 1,
  STATS_KIND_COUNT,
} StatsKind;

typedef enum StatsWindow {
  STATS_WINDOW_5S = 0,
  STATS_WINDOW_1M,
  STATS_WINDOW_10M,
  STATS_WINDOW_ALL,
  STATS_WINDOW_COUNT,
} StatsWindow;

void Stats_Init(void);
void Stats_Shutdown(void);
void Stats_PostTick(struct World *world, uint64_t tickTime, void *ctx);

void Stats_RecordItemProduced(uint16_t id, uint64_t amount);
void Stats_RecordItemConsumed(uint16_t id, uint64_t amount);
void Stats_RecordFluidProduced(uint16_t id, uint64_t amount);
void Stats_RecordFluidConsumed(uint16_t id, uint64_t amount);

int Stats_SeriesCount(StatsKind kind);
uint16_t Stats_SeriesId(StatsKind kind, int index);
int Stats_FindSeries(StatsKind kind, uint16_t id);
uint64_t Stats_SeriesTotal(StatsKind kind, int index, bool consumed);
uint64_t Stats_SeriesWindow(StatsKind kind, int index, StatsWindow window,
                            bool consumed);
uint32_t Stats_SeriesBucket(StatsKind kind, int index, int back,
                            bool consumed);
int Stats_WindowBuckets(StatsWindow window);
