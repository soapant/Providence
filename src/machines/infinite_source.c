#include "block.h"
#include "machines.h"
#include "module_init.h"
#include "energy_tier.h"
#include "world.h"
#include <ctype.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define INFINITE_SOURCE_CAPACITY ((uint64_t)1 << 60)

static const int infiniteSourceDirs[6][3] = {
    {1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1},
};

static void InfiniteSourceTick(MachineContext *ctx) {
  if (!ctx->state || !ctx->world)
    return;
  BlockEnergyStorage *e = MachineCtx_Energy(ctx, 0);
  if (e == NULL)
    return;
  if (e->amount < e->capacity)
    e->amount = e->capacity;
  for (int d = 0; d < 6; d++) {
    int nx = ctx->x + infiniteSourceDirs[d][0];
    int ny = ctx->y + infiniteSourceDirs[d][1];
    int nz = ctx->z + infiniteSourceDirs[d][2];
    for (int storage = 0; storage < 4; storage++) {
      uint64_t amount = 0, cap = 0, maxReceive = 0, maxExtract = 0;
      if (!World_BlockStateGetEnergyEx(ctx->world, nx, ny, nz, storage,
                                       &amount, &cap, &maxReceive,
                                       &maxExtract))
        break;
      World_BlockStateTransferEnergyInternal(ctx->world, ctx->x, ctx->y,
                                             ctx->z, 0, nx, ny, nz, storage,
                                             UINT64_MAX);
    }
  }
  if (e->amount < e->capacity)
    e->amount = e->capacity;
}

static void InfiniteSourceInit(void) {
  for (int t = VOLT_ULV; t <= VOLT_MAX; t++) {
    VoltageTier tier = (VoltageTier)t;
    const VoltageTierDef *td = VoltageTier_Get(tier);
    if (td == NULL || td->name == NULL)
      continue;
    char low[32];
    size_t tl = strlen(td->name);
    if (tl >= sizeof(low))
      tl = sizeof(low) - 1;
    for (size_t k = 0; k < tl; k++)
      low[k] = (char)tolower((unsigned char)td->name[k]);
    low[tl] = '\0';

    MachineDef m = {0};
    snprintf(m.id, sizeof(m.id), "%s_infinite_source", low);
    snprintf(m.name, sizeof(m.name), "%s Infinite Source", td->name);
    m.kind = MACHINE_KIND_EU_PRODUCER;
    m.voltageTier = (uint8_t)tier;
    m.energyStorageCount = 1;
    m.energyStorages[0].output = true;
    m.energyStorages[0].capacity = INFINITE_SOURCE_CAPACITY;
    m.energyStorages[0].maxExtract = VoltageTier_EuPerTick(tier);
    m.energyStorages[0].tier = tier;
    m.energyStorages[0].hasTier = true;
    m.tickFn = InfiniteSourceTick;
    m.defaultTime = 1;

    char top[256], side[256], bottom[256];
    snprintf(top, sizeof(top), "assets/block/casings/%s_machine_casing_top.png",
             low);
    snprintf(side, sizeof(side),
             "assets/block/casings/%s_machine_casing_side.png", low);
    snprintf(bottom, sizeof(bottom),
             "assets/block/casings/%s_machine_casing_bottom.png", low);
    char blockName[192];
    snprintf(blockName, sizeof(blockName), "%s Infinite Source", td->name);
    BlockDef b = {0};
    b.name = blockName;
    b.tex[0] = bottom;
    b.tex[1] = top;
    b.tex[2] = side;
    b.tex[3] = side;
    b.tex[4] = side;
    b.tex[5] = side;
    b.solid = true;
    b.hardness = 3.0f;
    b.machine = m.id;
    b.onInteract = MachineInteractDefault;
    Machine_RegisterBlock(&m, &b, NULL);
  }
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, InfiniteSourceInit);
