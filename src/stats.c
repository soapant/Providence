#include "stats.h"
#include "world.h"
#include <stdlib.h>
#include <string.h>

#define STATS_MACHINE_SLOTS 64
#define STATS_COARSE_BUCKETS (24 * 60)

typedef struct {
  int32_t x, y, z;
  uint64_t lastTick;
  uint16_t machineIndex;
  uint8_t consumed;
} StatsMachineSlot;

typedef struct {
  uint16_t id;
  uint8_t kind;
  uint64_t totalProduced;
  uint64_t totalConsumed;
  uint32_t produced[STATS_BUCKETS];
  uint32_t consumed[STATS_BUCKETS];
  uint32_t coarseProduced[STATS_COARSE_BUCKETS];
  uint32_t coarseConsumed[STATS_COARSE_BUCKETS];
  StatsMachineSlot machines[STATS_MACHINE_SLOTS];
  int machineCount;
} StatsSeries;

typedef struct {
  StatsSeries *series[STATS_KIND_COUNT];
  int count[STATS_KIND_COUNT];
  int cap[STATS_KIND_COUNT];
  int *index[STATS_KIND_COUNT];
  int indexCap[STATS_KIND_COUNT];
} StatsStore;

static StatsStore gStats;
static int gHead;
static int gTicksInBucket;
static int gCoarseHead;
static int gCoarseTicks;
static float gTickHz = (float)TICK_HZ;
static uint64_t gTick;

static int CoarseTicksPerBucket(void) {
  float hz = gTickHz > 0.0f ? gTickHz : (float)TICK_HZ;
  return (int)(hz * 60.0f + 0.5f);
}

static bool SaveWriteStats(World *world, uint32_t *len, unsigned char **data,
                           void *ud);
static bool SaveReadStats(World *world, const unsigned char *data, uint32_t len,
                          void *ud);

uint64_t Stats_WindowTicks(StatsWindow window) {
  uint64_t hz = (uint64_t)(gTickHz > 0.0f ? gTickHz : (float)TICK_HZ);
  switch (window) {
  case STATS_WINDOW_1S:
    return 1ull * hz;
  case STATS_WINDOW_5S:
    return 5ull * hz;
  case STATS_WINDOW_1M:
    return 60ull * hz;
  case STATS_WINDOW_10M:
    return 600ull * hz;
  case STATS_WINDOW_1H:
    return 3600ull * hz;
  case STATS_WINDOW_10H:
    return 36000ull * hz;
  case STATS_WINDOW_24H:
    return 86400ull * hz;
  case STATS_WINDOW_ALL:
  default:
    return UINT64_MAX;
  }
}

double Stats_WindowMinutes(StatsWindow window) {
  double hz = gTickHz > 0.0f ? (double)gTickHz : (double)TICK_HZ;
  uint64_t ticks = Stats_WindowTicks(window);
  if (ticks == UINT64_MAX)
    ticks = gTick;
  return (double)ticks / hz / 60.0;
}

double Stats_TickHz(void) {
  return gTickHz > 0.0f ? (double)gTickHz : (double)TICK_HZ;
}

int Stats_WindowBuckets(StatsWindow window) {
  uint64_t ticks = Stats_WindowTicks(window);
  if (window == STATS_WINDOW_ALL)
    return STATS_BUCKETS;
  if (window <= STATS_WINDOW_10M)
    return (int)(ticks / STATS_TICKS_PER_BUCKET);
  return (int)(ticks / (uint64_t)CoarseTicksPerBucket());
}

void Stats_Init(void) {
  memset(&gStats, 0, sizeof(gStats));
  gHead = 0;
  gTicksInBucket = 0;
  gCoarseHead = 0;
  gCoarseTicks = 0;
  gTickHz = (float)TICK_HZ;
  gTick = 0;
  World_RegisterSaveSection("stats", SaveWriteStats, SaveReadStats, NULL);
}

void Stats_Shutdown(void) {
  for (int k = 0; k < STATS_KIND_COUNT; k++) {
    free(gStats.series[k]);
    free(gStats.index[k]);
  }
  memset(&gStats, 0, sizeof(gStats));
  gHead = 0;
  gTicksInBucket = 0;
  gCoarseHead = 0;
  gCoarseTicks = 0;
  gTickHz = (float)TICK_HZ;
  gTick = 0;
}

static void IndexEnsure(StatsKind kind, int id) {
  if (id < gStats.indexCap[kind])
    return;
  int cap = gStats.indexCap[kind] > 0 ? gStats.indexCap[kind] : 64;
  while (cap <= id)
    cap *= 2;
  int *grown = realloc(gStats.index[kind], (size_t)cap * sizeof(int));
  if (grown == NULL)
    return;
  for (int i = gStats.indexCap[kind]; i < cap; i++)
    grown[i] = STATS_INDEX_NONE;
  gStats.index[kind] = grown;
  gStats.indexCap[kind] = cap;
}

static int SeriesFind(StatsKind kind, uint16_t id) {
  if (id == 0 || id >= gStats.indexCap[kind])
    return STATS_INDEX_NONE;
  return gStats.index[kind][id];
}

static int SeriesCreate(StatsKind kind, uint16_t id) {
  IndexEnsure(kind, id);
  if (id >= gStats.indexCap[kind])
    return STATS_INDEX_NONE;
  if (gStats.count[kind] == gStats.cap[kind]) {
    int cap = gStats.cap[kind] > 0 ? gStats.cap[kind] * 2 : 64;
    StatsSeries *grown =
        realloc(gStats.series[kind], (size_t)cap * sizeof(*grown));
    if (grown == NULL)
      return STATS_INDEX_NONE;
    gStats.series[kind] = grown;
    gStats.cap[kind] = cap;
  }
  int index = gStats.count[kind]++;
  StatsSeries *s = &gStats.series[kind][index];
  memset(s, 0, sizeof(*s));
  s->id = id;
  s->kind = (uint8_t)kind;
  gStats.index[kind][id] = index;
  return index;
}

static void Record(StatsKind kind, uint16_t id, uint64_t amount,
                   bool consumed) {
  if (id == 0 || amount == 0)
    return;
  int index = SeriesFind(kind, id);
  if (index == STATS_INDEX_NONE)
    index = SeriesCreate(kind, id);
  if (index == STATS_INDEX_NONE)
    return;
  StatsSeries *s = &gStats.series[kind][index];
  uint32_t *bucket = consumed ? s->consumed : s->produced;
  uint64_t sum = (uint64_t)bucket[gHead] + amount;
  bucket[gHead] = sum > UINT32_MAX ? UINT32_MAX : (uint32_t)sum;
  uint32_t *coarse = consumed ? s->coarseConsumed : s->coarseProduced;
  uint64_t coarseSum = (uint64_t)coarse[gCoarseHead] + amount;
  coarse[gCoarseHead] =
      coarseSum > UINT32_MAX ? UINT32_MAX : (uint32_t)coarseSum;
  if (consumed)
    s->totalConsumed += amount;
  else
    s->totalProduced += amount;
}

void Stats_RecordItemProduced(uint16_t id, uint64_t amount) {
  Record(STATS_KIND_ITEM, id, amount, false);
}

void Stats_RecordItemConsumed(uint16_t id, uint64_t amount) {
  Record(STATS_KIND_ITEM, id, amount, true);
}

void Stats_RecordFluidProduced(uint16_t id, uint64_t amount) {
  Record(STATS_KIND_FLUID, id, amount, false);
}

void Stats_RecordFluidConsumed(uint16_t id, uint64_t amount) {
  Record(STATS_KIND_FLUID, id, amount, true);
}

void Stats_RecordEuProduced(uint64_t amount) {
  Record(STATS_KIND_EU, STATS_EU_ID, amount, false);
}

void Stats_RecordEuConsumed(uint64_t amount) {
  Record(STATS_KIND_EU, STATS_EU_ID, amount, true);
}

void Stats_NoteMachine(StatsKind kind, uint16_t id, int machineIndex, int x,
                       int y, int z, bool consumed) {
  if (id == 0)
    return;
  int index = SeriesFind(kind, id);
  if (index == STATS_INDEX_NONE)
    index = SeriesCreate(kind, id);
  if (index == STATS_INDEX_NONE)
    return;
  StatsSeries *s = &gStats.series[kind][index];
  uint8_t flag = consumed ? 1 : 0;
  int slot = -1;
  for (int i = 0; i < s->machineCount; i++)
    if (s->machines[i].x == x && s->machines[i].y == y &&
        s->machines[i].z == z && s->machines[i].consumed == flag) {
      slot = i;
      break;
    }
  if (slot < 0) {
    if (s->machineCount < STATS_MACHINE_SLOTS) {
      slot = s->machineCount++;
    } else {
      slot = 0;
      for (int i = 1; i < s->machineCount; i++)
        if (s->machines[i].lastTick < s->machines[slot].lastTick)
          slot = i;
    }
  }
  s->machines[slot].x = x;
  s->machines[slot].y = y;
  s->machines[slot].z = z;
  s->machines[slot].lastTick = gTick;
  s->machines[slot].machineIndex =
      (uint16_t)(machineIndex < 0 ? 0 : machineIndex);
  s->machines[slot].consumed = flag;
}

static void BucketRotate(void) {
  gHead = (gHead + 1) % STATS_BUCKETS;
  for (int k = 0; k < STATS_KIND_COUNT; k++)
    for (int i = 0; i < gStats.count[k]; i++) {
      gStats.series[k][i].produced[gHead] = 0;
      gStats.series[k][i].consumed[gHead] = 0;
    }
}

static void CoarseBucketRotate(void) {
  gCoarseHead = (gCoarseHead + 1) % STATS_COARSE_BUCKETS;
  for (int k = 0; k < STATS_KIND_COUNT; k++)
    for (int i = 0; i < gStats.count[k]; i++) {
      gStats.series[k][i].coarseProduced[gCoarseHead] = 0;
      gStats.series[k][i].coarseConsumed[gCoarseHead] = 0;
    }
}

void Stats_PostTick(World *world, uint64_t tickTime, void *ctx) {
  (void)tickTime;
  (void)ctx;
  if (world != NULL && world->tickHz > 0.0f)
    gTickHz = world->tickHz;
  gTick++;
  gTicksInBucket++;
  gCoarseTicks++;
  if (gTicksInBucket >= STATS_TICKS_PER_BUCKET) {
    gTicksInBucket = 0;
    BucketRotate();
  }
  if (gCoarseTicks >= CoarseTicksPerBucket()) {
    gCoarseTicks = 0;
    CoarseBucketRotate();
  }
}

int Stats_SeriesCount(StatsKind kind) {
  if (kind < 0 || kind >= STATS_KIND_COUNT)
    return 0;
  return gStats.count[kind];
}

uint16_t Stats_SeriesId(StatsKind kind, int index) {
  if (kind < 0 || kind >= STATS_KIND_COUNT || index < 0 ||
      index >= gStats.count[kind])
    return 0;
  return gStats.series[kind][index].id;
}

int Stats_FindSeries(StatsKind kind, uint16_t id) {
  if (kind < 0 || kind >= STATS_KIND_COUNT)
    return STATS_INDEX_NONE;
  return SeriesFind(kind, id);
}

uint64_t Stats_SeriesTotal(StatsKind kind, int index, bool consumed) {
  if (kind < 0 || kind >= STATS_KIND_COUNT || index < 0 ||
      index >= gStats.count[kind])
    return 0;
  const StatsSeries *s = &gStats.series[kind][index];
  return consumed ? s->totalConsumed : s->totalProduced;
}

uint64_t Stats_SeriesWindow(StatsKind kind, int index, StatsWindow window,
                            bool consumed) {
  if (kind < 0 || kind >= STATS_KIND_COUNT || index < 0 ||
      index >= gStats.count[kind])
    return 0;
  if (window == STATS_WINDOW_ALL)
    return Stats_SeriesTotal(kind, index, consumed);
  const StatsSeries *s = &gStats.series[kind][index];
  int buckets = Stats_WindowBuckets(window);
  uint64_t sum = 0;
  if (window <= STATS_WINDOW_10M) {
    if (buckets > STATS_BUCKETS)
      buckets = STATS_BUCKETS;
    for (int i = 0; i < buckets; i++) {
      int b = (gHead - i + STATS_BUCKETS * 2) % STATS_BUCKETS;
      sum += consumed ? s->consumed[b] : s->produced[b];
    }
  } else {
    if (buckets > STATS_COARSE_BUCKETS)
      buckets = STATS_COARSE_BUCKETS;
    for (int i = 0; i < buckets; i++) {
      int b =
          (gCoarseHead - i + STATS_COARSE_BUCKETS * 2) % STATS_COARSE_BUCKETS;
      sum += consumed ? s->coarseConsumed[b] : s->coarseProduced[b];
    }
  }
  return sum;
}

uint32_t Stats_SeriesBucket(StatsKind kind, int index, int back,
                            bool consumed) {
  if (kind < 0 || kind >= STATS_KIND_COUNT || index < 0 ||
      index >= gStats.count[kind])
    return 0;
  if (back < 0)
    back = 0;
  if (back >= STATS_BUCKETS)
    back = STATS_BUCKETS - 1;
  const StatsSeries *s = &gStats.series[kind][index];
  int b = (gHead - back + STATS_BUCKETS * 2) % STATS_BUCKETS;
  return consumed ? s->consumed[b] : s->produced[b];
}

double Stats_SeriesPace(StatsKind kind, int index, StatsWindow window,
                        bool consumed) {
  uint64_t amount = Stats_SeriesWindow(kind, index, window, consumed);
  uint64_t span = Stats_WindowTicks(window);
  if (window == STATS_WINDOW_ALL || span > gTick)
    span = gTick;
  if (span == 0)
    return 0.0;
  double hz = gTickHz > 0.0f ? (double)gTickHz : (double)TICK_HZ;
  return (double)amount * (60.0 * hz) / (double)span;
}

int Stats_MachineActive(StatsKind kind, int index, StatsWindow window,
                        bool consumed, int *machineIndexOut) {
  if (machineIndexOut != NULL)
    *machineIndexOut = -1;
  if (kind < 0 || kind >= STATS_KIND_COUNT || index < 0 ||
      index >= gStats.count[kind])
    return 0;
  const StatsSeries *s = &gStats.series[kind][index];
  uint8_t flag = consumed ? 1 : 0;
  bool all = window == STATS_WINDOW_ALL;
  uint64_t minTick = 0;
  if (!all) {
    uint64_t ticks = Stats_WindowTicks(window);
    minTick = gTick > ticks ? gTick - ticks : 0;
  }
  int active = 0;
  int bestMachine = -1;
  int bestCount = 0;
  for (int i = 0; i < s->machineCount; i++) {
    if (s->machines[i].consumed != flag)
      continue;
    if (!all && s->machines[i].lastTick < minTick)
      continue;
    active++;
    int c = 0;
    for (int j = 0; j < s->machineCount; j++)
      if (s->machines[j].consumed == flag &&
          (all || s->machines[j].lastTick >= minTick) &&
          s->machines[j].machineIndex == s->machines[i].machineIndex)
        c++;
    if (c > bestCount) {
      bestCount = c;
      bestMachine = s->machines[i].machineIndex;
    }
  }
  if (machineIndexOut != NULL)
    *machineIndexOut = bestMachine;
  return active;
}

static bool SaveWriteStats(World *world, uint32_t *len, unsigned char **data,
                           void *ud) {
  (void)world;
  (void)ud;
  uint32_t version = 1;
  int total = 0;
  for (int k = 0; k < STATS_KIND_COUNT; k++)
    total += gStats.count[k];
  uint32_t count = (uint32_t)total;
  size_t size = 4 + 4 + (size_t)count * (1 + 2 + 8 + 8);
  unsigned char *buf = malloc(size);
  if (buf == NULL)
    return false;
  unsigned char *p = buf;
  memcpy(p, &version, 4);
  p += 4;
  memcpy(p, &count, 4);
  p += 4;
  for (int k = 0; k < STATS_KIND_COUNT; k++)
    for (int i = 0; i < gStats.count[k]; i++) {
      const StatsSeries *s = &gStats.series[k][i];
      *p++ = s->kind;
      memcpy(p, &s->id, 2);
      p += 2;
      memcpy(p, &s->totalProduced, 8);
      p += 8;
      memcpy(p, &s->totalConsumed, 8);
      p += 8;
    }
  *len = (uint32_t)size;
  *data = buf;
  return true;
}

static bool SaveReadStats(World *world, const unsigned char *data, uint32_t len,
                          void *ud) {
  (void)world;
  (void)ud;
  if (len < 8)
    return false;
  uint32_t version = 0, count = 0;
  memcpy(&version, data, 4);
  memcpy(&count, data + 4, 4);
  if (version != 1)
    return false;
  const unsigned char *p = data + 8;
  const unsigned char *end = data + len;
  for (uint32_t i = 0; i < count; i++) {
    if ((size_t)(end - p) < 1 + 2 + 8 + 8)
      return false;
    uint8_t kind = *p++;
    uint16_t id = 0;
    memcpy(&id, p, 2);
    p += 2;
    uint64_t produced = 0, consumed = 0;
    memcpy(&produced, p, 8);
    p += 8;
    memcpy(&consumed, p, 8);
    p += 8;
    if (kind >= STATS_KIND_COUNT)
      continue;
    int index = SeriesFind((StatsKind)kind, id);
    if (index == STATS_INDEX_NONE)
      index = SeriesCreate((StatsKind)kind, id);
    if (index == STATS_INDEX_NONE)
      continue;
    gStats.series[kind][index].totalProduced = produced;
    gStats.series[kind][index].totalConsumed = consumed;
  }
  return true;
}
