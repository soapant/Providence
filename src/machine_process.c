#include "world_internal.h"
#include "machines.h"
#include "block_keys.h"
#include "capability.h"
#include "game.h"
#include "gui.h"
#include "providence.h"
#include "stats.h"

static int MachineHatchFluids(MachineContext *ctx, int busKind,
                              BlockFluidTank **out, int max);

static void StatsNoteMachine(MachineContext *ctx, StatsKind kind, uint16_t id,
                             bool consumed) {
  if (ctx == NULL || ctx->def == NULL)
    return;
  Stats_NoteMachine(kind, id, Machine_FindIndex(ctx->def->id), ctx->x, ctx->y,
                    ctx->z, consumed);
}

int MachineCtx_GetProgress(MachineContext *ctx) {
  return (ctx && ctx->state) ? ctx->state->progress : 0;
}

void MachineCtx_SetProgress(MachineContext *ctx, int progress) {
  if (ctx && ctx->state)
    ctx->state->progress = progress;
}

ItemStack *MachineCtx_Slot(MachineContext *ctx, int slot) {
  if (!ctx || !ctx->state || !ctx->def || slot < 0 ||
      slot >= ctx->def->slotCount)
    return NULL;
  return BlockState_Slot(ctx->state, slot);
}

static bool BlockState_CopyInto(BlockState *dst, const BlockState *src) {
  if (!BlockState_EnsureSlots(dst, src->slotCount))
    return false;
  dst->slotCount = src->slotCount;
  for (int i = 0; i < src->slotCount; i++)
    dst->slots[i] = src->slots[i];
  dst->progress = src->progress;
  dst->recipeSig = src->recipeSig;
  dst->recipeCache = src->recipeCache;
  dst->recipeCacheValid = src->recipeCacheValid;
  int kvn = src->kvCount < 0 ? 0 : src->kvCount;
  if (kvn > dst->kvCap) {
    BlockKV *grown = realloc(dst->kv, (size_t)kvn * sizeof(BlockKV));
    if (grown == NULL)
      return false;
    dst->kv = grown;
    dst->kvCap = kvn;
  }
  dst->kvCount = kvn;
  memcpy(dst->kv, src->kv, sizeof(BlockKV) * (size_t)kvn);
  if (!BlockStateEnsureFluids(dst, src->fluidCount) ||
      !BlockStateEnsureEnergy(dst, src->energyCount))
    return false;
  dst->fluidCount = src->fluidCount;
  memcpy(dst->fluids, src->fluids,
         sizeof(BlockFluidTank) * (size_t)src->fluidCount);
  dst->energyCount = src->energyCount;
  memcpy(dst->energy, src->energy,
         sizeof(BlockEnergyStorage) * (size_t)src->energyCount);
  return true;
}

static _Thread_local BlockState snapshotPool[8];
static _Thread_local int snapshotPoolDepth;

static BlockState *SnapshotAcquire(bool *pooled) {
  if (snapshotPoolDepth < 8) {
    BlockState *s = &snapshotPool[snapshotPoolDepth++];
    s->slotCount = 0;
    s->progress = 0;
    s->kvCount = 0;
    s->fluidCount = 0;
    s->energyCount = 0;
    *pooled = true;
    return s;
  }
  *pooled = false;
  return calloc(1, sizeof(BlockState));
}

static void SnapshotRelease(BlockState *s, bool pooled) {
  if (pooled) {
    snapshotPoolDepth--;
    return;
  }
  free(s->slots);
  free(s->kv);
  free(s->fluids);
  free(s->energy);
  free(s);
}

bool MachineInteractDefault(struct World *w, int x, int y, int z,
                            struct GameState *game) {
  const MachineDef *m =
      Block_GetMachineDef((BlockId)World_GetBlock(w, x, y, z));
  if (m == NULL)
    return false;
  if (m->multiblock &&
      !Multiblock_TickValidateSet(w, x, y, z, m->multiblock, NULL))
    return false;
  return Gui_OpenMachine(game, w, x, y, z, m);
}

bool Machine_Edit(struct World *w, int x, int y, int z, const MachineDef *m,
                  void (*fn)(MachineContext *ctx, void *ud), void *ud) {
  if (!w || !m || !fn)
    return false;
  if (y < WORLD_HEIGHT_BASE || y >= WORLD_HEIGHT_BASE + WORLD_HEIGHT)
    return false;

  bool pooled = false;
  BlockState *snapshot = SnapshotAcquire(&pooled);
  if (snapshot == NULL)
    return false;
  BlockId blockBefore = BLOCK_AIR;

  WORLD_LOCK(w);
  Chunk *c = ChunkMap_Find(w, ChunkCoord(x), ChunkCoord(z));
  BlockState *live = NULL;
  if (c != NULL && c->state != CHUNK_QUEUED && c->states != NULL) {
    int lx = LocalCoord(x), ly = y - WORLD_HEIGHT_BASE, lz = LocalCoord(z);
    live = c->states[BlockStateIndex(lx, ly, lz)];
    blockBefore = c->blocks[lx][ly][lz];
  }
  if (live == NULL) {
    BlockId detachedId = BLOCK_AIR;
    live = World_FindDetachedStateLocked(w, x, y, z, &detachedId);
    if (live != NULL)
      blockBefore = detachedId;
  }
  bool ok = live != NULL && BlockState_CopyInto(snapshot, live);
  uint64_t baseVersion = ok ? live->version : 0;
  if (ok)
    snapshot->version = baseVersion;
  WORLD_UNLOCK(w);
  if (!ok) {
    SnapshotRelease(snapshot, pooled);
    return false;
  }

  if (!BlockState_EnsureSlots(snapshot, m->slotCount)) {
    SnapshotRelease(snapshot, pooled);
    return false;
  }
  MachineContext ctx = {w, x, y, z, snapshot, m};
  fn(&ctx, ud);

  WORLD_LOCK(w);
  c = ChunkMap_Find(w, ChunkCoord(x), ChunkCoord(z));
  bool wrote = false;
  if (c != NULL && c->state != CHUNK_QUEUED && c->states != NULL) {
    int lx = LocalCoord(x), ly = y - WORLD_HEIGHT_BASE, lz = LocalCoord(z);
    if (c->blocks[lx][ly][lz] == blockBefore) {
      BlockState *st = c->states[BlockStateIndex(lx, ly, lz)];
      if (st != NULL && st->version == baseVersion) {
        BlockState_CopyInto(st, snapshot);
        st->version = baseVersion + 1;
        wrote = true;
      }
    }
  }
  if (!wrote) {
    BlockId detachedId = BLOCK_AIR;
    BlockState *dst = World_FindDetachedStateLocked(w, x, y, z, &detachedId);
    if (dst != NULL && detachedId == blockBefore &&
        dst->version == baseVersion) {
      BlockState_CopyInto(dst, snapshot);
      dst->version = baseVersion + 1;
    }
  }
  WORLD_UNLOCK(w);
  SnapshotRelease(snapshot, pooled);
  return true;
}

const char *Machine_StatusName(int status) {
  switch (status) {
  case MACHINE_STATUS_RUNNING:
    return "Running";
  case MACHINE_STATUS_NO_RECIPE:
    return "No recipe";
  case MACHINE_STATUS_NO_POWER:
    return "No power";
  case MACHINE_STATUS_NO_FUEL:
    return "No fuel";
  case MACHINE_STATUS_OUTPUT_FULL:
    return "Output full";
  default:
    return NULL;
  }
}

const char *Machine_StatusColor(int status) {
  switch (status) {
  case MACHINE_STATUS_RUNNING:
    return "55FF55";
  case MACHINE_STATUS_OUTPUT_FULL:
    return "FFA500";
  case MACHINE_STATUS_NO_RECIPE:
  case MACHINE_STATUS_NO_POWER:
  case MACHINE_STATUS_NO_FUEL:
    return "FF5555";
  default:
    return NULL;
  }
}

static void MachineSetStatus(MachineContext *ctx, int status) {
  if (ctx != NULL && ctx->state != NULL)
    BlockState_SetInt(ctx->state, MACHINE_STATUS_KEY, status);
}

U128 Machine_GenerateEu(MachineContext *ctx, int storage, U128 baseEu) {
  if (ctx == NULL || ctx->state == NULL || baseEu == 0)
    return 0;
  bool multiblock = ctx->def != NULL && ctx->def->multiblock != NULL;
  BlockEnergyStorage *e = NULL;
  U128 space = 0;
  if (multiblock) {
    space =
        Multiblock_EnergySpace(ctx->world, ctx->x, ctx->y, ctx->z, ctx->state);
  } else {
    e = MachineCtx_Energy(ctx, storage);
    if (e == NULL || e->capacity == 0)
      return 0;
    space = e->capacity > e->amount ? e->capacity - e->amount : 0;
  }
  if (space == 0)
    return 0;
  U128 euMilli = baseEu > U128_MAX / PROVIDENCE_MULT_SCALE
                     ? U128_MAX
                     : baseEu * PROVIDENCE_MULT_SCALE;
  const ProvidenceTier *prov = Providence_Get(Machine_Providence(ctx));
  if (prov != NULL && prov->euMult > 0 &&
      baseEu <=
          U128_MAX / ((U128)PROVIDENCE_MULT_SCALE * PROVIDENCE_MULT_SCALE))
    euMilli = baseEu * PROVIDENCE_MULT_SCALE * PROVIDENCE_MULT_SCALE /
              (U128)prov->euMult;
  int32_t carry = BlockState_GetInt(ctx->state, MACHINE_PROV_GEN_CARRY_KEY, 0);
  if (carry < 0 || carry >= (int32_t)PROVIDENCE_MULT_SCALE)
    carry = 0;
  U128 total = euMilli + (U128)carry;
  U128 gen = total / PROVIDENCE_MULT_SCALE;
  if (gen > space)
    gen = space;
  else
    BlockState_SetInt(ctx->state, MACHINE_PROV_GEN_CARRY_KEY,
                      (int32_t)(uint64_t)(total % PROVIDENCE_MULT_SCALE));
  if (multiblock)
    gen = Multiblock_AddEnergy(ctx->world, ctx->x, ctx->y, ctx->z, ctx->state,
                               gen);
  else
    e->amount += gen;
  if (gen > 0) {
    Stats_RecordEuProduced(U128_ToU64(gen));
    StatsNoteMachine(ctx, STATS_KIND_EU, STATS_EU_ID, false);
  }
  return gen;
}

static uint64_t Machine_BurnLoad(MachineContext *ctx) {
  uint64_t lo =
      (uint32_t)BlockState_GetInt(ctx->state, MACHINE_BURN_EU_LO_KEY, 0);
  uint64_t hi =
      (uint32_t)BlockState_GetInt(ctx->state, MACHINE_BURN_EU_HI_KEY, 0);
  return (hi << 32) | lo;
}

static void Machine_BurnStore(MachineContext *ctx, uint64_t burn) {
  BlockState_SetInt(ctx->state, MACHINE_BURN_EU_LO_KEY,
                    (int32_t)(uint32_t)burn);
  BlockState_SetInt(ctx->state, MACHINE_BURN_EU_HI_KEY,
                    (int32_t)(uint32_t)(burn >> 32));
}

U128 Machine_ParallelScaleEu(const MachineContext *ctx, U128 euPerTick) {
  int parallel = Machine_Parallel(ctx);
  if (parallel < 1)
    parallel = 1;
  return U128_Mul(euPerTick, U128_FromU64((uint64_t)parallel));
}

U128 Machine_BurnFluidEu(MachineContext *ctx, int tank, U128 euPerTick) {
  if (ctx == NULL || ctx->state == NULL || euPerTick == 0)
    return 0;
  bool multiblock = ctx->def != NULL && ctx->def->multiblock != NULL;
  if (tank < 0 || (!multiblock && tank >= ctx->state->fluidCount))
    return 0;
  if (euPerTick > U128_FromU64(UINT32_MAX))
    return 0;
  if (ctx->def != NULL && ctx->def->multiblock != NULL) {
    if (Multiblock_EnergySpace(ctx->world, ctx->x, ctx->y, ctx->z, ctx->state) <
        euPerTick)
      return 0;
  } else {
    BlockEnergyStorage *e = MachineCtx_Energy(ctx, 0);
    if (e == NULL || e->capacity <= e->amount ||
        e->capacity - e->amount < euPerTick)
      return 0;
  }
  uint64_t need = U128_ToU64(euPerTick) * 1000ull;
  uint64_t burn = Machine_BurnLoad(ctx);
  BlockFluidTank *t = NULL;
  if (multiblock) {
    BlockFluidTank *refs[64];
    int n = MachineHatchFluids(ctx, BUS_FLUID_INPUT, refs, 64);
    if (tank < n && refs[tank]->amount > 0)
      t = refs[tank];
    for (int i = 0; i < n && t == NULL; i++)
      if (refs[i]->amount > 0)
        t = refs[i];
  } else if (tank >= 0 && tank < ctx->state->fluidCount) {
    t = &ctx->state->fluids[tank];
  }
  if (t == NULL)
    return 0;
  if (burn < need) {
    if (t->amount == 0 || t->id == FLUID_NONE)
      return 0;
    Fluid *fl = Fluid_Get(t->id);
    uint32_t fuel = fl != NULL ? fl->fuelValue : 0;
    if (fuel == 0)
      return 0;
    uint64_t deficit = need - burn;
    uint64_t mB = (deficit + (uint64_t)fuel - 1ull) / (uint64_t)fuel;
    if (mB > t->amount)
      return 0;
    FluidId burnedFluid = t->id;
    t->amount -= (uint32_t)mB;
    Stats_RecordFluidConsumed((uint16_t)burnedFluid, mB);
    StatsNoteMachine(ctx, STATS_KIND_FLUID, (uint16_t)burnedFluid, true);
    if (t->amount == 0)
      t->id = FLUID_NONE;
    burn += mB * (uint64_t)fuel;
  }
  U128 gen = Machine_GenerateEu(ctx, 0, euPerTick);
  if (gen == 0)
    return 0;
  burn -= need;
  Machine_BurnStore(ctx, burn);
  return gen;
}

static uint32_t Machine_RngNext(MachineContext *ctx) {
  uint32_t s = (uint32_t)BlockState_GetInt(ctx->state, MACHINE_RNG_KEY, 0);
  if (s == 0)
    s = ((uint32_t)ctx->x * 73856093u) ^ ((uint32_t)ctx->y * 19349663u) ^
        ((uint32_t)ctx->z * 83492791u);
  s ^= s << 13;
  s ^= s >> 17;
  s ^= s << 5;
  BlockState_SetInt(ctx->state, MACHINE_RNG_KEY, (int32_t)s);
  return s;
}

static bool Machine_RollChance(MachineContext *ctx, uint8_t chance) {
  if (chance >= 100)
    return true;
  if (chance == 0)
    return false;
  return (Machine_RngNext(ctx) % 100u) < (uint32_t)chance;
}

static uint64_t Machine_ScaleAmount(uint64_t base, uint32_t multMilli,
                                    int32_t carryIn, int32_t *carryOut) {
  if (multMilli == PROVIDENCE_MULT_SCALE) {
    if (carryOut != NULL)
      *carryOut = carryIn;
    return base;
  }
  if (base > (UINT64_MAX - (uint64_t)carryIn) / multMilli)
    return base;
  uint64_t total = base * multMilli + (uint64_t)carryIn;
  if (carryOut != NULL)
    *carryOut = (int32_t)(total % PROVIDENCE_MULT_SCALE);
  return total / PROVIDENCE_MULT_SCALE;
}

uint64_t Machine_ApplyProvidence(MachineContext *ctx, uint64_t amount,
                                 MachineProvidenceMult mult) {
  if (ctx == NULL)
    return amount;
  const ProvidenceTier *prov = Providence_Get(Machine_Providence(ctx));
  if (prov == NULL)
    return amount;
  uint32_t m = PROVIDENCE_MULT_SCALE;
  const char *carryKey = NULL;
  switch (mult) {
  case MACHINE_PROV_EU:
    m = prov->euMult;
    break;
  case MACHINE_PROV_INPUT:
    m = prov->inputMult;
    carryKey = MACHINE_PROV_IN_CARRY_KEY;
    break;
  case MACHINE_PROV_OUTPUT:
    m = prov->outputMult;
    carryKey = MACHINE_PROV_OUT_CARRY_KEY;
    break;
  case MACHINE_PROV_TIME:
    m = prov->timeMult;
    break;
  }
  if (m == 0)
    return amount;
  int32_t carry = 0;
  if (carryKey != NULL && ctx->state != NULL) {
    carry = BlockState_GetInt(ctx->state, carryKey, 0);
    if (carry < 0 || carry >= (int32_t)PROVIDENCE_MULT_SCALE)
      carry = 0;
  }
  int32_t carryOut = 0;
  uint64_t scaled = Machine_ScaleAmount(amount, m, carry, &carryOut);
  if (carryKey != NULL && ctx->state != NULL)
    BlockState_SetInt(ctx->state, carryKey, carryOut);
  return scaled;
}

static uint32_t Machine_ProvidenceTime(MachineContext *ctx, uint32_t time) {
  const ProvidenceTier *prov = Providence_Get(Machine_Providence(ctx));
  if (prov == NULL || prov->timeMult == PROVIDENCE_MULT_SCALE)
    return time;
  uint64_t scaled = Machine_ScaleAmount(time, prov->timeMult, 0, NULL);
  if (scaled == 0)
    scaled = 1;
  if (scaled > UINT32_MAX)
    scaled = UINT32_MAX;
  return (uint32_t)scaled;
}

static uint32_t Machine_OcMinTicks(MachineContext *ctx, uint32_t baseTime,
                                   int steps) {
  if (Machine_PerfectOverclock(ctx))
    return VoltageTier_PerfectOcMinTicks(baseTime, steps);
  return VoltageTier_OcMinTicks(baseTime, steps);
}

static uint64_t MachineEuPerTickForSteps(MachineContext *ctx, const Recipe *r,
                                         int steps) {
  if (ctx == NULL || r == NULL || steps < 0)
    return 0;
  uint64_t euPerTick64 =
      VoltageTier_OcEuPerTick((VoltageTier)r->voltageFloor, steps);
  if (euPerTick64 == 0)
    euPerTick64 = r->euPerTick;
  const ProvidenceTier *prov = Providence_Get(Machine_Providence(ctx));
  if (prov != NULL && prov->euMult != PROVIDENCE_MULT_SCALE) {
    uint64_t scaled = Machine_ScaleAmount(euPerTick64, prov->euMult, 0, NULL);
    euPerTick64 = scaled > 0 ? scaled : 1;
  }
  return euPerTick64;
}

U128 Machine_RecipeEuPerTick(MachineContext *ctx, const Recipe *r,
                             int parallel) {
  if (ctx == NULL || r == NULL)
    return 0;
  int steps = VoltageTier_OverclockSteps(Machine_EffectiveTier(ctx),
                                         (VoltageTier)r->voltageFloor);
  if (ctx->state != NULL) {
    int locked = BlockState_GetInt(ctx->state, MACHINE_OC_STEPS_KEY, -1);
    if (locked >= 0)
      steps = locked;
  }
  uint64_t euPerTick64 = MachineEuPerTickForSteps(ctx, r, steps);
  if (parallel < 1)
    parallel = 1;
  return U128_Mul(U128_FromU64(euPerTick64), U128_FromU64((uint64_t)parallel));
}

static uint64_t Machine_SatMulU64(uint64_t a, uint64_t b) {
  if (a == 0 || b == 0)
    return 0;
  return a > UINT64_MAX / b ? UINT64_MAX : a * b;
}

static bool Machine_IngredientMatchesStack(const Ingredient *ing, ItemId id) {
  if (id == ITEM_NONE)
    return false;
  if (ing->kind == INGREDIENT_ITEM)
    return id == ing->item;
  if (ing->kind == INGREDIENT_TAG)
    for (int t = 0; t < ing->tagCount; t++)
      if (Item_HasTag(id, ing->tags[t]))
        return true;
  return false;
}

static int Machine_MaxCopies(const Recipe *r, const ItemStack *inputs,
                             int inputCount, const FluidStack *fluids,
                             int fluidCount, int cap) {
  if (r == NULL || cap < 1)
    return 0;
  ItemStack items[inputCount > 0 ? inputCount : 1];
  for (int i = 0; i < inputCount; i++)
    items[i] = inputs[i];
  uint64_t fluidAmounts[fluidCount > 0 ? fluidCount : 1];
  for (int i = 0; i < fluidCount; i++)
    fluidAmounts[i] = fluids[i].amount;

  int copies = cap;
  for (int i = 0; i < r->inputCount; i++) {
    const Ingredient *ing = &r->inputs[i];
    if (ing->amount == 0)
      continue;
    if (r->inputNonconsumable != NULL && r->inputNonconsumable[i])
      continue;
    U128 available = 0;
    if (ing->kind == INGREDIENT_FLUID) {
      for (int t = 0; t < fluidCount; t++)
        if (fluids[t].id == ing->fluid)
          available = U128_Add(available, U128_FromU64(fluidAmounts[t]));
    } else {
      for (int s = 0; s < inputCount; s++)
        if (Machine_IngredientMatchesStack(ing, items[s].id))
          available = U128_Add(available, items[s].count);
    }
    U128 possible = available / U128_FromU64(ing->amount);
    int possibleCount = U128_ToInt(possible);
    if (possibleCount < copies)
      copies = possibleCount;
    if (copies <= 0)
      return 0;
    U128 need =
        U128_Mul(U128_FromU64(ing->amount), U128_FromU64((uint64_t)copies));
    if (ing->kind == INGREDIENT_FLUID) {
      for (int t = 0; t < fluidCount && need > 0; t++) {
        if (fluids[t].id != ing->fluid)
          continue;
        U128 take = U128_Min(U128_FromU64(fluidAmounts[t]), need);
        fluidAmounts[t] -= U128_ToU64(take);
        need -= take;
      }
    } else {
      for (int s = 0; s < inputCount && need > 0; s++) {
        if (!Machine_IngredientMatchesStack(ing, items[s].id))
          continue;
        U128 take = U128_Min(items[s].count, need);
        items[s].count -= take;
        need -= take;
      }
    }
  }
  return copies;
}

static void Machine_ScaleRecipe(const Recipe *r, int copies, Recipe *out,
                                Ingredient *inputBuf, Ingredient *outputBuf) {
  *out = *r;
  for (int i = 0; i < r->inputCount; i++) {
    inputBuf[i] = r->inputs[i];
    inputBuf[i].amount =
        Machine_SatMulU64(inputBuf[i].amount, (uint64_t)copies);
  }
  for (int i = 0; i < r->outputCount; i++) {
    outputBuf[i] = r->outputs[i];
    outputBuf[i].amount =
        Machine_SatMulU64(outputBuf[i].amount, (uint64_t)copies);
  }
  out->inputs = inputBuf;
  out->outputs = outputBuf;
}

#define MACHINE_PROD_SLOTS_MAX 16

static void MachineProdKey(char *buf, size_t cap, const char *base, int slot) {
  snprintf(buf, cap, "%s%d", base, slot);
}

static int MachineOutputSlots(const MachineDef *m, int *out, int max) {
  int n = 0;
  for (int i = 0; i < m->slotCount && n < max; i++)
    if (m->slots[i].role == MACHINE_SLOT_OUTPUT)
      out[n++] = i;
  return n;
}

void Machine_ResetTrackedProduction(World *world, int x, int y, int z) {
  BlockState *st = World_GetBlockState(world, x, y, z);
  if (st == NULL)
    return;
  world->trackPredictTime = 0;
  char key[BLOCK_KV_KEY_MAX];
  for (int i = 0; i < MACHINE_PROD_SLOTS_MAX; i++) {
    MachineProdKey(key, sizeof(key), MACHINE_PROD_LAST_KEY, i);
    if (BlockState_GetInt(st, key, -1) < 0)
      BlockState_SetInt(st, key, (int32_t)world->tickTime);
  }
}

static void MachinePredictProduction(MachineContext *ctx, const MachineDef *m,
                                     const int *outSlots, int outN) {
  if (ctx == NULL || ctx->state == NULL || ctx->world == NULL || m == NULL ||
      m->tickFn == NULL || outN <= 0 || m->multiblock != NULL)
    return;
  BlockState *st = ctx->state;
  char key[BLOCK_KV_KEY_MAX];
  for (int k = 0; k < outN; k++) {
    MachineProdKey(key, sizeof(key), MACHINE_PROD_ID_KEY, k);
    if (BlockState_GetItem(st, key, ITEM_NONE) != ITEM_NONE)
      return;
  }
  if (ctx->world->trackPredictTime != 0 &&
      ctx->world->tickTime - ctx->world->trackPredictTime < 100)
    return;
  ctx->world->trackPredictTime = ctx->world->tickTime;
  BlockState *clone = calloc(1, sizeof(BlockState));
  if (clone == NULL)
    return;
  if (!BlockState_CopyInto(clone, st)) {
    BlockStateFree(clone);
    return;
  }
  MachineContext pctx = *ctx;
  pctx.state = clone;
  int tickIv = 1;
  {
    BlockType *bt = Block_GetType(
        (BlockId)World_GetBlock(ctx->world, ctx->x, ctx->y, ctx->z));
    if (bt != NULL && bt->tickInterval > 1)
      tickIv = (int)bt->tickInterval;
  }
  uint32_t cap = m->defaultTime > 0 ? m->defaultTime : (uint32_t)TICK_HZ;
  if (cap > 2000)
    cap = 2000;
  ItemStack prev[MACHINE_PROD_SLOTS_MAX];
  for (int k = 0; k < outN; k++)
    prev[k] = outSlots[k] < clone->slotCount ? clone->slots[outSlots[k]]
                                             : (ItemStack){0};
  for (uint32_t i = 0; i < cap; i++) {
    m->tickFn(&pctx);
    bool produced = false;
    for (int k = 0; k < outN; k++) {
      ItemStack cur = outSlots[k] < clone->slotCount ? clone->slots[outSlots[k]]
                                                     : (ItemStack){0};
      U128 delta = 0;
      if (cur.id == prev[k].id) {
        if (cur.count > prev[k].count)
          delta = cur.count - prev[k].count;
      } else if (cur.count > 0) {
        delta = cur.count;
      }
      if (delta > 0 && cur.id != ITEM_NONE) {
        int32_t fullTime = BlockState_GetInt(clone, MACHINE_FULL_TIME_KEY, 0);
        int32_t cycleTicks =
            fullTime > 0 ? fullTime * tickIv : (int32_t)(i + 1);
        MachineProdKey(key, sizeof(key), MACHINE_PROD_ID_KEY, k);
        BlockState_SetItem(st, key, cur.id);
        MachineProdKey(key, sizeof(key), MACHINE_PROD_COUNT_KEY, k);
        BlockState_SetInt(st, key, U128_ToInt(delta));
        MachineProdKey(key, sizeof(key), MACHINE_PROD_INT_KEY, k);
        BlockState_SetInt(st, key, cycleTicks > 0 ? cycleTicks : 1);
        MachineProdKey(key, sizeof(key), MACHINE_PROD_LAST_KEY, k);
        BlockState_SetInt(st, key, (int32_t)ctx->world->tickTime);
        produced = true;
      }
      prev[k] = cur;
    }
    if (produced)
      break;
  }
  BlockStateFree(clone);
}

void Machine_RunTrackedTick(MachineContext *ctx, const MachineDef *m) {
  if (ctx == NULL || m == NULL || m->tickFn == NULL)
    return;
  World *world = ctx->world;
  bool track = world != NULL && world->trackActive && world->trackX == ctx->x &&
               world->trackY == ctx->y && world->trackZ == ctx->z;
  if (!track) {
    m->tickFn(ctx);
    return;
  }
  int outSlots[MACHINE_PROD_SLOTS_MAX];
  int outN = MachineOutputSlots(m, outSlots, MACHINE_PROD_SLOTS_MAX);
  MachinePredictProduction(ctx, m, outSlots, outN);
  ItemStack before[MACHINE_PROD_SLOTS_MAX];
  memset(before, 0, sizeof(before));
  BlockState *st = ctx->state;
  for (int k = 0; k < outN; k++)
    if (st != NULL && outSlots[k] < st->slotCount)
      before[k] = st->slots[outSlots[k]];
  m->tickFn(ctx);
  if (st == NULL)
    return;
  char key[BLOCK_KV_KEY_MAX];
  for (int k = 0; k < outN; k++) {
    int idx = outSlots[k];
    ItemStack after = {0};
    if (idx < st->slotCount)
      after = st->slots[idx];
    U128 delta = 0;
    if (after.id == before[k].id) {
      if (after.count > before[k].count)
        delta = after.count - before[k].count;
    } else if (after.count > 0) {
      delta = after.count;
    }
    MachineProdKey(key, sizeof(key), MACHINE_PROD_ID_KEY, k);
    ItemId storedId = BlockState_GetItem(st, key, ITEM_NONE);
    if (after.id == ITEM_NONE && storedId == ITEM_NONE && delta == 0)
      continue;
    MachineProdKey(key, sizeof(key), MACHINE_PROD_LAST_KEY, k);
    int32_t last = BlockState_GetInt(st, key, (int32_t)world->tickTime);
    if (after.id != ITEM_NONE && after.id != storedId) {
      if (storedId != ITEM_NONE) {
        last = (int32_t)world->tickTime;
        MachineProdKey(key, sizeof(key), MACHINE_PROD_INT_KEY, k);
        BlockState_Clear(st, key);
      }
      storedId = after.id;
    }
    if (delta > 0) {
      int32_t elapsed = (int32_t)world->tickTime - last;
      int32_t fullTime = BlockState_GetInt(st, MACHINE_FULL_TIME_KEY, 0);
      int32_t tickIv = 1;
      {
        BlockType *bt = Block_GetType(
            (BlockId)World_GetBlock(world, ctx->x, ctx->y, ctx->z));
        if (bt != NULL && bt->tickInterval > 1)
          tickIv = (int32_t)bt->tickInterval;
      }
      if (fullTime > 0)
        elapsed = fullTime * tickIv;
      MachineProdKey(key, sizeof(key), MACHINE_PROD_ID_KEY, k);
      BlockState_SetItem(st, key, storedId);
      MachineProdKey(key, sizeof(key), MACHINE_PROD_COUNT_KEY, k);
      BlockState_SetInt(st, key, U128_ToInt(delta));
      MachineProdKey(key, sizeof(key), MACHINE_PROD_INT_KEY, k);
      BlockState_SetInt(st, key, elapsed > 0 ? elapsed : 1);
      MachineProdKey(key, sizeof(key), MACHINE_PROD_LAST_KEY, k);
      BlockState_SetInt(st, key, (int32_t)world->tickTime);
    }
  }
}

int Machine_GetOutputRates(MachineContext *ctx, MachineOutputRate *out,
                           int max) {
  if (ctx == NULL || ctx->state == NULL || ctx->def == NULL || out == NULL ||
      max <= 0)
    return 0;
  const Recipe *r = NULL;
  if (ctx->state->recipeCacheValid && ctx->state->recipeCache >= 0)
    r = Recipes_Get(ctx->state->recipeCache);
  if (r == NULL) {
    double tickHz = ctx->world != NULL && ctx->world->tickHz > 0.0f
                        ? (double)ctx->world->tickHz
                        : (double)TICK_HZ;
    int outSlots[MACHINE_PROD_SLOTS_MAX];
    int outN = MachineOutputSlots(ctx->def, outSlots, MACHINE_PROD_SLOTS_MAX);
    int n = 0;
    char key[BLOCK_KV_KEY_MAX];
    for (int k = 0; k < outN && n < max; k++) {
      MachineProdKey(key, sizeof(key), MACHINE_PROD_ID_KEY, k);
      ItemId prodId = BlockState_GetItem(ctx->state, key, ITEM_NONE);
      MachineProdKey(key, sizeof(key), MACHINE_PROD_COUNT_KEY, k);
      int prodCount = BlockState_GetInt(ctx->state, key, 0);
      MachineProdKey(key, sizeof(key), MACHINE_PROD_INT_KEY, k);
      int prodTicks = BlockState_GetInt(ctx->state, key, 0);
      if (prodId == ITEM_NONE || prodCount <= 0 || prodTicks <= 0)
        continue;
      out[n].kind = 0;
      out[n].id = (uint16_t)prodId;
      out[n].perSecondMilli =
          (uint32_t)((double)prodCount * tickHz * 1000.0 / (double)prodTicks);
      out[n].chance = 100;
      n++;
    }
    return n;
  }
  uint32_t baseTime = r->time > 0 ? r->time : ctx->def->defaultTime;
  if (baseTime == 0)
    baseTime = 1;
  uint32_t fullTime = baseTime;
  if (r->energyType == RECIPE_ENERGY_EU) {
    int steps = VoltageTier_OverclockSteps(Machine_EffectiveTier(ctx),
                                           (VoltageTier)r->voltageFloor);
    fullTime = Machine_OcMinTicks(ctx, baseTime, steps);
  }
  fullTime = Machine_ProvidenceTime(ctx, fullTime);
  if (fullTime == 0)
    fullTime = 1;
  const ProvidenceTier *prov = Providence_Get(Machine_Providence(ctx));
  uint32_t outMult = prov != NULL ? prov->outputMult : PROVIDENCE_MULT_SCALE;
  double tickHz = ctx->world != NULL && ctx->world->tickHz > 0.0f
                      ? (double)ctx->world->tickHz
                      : (double)TICK_HZ;
  int n = 0;
  for (int i = 0; i < r->outputCount && n < max; i++) {
    const Ingredient *ing = &r->outputs[i];
    if (ing->amount == 0)
      continue;
    uint64_t scaled = Machine_ScaleAmount(ing->amount, outMult, 0, NULL);
    if (scaled == 0)
      scaled = 1;
    int id = 0;
    if (ing->kind == INGREDIENT_FLUID)
      id = (int)ing->fluid;
    else {
      ItemStack stk = {0};
      if (!Ingredient_ToStack(ing, &stk) || stk.id == ITEM_NONE)
        continue;
      id = (int)stk.id;
    }
    out[n].kind = ing->kind;
    out[n].id = (uint16_t)id;
    out[n].perSecondMilli =
        (uint32_t)((double)scaled * tickHz / (double)fullTime * 1000.0);
    out[n].chance = r->outputChance != NULL ? r->outputChance[i] : 100;
    n++;
  }
  return n;
}

static bool Machine_OutputPassSlots(MachineContext *ctx, const Recipe *r,
                                    ItemStack *const *outputSlots, int outN,
                                    BlockFluidTank **outTanks, int outTankN,
                                    bool chanced, bool commit, uint32_t outMult,
                                    int32_t carryIn, int32_t *carryOut) {
  ItemStack itemTmp[outN > 0 ? outN : 1];
  BlockFluidTank fluidTmp[outTankN > 0 ? outTankN : 1];
  for (int i = 0; i < outN; i++) {
    ItemStack *s = outputSlots[i];
    if (s == NULL)
      return false;
    itemTmp[i] = *s;
  }
  for (int i = 0; i < outTankN; i++)
    fluidTmp[i] = *outTanks[i];

  for (int o = 0; o < r->outputCount; o++) {
    const Ingredient *ing = &r->outputs[o];
    if (ing->amount == 0)
      continue;
    bool isChanced = r->outputChance[o] < 100;
    if (isChanced != chanced)
      continue;
    if (isChanced && !Machine_RollChance(ctx, r->outputChance[o]))
      continue;
    uint64_t amount =
        Machine_ScaleAmount(ing->amount, outMult, carryIn,
                            isChanced || carryOut == NULL ? NULL : carryOut);
    if (amount == 0)
      continue;
    bool placed = false;
    if (ing->kind == INGREDIENT_FLUID) {
      int chosen = -1;
      for (int t = 0; t < outTankN && chosen < 0; t++)
        if (fluidTmp[t].amount > 0 && fluidTmp[t].id == ing->fluid)
          chosen = t;
      for (int t = 0; t < outTankN && chosen < 0; t++)
        if (fluidTmp[t].amount == 0 && fluidTmp[t].capacity >= amount)
          chosen = t;
      if (chosen >= 0) {
        BlockFluidTank *tank = &fluidTmp[chosen];
        uint64_t space =
            tank->capacity > tank->amount ? tank->capacity - tank->amount : 0;
        if (space >= amount) {
          tank->id = ing->fluid;
          tank->amount += (uint32_t)amount;
          placed = true;
        }
      }
    } else {
      ItemStack out = {ing->item, amount, {0, 0}};
      for (int i = 0; i < outN && !placed; i++) {
        if (ItemStack_CanMerge(&itemTmp[i], out.id, out.count)) {
          ItemStack_Merge(&itemTmp[i], out.id, out.count);
          placed = true;
        }
      }
    }
    if (!placed && !isChanced)
      return false;
    if (placed && commit) {
      if (ing->kind == INGREDIENT_FLUID) {
        Stats_RecordFluidProduced(ing->fluid, amount);
        StatsNoteMachine(ctx, STATS_KIND_FLUID, ing->fluid, false);
      } else {
        Stats_RecordItemProduced(ing->item, amount);
        StatsNoteMachine(ctx, STATS_KIND_ITEM, ing->item, false);
      }
    }
  }

  if (commit) {
    for (int i = 0; i < outN; i++)
      *outputSlots[i] = itemTmp[i];
    for (int i = 0; i < outTankN; i++)
      *outTanks[i] = fluidTmp[i];
  }
  return true;
}

static int32_t Machine_LoadCarry(MachineContext *ctx, const char *key) {
  int32_t carry = BlockState_GetInt(ctx->state, key, 0);
  return (carry < 0 || carry >= (int32_t)PROVIDENCE_MULT_SCALE) ? 0 : carry;
}

static bool Machine_FinishRecipe(MachineContext *ctx, const Recipe *r,
                                 ItemStack *const *inputSlots, int inN,
                                 const int *nonConsumableSlots, int ncN,
                                 ItemStack *const *outputSlots, int outN,
                                 BlockFluidTank **inTanks, int inTankN,
                                 BlockFluidTank **outTanks, int outTankN,
                                 ItemStack *fuel, const char *fuelTag) {
  const ProvidenceTier *prov = Providence_Get(Machine_Providence(ctx));
  uint32_t inMult = prov ? prov->inputMult : PROVIDENCE_MULT_SCALE;
  uint32_t outMult = prov ? prov->outputMult : PROVIDENCE_MULT_SCALE;

  int32_t outCarry = Machine_LoadCarry(ctx, MACHINE_PROV_OUT_CARRY_KEY);
  if (!Machine_OutputPassSlots(ctx, r, outputSlots, outN, outTanks, outTankN,
                               false, false, outMult, outCarry, NULL))
    return false;
  int32_t newOutCarry = outCarry;
  Machine_OutputPassSlots(ctx, r, outputSlots, outN, outTanks, outTankN, false,
                          true, outMult, outCarry, &newOutCarry);
  Machine_OutputPassSlots(ctx, r, outputSlots, outN, outTanks, outTankN, true,
                          true, outMult, outCarry, NULL);
  BlockState_SetInt(ctx->state, MACHINE_PROV_OUT_CARRY_KEY, newOutCarry);

  int32_t inCarry = Machine_LoadCarry(ctx, MACHINE_PROV_IN_CARRY_KEY);
  ItemStack items[inN > 0 ? inN : 1];
  for (int i = 0; i < inN; i++)
    items[i] = inputSlots[i] ? *inputSlots[i] : (ItemStack){0};
  Recipes_ConsumeProvidence(r, items, inN, inMult, &inCarry);
  for (int i = 0; i < inN; i++) {
    ItemStack *slot = inputSlots[i];
    if (slot == NULL)
      continue;
    if (slot->id != ITEM_NONE && items[i].count < slot->count) {
      U128 used = slot->count - items[i].count;
      Stats_RecordItemConsumed(slot->id, U128_ToU64(used));
      StatsNoteMachine(ctx, STATS_KIND_ITEM, slot->id, true);
    }
    *slot = items[i];
  }
  for (int i = 0; i < ncN; i++) {
    ItemStack *tool = MachineCtx_Slot(ctx, nonConsumableSlots[i]);
    if (tool != NULL && tool->count > 0)
      ItemStack_Wear(tool);
  }

  for (int j = 0; j < r->inputCount; j++) {
    const Ingredient *ing = &r->inputs[j];
    if (ing->kind != INGREDIENT_FLUID || ing->amount == 0)
      continue;
    uint64_t need = Machine_ScaleAmount(ing->amount, inMult, inCarry, &inCarry);
    for (int t = 0; t < inTankN && need > 0; t++) {
      BlockFluidTank *tank = inTanks[t];
      if (tank->id != ing->fluid || tank->amount == 0)
        continue;
      uint32_t take = tank->amount < need ? tank->amount : (uint32_t)need;
      tank->amount -= take;
      if (take > 0) {
        Stats_RecordFluidConsumed(ing->fluid, take);
        StatsNoteMachine(ctx, STATS_KIND_FLUID, ing->fluid, true);
      }
      if (tank->amount == 0)
        tank->id = FLUID_NONE;
      need -= take;
    }
  }

  BlockState_SetInt(ctx->state, MACHINE_PROV_IN_CARRY_KEY, inCarry);

  if (fuel && fuelTag != NULL) {
    if (--fuel->count == 0)
      ItemStack_Clear(fuel);
  }
  ctx->state->progress = 0;
  BlockState_SetInt(ctx->state, MACHINE_PARALLEL_KEY, 0);
  BlockState_SetInt(ctx->state, MACHINE_OC_STEPS_KEY, -1);
  return true;
}

bool Machine_PayEu(MachineContext *ctx, U128 eu) {
  const MachineDef *m = ctx->def;
  if (m->multiblock != NULL) {
    U128 paid = Multiblock_PayEnergy(ctx->world, ctx->x, ctx->y, ctx->z,
                                     ctx->state, eu);
    if (paid < eu)
      return false;
    if (eu > 0) {
      Stats_RecordEuConsumed(U128_ToU64(eu));
      StatsNoteMachine(ctx, STATS_KIND_EU, STATS_EU_ID, true);
    }
    return true;
  }
  bool anyInput = false;
  for (int i = 0; i < m->energyStorageCount; i++)
    if (m->energyStorages[i].input) {
      anyInput = true;
      break;
    }
  U128 available = 0;
  for (int i = 0; i < m->energyStorageCount; i++) {
    if (anyInput && !m->energyStorages[i].input)
      continue;
    BlockEnergyStorage *es = MachineCtx_Energy(ctx, i);
    if (es != NULL)
      available += es->amount;
  }
  if (available < eu)
    return false;
  U128 remaining = eu;
  for (int i = 0; i < m->energyStorageCount && remaining > 0; i++) {
    if (anyInput && !m->energyStorages[i].input)
      continue;
    BlockEnergyStorage *es = MachineCtx_Energy(ctx, i);
    if (es == NULL)
      continue;
    U128 take = es->amount < remaining ? es->amount : remaining;
    es->amount -= take;
    remaining -= take;
  }
  if (eu > 0) {
    Stats_RecordEuConsumed(U128_ToU64(eu));
    StatsNoteMachine(ctx, STATS_KIND_EU, STATS_EU_ID, true);
  }
  return true;
}

bool Machine_TickCycle(MachineContext *ctx, uint32_t fallbackCycle,
                       bool useEu) {
  MachinePowerOpts power = {.useEu = useEu};
  return Machine_TickPowered(ctx, fallbackCycle, &power);
}

static bool Machine_BurnFuelTick(MachineContext *ctx, int fuelSlot,
                                 const char *fuelTag, const char *burnKey,
                                 uint32_t fallbackBurn) {
  if (burnKey == NULL)
    return false;
  int burnLeft = BlockState_GetInt(ctx->state, burnKey, 0);
  if (burnLeft <= 0) {
    ItemStack *fuel = MachineCtx_Slot(ctx, fuelSlot);
    if (fuel == NULL || ItemStack_IsEmpty(fuel) ||
        !Item_HasTag(fuel->id, fuelTag))
      return false;
    uint32_t fv = Item_Get(fuel->id)->fuelValue;
    if (--fuel->count == 0)
      ItemStack_Clear(fuel);
    burnLeft = (int)(fv > 0 ? fv : (fallbackBurn > 0 ? fallbackBurn : 200));
  }
  BlockState_SetInt(ctx->state, burnKey, burnLeft - 1);
  return true;
}

static bool Machine_CanAcceptEnergy(const MachineContext *ctx) {
  if (ctx == NULL || ctx->def == NULL)
    return false;
  const MachineDef *m = ctx->def;
  if (m->multiblock != NULL)
    return true;
  for (int i = 0; i < m->energyStorageCount; i++)
    if (m->energyStorages[i].input)
      return true;
  return false;
}

static U128 MachineInputEnergy(const MachineContext *ctx) {
  if (ctx == NULL || ctx->def == NULL)
    return 0;
  const MachineDef *m = ctx->def;
  if (m->multiblock != NULL)
    return Multiblock_EnergyAvailable(ctx->world, ctx->x, ctx->y, ctx->z,
                                      ctx->state);
  bool anyInput = false;
  for (int i = 0; i < m->energyStorageCount; i++)
    if (m->energyStorages[i].input) {
      anyInput = true;
      break;
    }
  U128 available = 0;
  for (int i = 0; i < m->energyStorageCount; i++) {
    if (anyInput && !m->energyStorages[i].input)
      continue;
    BlockEnergyStorage *es = MachineCtx_Energy((MachineContext *)ctx, i);
    if (es != NULL)
      available = U128_Add(available, es->amount);
  }
  return available;
}

static U128 MachineInputReceive(const MachineContext *ctx) {
  if (ctx == NULL || ctx->def == NULL)
    return 0;
  const MachineDef *m = ctx->def;
  if (m->multiblock != NULL)
    return Multiblock_EnergyReceive(ctx->world, ctx->x, ctx->y, ctx->z,
                                    ctx->state);
  bool anyInput = false;
  for (int i = 0; i < m->energyStorageCount; i++)
    if (m->energyStorages[i].input) {
      anyInput = true;
      break;
    }
  U128 receive = 0;
  for (int i = 0; i < m->energyStorageCount; i++) {
    if (anyInput && !m->energyStorages[i].input)
      continue;
    BlockEnergyStorage *es = MachineCtx_Energy((MachineContext *)ctx, i);
    if (es != NULL)
      receive = U128_Add(receive, es->maxReceive);
  }
  return receive;
}

bool Machine_TickPowered(MachineContext *ctx, uint32_t fallbackCycle,
                         const MachinePowerOpts *power) {
  int steps = 0;
  if (power != NULL && power->useEu) {
    int baseTier = (int)ctx->def->voltageTier;
    int maxSteps = VoltageTier_OverclockSteps(Machine_EffectiveTier(ctx),
                                              (VoltageTier)baseTier);
    steps = maxSteps;
    int parallel = 1;
    int lockedParallel = BlockState_GetInt(ctx->state, MACHINE_PARALLEL_KEY, 0);
    int lockedSteps = BlockState_GetInt(ctx->state, MACHINE_OC_STEPS_KEY, -1);
    if (ctx->state->progress > 0 && lockedParallel > 0) {
      parallel = lockedParallel;
      if (lockedSteps >= 0)
        steps = lockedSteps;
    } else {
      int desired = Machine_Parallel(ctx);
      if (desired < 1)
        desired = 1;
      U128 budget = MachineInputEnergy(ctx);
      U128 receive = MachineInputReceive(ctx);
      if (receive > 0 && budget > receive)
        budget = receive;
      U128 bestScore = 0;
      int bestParallel = 1;
      int bestSteps = 0;
      bool found = false;
      for (int st = 0; st <= maxSteps; st++) {
        uint64_t euOne = VoltageTier_OcEuPerTick((VoltageTier)baseTier, st);
        if (euOne == 0)
          euOne = VoltageTier_EuPerTick((VoltageTier)baseTier);
        euOne = Machine_ApplyProvidence(ctx, euOne, MACHINE_PROV_EU);
        if (euOne == 0)
          euOne = 1;
        U128 affordableU = budget / U128_FromU64(euOne);
        uint64_t affordable = U128_ToU64(affordableU);
        if (affordable > (uint64_t)desired)
          affordable = (uint64_t)desired;
        if (affordable < 1)
          continue;
        uint64_t speed = 1;
        uint64_t mult = Machine_PerfectOverclock(ctx) ? 4 : 2;
        for (int k = 0; k < st; k++) {
          if (speed > UINT64_MAX / mult) {
            speed = UINT64_MAX;
            break;
          }
          speed *= mult;
        }
        U128 score = U128_Mul(U128_FromU64(affordable), U128_FromU64(speed));
        int cmp = found ? U128_Cmp(score, bestScore) : 1;
        if (cmp > 0 || (cmp == 0 && affordable > (uint64_t)bestParallel)) {
          found = true;
          bestScore = score;
          bestParallel = (int)affordable;
          bestSteps = st;
        }
      }
      if (found) {
        parallel = bestParallel;
        steps = bestSteps;
      } else {
        parallel = 1;
        steps = 0;
      }
      BlockState_SetInt(ctx->state, MACHINE_PARALLEL_KEY, parallel);
      BlockState_SetInt(ctx->state, MACHINE_OC_STEPS_KEY, steps);
    }
    uint64_t eu = VoltageTier_OcEuPerTick((VoltageTier)baseTier, steps);
    if (eu == 0)
      eu = VoltageTier_EuPerTick((VoltageTier)baseTier);
    eu = Machine_ApplyProvidence(ctx, eu, MACHINE_PROV_EU);
    U128 cost = U128_Mul(U128_FromU64(eu > 0 ? eu : 1),
                         U128_FromU64((uint64_t)parallel));
    if (!Machine_PayEu(ctx, cost)) {
      MachineSetStatus(ctx, MACHINE_STATUS_NO_POWER);
      return false;
    }
  } else if (power != NULL) {
    if (!Machine_BurnFuelTick(ctx, power->fuelSlot, power->fuelTag,
                              power->burnKey, power->fallbackBurn)) {
      MachineSetStatus(ctx, MACHINE_STATUS_NO_FUEL);
      MachineCtx_SetProgress(ctx, 0);
      return false;
    }
  }
  MachineSetStatus(ctx, MACHINE_STATUS_RUNNING);
  uint32_t cycle =
      ctx->def->defaultTime > 0 ? ctx->def->defaultTime : fallbackCycle;
  cycle = Machine_OcMinTicks(ctx, cycle, steps);
  uint64_t scaledCycle = Machine_ProvidenceTime(ctx, cycle);
  if (scaledCycle == 0)
    scaledCycle = 1;
  if (scaledCycle > UINT32_MAX)
    scaledCycle = UINT32_MAX;
  cycle = (uint32_t)scaledCycle;
  BlockState_SetInt(ctx->state, MACHINE_FULL_TIME_KEY, (int32_t)cycle);
  int progress = MachineCtx_GetProgress(ctx) + 1;
  if (progress < (int)cycle) {
    MachineCtx_SetProgress(ctx, progress);
    return false;
  }
  MachineCtx_SetProgress(ctx, 0);
  return true;
}

ItemStack *Machine_OutputSlot(MachineContext *ctx, int idx, ItemId out) {
  ItemStack *slot = MachineCtx_Slot(ctx, idx);
  if (slot == NULL)
    return NULL;
  if (slot->count > 0 &&
      (slot->id != out || slot->fluid.id != 0 || slot->fluid.amount != 0))
    return NULL;
  if (slot->count >= (uint64_t)ItemStack_Max(out))
    return NULL;
  return slot;
}

void Machine_ProduceItem(MachineContext *ctx, int slotIdx, ItemId out,
                         U128 yield) {
  ItemStack *slot = MachineCtx_Slot(ctx, slotIdx);
  if (slot == NULL)
    return;
  uint64_t maxs = (uint64_t)ItemStack_Max(out);
  U128 space = slot->count < maxs ? (U128)maxs - slot->count : 0;
  if (yield > space)
    yield = space;
  if (slot->count == 0) {
    slot->id = out;
    slot->fluid.id = 0;
    slot->fluid.amount = 0;
    slot->durability = 0;
  }
  slot->count += yield;
  if (yield > 0) {
    Stats_RecordItemProduced(out, U128_ToU64(yield));
    StatsNoteMachine(ctx, STATS_KIND_ITEM, out, false);
  }
}

static const Recipe *MachineMatchRecipe(MachineContext *ctx,
                                        const ItemStack *inputs, int matchN,
                                        const FluidStack *fluids, int inTankN) {
  const MachineDef *m = ctx->def;
  uint8_t mode = (uint8_t)BlockState_GetInt(ctx->state, MACHINE_MODE_KEY, 0);
  const Recipe *r = NULL;
  int recipeIdCount = Machine_RecipeIdCount(m);
  uint64_t sig = 1469598103934665603ULL;
  sig ^= (uint64_t)mode + 0x9e3779b97f4a7c15ULL + (sig << 6) + (sig >> 2);
  sig ^= (uint64_t)World_GetTechTier(ctx->world) + 0x9e3779b97f4a7c15ULL +
         (sig << 6) + (sig >> 2);
  sig ^= (uint64_t)Machine_EffectiveTier(ctx) + 0x9e3779b97f4a7c15ULL +
         (sig << 6) + (sig >> 2);
  for (int i = 0; i < matchN; i++) {
    sig ^= (uint64_t)inputs[i].id + 0x9e3779b97f4a7c15ULL + (sig << 6) +
           (sig >> 2);
    uint64_t cntMix =
        (uint64_t)inputs[i].count ^ (uint64_t)(inputs[i].count >> 64);
    sig ^= cntMix + 0x9e3779b97f4a7c15ULL + (sig << 6) + (sig >> 2);
    sig ^= (uint64_t)inputs[i].fluid.id + 0x9e3779b97f4a7c15ULL + (sig << 6) +
           (sig >> 2);
    sig ^= (uint64_t)inputs[i].fluid.amount + 0x9e3779b97f4a7c15ULL +
           (sig << 6) + (sig >> 2);
  }
  for (int i = 0; i < inTankN; i++) {
    sig ^= (uint64_t)fluids[i].id + 0x9e3779b97f4a7c15ULL + (sig << 6) +
           (sig >> 2);
    sig ^= (uint64_t)fluids[i].amount + 0x9e3779b97f4a7c15ULL + (sig << 6) +
           (sig >> 2);
  }
  bool cacheHit = ctx->state->recipeCacheValid && ctx->state->recipeSig == sig;
  if (cacheHit && ctx->state->recipeCache >= 0)
    r = Recipes_Get(ctx->state->recipeCache);
  if (!cacheHit) {
    for (int ri = 0; ri < recipeIdCount && r == NULL; ri++) {
      const char *recipeMachine = Machine_RecipeIdAt(m, ri);
      if ((recipeMachine == NULL || recipeMachine[0] == '\0') && ri == 0)
        recipeMachine = m->id;
      if (recipeMachine == NULL || recipeMachine[0] == '\0')
        continue;
      r = Recipes_MatchExtendedModeGated(
          recipeMachine, inputs, matchN, fluids, inTankN, mode,
          World_GetTechTier(ctx->world), (uint8_t)Machine_EffectiveTier(ctx));
    }
    ctx->state->recipeSig = sig;
    ctx->state->recipeCache = r != NULL ? (int)(r - Recipes_Get(0)) : -1;
    ctx->state->recipeCacheValid = true;
  }
  return r;
}

typedef struct {
  int x, y, z, slot;
  ItemStack stack;
} MbItemSlotRef;

static int MachineHatchItemSlots(MachineContext *ctx, int busKind,
                                 MbItemSlotRef *out, int max) {
  if (ctx == NULL || ctx->def == NULL || ctx->state == NULL ||
      ctx->def->multiblock == NULL || out == NULL || max <= 0)
    return 0;
  const MachineDef *m = ctx->def;
  int patternIndex = BlockState_GetInt(ctx->state, BLOCK_MB_PATTERN_KEY, -1);
  if (patternIndex < 0 || patternIndex >= m->multiblock->patternCount)
    return 0;
  const Multiblock *pattern = &m->multiblock->patterns[patternIndex];
  int rot = BlockState_GetInt(ctx->state, BLOCK_MB_ROT_KEY, -1);
  int facing = (!pattern->anyOrientation && !pattern->ignoreFacing)
                   ? World_GetBlockFacing(ctx->world, ctx->x, ctx->y, ctx->z)
                   : INT32_MIN;
  int n = 0;
  MbBusHit hits[MULTIBLOCK_CACHE_MAX_BUS_HITS];
  int hitCount = Multiblock_BusHits(ctx->world, ctx->x, ctx->y, ctx->z, pattern,
                                    rot, hits, MULTIBLOCK_CACHE_MAX_BUS_HITS);
  if (hitCount >= 0) {
    for (int i = 0; i < hitCount && n < max; i++) {
      if (busKind >= 0 && busKind < 32 &&
          (hits[i].busKindMask & (1u << busKind)) == 0)
        continue;
      const MachineDef *busDef = Block_GetMachineDef(hits[i].bid);
      int slots = busDef != NULL ? busDef->slotCount : 0;
      for (int s = 0; s < slots && n < max; s++) {
        out[n].x = hits[i].x;
        out[n].y = hits[i].y;
        out[n].z = hits[i].z;
        out[n].slot = s;
        out[n].stack = (ItemStack){0};
        World_BlockStateGetSlot(ctx->world, out[n].x, out[n].y, out[n].z, s,
                                &out[n].stack);
        n++;
      }
    }
    return n;
  }
  for (int i = 0; i < pattern->cellCount && n < max; i++) {
    const MultiblockCell *cell = &pattern->cells[i];
    int px, py, pz;
    Multiblock_CellPos(ctx->world, ctx->x, ctx->y, ctx->z, pattern, cell,
                       facing, rot, &px, &py, &pz);
    BlockId bid = (BlockId)World_GetBlock(ctx->world, px, py, pz);
    BlockType *bt = Block_GetType(bid);
    if (!Block_ActsAsBusKind(bt, (BusKind)busKind))
      continue;
    const MachineDef *busDef = Block_GetMachineDef(bid);
    int slots = busDef != NULL ? busDef->slotCount : 0;
    for (int s = 0; s < slots && n < max; s++) {
      out[n].x = px;
      out[n].y = py;
      out[n].z = pz;
      out[n].slot = s;
      out[n].stack = (ItemStack){0};
      World_BlockStateGetSlot(ctx->world, px, py, pz, s, &out[n].stack);
      n++;
    }
  }
  return n;
}

static int MachineHatchFluids(MachineContext *ctx, int busKind,
                              BlockFluidTank **out, int max) {
  if (ctx == NULL || ctx->def == NULL || ctx->state == NULL ||
      ctx->def->multiblock == NULL || out == NULL || max <= 0)
    return 0;
  const MachineDef *m = ctx->def;
  int patternIndex = BlockState_GetInt(ctx->state, BLOCK_MB_PATTERN_KEY, -1);
  if (patternIndex < 0 || patternIndex >= m->multiblock->patternCount)
    return 0;
  const Multiblock *pattern = &m->multiblock->patterns[patternIndex];
  int rot = BlockState_GetInt(ctx->state, BLOCK_MB_ROT_KEY, -1);
  int facing = (!pattern->anyOrientation && !pattern->ignoreFacing)
                   ? World_GetBlockFacing(ctx->world, ctx->x, ctx->y, ctx->z)
                   : INT32_MIN;
  int n = 0;
  MbBusHit hits[MULTIBLOCK_CACHE_MAX_BUS_HITS];
  int hitCount = Multiblock_BusHits(ctx->world, ctx->x, ctx->y, ctx->z, pattern,
                                    rot, hits, MULTIBLOCK_CACHE_MAX_BUS_HITS);
  if (hitCount >= 0) {
    for (int i = 0; i < hitCount && n < max; i++) {
      if (busKind >= 0 && busKind < 32 &&
          (hits[i].busKindMask & (1u << busKind)) == 0)
        continue;
      BlockState *st =
          World_GetBlockState(ctx->world, hits[i].x, hits[i].y, hits[i].z);
      if (st == NULL || st->fluidCount <= 0)
        continue;
      out[n++] = &st->fluids[0];
    }
    return n;
  }
  for (int i = 0; i < pattern->cellCount && n < max; i++) {
    const MultiblockCell *cell = &pattern->cells[i];
    int px, py, pz;
    Multiblock_CellPos(ctx->world, ctx->x, ctx->y, ctx->z, pattern, cell,
                       facing, rot, &px, &py, &pz);
    BlockId bid = (BlockId)World_GetBlock(ctx->world, px, py, pz);
    BlockType *bt = Block_GetType(bid);
    if (!Block_ActsAsBusKind(bt, (BusKind)busKind))
      continue;
    BlockState *st = World_GetBlockState(ctx->world, px, py, pz);
    if (st == NULL || st->fluidCount <= 0)
      continue;
    out[n++] = &st->fluids[0];
  }
  return n;
}

bool Machine_ProcessRecipe(MachineContext *ctx, int fuelSlot,
                           const char *fuelTag, uint32_t defaultTime) {
  if (!ctx || !ctx->def || !ctx->state)
    return false;
  const MachineDef *m = ctx->def;

  int slotTotal = m->slotCount > 0 ? m->slotCount : 1;
  int inputSlots[slotTotal];
  int outputSlots[slotTotal];
  int nonConsumableSlots[slotTotal];
  int inN = 0, outN = 0, ncN = 0;
  for (int i = 0; i < m->slotCount; i++) {
    if (m->slots[i].role == MACHINE_SLOT_INPUT)
      inputSlots[inN++] = i;
    else if (m->slots[i].role == MACHINE_SLOT_OUTPUT)
      outputSlots[outN++] = i;
    else if (m->slots[i].role == MACHINE_SLOT_NONCONSUMABLE)
      nonConsumableSlots[ncN++] = i;
  }

  int tankCap = m->multiblock != NULL
                    ? 64
                    : (m->fluidTankCount > 0 ? m->fluidTankCount : 1);
  BlockFluidTank *inTanks[tankCap];
  BlockFluidTank *outTanks[tankCap];
  int inTankN = 0, outTankN = 0;
  MbItemSlotRef inItemSlots[64];
  MbItemSlotRef outItemSlots[64];
  int inItemN = 0, outItemN = 0;
  if (m->multiblock != NULL) {
    inTankN = MachineHatchFluids(ctx, BUS_FLUID_INPUT, inTanks, tankCap);
    outTankN = MachineHatchFluids(ctx, BUS_FLUID_OUTPUT, outTanks, tankCap);
    inItemN = MachineHatchItemSlots(ctx, BUS_ITEM_INPUT, inItemSlots, 64);
    outItemN = MachineHatchItemSlots(ctx, BUS_ITEM_OUTPUT, outItemSlots, 64);
  } else {
    int tankCount = m->fluidTankCount < ctx->state->fluidCount
                        ? m->fluidTankCount
                        : ctx->state->fluidCount;
    for (int i = 0; i < tankCount; i++) {
      if (m->fluidTanks[i].input)
        inTanks[inTankN++] = &ctx->state->fluids[i];
      if (m->fluidTanks[i].output)
        outTanks[outTankN++] = &ctx->state->fluids[i];
    }
  }
  if (outN <= 0 && outTankN <= 0 && outItemN <= 0)
    return false;

  int matchN = inN + ncN;
  ItemStack inputs[matchN > 0 ? matchN : 1];
  for (int i = 0; i < inN; i++) {
    ItemStack *s = MachineCtx_Slot(ctx, inputSlots[i]);
    inputs[i] = s ? *s : (ItemStack){0};
  }
  for (int i = 0; i < ncN; i++) {
    ItemStack *s = MachineCtx_Slot(ctx, nonConsumableSlots[i]);
    inputs[inN + i] = s ? *s : (ItemStack){0};
  }
  int busMatchN = inItemN + ncN;
  ItemStack busInputs[busMatchN > 0 ? busMatchN : 1];
  for (int i = 0; i < inItemN; i++)
    busInputs[i] = inItemSlots[i].stack;
  for (int i = 0; i < ncN; i++) {
    ItemStack *s = MachineCtx_Slot(ctx, nonConsumableSlots[i]);
    busInputs[inItemN + i] = s ? *s : (ItemStack){0};
  }
  FluidStack fluids[inTankN > 0 ? inTankN : 1];
  for (int i = 0; i < inTankN; i++)
    fluids[i] = (FluidStack){inTanks[i]->id, inTanks[i]->amount};

  const Recipe *r = MachineMatchRecipe(ctx, inputs, matchN, fluids, inTankN);
  bool useBusItems = false;
  if (!r && m->multiblock != NULL && inItemN > 0) {
    r = MachineMatchRecipe(ctx, busInputs, busMatchN, fluids, inTankN);
    if (r != NULL)
      useBusItems = true;
  }
  if (!r) {
    MachineSetStatus(ctx, MACHINE_STATUS_NO_RECIPE);
    if (ctx->state->progress != 0)
      ctx->state->progress = 0;
    return false;
  }
  Recipe adjustedRecipe;
  if (r->energyType == RECIPE_ENERGY_NONE && fuelTag == NULL &&
      Machine_CanAcceptEnergy(ctx)) {
    adjustedRecipe = *r;
    adjustedRecipe.energyType = RECIPE_ENERGY_EU;
    if (adjustedRecipe.euPerTick == 0)
      adjustedRecipe.euPerTick = VoltageTier_EuPerTick(VOLT_ULV);
    adjustedRecipe.voltageFloor = (uint8_t)VOLT_ULV;
    r = &adjustedRecipe;
  }
  VoltageTier recipeTier = (VoltageTier)r->voltageFloor;
  int maxSteps = VoltageTier_OverclockSteps(Machine_EffectiveTier(ctx),
                                            recipeTier);
  int steps = maxSteps;
  int parallel = 1;
  {
    int hatch = Machine_Parallel(ctx);
    int lockedParallel = BlockState_GetInt(ctx->state, MACHINE_PARALLEL_KEY, 0);
    int lockedSteps = BlockState_GetInt(ctx->state, MACHINE_OC_STEPS_KEY, -1);
    if (ctx->state->progress > 0 && lockedParallel > 0) {
      parallel = lockedParallel;
      if (lockedSteps >= 0)
        steps = lockedSteps;
    } else {
      int desired = 1;
      if (hatch > 1) {
        int maxCopies = useBusItems ? Machine_MaxCopies(r, busInputs, busMatchN,
                                                        fluids, inTankN, hatch)
                                    : Machine_MaxCopies(r, inputs, matchN,
                                                        fluids, inTankN, hatch);
        desired = maxCopies > 0 ? maxCopies : 1;
      }
      U128 budget = MachineInputEnergy(ctx);
      U128 bestScore = 0;
      int bestParallel = 1;
      int bestSteps = 0;
      bool found = false;
      for (int st = 0; st <= maxSteps; st++) {
        uint64_t euOne = MachineEuPerTickForSteps(ctx, r, st);
        if (euOne == 0)
          euOne = 1;
        U128 affordableU = budget / U128_FromU64(euOne);
        uint64_t affordable = U128_ToU64(affordableU);
        if (affordable > (uint64_t)desired)
          affordable = (uint64_t)desired;
        if (affordable < 1)
          continue;
        uint64_t speed = 1;
        uint64_t mult = Machine_PerfectOverclock(ctx) ? 4 : 2;
        for (int k = 0; k < st; k++) {
          if (speed > UINT64_MAX / mult) {
            speed = UINT64_MAX;
            break;
          }
          speed *= mult;
        }
        U128 score = U128_Mul(U128_FromU64(affordable), U128_FromU64(speed));
        int cmp = found ? U128_Cmp(score, bestScore) : 1;
        if (cmp > 0 || (cmp == 0 && affordable > (uint64_t)bestParallel)) {
          found = true;
          bestScore = score;
          bestParallel = (int)affordable;
          bestSteps = st;
        }
      }
      if (found) {
        parallel = bestParallel;
        steps = bestSteps;
      } else {
        parallel = 1;
        steps = 0;
      }
      BlockState_SetInt(ctx->state, MACHINE_PARALLEL_KEY, parallel);
      BlockState_SetInt(ctx->state, MACHINE_OC_STEPS_KEY, steps);
    }
  }
  Recipe scaledRecipe;
  Ingredient scaledInputs[r->inputCount > 0 ? r->inputCount : 1];
  Ingredient scaledOutputs[r->outputCount > 0 ? r->outputCount : 1];
  if (parallel > 1) {
    Machine_ScaleRecipe(r, parallel, &scaledRecipe, scaledInputs,
                        scaledOutputs);
    r = &scaledRecipe;
  }

  ItemStack *activeIn[64];
  int activeInN = useBusItems ? inItemN : inN;
  if (activeInN > 64)
    activeInN = 64;
  for (int i = 0; i < activeInN; i++)
    activeIn[i] = useBusItems ? &inItemSlots[i].stack
                              : MachineCtx_Slot(ctx, inputSlots[i]);
  ItemStack *activeOut[64];
  int activeOutN = (m->multiblock != NULL && outItemN > 0) ? outItemN : outN;
  if (activeOutN > 64)
    activeOutN = 64;
  for (int i = 0; i < activeOutN; i++)
    activeOut[i] = (m->multiblock != NULL && outItemN > 0)
                       ? &outItemSlots[i].stack
                       : MachineCtx_Slot(ctx, outputSlots[i]);

  {
    const ProvidenceTier *prov = Providence_Get(Machine_Providence(ctx));
    uint32_t outMult = prov ? prov->outputMult : PROVIDENCE_MULT_SCALE;
    int32_t outCarry = Machine_LoadCarry(ctx, MACHINE_PROV_OUT_CARRY_KEY);
    if (!Machine_OutputPassSlots(ctx, r, activeOut, activeOutN, outTanks,
                                 outTankN, false, false, outMult, outCarry,
                                 NULL)) {
      MachineSetStatus(ctx, MACHINE_STATUS_OUTPUT_FULL);
      return false;
    }
  }

  ItemStack *fuel = NULL;
  if (fuelSlot >= 0) {
    fuel = MachineCtx_Slot(ctx, fuelSlot);
    if (!fuel)
      return false;
  }

  if (r->energyType == RECIPE_ENERGY_NONE) {
    if (fuelTag != NULL) {
      int32_t burn = BlockState_GetInt(ctx->state, MACHINE_FUEL_BURN_KEY, 0);
      if (burn <= 0) {
        if (!fuel || ItemStack_IsEmpty(fuel) ||
            !Item_HasTag(fuel->id, fuelTag)) {
          MachineSetStatus(ctx, MACHINE_STATUS_NO_FUEL);
          if (ctx->state->progress != 0)
            ctx->state->progress = 0;
          return false;
        }
        uint32_t fv = Item_Get(fuel->id)->fuelValue;
        burn = fv > 0 ? (int32_t)fv : 1;
        if (--fuel->count == 0)
          ItemStack_Clear(fuel);
      }
      BlockState_SetInt(ctx->state, MACHINE_FUEL_BURN_KEY, burn - 1);
    } else if (Machine_CanAcceptEnergy(ctx)) {
      Recipe euRecipe = *r;
      euRecipe.energyType = RECIPE_ENERGY_EU;
      euRecipe.euPerTick = VoltageTier_EuPerTick(VOLT_ULV);
      euRecipe.voltageFloor = (uint8_t)VOLT_ULV;
      uint32_t baseTime = euRecipe.time > 0 ? euRecipe.time : defaultTime;
      int euSteps = VoltageTier_OverclockSteps(Machine_EffectiveTier(ctx),
                                               (VoltageTier)euRecipe.voltageFloor);
      uint32_t fullTime =
          Machine_ProvidenceTime(ctx, Machine_OcMinTicks(ctx, baseTime, euSteps));
      BlockState_SetInt(ctx->state, MACHINE_FULL_TIME_KEY, (int32_t)fullTime);
      U128 euCost = Machine_RecipeEuPerTick(ctx, &euRecipe, parallel);
      if (!Machine_PayEu(ctx, euCost)) {
        MachineSetStatus(ctx, MACHINE_STATUS_NO_POWER);
        return false;
      }
      MachineSetStatus(ctx, MACHINE_STATUS_RUNNING);
      ctx->state->progress += 1;
      if ((uint32_t)ctx->state->progress >= fullTime) {
        bool ok = Machine_FinishRecipe(
            ctx, r, activeIn, activeInN, nonConsumableSlots, ncN, activeOut,
            activeOutN, inTanks, inTankN, outTanks, outTankN, NULL, NULL);
        if (ok && m->multiblock != NULL) {
          if (useBusItems)
            for (int i = 0; i < inItemN; i++)
              World_BlockStateSetSlot(ctx->world, inItemSlots[i].x,
                                      inItemSlots[i].y, inItemSlots[i].z,
                                      inItemSlots[i].slot, inItemSlots[i].stack);
          if (outItemN > 0)
            for (int i = 0; i < outItemN; i++)
              World_BlockStateSetSlot(
                  ctx->world, outItemSlots[i].x, outItemSlots[i].y,
                  outItemSlots[i].z, outItemSlots[i].slot, outItemSlots[i].stack);
        }
        return ok;
      }
      return true;
    }
    uint32_t fullTime = r->time > 0 ? r->time : defaultTime;
    if (fullTime == 0)
      fullTime = 1;
    fullTime = Machine_ProvidenceTime(ctx, fullTime);
    BlockState_SetInt(ctx->state, MACHINE_FULL_TIME_KEY, (int32_t)fullTime);
    MachineSetStatus(ctx, MACHINE_STATUS_RUNNING);
    ctx->state->progress += 1;
    if ((uint32_t)ctx->state->progress >= fullTime) {
      bool ok = Machine_FinishRecipe(
          ctx, r, activeIn, activeInN, nonConsumableSlots, ncN, activeOut,
          activeOutN, inTanks, inTankN, outTanks, outTankN, NULL, NULL);
      if (ok && m->multiblock != NULL) {
        if (useBusItems)
          for (int i = 0; i < inItemN; i++)
            World_BlockStateSetSlot(ctx->world, inItemSlots[i].x,
                                    inItemSlots[i].y, inItemSlots[i].z,
                                    inItemSlots[i].slot, inItemSlots[i].stack);
        if (outItemN > 0)
          for (int i = 0; i < outItemN; i++)
            World_BlockStateSetSlot(
                ctx->world, outItemSlots[i].x, outItemSlots[i].y,
                outItemSlots[i].z, outItemSlots[i].slot, outItemSlots[i].stack);
      }
      return ok;
    }
    return true;
  }

  if (r->energyType == RECIPE_ENERGY_EU) {
    uint32_t baseTime = r->time > 0 ? r->time : defaultTime;
    uint32_t fullTime =
        Machine_ProvidenceTime(ctx, Machine_OcMinTicks(ctx, baseTime, steps));
    BlockState_SetInt(ctx->state, MACHINE_FULL_TIME_KEY, (int32_t)fullTime);
    U128 euCost = Machine_RecipeEuPerTick(ctx, r, parallel);
    if (!Machine_PayEu(ctx, euCost)) {
      MachineSetStatus(ctx, MACHINE_STATUS_NO_POWER);
      return false;
    }
    MachineSetStatus(ctx, MACHINE_STATUS_RUNNING);
    ctx->state->progress += 1;
    if ((uint32_t)ctx->state->progress >= fullTime) {
      bool ok = Machine_FinishRecipe(
          ctx, r, activeIn, activeInN, nonConsumableSlots, ncN, activeOut,
          activeOutN, inTanks, inTankN, outTanks, outTankN, NULL, NULL);
      if (ok && m->multiblock != NULL) {
        if (useBusItems)
          for (int i = 0; i < inItemN; i++)
            World_BlockStateSetSlot(ctx->world, inItemSlots[i].x,
                                    inItemSlots[i].y, inItemSlots[i].z,
                                    inItemSlots[i].slot, inItemSlots[i].stack);
        if (outItemN > 0)
          for (int i = 0; i < outItemN; i++)
            World_BlockStateSetSlot(
                ctx->world, outItemSlots[i].x, outItemSlots[i].y,
                outItemSlots[i].z, outItemSlots[i].slot, outItemSlots[i].stack);
      }
      return ok;
    }
    return true;
  }

  if (ctx->state->progress != 0)
    ctx->state->progress = 0;
  return false;
}

#define MACHINE_AUTO_ITEM_RATE 64u
#define MACHINE_AUTO_FLUID_RATE 1000u

int Machine_SideIoMode(struct World *w, int x, int y, int z, BlockDir side) {
  if (w == NULL || side < 0 || side >= BLOCK_DIR_COUNT)
    return 0;
  BlockState *st = World_GetBlockState(w, x, y, z);
  if (st == NULL)
    return 0;
  int packed = BlockState_GetInt(st, MACHINE_SIDE_IO_KEY, 0);
  return (packed >> (2 * (int)side)) & 3;
}

bool Machine_CycleSideIo(struct World *w, int x, int y, int z, BlockDir side) {
  if (w == NULL || side < 0 || side >= BLOCK_DIR_COUNT)
    return false;
  BlockState *st = World_EnsureBlockState(w, x, y, z);
  if (st == NULL)
    return false;
  int packed = BlockState_GetInt(st, MACHINE_SIDE_IO_KEY, 0);
  int shift = 2 * (int)side;
  int mode = (((packed >> shift) & 3) + 1) % 3;
  packed = (packed & ~(3 << shift)) | (mode << shift);
  if (!BlockState_SetInt(st, MACHINE_SIDE_IO_KEY, packed))
    return false;
  World_ScheduleTick(w, x, y, z, 1);
  World_MarkDirty(w, x, y, z);
  return true;
}

static bool MachineSideNeighbor(int x, int y, int z, BlockDir side, int *nx,
                                int *ny, int *nz) {
  BlockDir_Delta(side, nx, ny, nz);
  *nx += x;
  *ny += y;
  *nz += z;
  return *ny >= WORLD_HEIGHT_BASE && *ny < WORLD_HEIGHT_BASE + WORLD_HEIGHT;
}

static void MachineAutoItemPull(World *w, int x, int y, int z,
                                const MachineDef *m, BlockDir side) {
  int nx, ny, nz;
  if (!MachineSideNeighbor(x, y, z, side, &nx, &ny, &nz))
    return;
  BlockDir nbSide = BlockDir_Opposite(side);
  ItemCapability nb = {0};
  if (!World_GetItemCapabilityOnSide(w, nx, ny, nz, nbSide, &nb))
    return;
  ItemCapability self = {0};
  if (!World_GetItemCapability(w, x, y, z, &self))
    return;
  if (!ItemCap_Ensure(&self, m->slotCount))
    return;
  U128 budget = MACHINE_AUTO_ITEM_RATE;
  int nbSlots = ItemCap_SlotCount(&nb);
  for (int s = 0; s < nbSlots && budget > 0; s++) {
    if (!ItemSlotExtractable(w, nx, ny, nz, s))
      continue;
    for (int ms = 0; ms < m->slotCount && budget > 0; ms++) {
      MachineSlotRole role = m->slots[ms].role;
      if (role != MACHINE_SLOT_INPUT && role != MACHINE_SLOT_NONCONSUMABLE)
        continue;
      U128 moved =
          ItemCap_TransferOnSide(&nb, s, &self, ms, budget, nbSide, side);
      budget -= moved;
    }
  }
}

static void MachineAutoItemPush(World *w, int x, int y, int z,
                                const MachineDef *m, BlockDir side) {
  int nx, ny, nz;
  if (!MachineSideNeighbor(x, y, z, side, &nx, &ny, &nz))
    return;
  BlockDir nbSide = BlockDir_Opposite(side);
  ItemCapability nb = {0};
  if (!World_GetItemCapabilityOnSide(w, nx, ny, nz, nbSide, &nb))
    return;
  ItemCapability self = {0};
  if (!World_GetItemCapability(w, x, y, z, &self))
    return;
  if (!ItemCap_Ensure(&self, m->slotCount))
    return;
  bool hasOutput = false;
  for (int ms = 0; ms < m->slotCount && !hasOutput; ms++)
    if (m->slots[ms].role == MACHINE_SLOT_OUTPUT)
      hasOutput = true;
  U128 budget = MACHINE_AUTO_ITEM_RATE;
  int nbSlots = ItemCap_SlotCount(&nb);
  for (int ms = 0; ms < m->slotCount && budget > 0; ms++) {
    MachineSlotRole role = m->slots[ms].role;
    if (role == MACHINE_SLOT_NONE)
      continue;
    if (hasOutput ? role != MACHINE_SLOT_OUTPUT
                  : (role != MACHINE_SLOT_INPUT && role != MACHINE_SLOT_AUX &&
                     role != MACHINE_SLOT_NONCONSUMABLE))
      continue;
    for (int s = 0; s < nbSlots && budget > 0; s++) {
      U128 moved =
          ItemCap_TransferOnSide(&self, ms, &nb, s, budget, side, nbSide);
      budget -= moved;
    }
  }
}

static void MachineAutoFluidPull(World *w, int x, int y, int z,
                                 const MachineDef *m, BlockDir side) {
  if (m->fluidTankCount <= 0)
    return;
  int nx, ny, nz;
  if (!MachineSideNeighbor(x, y, z, side, &nx, &ny, &nz))
    return;
  BlockDir nbSide = BlockDir_Opposite(side);
  FluidCapability nb = {0};
  if (!World_GetFluidCapabilityOnSide(w, nx, ny, nz, nbSide, &nb))
    return;
  FluidCapability self = {0};
  if (!World_GetFluidCapability(w, x, y, z, &self))
    return;
  if (!FluidCap_Ensure(&self, m->fluidTankCount))
    return;
  U128 budget = MACHINE_AUTO_FLUID_RATE;
  int nbTanks = FluidCap_TankCount(&nb);
  for (int t = 0; t < nbTanks && budget > 0; t++) {
    FluidStack src = {0};
    U128 srcCap = 0;
    if (!FluidCap_Get(&nb, t, &src, &srcCap) || src.amount == 0 ||
        src.id == FLUID_NONE)
      continue;
    int dest = -1;
    for (int mt = 0; mt < m->fluidTankCount && dest < 0; mt++) {
      if (!m->fluidTanks[mt].input)
        continue;
      FluidStack cur = {0};
      U128 curCap = 0;
      if (FluidCap_Get(&self, mt, &cur, &curCap) && cur.amount > 0 &&
          cur.id == src.id)
        dest = mt;
    }
    for (int mt = 0; mt < m->fluidTankCount && dest < 0; mt++) {
      if (!m->fluidTanks[mt].input)
        continue;
      FluidStack cur = {0};
      U128 curCap = 0;
      if (FluidCap_Get(&self, mt, &cur, &curCap) && cur.amount == 0)
        dest = mt;
    }
    if (dest < 0)
      continue;
    U128 moved =
        FluidCap_TransferOnSide(&nb, t, &self, dest, budget, nbSide, side);
    budget -= moved;
  }
}

static void MachineAutoFluidPush(World *w, int x, int y, int z,
                                 const MachineDef *m, BlockDir side) {
  if (m->fluidTankCount <= 0)
    return;
  int nx, ny, nz;
  if (!MachineSideNeighbor(x, y, z, side, &nx, &ny, &nz))
    return;
  BlockDir nbSide = BlockDir_Opposite(side);
  FluidCapability nb = {0};
  if (!World_GetFluidCapabilityOnSide(w, nx, ny, nz, nbSide, &nb))
    return;
  FluidCapability self = {0};
  if (!World_GetFluidCapability(w, x, y, z, &self))
    return;
  if (!FluidCap_Ensure(&self, m->fluidTankCount))
    return;
  U128 budget = MACHINE_AUTO_FLUID_RATE;
  int nbTanks = FluidCap_TankCount(&nb);
  for (int mt = 0; mt < m->fluidTankCount && budget > 0; mt++) {
    if (!m->fluidTanks[mt].output)
      continue;
    for (int t = 0; t < nbTanks && budget > 0; t++) {
      uint32_t moved =
          FluidCap_TransferOnSide(&self, mt, &nb, t, budget, side, nbSide);
      if (moved > 0)
        return;
    }
  }
}

static U128 MachineAutoEuRate(const MachineDef *m) {
  uint64_t rate =
      m != NULL ? VoltageTier_EuPerTick((VoltageTier)m->voltageTier) : 0;
  return rate > 0 ? (U128)rate : (U128)1;
}

static void MachineAutoEnergyPull(World *w, int x, int y, int z,
                                  const MachineDef *m, BlockDir side) {
  if (m->energyStorageCount <= 0)
    return;
  int nx, ny, nz;
  if (!MachineSideNeighbor(x, y, z, side, &nx, &ny, &nz))
    return;
  BlockDir nbSide = BlockDir_Opposite(side);
  EnergyCapability nb = {0};
  if (!World_GetEnergyCapabilityOnSide(w, nx, ny, nz, nbSide, &nb))
    return;
  EnergyCapability self = {0};
  if (!World_GetEnergyCapability(w, x, y, z, &self))
    return;
  U128 budget = MachineAutoEuRate(m);
  int nbStorages = EnergyCap_StorageCount(&nb);
  for (int s = 0; s < nbStorages && budget > 0; s++) {
    for (int ms = 0; ms < m->energyStorageCount && budget > 0; ms++) {
      if (!m->energyStorages[ms].input)
        continue;
      U128 moved =
          EnergyCap_TransferOnSide(&nb, s, &self, ms, budget, nbSide, side);
      budget -= moved;
    }
  }
}

static void MachineAutoEnergyPush(World *w, int x, int y, int z,
                                  const MachineDef *m, BlockDir side) {
  if (m->energyStorageCount <= 0)
    return;
  int nx, ny, nz;
  if (!MachineSideNeighbor(x, y, z, side, &nx, &ny, &nz))
    return;
  BlockDir nbSide = BlockDir_Opposite(side);
  EnergyCapability nb = {0};
  if (!World_GetEnergyCapabilityOnSide(w, nx, ny, nz, nbSide, &nb))
    return;
  EnergyCapability self = {0};
  if (!World_GetEnergyCapability(w, x, y, z, &self))
    return;
  U128 budget = MachineAutoEuRate(m);
  int nbStorages = EnergyCap_StorageCount(&nb);
  for (int ms = 0; ms < m->energyStorageCount && budget > 0; ms++) {
    if (!m->energyStorages[ms].output)
      continue;
    for (int s = 0; s < nbStorages && budget > 0; s++) {
      U128 moved =
          EnergyCap_TransferOnSide(&self, ms, &nb, s, budget, side, nbSide);
      budget -= moved;
    }
  }
}

bool Machine_SideConfigured(World *world, int x, int y, int z, BlockDir side) {
  const MachineDef *m =
      Block_GetMachineDef((BlockId)World_GetBlock(world, x, y, z));
  if (m == NULL || m->multiblock != NULL)
    return false;
  return Machine_SideIoMode(world, x, y, z, side) != 0;
}

bool Machine_AcceptsItem(World *world, int x, int y, int z, BlockDir side,
                         ItemStack item, ItemCapability *outCap, int *outSlot) {
  ItemCapability cap = {0};
  if (!World_GetItemCapabilityOnSide(world, x, y, z, side, &cap))
    return false;
  const MachineDef *m =
      Block_GetMachineDef((BlockId)World_GetBlock(world, x, y, z));
  int slots = ItemCap_SlotCount(&cap);
  uint64_t maxs = (uint64_t)ItemStack_Max(item.id);
  bool hasSpecificHome = false;
  for (int s = 0; s < slots && !hasSpecificHome; s++) {
    const MachineSlot *ms = Machine_Slot(m, s);
    if (ms != NULL && ms->acceptTag != NULL &&
        Machine_SlotAccept(m, s, item.id, item.count))
      hasSpecificHome = true;
  }
  bool wantsInput = m != NULL && Recipes_MachineHasInput(m->id, item.id);
  int passCount = hasSpecificHome && !wantsInput ? 1 : 2;
  for (int pass = 0; pass < passCount; pass++) {
    for (int wantMerge = 1; wantMerge >= 0; wantMerge--) {
      for (int s = 0; s < slots; s++) {
        const MachineSlot *ms = Machine_Slot(m, s);
        if ((pass == 0) != (ms != NULL && ms->acceptTag != NULL))
          continue;
        ItemStack cur = {0};
        ItemCap_Get(&cap, s, &cur);
        bool mergeable = cur.count != 0 && cur.id == item.id &&
                         cur.fluid.id == item.fluid.id &&
                         cur.fluid.amount == item.fluid.amount &&
                         cur.instanceId == item.instanceId && cur.count < maxs;
        bool empty = cur.count == 0;
        if (wantMerge ? !mergeable : !empty)
          continue;
        if (m != NULL && !Machine_SlotAccept(m, s, item.id, item.count))
          continue;
        if (outCap != NULL)
          *outCap = cap;
        if (outSlot != NULL)
          *outSlot = s;
        return true;
      }
    }
  }
  return false;
}

void Machine_AutoIo(World *w, int x, int y, int z, const MachineDef *m) {
  if (w == NULL || m == NULL || m->multiblock != NULL)
    return;
  BlockState *st = World_GetBlockState(w, x, y, z);
  if (st == NULL)
    return;
  int packed = BlockState_GetInt(st, MACHINE_SIDE_IO_KEY, 0);
  if (packed == 0)
    return;
  for (BlockDir side = BLOCK_DIR_NEG_Y; side < BLOCK_DIR_COUNT; side++) {
    int mode = (packed >> (2 * (int)side)) & 3;
    if (mode == 1) {
      MachineAutoItemPull(w, x, y, z, m, side);
      MachineAutoFluidPull(w, x, y, z, m, side);
      MachineAutoEnergyPull(w, x, y, z, m, side);
    } else if (mode == 2) {
      MachineAutoItemPush(w, x, y, z, m, side);
      MachineAutoFluidPush(w, x, y, z, m, side);
      MachineAutoEnergyPush(w, x, y, z, m, side);
    }
  }
}
