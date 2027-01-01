#include "world_internal.h"
#include "machines.h"
#include "ore_gen.h"
#include "save_io.h"
#include "input.h"
#include "deps/stb_ds.h"

static const char SAVE_MAGIC[8] = {'R', 'V', 'G', 'W', 'S', 'A', 'V', 'E'};
#define SAVE_VERSION 23
#define SAVE_LEGACY_FLUID_TANKS_MAX 9
#define SAVE_BACKUP_COUNT 3
#define KEYBIND_SAVE_MAGIC 0x4B425631u

typedef struct SaveSectionDef {
  const char *name;
  WorldSaveSectionWriteFn write;
  WorldSaveSectionReadFn read;
  void *ud;
} SaveSectionDef;

#define MAX_SAVE_SECTIONS 16
static SaveSectionDef gSaveSections[MAX_SAVE_SECTIONS];
static int gSaveSectionCount = 0;

static void DetachedStatePos(const DetachedChunk *dc,
                             const DetachedBlockState *de, int32_t *x,
                             int32_t *y, int32_t *z) {
  int lx = (int)((size_t)de->index / ((size_t)WORLD_HEIGHT * CHUNK_SIZE));
  int ly = (int)(((size_t)de->index / CHUNK_SIZE) % WORLD_HEIGHT);
  int lz = (int)((size_t)de->index % CHUNK_SIZE);
  *x = dc->cx * CHUNK_SIZE + lx;
  *y = ly + WORLD_HEIGHT_BASE;
  *z = dc->cz * CHUNK_SIZE + lz;
}

static void World_CollectSaveRefs(World *world,
                                  const PendingBlockState *pendStates,
                                  int pendStateCount) {
  arrsetlen(world->saveStates, 0);
  arrsetlen(world->saveAuxRefs, 0);
  size_t perChunk = (size_t)CHUNK_SIZE * WORLD_HEIGHT * CHUNK_SIZE;
  for (int i = 0; i < world->capacity; i++) {
    Chunk *c = world->table[i];
    if (c == NULL || c->state == CHUNK_QUEUED)
      continue;
    if (c->states != NULL) {
      for (size_t k = 0; k < perChunk; k++) {
        BlockState *st = c->states[k];
        if (st == NULL)
          continue;
        int lx = (int)(k / ((size_t)WORLD_HEIGHT * CHUNK_SIZE));
        int ly = (int)((k / CHUNK_SIZE) % WORLD_HEIGHT);
        int lz = (int)(k % CHUNK_SIZE);
        SaveStateRef ref = {c->chunkX * CHUNK_SIZE + lx,
                            ly + WORLD_HEIGHT_BASE,
                            c->chunkZ * CHUNK_SIZE + lz,
                            c->blocks[lx][ly][lz],
                            st,
                            NULL};
        arrpush(world->saveStates, ref);
      }
    }
    if (c->aux != NULL) {
      for (size_t k = 0; k < perChunk; k++) {
        uint16_t aux = c->aux[k];
        if (aux == 0)
          continue;
        int lx = (int)(k / ((size_t)WORLD_HEIGHT * CHUNK_SIZE));
        int ly = (int)((k / CHUNK_SIZE) % WORLD_HEIGHT);
        int lz = (int)(k % CHUNK_SIZE);
        SaveAuxRef ref = {c->chunkX * CHUNK_SIZE + lx, ly + WORLD_HEIGHT_BASE,
                          c->chunkZ * CHUNK_SIZE + lz, aux};
        arrpush(world->saveAuxRefs, ref);
      }
    }
  }
  for (int d = 0; d < world->detachedChunkCount; d++) {
    DetachedChunk *dc = &world->detachedChunks[d];
    for (int e = 0; e < dc->count; e++) {
      DetachedBlockState *de = &dc->entries[e];
      int32_t x = 0, y = 0, z = 0;
      DetachedStatePos(dc, de, &x, &y, &z);
      SaveStateRef ref = {x, y, z, de->id, de->state, NULL};
      arrpush(world->saveStates, ref);
    }
  }
  for (int i = 0; i < pendStateCount; i++) {
    SaveStateRef ref = {
        pendStates[i].x, pendStates[i].y, pendStates[i].z, BLOCK_AIR, NULL,
        &pendStates[i]};
    arrpush(world->saveStates, ref);
  }
  world->saveStateCount = (int)arrlen(world->saveStates);
  world->saveAuxCount = (int)arrlen(world->saveAuxRefs);
}

static void World_FreeSaveRefs(World *world) {
  arrfree(world->saveStates);
  arrfree(world->saveAuxRefs);
  world->saveStateCount = 0;
  world->saveAuxCount = 0;
}

static uint32_t gSaveLoadVersion = SAVE_VERSION;

static bool SaveWriteSettings(World *world, uint32_t *len, unsigned char **data,
                              void *ud) {
  (void)ud;
  SaveBuf b;
  SaveBuf_Init(&b);
  SaveBuf_U32(&b, (uint32_t)(world->tickHz * 1000.0f));
  SaveBuf_U32(&b, KEYBIND_SAVE_MAGIC);
  int count = 0;
  for (int i = 0; i < Input_ActionCount(); i++) {
    const InputActionDef *d = Input_ActionDefAt(i);
    if (d != NULL && d->id != NULL && d->id[0] != '\0')
      count++;
  }
  SaveBuf_U32(&b, (uint32_t)count);
  for (int i = 0; i < Input_ActionCount(); i++) {
    const InputActionDef *d = Input_ActionDefAt(i);
    if (d == NULL || d->id == NULL || d->id[0] == '\0')
      continue;
    SaveBuf_Str(&b, d->id);
    SaveBuf_I32(&b, (int32_t)Input_ActionPrimaryKey((InputAction)i));
    SaveBuf_I32(&b, (int32_t)Input_ActionSecondaryKey((InputAction)i));
  }
  if (!b.ok) {
    SaveBuf_Free(&b);
    return false;
  }
  *data = b.data;
  *len = (uint32_t)b.len;
  return true;
}

static bool SaveReadSettings(World *world, const unsigned char *data,
                             uint32_t len, void *ud) {
  (void)ud;
  SaveCursor c = SaveCursor_Init(data, len);
  uint32_t milli = 0;
  if (!SaveCursor_U32(&c, &milli))
    return false;
  if (milli > 0)
    world->tickHz = (float)milli / 1000.0f;
  if (c.p >= c.end)
    return true;
  uint32_t magic = 0;
  if (!SaveCursor_U32(&c, &magic) || magic != KEYBIND_SAVE_MAGIC)
    return true;
  uint32_t count = 0;
  if (!SaveCursor_U32(&c, &count))
    return true;
  if (count > 4096)
    count = 4096;
  Input_ResetDefaults();
  for (uint32_t i = 0; i < count && c.ok; i++) {
    char id[64];
    int32_t primary = 0, secondary = 0;
    if (!SaveCursor_Str(&c, id, sizeof(id)) || !SaveCursor_I32(&c, &primary) ||
        !SaveCursor_I32(&c, &secondary))
      break;
    int action = Input_ActionFromId(id);
    if (action >= 0)
      Input_SetBindingKeys((InputAction)action, primary, secondary);
  }
  return true;
}

static bool SaveWriteWorldgen(World *world, uint32_t *len, unsigned char **data,
                              void *ud) {
  (void)ud;
  SaveBuf b;
  SaveBuf_Init(&b);
  SaveBuf_U32(&b, world->worldgenVersion);
  SaveBuf_U32(&b, world->depositScale);
  if (!b.ok) {
    SaveBuf_Free(&b);
    return false;
  }
  *data = b.data;
  *len = (uint32_t)b.len;
  return true;
}

static bool SaveReadWorldgen(World *world, const unsigned char *data,
                             uint32_t len, void *ud) {
  (void)ud;
  SaveCursor c = SaveCursor_Init(data, len);
  uint32_t version = 0;
  uint32_t scale = 0;
  if (!SaveCursor_U32(&c, &version) || !SaveCursor_U32(&c, &scale))
    return false;
  world->worldgenVersion = version;
  world->depositScale = scale;
  return true;
}

static bool SaveWriteTech(World *world, uint32_t *len, unsigned char **data,
                          void *ud) {
  (void)ud;
  *len = 0;
  *data = NULL;
  if (world->techTier == VOLT_ULV)
    return true;
  SaveBuf b;
  SaveBuf_Init(&b);
  SaveBuf_U32(&b, (uint32_t)world->techTier);
  if (!b.ok) {
    SaveBuf_Free(&b);
    return false;
  }
  *data = b.data;
  *len = (uint32_t)b.len;
  return true;
}

static bool SaveReadTech(World *world, const unsigned char *data, uint32_t len,
                         void *ud) {
  (void)ud;
  SaveCursor c = SaveCursor_Init(data, len);
  uint32_t tier = 0;
  if (!SaveCursor_U32(&c, &tier))
    return false;
  if (tier < VOLT_COUNT)
    world->techTier = (uint8_t)tier;
  return true;
}

static bool SaveWriteStackSize(World *world, uint32_t *len,
                               unsigned char **data, void *ud) {
  (void)ud;
  *len = 0;
  *data = NULL;
  if (world->stackSizeOverride == 0)
    return true;
  SaveBuf b;
  SaveBuf_Init(&b);
  SaveBuf_U32(&b, world->stackSizeOverride);
  if (!b.ok) {
    SaveBuf_Free(&b);
    return false;
  }
  *data = b.data;
  *len = (uint32_t)b.len;
  return true;
}

static bool SaveReadStackSize(World *world, const unsigned char *data,
                              uint32_t len, void *ud) {
  (void)ud;
  SaveCursor c = SaveCursor_Init(data, len);
  uint32_t size = 0;
  if (!SaveCursor_U32(&c, &size))
    return false;
  world->stackSizeOverride = size <= 2147483647u ? size : 0;
  return true;
}

static bool SaveWriteHomes(World *world, uint32_t *len, unsigned char **data,
                           void *ud) {
  (void)ud;
  *len = 0;
  *data = NULL;
  int count = world->homeCount;
  if (count <= 0)
    return true;
  if (count > WORLD_HOME_SLOTS)
    count = WORLD_HOME_SLOTS;
  SaveBuf b;
  SaveBuf_Init(&b);
  SaveBuf_U32(&b, (uint32_t)count);
  for (int i = 0; i < count; i++) {
    SaveBuf_Str(&b, world->homes[i].name);
    uint32_t bits[3];
    memcpy(&bits[0], &world->homes[i].x, sizeof(float));
    memcpy(&bits[1], &world->homes[i].y, sizeof(float));
    memcpy(&bits[2], &world->homes[i].z, sizeof(float));
    SaveBuf_U32(&b, bits[0]);
    SaveBuf_U32(&b, bits[1]);
    SaveBuf_U32(&b, bits[2]);
  }
  if (!b.ok) {
    SaveBuf_Free(&b);
    return false;
  }
  *data = b.data;
  *len = (uint32_t)b.len;
  return true;
}

static bool SaveReadHomes(World *world, const unsigned char *data, uint32_t len,
                          void *ud) {
  (void)ud;
  SaveCursor c = SaveCursor_Init(data, len);
  uint32_t count = 0;
  if (!SaveCursor_U32(&c, &count))
    return false;
  if (count > WORLD_HOME_SLOTS)
    count = WORLD_HOME_SLOTS;
  world->homeCount = 0;
  for (uint32_t i = 0; i < count; i++) {
    WorldHome *h = &world->homes[world->homeCount];
    if (!SaveCursor_Str(&c, h->name, sizeof(h->name)))
      return false;
    uint32_t bits[3];
    if (!SaveCursor_U32(&c, &bits[0]) || !SaveCursor_U32(&c, &bits[1]) ||
        !SaveCursor_U32(&c, &bits[2]))
      return false;
    memcpy(&h->x, &bits[0], sizeof(float));
    memcpy(&h->y, &bits[1], sizeof(float));
    memcpy(&h->z, &bits[2], sizeof(float));
    world->homeCount++;
  }
  return true;
}

static bool SaveWriteItemInstances(World *world, uint32_t *len,
                                   unsigned char **data, void *ud) {
  (void)world;
  (void)ud;
  *len = 0;
  *data = NULL;
  int count = ItemInstance_Count();
  if (count <= 0)
    return true;
  SaveBuf b;
  SaveBuf_Init(&b);
  SaveBuf_U32(&b, (uint32_t)count);
  for (int i = 0; i < count; i++) {
    const ItemInstanceKind *kind = ItemInstance_KindAt(i);
    SaveBuf_Str(&b, kind != NULL ? kind->name : "");
    SaveBuf_U32(&b, ItemInstance_IdAt(i));
    SaveBuf tmp;
    SaveBuf_Init(&tmp);
    if (kind != NULL && kind->serialize != NULL) {
      kind->serialize(ItemInstance_PayloadAt(i), &tmp);
    } else if (kind != NULL && kind->stackCount > 0) {
      const ItemStack *slots = ItemInstance_PayloadAt(i);
      for (int s = 0; s < kind->stackCount; s++)
        ItemStack_SaveToBuf(&tmp, &slots[s]);
    }
    SaveBuf_U32(&b, (uint32_t)tmp.len);
    if (tmp.len > 0)
      SaveBuf_Put(&b, tmp.data, tmp.len);
    SaveBuf_Free(&tmp);
  }
  if (!b.ok) {
    SaveBuf_Free(&b);
    return false;
  }
  *data = b.data;
  *len = (uint32_t)b.len;
  return true;
}

static bool SaveReadItemInstances(World *world, const unsigned char *data,
                                  uint32_t len, void *ud) {
  (void)world;
  (void)ud;
  SaveCursor c = SaveCursor_Init(data, len);
  uint32_t count = 0;
  if (!SaveCursor_U32(&c, &count))
    return false;
  ItemInstance_ClearAll();
  if (count > 4096)
    count = 4096;
  for (uint32_t i = 0; i < count; i++) {
    char kindName[64];
    uint32_t id = 0, blobLen = 0;
    if (!SaveCursor_Str(&c, kindName, sizeof(kindName)) ||
        !SaveCursor_U32(&c, &id) || !SaveCursor_U32(&c, &blobLen))
      return false;
    if ((size_t)(c.end - c.p) < blobLen) {
      c.ok = false;
      return false;
    }
    const unsigned char *blob = c.p;
    c.p += blobLen;
    void *payload = NULL;
    if (ItemInstance_Add(kindName, id, &payload) && payload != NULL) {
      const ItemInstanceKind *kind = ItemInstance_FindKind(kindName);
      if (kind != NULL && kind->deserialize != NULL) {
        SaveCursor sub = SaveCursor_Init(blob, blobLen);
        kind->deserialize(payload, &sub);
      } else if (kind != NULL && kind->stackCount > 0) {
        SaveCursor sub = SaveCursor_Init(blob, blobLen);
        ItemStack *slots = payload;
        for (int s = 0; s < kind->stackCount; s++)
          if (!ItemStack_LoadFromBuf(&sub, &slots[s]))
            break;
      }
    }
  }
  return true;
}

static bool SaveBuf_WriteFluidTanks(SaveBuf *b, int32_t x, int32_t y, int32_t z,
                                    const BlockFluidTank *tanks, int count) {
  SaveBuf_I32(b, x);
  SaveBuf_I32(b, y);
  SaveBuf_I32(b, z);
  SaveBuf_I32(b, (int32_t)count);
  for (int t = 0; t < count; t++) {
    Fluid *fl = tanks[t].id != FLUID_NONE ? Fluid_Get(tanks[t].id) : NULL;
    SaveBuf_Str(b, fl != NULL ? fl->name : "");
    if (World_SaveWriteVersion() >= 23) {
      SaveBuf_U128(b, tanks[t].amount);
      SaveBuf_U128(b, tanks[t].capacity);
    } else {
      SaveBuf_U32(b, (uint32_t)tanks[t].amount);
      SaveBuf_U32(b, (uint32_t)tanks[t].capacity);
    }
  }
  return b->ok;
}

static bool SaveBuf_WriteFluidState(SaveBuf *b, int32_t x, int32_t y, int32_t z,
                                    BlockState *st) {
  return SaveBuf_WriteFluidTanks(b, x, y, z, st->fluids, st->fluidCount);
}

static bool SaveStateRefHasFluidsAt(World *world, int32_t x, int32_t y,
                                    int32_t z) {
  for (int i = 0; i < world->saveStateCount; i++) {
    SaveStateRef *ref = &world->saveStates[i];
    if (ref->x == x && ref->y == y && ref->z == z && ref->state != NULL &&
        ref->state->fluidCount > 0)
      return true;
  }
  return false;
}

static bool SaveWriteBlockFluids(World *world, uint32_t *len,
                                 unsigned char **data, void *ud) {
  (void)ud;
  *len = 0;
  *data = NULL;
  SaveBuf b;
  SaveBuf_Init(&b);
  uint32_t fluidStateCount = 0;
  for (int i = 0; i < world->saveStateCount; i++)
    if (world->saveStates[i].state->fluidCount > 0)
      fluidStateCount++;
  for (int i = 0; i < world->savePendingFluidCount; i++) {
    PendingFluidState *ps = &world->savePendingFluids[i];
    if (ps->fluidCount > 0 &&
        !SaveStateRefHasFluidsAt(world, ps->x, ps->y, ps->z))
      fluidStateCount++;
  }
  if (fluidStateCount == 0)
    return true;
  SaveBuf_U32(&b, fluidStateCount);
  for (int i = 0; i < world->saveStateCount && b.ok; i++) {
    SaveStateRef *ref = &world->saveStates[i];
    if (ref->state->fluidCount <= 0)
      continue;
    SaveBuf_WriteFluidState(&b, ref->x, ref->y, ref->z, ref->state);
  }
  for (int i = 0; i < world->savePendingFluidCount && b.ok; i++) {
    PendingFluidState *ps = &world->savePendingFluids[i];
    if (ps->fluidCount <= 0 ||
        SaveStateRefHasFluidsAt(world, ps->x, ps->y, ps->z))
      continue;
    SaveBuf_WriteFluidTanks(&b, ps->x, ps->y, ps->z, ps->fluids,
                            ps->fluidCount);
  }
  if (!b.ok) {
    SaveBuf_Free(&b);
    return false;
  }
  *data = b.data;
  *len = (uint32_t)b.len;
  return true;
}

static bool PendingApplyTryEnter(World *world) {
  int expected = 0;
  return __atomic_compare_exchange_n(&world->pendingApplying, &expected, 1,
                                     false, __ATOMIC_ACQ_REL, __ATOMIC_RELAXED);
}

static void PendingApplyEnter(World *world) {
  while (!PendingApplyTryEnter(world)) {
#if defined(__x86_64__) || defined(__i386__)
    __builtin_ia32_pause();
#endif
  }
}

static void PendingApplyLeave(World *world) {
  __atomic_store_n(&world->pendingApplying, 0, __ATOMIC_RELEASE);
}

static bool SaveReadBlockFluids(World *world, const unsigned char *data,
                                uint32_t len, void *ud) {
  (void)ud;
  SaveCursor c = SaveCursor_Init(data, len);
  uint32_t fsc = 0;
  if (!SaveCursor_U32(&c, &fsc))
    return false;
  for (uint32_t fi = 0; fi < fsc; fi++) {
    int32_t x = 0, y = 0, z = 0, fc = 0;
    if (!SaveCursor_I32(&c, &x) || !SaveCursor_I32(&c, &y) ||
        !SaveCursor_I32(&c, &z) || !SaveCursor_I32(&c, &fc) || fc < 0)
      return false;
    int stored = gSaveLoadVersion >= 13 ? fc : SAVE_LEGACY_FLUID_TANKS_MAX;
    BlockFluidTank *tanks =
        stored > 0 ? calloc((size_t)stored, sizeof(BlockFluidTank)) : NULL;
    if (stored > 0 && tanks == NULL)
      return false;
    for (int t = 0; t < stored; t++) {
      if (gSaveLoadVersion >= 14) {
        char fname[64];
        if (!SaveCursor_Str(&c, fname, sizeof(fname))) {
          free(tanks);
          return false;
        }
        if (gSaveLoadVersion >= 23) {
          if (!SaveCursor_U128(&c, &tanks[t].amount) ||
              !SaveCursor_U128(&c, &tanks[t].capacity)) {
            free(tanks);
            return false;
          }
        } else {
          uint32_t amt = 0, cap = 0;
          if (!SaveCursor_U32(&c, &amt) || !SaveCursor_U32(&c, &cap)) {
            free(tanks);
            return false;
          }
          tanks[t].amount = amt;
          tanks[t].capacity = cap;
        }
        tanks[t].id = fname[0] != '\0' ? Fluid_FromName(fname) : FLUID_NONE;
      } else {
        uint16_t fid = 0;
        uint32_t amt = 0, cap = 0;
        if (!SaveCursor_U16(&c, &fid) || !SaveCursor_U32(&c, &amt) ||
            !SaveCursor_U32(&c, &cap)) {
          free(tanks);
          return false;
        }
        tanks[t].id = fid;
        tanks[t].amount = amt;
        tanks[t].capacity = cap;
      }
    }
    BlockState *fst = World_EnsureBlockState(world, x, y, z);
    if (fst) {
      if (!BlockStateEnsureFluids(fst, fc)) {
        free(tanks);
        return false;
      }
      fst->fluidCount = fc;
      int copy = fc < stored ? fc : stored;
      for (int t = 0; t < copy; t++)
        fst->fluids[t] = tanks[t];
      free(tanks);
    } else {
      PendingApplyEnter(world);
      if (world->pendingFluidCount == world->pendingFluidCap) {
        int nc = world->pendingFluidCap == 0 ? 16 : world->pendingFluidCap * 2;
        PendingFluidState *np = realloc(world->pendingFluids,
                                        (size_t)nc * sizeof(PendingFluidState));
        if (np) {
          world->pendingFluids = np;
          world->pendingFluidCap = nc;
        }
      }
      if (world->pendingFluidCount < world->pendingFluidCap) {
        PendingFluidState *ps =
            &world->pendingFluids[world->pendingFluidCount++];
        ps->x = x;
        ps->y = y;
        ps->z = z;
        ps->fluidCount = fc;
        ps->fluids = tanks;
      } else {
        free(tanks);
      }
      PendingApplyLeave(world);
    }
  }
  return c.ok;
}

static bool SaveBuf_WriteEnergyStorages(SaveBuf *b, int32_t x, int32_t y,
                                        int32_t z,
                                        const BlockEnergyStorage *storages,
                                        int count) {
  SaveBuf_I32(b, x);
  SaveBuf_I32(b, y);
  SaveBuf_I32(b, z);
  SaveBuf_I32(b, (int32_t)count);
  for (int t = 0; t < count; t++) {
    if (World_SaveWriteVersion() >= 22) {
      SaveBuf_U128(b, storages[t].amount);
      SaveBuf_U128(b, storages[t].capacity);
      SaveBuf_U128(b, storages[t].maxReceive);
      SaveBuf_U128(b, storages[t].maxExtract);
    } else {
      SaveBuf_U64(b, U128_ToU64(storages[t].amount));
      SaveBuf_U64(b, U128_ToU64(storages[t].capacity));
      SaveBuf_U64(b, U128_ToU64(storages[t].maxReceive));
      SaveBuf_U64(b, U128_ToU64(storages[t].maxExtract));
    }
  }
  return b->ok;
}

static bool SaveBuf_WriteEnergyState(SaveBuf *b, int32_t x, int32_t y,
                                     int32_t z, BlockState *st) {
  return SaveBuf_WriteEnergyStorages(b, x, y, z, st->energy, st->energyCount);
}

static bool SaveStateRefHasEnergyAt(World *world, int32_t x, int32_t y,
                                    int32_t z) {
  for (int i = 0; i < world->saveStateCount; i++) {
    SaveStateRef *ref = &world->saveStates[i];
    if (ref->x == x && ref->y == y && ref->z == z && ref->state != NULL &&
        ref->state->energyCount > 0)
      return true;
  }
  return false;
}

static bool SaveWriteBlockEnergy(World *world, uint32_t *len,
                                 unsigned char **data, void *ud) {
  (void)ud;
  *len = 0;
  *data = NULL;
  SaveBuf b;
  SaveBuf_Init(&b);
  uint32_t esc = 0;
  for (int i = 0; i < world->saveStateCount; i++)
    if (world->saveStates[i].state->energyCount > 0)
      esc++;
  for (int i = 0; i < world->savePendingEnergyCount; i++) {
    PendingEnergyState *ps = &world->savePendingEnergy[i];
    if (ps->energyCount > 0 &&
        !SaveStateRefHasEnergyAt(world, ps->x, ps->y, ps->z))
      esc++;
  }
  if (esc == 0)
    return true;
  SaveBuf_U32(&b, esc);
  for (int i = 0; i < world->saveStateCount && b.ok; i++) {
    SaveStateRef *ref = &world->saveStates[i];
    if (ref->state->energyCount <= 0)
      continue;
    SaveBuf_WriteEnergyState(&b, ref->x, ref->y, ref->z, ref->state);
  }
  for (int i = 0; i < world->savePendingEnergyCount && b.ok; i++) {
    PendingEnergyState *ps = &world->savePendingEnergy[i];
    if (ps->energyCount <= 0 ||
        SaveStateRefHasEnergyAt(world, ps->x, ps->y, ps->z))
      continue;
    SaveBuf_WriteEnergyStorages(&b, ps->x, ps->y, ps->z, ps->energy,
                                ps->energyCount);
  }
  if (!b.ok) {
    SaveBuf_Free(&b);
    return false;
  }
  *data = b.data;
  *len = (uint32_t)b.len;
  return true;
}

static bool SaveReadBlockEnergy(World *world, const unsigned char *data,
                                uint32_t len, void *ud) {
  (void)ud;
  SaveCursor c = SaveCursor_Init(data, len);
  uint32_t esc = 0;
  if (!SaveCursor_U32(&c, &esc))
    return false;
  for (uint32_t ei = 0; ei < esc; ei++) {
    int32_t x = 0, y = 0, z = 0, ec = 0;
    if (!SaveCursor_I32(&c, &x) || !SaveCursor_I32(&c, &y) ||
        !SaveCursor_I32(&c, &z) || !SaveCursor_I32(&c, &ec) || ec < 0)
      return false;
    int stored = gSaveLoadVersion >= 13 ? ec : BLOCK_ENERGY_STORAGES_MAX;
    BlockEnergyStorage *ebuf =
        stored > 0 ? calloc((size_t)stored, sizeof(BlockEnergyStorage)) : NULL;
    if (stored > 0 && ebuf == NULL)
      return false;
    for (int t = 0; t < stored; t++) {
      bool ok = true;
      if (gSaveLoadVersion >= 22)
        ok = SaveCursor_U128(&c, &ebuf[t].amount) &&
             SaveCursor_U128(&c, &ebuf[t].capacity) &&
             SaveCursor_U128(&c, &ebuf[t].maxReceive) &&
             SaveCursor_U128(&c, &ebuf[t].maxExtract);
      else {
        uint64_t v = 0;
        ok = true;
        if (ok && SaveCursor_U64(&c, &v))
          ebuf[t].amount = v;
        else
          ok = false;
        if (ok && SaveCursor_U64(&c, &v))
          ebuf[t].capacity = v;
        else
          ok = false;
        if (ok && SaveCursor_U64(&c, &v))
          ebuf[t].maxReceive = v;
        else
          ok = false;
        if (ok && SaveCursor_U64(&c, &v))
          ebuf[t].maxExtract = v;
        else
          ok = false;
      }
      if (!ok) {
        free(ebuf);
        return false;
      }
    }
    BlockState *st = World_EnsureBlockState(world, x, y, z);
    if (st) {
      if (!BlockStateEnsureEnergy(st, ec)) {
        free(ebuf);
        return false;
      }
      st->energyCount = ec;
      int copy = ec < stored ? ec : stored;
      for (int t = 0; t < copy; t++)
        st->energy[t] = ebuf[t];
      free(ebuf);
    } else {
      PendingApplyEnter(world);
      if (world->pendingEnergyCount == world->pendingEnergyCap) {
        int nc =
            world->pendingEnergyCap == 0 ? 16 : world->pendingEnergyCap * 2;
        PendingEnergyState *np = realloc(
            world->pendingEnergy, (size_t)nc * sizeof(PendingEnergyState));
        if (np) {
          world->pendingEnergy = np;
          world->pendingEnergyCap = nc;
        }
      }
      if (world->pendingEnergyCount < world->pendingEnergyCap) {
        PendingEnergyState *ps =
            &world->pendingEnergy[world->pendingEnergyCount++];
        ps->x = x;
        ps->y = y;
        ps->z = z;
        ps->energyCount = ec;
        ps->energy = ebuf;
      } else {
        free(ebuf);
      }
      PendingApplyLeave(world);
    }
  }
  return c.ok;
}

typedef struct {
  World *world;
  PendingFluidState *ps;
} PendingFluidApplyUd;

static void ApplyPendingFluidEdit(BlockState *st, void *ud) {
  PendingFluidApplyUd *u = ud;
  PendingFluidState *ps = u->ps;
  u->world->stateChanges++;
  if (!BlockStateEnsureFluids(st, ps->fluidCount))
    return;
  st->fluidCount = ps->fluidCount;
  for (int t = 0; t < ps->fluidCount; t++)
    st->fluids[t] = ps->fluids[t];
}

void World_ApplyPendingFluids(World *world) {
  if (!world->pendingFluids || world->pendingFluidCount <= 0)
    return;
  if (!PendingApplyTryEnter(world))
    return;
  int remain = 0;
  for (int i = 0; i < world->pendingFluidCount; i++) {
    PendingFluidState *ps = &world->pendingFluids[i];
    PendingFluidApplyUd ud = {world, ps};
    if (World_BlockStateEdit(world, ps->x, ps->y, ps->z, ApplyPendingFluidEdit,
                             &ud)) {
      free(ps->fluids);
      ps->fluids = NULL;
    } else {
      if (remain != i)
        world->pendingFluids[remain] = *ps;
      remain++;
    }
  }
  world->pendingFluidCount = remain;
  if (remain == 0) {
    free(world->pendingFluids);
    world->pendingFluids = NULL;
    world->pendingFluidCap = 0;
  }
  PendingApplyLeave(world);
}

typedef struct {
  World *world;
  PendingEnergyState *ps;
} PendingEnergyApplyUd;

static void ApplyPendingEnergyEdit(BlockState *st, void *ud) {
  PendingEnergyApplyUd *u = ud;
  PendingEnergyState *ps = u->ps;
  u->world->stateChanges++;
  if (!BlockStateEnsureEnergy(st, ps->energyCount))
    return;
  st->energyCount = ps->energyCount;
  for (int t = 0; t < ps->energyCount; t++)
    st->energy[t] = ps->energy[t];
}

void World_ApplyPendingEnergy(World *world) {
  if (!world->pendingEnergy || world->pendingEnergyCount <= 0)
    return;
  if (!PendingApplyTryEnter(world))
    return;
  int remain = 0;
  for (int i = 0; i < world->pendingEnergyCount; i++) {
    PendingEnergyState *ps = &world->pendingEnergy[i];
    PendingEnergyApplyUd ud = {world, ps};
    if (World_BlockStateEdit(world, ps->x, ps->y, ps->z, ApplyPendingEnergyEdit,
                             &ud)) {
      free(ps->energy);
      ps->energy = NULL;
    } else {
      if (remain != i)
        world->pendingEnergy[remain] = *ps;
      remain++;
    }
  }
  world->pendingEnergyCount = remain;
  if (remain == 0) {
    free(world->pendingEnergy);
    world->pendingEnergy = NULL;
    world->pendingEnergyCap = 0;
  }
  PendingApplyLeave(world);
}

static void SaveSlotKey(const MachineDef *m, int idx, char *out, size_t cap) {
  if (m == NULL || idx < 0 || idx >= m->slotCount) {
    snprintf(out, cap, "raw:%d", idx);
    return;
  }
  const MachineSlot *s = &m->slots[idx];
  const char *prefix = s->role == MACHINE_SLOT_INPUT           ? "in"
                       : s->role == MACHINE_SLOT_OUTPUT        ? "out"
                       : s->role == MACHINE_SLOT_AUX           ? "aux"
                       : s->role == MACHINE_SLOT_NONCONSUMABLE ? "nc"
                                                               : "none";
  const char *tag = s->acceptTag != NULL ? s->acceptTag : "";
  int ord = 0;
  for (int j = 0; j < idx; j++) {
    if (m->slots[j].role != s->role)
      continue;
    const char *tj = m->slots[j].acceptTag != NULL ? m->slots[j].acceptTag : "";
    if (strcmp(tj, tag) == 0)
      ord++;
  }
  snprintf(out, cap, "%s:%s:%d", prefix, tag, ord);
}

static void ApplySavedSlots(BlockState *st, const ItemStack *saved,
                            char (*keys)[SAVE_SLOT_KEY_MAX], int32_t savedCount,
                            const MachineDef *def) {
  if (st == NULL || saved == NULL || savedCount <= 0)
    return;
  int defCount = def != NULL ? def->slotCount : 0;
  if (keys == NULL) {
    BlockState_EnsureSlots(st, savedCount);
    for (int s = 0; s < savedCount && s < st->slotCount; s++)
      st->slots[s] = saved[s];
    st->version++;
    return;
  }
  char (*defKeys)[SAVE_SLOT_KEY_MAX] = NULL;
  if (defCount > 0) {
    defKeys = malloc((size_t)defCount * sizeof(*defKeys));
    if (defKeys != NULL)
      for (int i = 0; i < defCount; i++)
        SaveSlotKey(def, i, defKeys[i], sizeof(defKeys[i]));
  }
  int need = defCount > savedCount ? defCount : savedCount;
  BlockState_EnsureSlots(st, need);
  int overflow = st->slotCount > defCount ? st->slotCount : defCount;
  for (int s = 0; s < savedCount; s++) {
    const ItemStack *stack = &saved[s];
    if (stack->count == 0 || stack->id == ITEM_NONE)
      continue;
    ItemStack carry = *stack;
    int target = -1;
    if (defKeys != NULL) {
      for (int i = 0; i < defCount; i++) {
        if (strcmp(defKeys[i], keys[s]) == 0) {
          target = i;
          break;
        }
      }
    }
    if (target >= 0 && target < st->slotCount) {
      ItemStack *dst = &st->slots[target];
      if (dst->count == 0 || dst->id == ITEM_NONE) {
        *dst = carry;
        continue;
      }
      bool mergeable =
          dst->id == carry.id && dst->fluid.id == carry.fluid.id &&
          (carry.fluid.id == 0 || dst->fluid.amount == carry.fluid.amount) &&
          dst->durability == 0 && carry.durability == 0 &&
          dst->instanceId == 0 && carry.instanceId == 0;
      if (mergeable) {
        uint64_t maxStack = (uint64_t)ItemStack_Max(carry.id);
        U128 space = maxStack > dst->count ? (U128)maxStack - dst->count : 0;
        U128 move = carry.count < space ? carry.count : space;
        dst->count += move;
        carry.count -= move;
        if (carry.count == 0)
          continue;
      }
    }
    if (BlockState_EnsureSlots(st, overflow + 1) && overflow < st->slotCount)
      st->slots[overflow] = carry;
    overflow++;
  }
  st->version++;
  free(defKeys);
}

typedef struct {
  World *world;
  PendingBlockState *ps;
  BlockId loadId;
  const MachineDef *def;
} PendingBlockApplyUd;

static void ApplyPendingBlockStateEdit(BlockState *st, void *ud) {
  PendingBlockApplyUd *u = ud;
  PendingBlockState *ps = u->ps;
  u->world->stateChanges++;
  st->progress = ps->progress;
  ApplySavedSlots(st, ps->slots, ps->slotKeys, ps->slotCount, u->def);
  if (BlockStateEnsureKV(st, ps->kvCount)) {
    memcpy(st->kv, ps->kv, sizeof(BlockKV) * (size_t)ps->kvCount);
    st->kvCount = ps->kvCount;
  }
  BlockType *loadBt = Block_GetType(u->loadId);
  if (loadBt != NULL && loadBt->onLoad != NULL)
    loadBt->onLoad(u->world, ps->x, ps->y, ps->z, u->loadId, st,
                   ps->schemaVersion);
}

void World_ApplyPendingBlockStates(World *world) {
  if (!world->pendingBlockStates || world->pendingBlockStateCount <= 0)
    return;
  if (!PendingApplyTryEnter(world))
    return;
  int remain = 0;
  for (int i = 0; i < world->pendingBlockStateCount; i++) {
    PendingBlockState *ps = &world->pendingBlockStates[i];
    BlockId loadId = (BlockId)World_GetBlock(world, ps->x, ps->y, ps->z);
    PendingBlockApplyUd ud = {world, ps, loadId, Block_GetMachineDef(loadId)};
    if (World_BlockStateEdit(world, ps->x, ps->y, ps->z,
                             ApplyPendingBlockStateEdit, &ud)) {
      World_EnsureBlockRuntimeState(world, ps->x, ps->y, ps->z, loadId);
      World_MarkDirty(world, ps->x, ps->y, ps->z);
      free(ps->slots);
      ps->slots = NULL;
      free(ps->slotKeys);
      ps->slotKeys = NULL;
      free(ps->kv);
      ps->kv = NULL;
    } else {
      if (remain != i)
        world->pendingBlockStates[remain] = *ps;
      remain++;
    }
  }
  world->pendingBlockStateCount = remain;
  if (remain == 0) {
    free(world->pendingBlockStates);
    world->pendingBlockStates = NULL;
    world->pendingBlockStateCap = 0;
  }
  PendingApplyLeave(world);
}

static bool SaveWritePlaytime(World *world, uint32_t *len, unsigned char **data,
                              void *ud) {
  (void)ud;
  *len = 0;
  *data = NULL;
  SaveBuf b;
  SaveBuf_Init(&b);
  SaveBuf_U64(&b, world->playTicks);
  SaveBuf_U64(&b, (uint64_t)(World_RealPlaySeconds(world) * 1000.0));
  if (!b.ok) {
    SaveBuf_Free(&b);
    return false;
  }
  *data = b.data;
  *len = (uint32_t)b.len;
  return true;
}

static bool SaveReadPlaytime(World *world, const unsigned char *data,
                             uint32_t len, void *ud) {
  (void)ud;
  SaveCursor c = SaveCursor_Init(data, len);
  uint64_t ticks = 0;
  uint64_t ms = 0;
  if (!SaveCursor_U64(&c, &ticks) || !SaveCursor_U64(&c, &ms))
    return false;
  world->playTicks = ticks;
  world->playSeconds = (double)ms / 1000.0;
  world->playSessionStartUs = Platform_NowMicros();
  return true;
}

void World_InitSaveSections(void) {
  World_RegisterSaveSection("block_fluids", SaveWriteBlockFluids,
                            SaveReadBlockFluids, NULL);
  World_RegisterSaveSection("block_energy", SaveWriteBlockEnergy,
                            SaveReadBlockEnergy, NULL);
  World_RegisterSaveSection("settings", SaveWriteSettings, SaveReadSettings,
                            NULL);
  World_RegisterSaveSection("tech", SaveWriteTech, SaveReadTech, NULL);
  World_RegisterSaveSection("stacksize", SaveWriteStackSize, SaveReadStackSize,
                            NULL);
  World_RegisterSaveSection("homes", SaveWriteHomes, SaveReadHomes, NULL);
  World_RegisterSaveSection("item_instances", SaveWriteItemInstances,
                            SaveReadItemInstances, NULL);
  World_RegisterSaveSection("playtime", SaveWritePlaytime, SaveReadPlaytime,
                            NULL);
  World_RegisterSaveSection("worldgen", SaveWriteWorldgen, SaveReadWorldgen,
                            NULL);
}

bool World_RegisterSaveSection(const char *name, WorldSaveSectionWriteFn write,
                               WorldSaveSectionReadFn read, void *ud) {
  if (name == NULL || name[0] == '\0' || gSaveSectionCount >= MAX_SAVE_SECTIONS)
    return false;
  for (int i = 0; i < gSaveSectionCount; i++)
    if (strcmp(gSaveSections[i].name, name) == 0) {
      gSaveSections[i] = (SaveSectionDef){name, write, read, ud};
      return true;
    }
  gSaveSections[gSaveSectionCount++] = (SaveSectionDef){name, write, read, ud};
  return true;
}

#define SAVE_HEADER_SIZE (8 + 4 + 4)
#define SAVE_RECORD_SIZE_V4 (4 + 4 + 4 + 2)
#define SAVE_PLAYER_SIZE (4 * 5)
#define SAVE_ITEM_SIZE_V4 (2 + 1)

typedef struct {
  int32_t x, y, z;
  int32_t progress;
  int32_t slotCount;
  ItemStack *slots;
  char (*slotKeys)[SAVE_SLOT_KEY_MAX];
  int32_t kvCount;
  BlockKV *kv;
  int32_t schemaVersion;
} StateRec;

static bool WriteStr(FILE *f, const char *s) {
  if (s == NULL)
    s = "";
  uint16_t len = (uint16_t)strlen(s);
  return fwrite(&len, 2, 1, f) == 1 && fwrite(s, 1, len, f) == len;
}

static bool ReadStr(const unsigned char **pp, const unsigned char *end,
                    char *out, size_t cap) {
  const unsigned char *p = *pp;
  if (p > end || (size_t)(end - p) < 2)
    return false;
  uint16_t len = 0;
  memcpy(&len, p, 2);
  p += 2;
  if (p > end || (size_t)(end - p) < len)
    return false;
  size_t n = len < cap - 1 ? len : cap - 1;
  if (n > 0)
    memcpy(out, p, n);
  out[n] = 0;
  p += len;
  *pp = p;
  return true;
}

static uint32_t gSaveWriteVersion = SAVE_VERSION;

uint32_t World_SaveWriteVersion(void) { return gSaveWriteVersion; }

void World_SaveSetWriteVersion(uint32_t version) {
  gSaveWriteVersion = version <= SAVE_VERSION ? version : SAVE_VERSION;
}

static bool SaveFileCopy(const char *from, const char *to) {
  FILE *in = fopen(from, "rb");
  if (in == NULL)
    return false;
  FILE *out = fopen(to, "wb");
  if (out == NULL) {
    fclose(in);
    return false;
  }
  char buf[64 * 1024];
  bool ok = true;
  size_t n;
  while ((n = fread(buf, 1, sizeof(buf), in)) > 0)
    if (fwrite(buf, 1, n, out) != n) {
      ok = false;
      break;
    }
  if (ferror(in))
    ok = false;
  fclose(in);
  if (fclose(out) != 0)
    ok = false;
  if (!ok)
    remove(to);
  return ok;
}

static void World_RotateSaveBackups(const char *path) {
  char from[512];
  char to[512];
  snprintf(from, sizeof(from), "%s.bak%d", path, SAVE_BACKUP_COUNT);
  remove(from);
  for (int i = SAVE_BACKUP_COUNT - 1; i >= 1; i--) {
    snprintf(from, sizeof(from), "%s.bak%d", path, i);
    FILE *probe = fopen(from, "rb");
    if (probe == NULL)
      continue;
    fclose(probe);
    snprintf(to, sizeof(to), "%s.bak%d", path, i + 1);
    Platform_ReplaceFile(from, to);
  }
  snprintf(to, sizeof(to), "%s.bak1", path);
  SaveFileCopy(path, to);
}

uint32_t World_SaveLoadVersion(void) { return gSaveLoadVersion; }

void World_DebugSetSaveVersion(uint32_t v) { gSaveWriteVersion = v; }

static bool WriteStack(FILE *f, const ItemStack *s) {
  const char *name =
      (s != NULL && s->id != ITEM_NONE) ? Item_Get(s->id)->name : "";
  U128 count = (s != NULL) ? s->count : 0;
  const char *fname =
      (s && s->fluid.id != 0) ? Fluid_Get(s->fluid.id)->name : "";
  U128 famt = s ? s->fluid.amount : 0;
  uint16_t dur = s ? s->durability : 0;
  uint32_t inst = s ? s->instanceId : 0;
  bool ok = WriteStr(f, name);
  if (ok) {
    if (gSaveWriteVersion >= 21) {
      uint64_t lo = (uint64_t)count;
      uint64_t hi = (uint64_t)(count >> 64);
      ok = fwrite(&lo, sizeof(lo), 1, f) == 1 &&
           fwrite(&hi, sizeof(hi), 1, f) == 1;
    } else {
      uint64_t legacy = U128_ToU64(count);
      ok = fwrite(&legacy, sizeof(legacy), 1, f) == 1;
    }
  }
  if (gSaveWriteVersion >= 23) {
    uint64_t lo = (uint64_t)famt;
    uint64_t hi = (uint64_t)(famt >> 64);
    ok = ok && WriteStr(f, fname) && fwrite(&lo, sizeof(lo), 1, f) == 1 &&
         fwrite(&hi, sizeof(hi), 1, f) == 1;
  } else {
    uint64_t legacy = U128_ToU64(famt);
    ok = ok && WriteStr(f, fname) && fwrite(&legacy, sizeof(legacy), 1, f) == 1;
  }
  if (ok && gSaveWriteVersion >= 15)
    ok = fwrite(&dur, sizeof(dur), 1, f) == 1;
  if (ok && gSaveWriteVersion >= 18)
    ok = fwrite(&inst, sizeof(inst), 1, f) == 1;
  return ok;
}

static bool ReadStackV4(const unsigned char **pp, const unsigned char *end,
                        ItemStack *s) {
  const unsigned char *p = *pp;
  if ((size_t)(end - p) < SAVE_ITEM_SIZE_V4)
    return false;
  uint16_t id;
  uint8_t count;
  memcpy(&id, p, 2);
  p += 2;
  count = *p;
  p += 1;
  s->id = id;
  s->count = count;
  s->fluid.id = 0;
  s->fluid.amount = 0;
  s->instanceId = 0;
  *pp = p;
  return true;
}

static bool ReadStackV7(const unsigned char **pp, const unsigned char *end,
                        ItemStack *s) {
  char name[64];
  if (!ReadStr(pp, end, name, sizeof(name)))
    return false;
  if ((size_t)(end - *pp) < 1)
    return false;
  uint8_t count = **pp;
  (*pp)++;
  s->id = name[0] ? Item_FromName(name) : ITEM_NONE;
  s->count = (s->id == ITEM_NONE) ? 0 : count;
  s->fluid.id = 0;
  s->fluid.amount = 0;
  s->instanceId = 0;
  return true;
}

static bool ReadStack(const unsigned char **pp, const unsigned char *end,
                      ItemStack *s) {
  char name[64];
  if (!ReadStr(pp, end, name, sizeof(name)))
    return false;
  if ((size_t)(end - *pp) < 1)
    return false;
  uint8_t count = **pp;
  (*pp)++;
  char fname[64] = {0};
  uint32_t famt = 0;
  if (!ReadStr(pp, end, fname, sizeof(fname)))
    return false;
  if ((size_t)(end - *pp) < 4)
    return false;
  memcpy(&famt, *pp, 4);
  (*pp) += 4;
  s->id = name[0] ? Item_FromName(name) : ITEM_NONE;
  s->count = (s->id == ITEM_NONE) ? 0 : count;
  s->fluid.id = (fname[0] && s->id != ITEM_NONE) ? Fluid_FromName(fname) : 0;
  s->fluid.amount = (s->fluid.id != 0) ? famt : 0;
  s->instanceId = 0;
  return true;
}

static void NormalizeDurability(ItemStack *s) {
  if (s == NULL || s->count == 0 || s->id == ITEM_NONE)
    return;
  Item *it = Item_Get(s->id);
  if (it != NULL && it->durability > 0 && s->durability == 0)
    s->durability = it->durability;
}

static bool ReadStackV11(const unsigned char **pp, const unsigned char *end,
                         ItemStack *s) {
  char name[64];
  if (!ReadStr(pp, end, name, sizeof(name)))
    return false;
  U128 count = 0;
  if (gSaveLoadVersion >= 21) {
    if ((size_t)(end - *pp) < 16)
      return false;
    uint64_t lo = 0, hi = 0;
    memcpy(&lo, *pp, 8);
    *pp += 8;
    memcpy(&hi, *pp, 8);
    *pp += 8;
    count = ((U128)hi << 64) | (U128)lo;
  } else {
    if ((size_t)(end - *pp) < sizeof(uint64_t))
      return false;
    uint64_t legacy = 0;
    memcpy(&legacy, *pp, sizeof(legacy));
    (*pp) += sizeof(legacy);
    count = legacy;
  }
  char fname[64] = {0};
  if (!ReadStr(pp, end, fname, sizeof(fname)))
    return false;
  if ((size_t)(end - *pp) < sizeof(uint64_t))
    return false;
  U128 famt = 0;
  if (gSaveLoadVersion >= 23) {
    if ((size_t)(end - *pp) < 16)
      return false;
    uint64_t lo = 0, hi = 0;
    memcpy(&lo, *pp, 8);
    *pp += 8;
    memcpy(&hi, *pp, 8);
    *pp += 8;
    famt = ((U128)hi << 64) | (U128)lo;
  } else {
    uint64_t legacy = 0;
    memcpy(&legacy, *pp, sizeof(legacy));
    (*pp) += sizeof(legacy);
    famt = legacy;
  }
  s->id = name[0] ? Item_FromName(name) : ITEM_NONE;
  s->count = (s->id == ITEM_NONE) ? 0 : count;
  s->fluid.id = (fname[0] && s->id != ITEM_NONE) ? Fluid_FromName(fname) : 0;
  s->fluid.amount = (s->fluid.id != 0) ? famt : 0;
  s->durability = 0;
  s->instanceId = 0;
  if (gSaveLoadVersion >= 15) {
    if ((size_t)(end - *pp) < sizeof(uint16_t))
      return false;
    uint16_t dur = 0;
    memcpy(&dur, *pp, sizeof(dur));
    *pp += sizeof(dur);
    s->durability = dur;
  }
  if (gSaveLoadVersion >= 18) {
    if ((size_t)(end - *pp) < sizeof(uint32_t))
      return false;
    memcpy(&s->instanceId, *pp, sizeof(uint32_t));
    *pp += sizeof(uint32_t);
  } else if (s->id != ITEM_NONE && s->durability != 0) {
    Item *it = Item_Get(s->id);
    if (it != NULL && it->instanceKind != NULL && it->durability == 0) {
      s->instanceId = s->durability;
      s->durability = 0;
    }
  }
  return true;
}

static bool SaveWriteStateRecord(FILE *f, int32_t x, int32_t y, int32_t z,
                                 BlockId saveId, BlockState *st,
                                 const PendingBlockState *pending) {
  int32_t progress = st->progress;
  int32_t slotCount = st->slotCount;
  int32_t kvCount = st->kvCount;
  BlockType *saveBt = pending != NULL ? NULL : Block_GetType(saveId);
  int32_t schemaVersion = pending != NULL
                              ? pending->schemaVersion
                              : (saveBt != NULL ? saveBt->schemaVersion : 0);
  bool ok = fwrite(&x, 4, 1, f) == 1 && fwrite(&y, 4, 1, f) == 1 &&
            fwrite(&z, 4, 1, f) == 1 && fwrite(&progress, 4, 1, f) == 1 &&
            fwrite(&slotCount, 4, 1, f) == 1;
  {
    const MachineDef *saveDef =
        pending != NULL ? NULL : Block_GetMachineDef(saveId);
    for (int s = 0; ok && s < st->slotCount; s++) {
      if (gSaveWriteVersion >= 19) {
        char key[SAVE_SLOT_KEY_MAX];
        if (pending != NULL && pending->slotKeys != NULL) {
          snprintf(key, sizeof(key), "%s", pending->slotKeys[s]);
        } else {
          SaveSlotKey(saveDef, s, key, sizeof(key));
        }
        ok = ok && WriteStr(f, key);
      }
      ok = ok && WriteStack(f, &st->slots[s]);
    }
  }
  ok = ok && fwrite(&kvCount, 4, 1, f) == 1;
  for (int k = 0; ok && k < st->kvCount; k++) {
    BlockKV *e = &st->kv[k];
    int32_t type = e->type, b = e->b;
    ok = ok && fwrite(e->key, 1, BLOCK_KV_KEY_MAX, f) == BLOCK_KV_KEY_MAX &&
         fwrite(&type, 4, 1, f) == 1 && fwrite(&e->i, 4, 1, f) == 1 &&
         fwrite(&e->f, 4, 1, f) == 1 && fwrite(&b, 4, 1, f) == 1 &&
         fwrite(e->s, 1, BLOCK_KV_STR_MAX, f) == BLOCK_KV_STR_MAX;
  }
  ok = ok && fwrite(&schemaVersion, 4, 1, f) == 1;
  return ok;
}

static PendingBlockState *CopyPendingBlockStates(World *world, int *outCount) {
  PendingApplyEnter(world);
  int count = world->pendingBlockStateCount;
  PendingBlockState *copy =
      count > 0 ? calloc((size_t)count, sizeof(PendingBlockState)) : NULL;
  bool ok = count <= 0 || copy != NULL;
  for (int i = 0; ok && i < count; i++) {
    PendingBlockState *src = &world->pendingBlockStates[i];
    PendingBlockState *dst = &copy[i];
    *dst = *src;
    dst->slots = NULL;
    dst->slotKeys = NULL;
    dst->kv = NULL;
    if (src->slotCount > 0 && src->slots != NULL) {
      dst->slots = malloc((size_t)src->slotCount * sizeof(ItemStack));
      if (dst->slots == NULL) {
        ok = false;
        break;
      }
      memcpy(dst->slots, src->slots,
             (size_t)src->slotCount * sizeof(ItemStack));
    }
    if (src->slotCount > 0 && src->slotKeys != NULL) {
      dst->slotKeys = malloc((size_t)src->slotCount * sizeof(*dst->slotKeys));
      if (dst->slotKeys == NULL) {
        ok = false;
        break;
      }
      memcpy(dst->slotKeys, src->slotKeys,
             (size_t)src->slotCount * sizeof(*dst->slotKeys));
    }
    if (src->kvCount > 0 && src->kv != NULL) {
      dst->kv = malloc((size_t)src->kvCount * sizeof(BlockKV));
      if (dst->kv == NULL) {
        ok = false;
        break;
      }
      memcpy(dst->kv, src->kv, (size_t)src->kvCount * sizeof(BlockKV));
    }
  }
  PendingApplyLeave(world);
  if (!ok) {
    for (int i = 0; i < count; i++) {
      free(copy[i].slots);
      free(copy[i].slotKeys);
      free(copy[i].kv);
    }
    free(copy);
    *outCount = 0;
    return NULL;
  }
  *outCount = count;
  return copy;
}

static PendingFluidState *CopyPendingFluids(World *world, int *outCount) {
  PendingApplyEnter(world);
  int count = world->pendingFluidCount;
  PendingFluidState *copy =
      count > 0 ? calloc((size_t)count, sizeof(PendingFluidState)) : NULL;
  bool ok = count <= 0 || copy != NULL;
  for (int i = 0; ok && i < count; i++) {
    PendingFluidState *src = &world->pendingFluids[i];
    PendingFluidState *dst = &copy[i];
    *dst = *src;
    dst->fluids = NULL;
    if (src->fluidCount > 0 && src->fluids != NULL) {
      dst->fluids = malloc((size_t)src->fluidCount * sizeof(BlockFluidTank));
      if (dst->fluids == NULL) {
        ok = false;
        break;
      }
      memcpy(dst->fluids, src->fluids,
             (size_t)src->fluidCount * sizeof(BlockFluidTank));
    }
  }
  PendingApplyLeave(world);
  if (!ok) {
    for (int i = 0; i < count; i++)
      free(copy[i].fluids);
    free(copy);
    *outCount = 0;
    return NULL;
  }
  *outCount = count;
  return copy;
}

static PendingEnergyState *CopyPendingEnergy(World *world, int *outCount) {
  PendingApplyEnter(world);
  int count = world->pendingEnergyCount;
  PendingEnergyState *copy =
      count > 0 ? calloc((size_t)count, sizeof(PendingEnergyState)) : NULL;
  bool ok = count <= 0 || copy != NULL;
  for (int i = 0; ok && i < count; i++) {
    PendingEnergyState *src = &world->pendingEnergy[i];
    PendingEnergyState *dst = &copy[i];
    *dst = *src;
    dst->energy = NULL;
    if (src->energyCount > 0 && src->energy != NULL) {
      dst->energy =
          malloc((size_t)src->energyCount * sizeof(BlockEnergyStorage));
      if (dst->energy == NULL) {
        ok = false;
        break;
      }
      memcpy(dst->energy, src->energy,
             (size_t)src->energyCount * sizeof(BlockEnergyStorage));
    }
  }
  PendingApplyLeave(world);
  if (!ok) {
    for (int i = 0; i < count; i++)
      free(copy[i].energy);
    free(copy);
    *outCount = 0;
    return NULL;
  }
  *outCount = count;
  return copy;
}

static void FreePendingCopies(PendingBlockState *states, int stateCount,
                              PendingFluidState *fluids, int fluidCount,
                              PendingEnergyState *energy, int energyCount) {
  for (int i = 0; i < stateCount; i++) {
    free(states[i].slots);
    free(states[i].slotKeys);
    free(states[i].kv);
  }
  free(states);
  for (int i = 0; i < fluidCount; i++)
    free(fluids[i].fluids);
  free(fluids);
  for (int i = 0; i < energyCount; i++)
    free(energy[i].energy);
  free(energy);
}

bool World_Save(World *world, Vector3 playerPos, float yaw, float pitch,
                const char *path, const ItemStack *mainInv, int mainInvCount,
                const ItemStack *craftInv, int craftInvCount,
                const ItemStack *cursor, int hotbarSlot) {
  char tmpPath[512];
  snprintf(tmpPath, sizeof(tmpPath), "%s.tmp", path);

  int pendStateCount = 0, pendFluidCount = 0, pendEnergyCount = 0;
  PendingBlockState *pendStates =
      CopyPendingBlockStates(world, &pendStateCount);
  PendingFluidState *pendFluids = CopyPendingFluids(world, &pendFluidCount);
  PendingEnergyState *pendEnergy = CopyPendingEnergy(world, &pendEnergyCount);

  WORLD_LOCK(world);
  uint32_t version = gSaveWriteVersion;
  uint32_t editCount = (uint32_t)world->editCount;
  uint64_t seed = world->seed;
  Edit *editsCopy = NULL;
  if (editCount > 0) {
    editsCopy = malloc((size_t)editCount * sizeof(Edit));
    if (editsCopy != NULL)
      memcpy(editsCopy, world->edits, (size_t)editCount * sizeof(Edit));
    else
      editCount = 0;
  }
  World_CollectSaveRefs(world, pendStates, pendStateCount);
  BlockState **origStates = NULL;
  BlockState **snapStates = NULL;
  bool snapOk = true;
  if (world->saveStateCount > 0) {
    origStates = malloc((size_t)world->saveStateCount * sizeof(BlockState *));
    snapStates = malloc((size_t)world->saveStateCount * sizeof(BlockState *));
    snapOk = origStates != NULL && snapStates != NULL;
    if (snapOk) {
      memset(snapStates, 0,
             (size_t)world->saveStateCount * sizeof(BlockState *));
      for (int i = 0; snapOk && i < world->saveStateCount; i++) {
        SaveStateRef *ref = &world->saveStates[i];
        BlockState *orig = ref->state;
        origStates[i] = orig;
        if (ref->pending == NULL && world->schedulingEnabled) {
          BlockType *bt = Block_GetType(ref->id);
          if (bt != NULL && bt->onSave != NULL)
            bt->onSave(world, ref->x, ref->y, ref->z, ref->id, orig);
        }
        BlockState *snap = calloc(1, sizeof(BlockState));
        if (snap == NULL) {
          snapOk = false;
          break;
        }
        snapStates[i] = snap;
        if (ref->pending != NULL) {
          snap->progress = ref->pending->progress;
          if (ref->pending->slotCount > 0 && ref->pending->slots != NULL) {
            if (!BlockState_EnsureSlots(snap, ref->pending->slotCount)) {
              snapOk = false;
              break;
            }
            snap->slotCount = ref->pending->slotCount;
            memcpy(snap->slots, ref->pending->slots,
                   (size_t)ref->pending->slotCount * sizeof(ItemStack));
          }
          if (ref->pending->kvCount > 0 && ref->pending->kv != NULL) {
            if (!BlockStateEnsureKV(snap, ref->pending->kvCount)) {
              snapOk = false;
              break;
            }
            snap->kvCount = ref->pending->kvCount;
            memcpy(snap->kv, ref->pending->kv,
                   (size_t)ref->pending->kvCount * sizeof(BlockKV));
          }
        } else {
          snap->progress = orig->progress;
          if (orig->slotCount > 0) {
            if (!BlockState_EnsureSlots(snap, orig->slotCount)) {
              snapOk = false;
              break;
            }
            memcpy(snap->slots, orig->slots,
                   (size_t)orig->slotCount * sizeof(ItemStack));
          }
          if (orig->kvCount > 0) {
            if (!BlockStateEnsureKV(snap, orig->kvCount)) {
              snapOk = false;
              break;
            }
            snap->kvCount = orig->kvCount;
            memcpy(snap->kv, orig->kv, (size_t)orig->kvCount * sizeof(BlockKV));
          }
          if (orig->fluidCount > 0) {
            if (!BlockStateEnsureFluids(snap, orig->fluidCount)) {
              snapOk = false;
              break;
            }
            memcpy(snap->fluids, orig->fluids,
                   (size_t)orig->fluidCount * sizeof(BlockFluidTank));
          }
          if (orig->energyCount > 0) {
            if (!BlockStateEnsureEnergy(snap, orig->energyCount)) {
              snapOk = false;
              break;
            }
            memcpy(snap->energy, orig->energy,
                   (size_t)orig->energyCount * sizeof(BlockEnergyStorage));
          }
        }
      }
    }
  }
  if (!snapOk) {
    if (snapStates != NULL)
      for (int i = 0; i < world->saveStateCount; i++)
        BlockStateFree(snapStates[i]);
    free(snapStates);
    free(origStates);
    free(editsCopy);
    FreePendingCopies(pendStates, pendStateCount, pendFluids, pendFluidCount,
                      pendEnergy, pendEnergyCount);
    WORLD_UNLOCK(world);
    return false;
  }
  for (int i = 0; i < world->saveStateCount; i++)
    world->saveStates[i].state = snapStates[i];
  WORLD_UNLOCK(world);

  FILE *f = fopen(tmpPath, "wb");
  if (f == NULL) {
    WORLD_LOCK(world);
    for (int i = 0; i < world->saveStateCount; i++) {
      world->saveStates[i].state = origStates[i];
      BlockStateFree(snapStates[i]);
    }
    free(snapStates);
    free(origStates);
    World_FreeSaveRefs(world);
    WORLD_UNLOCK(world);
    free(editsCopy);
    FreePendingCopies(pendStates, pendStateCount, pendFluids, pendFluidCount,
                      pendEnergy, pendEnergyCount);
    return false;
  }

  bool ok = true;
  ok = ok && fwrite(SAVE_MAGIC, 1, 8, f) == 8;
  ok = ok && fwrite(&version, 4, 1, f) == 1;
  if (gSaveWriteVersion >= 12)
    ok = ok && fwrite(&seed, 8, 1, f) == 1;
  ok = ok && fwrite(&editCount, 4, 1, f) == 1;

  for (int i = 0; ok && i < (int)editCount; i++) {
    int32_t x = editsCopy[i].x;
    int32_t y = editsCopy[i].y;
    int32_t z = editsCopy[i].z;
    BlockType *bt = Block_GetType(editsCopy[i].id);
    const char *name = (bt != NULL && bt->name != NULL) ? bt->name : "Air";
    ok = ok && fwrite(&x, 4, 1, f) == 1 && fwrite(&y, 4, 1, f) == 1 &&
         fwrite(&z, 4, 1, f) == 1 && WriteStr(f, name);
  }

  float pos[5] = {playerPos.x, playerPos.y, playerPos.z, yaw, pitch};
  ok = ok && fwrite(pos, 4, 5, f) == 5;

  int32_t mic = mainInvCount, cic = craftInvCount, hs = hotbarSlot;
  ok = ok && fwrite(&mic, 4, 1, f) == 1 && fwrite(&cic, 4, 1, f) == 1;
  for (int i = 0; ok && i < mainInvCount; i++)
    ok = ok && WriteStack(f, &mainInv[i]);
  for (int i = 0; ok && i < craftInvCount; i++)
    ok = ok && WriteStack(f, &craftInv[i]);
  ItemStack emptyCursor = {0};
  ok = ok && WriteStack(f, cursor != NULL ? cursor : &emptyCursor);
  ok = ok && fwrite(&hs, 4, 1, f) == 1;

  uint32_t stateCount = (uint32_t)world->saveStateCount;
  ok = ok && fwrite(&stateCount, 4, 1, f) == 1;

  for (int i = 0; ok && i < world->saveStateCount; i++) {
    SaveStateRef *ref = &world->saveStates[i];
    ok = SaveWriteStateRecord(f, ref->x, ref->y, ref->z, ref->id, ref->state,
                              ref->pending);
  }

  uint32_t auxCount = (uint32_t)world->saveAuxCount;
  ok = ok && fwrite(&auxCount, 4, 1, f) == 1;
  for (int i = 0; ok && i < world->saveAuxCount; i++) {
    SaveAuxRef *ref = &world->saveAuxRefs[i];
    int32_t x = ref->x, y = ref->y, z = ref->z;
    uint16_t aux = ref->aux;
    ok = ok && fwrite(&x, 4, 1, f) == 1 && fwrite(&y, 4, 1, f) == 1 &&
         fwrite(&z, 4, 1, f) == 1 && fwrite(&aux, 2, 1, f) == 1;
  }
  uint32_t sectionCount = 0;
  unsigned char *sectionData[MAX_SAVE_SECTIONS] = {0};
  int sectionDefs[MAX_SAVE_SECTIONS] = {0};
  uint32_t sectionLens[MAX_SAVE_SECTIONS] = {0};
  if (gSaveWriteVersion >= 12) {
    world->savePendingFluids = pendFluids;
    world->savePendingFluidCount = pendFluidCount;
    world->savePendingEnergy = pendEnergy;
    world->savePendingEnergyCount = pendEnergyCount;
    for (int i = 0; i < gSaveSectionCount && sectionCount < MAX_SAVE_SECTIONS;
         i++) {
      SaveSectionDef *sd = &gSaveSections[i];
      if (!sd->write)
        continue;
      uint32_t slen = 0;
      unsigned char *sdata = NULL;
      if (!sd->write(world, &slen, &sdata, sd->ud)) {
        ok = false;
        break;
      }
      if (sdata && slen > 0) {
        sectionDefs[sectionCount] = i;
        sectionLens[sectionCount] = slen;
        sectionData[sectionCount] = sdata;
        sectionCount++;
      } else {
        free(sdata);
      }
    }
    world->savePendingFluids = NULL;
    world->savePendingFluidCount = 0;
    world->savePendingEnergy = NULL;
    world->savePendingEnergyCount = 0;
  }
  ok = ok && fwrite(&sectionCount, 4, 1, f) == 1;
  for (uint32_t si = 0; ok && si < sectionCount; si++) {
    SaveSectionDef *sd = &gSaveSections[sectionDefs[si]];
    uint16_t nameLen = (uint16_t)strlen(sd->name);
    ok = ok && fwrite(&nameLen, 2, 1, f) == 1 &&
         fwrite(sd->name, 1, nameLen, f) == nameLen;
    ok = ok && fwrite(&sectionLens[si], 4, 1, f) == 1 &&
         fwrite(sectionData[si], 1, sectionLens[si], f) == sectionLens[si];
  }
  for (uint32_t si = 0; si < sectionCount; si++)
    free(sectionData[si]);

  fclose(f);

  WORLD_LOCK(world);
  for (int i = 0; i < world->saveStateCount; i++) {
    world->saveStates[i].state = origStates[i];
    BlockStateFree(snapStates[i]);
  }
  free(snapStates);
  free(origStates);
  World_FreeSaveRefs(world);
  WORLD_UNLOCK(world);
  free(editsCopy);
  FreePendingCopies(pendStates, pendStateCount, pendFluids, pendFluidCount,
                    pendEnergy, pendEnergyCount);

  if (!ok) {
    remove(tmpPath);
    return false;
  }
  World_RotateSaveBackups(path);
  if (!Platform_ReplaceFile(tmpPath, path)) {
    remove(tmpPath);
    return false;
  }
  return true;
}

bool World_Load(World *world, Vector3 *playerPos, float *yaw, float *pitch,
                const char *path, ItemStack *mainInv, int mainInvCount,
                ItemStack *craftInv, int craftInvCount, ItemStack *cursor,
                int *hotbarSlot) {
  FILE *f = fopen(path, "rb");
  if (f == NULL)
    return false;
  memset(world->mbCache, 0, sizeof(world->mbCache));
  world->worldgenVersion = 0;
  world->depositScale = 0;
  world->tickDueActive = false;
  world->tickDueCount = 0;
  world->tickDuePos = 0;

  if (fseek(f, 0, SEEK_END) != 0) {
    fclose(f);
    return false;
  }
  long size = ftell(f);
  if (size < 0) {
    fclose(f);
    return false;
  }
  rewind(f);

  unsigned char *buf = malloc((size_t)size);
  if (buf == NULL) {
    fclose(f);
    return false;
  }
  if (fread(buf, 1, (size_t)size, f) != (size_t)size) {
    free(buf);
    fclose(f);
    return false;
  }
  fclose(f);

  bool ok = true;
  const unsigned char *p = buf;
  const unsigned char *end = buf + size;

  ok = ok && size >= SAVE_HEADER_SIZE;
  ok = ok && memcmp(p, SAVE_MAGIC, 8) == 0;
  p += 8;

  uint32_t version = 0, editCount = 0;
  if (ok) {
    memcpy(&version, p, 4);
    p += 4;
    gSaveLoadVersion = version;
  }
  uint64_t seed = 0;
  if (ok && version >= 12) {
    if ((size_t)(end - p) < 8) {
      ok = false;
    } else {
      memcpy(&seed, p, 8);
      p += 8;
      world->seed = seed;
    }
  }
  if (ok) {
    memcpy(&editCount, p, 4);
    p += 4;
  }
  ok = ok && version >= 1 && version <= SAVE_VERSION;
  if (version <= 4)
    ok = ok && (size_t)(end - p) >=
                   (size_t)editCount * SAVE_RECORD_SIZE_V4 + SAVE_PLAYER_SIZE;

  Edit *edits = NULL;
  if (ok && editCount > 0) {
    edits = malloc((size_t)editCount * sizeof(Edit));
    ok = edits != NULL;
  }

  for (uint32_t i = 0; ok && i < editCount; i++) {
    int32_t xx = 0, yy = 0, zz = 0;
    if (p > end || (size_t)(end - p) < 12) {
      ok = false;
      break;
    }
    memcpy(&xx, p, 4);
    p += 4;
    memcpy(&yy, p, 4);
    p += 4;
    memcpy(&zz, p, 4);
    p += 4;
    edits[i].x = xx;
    edits[i].y = yy;
    edits[i].z = zz;
    if (version >= 5) {
      char bname[64];
      ok = ReadStr(&p, end, bname, sizeof(bname));
      edits[i].id = ok ? Block_FromName(bname) : BLOCK_AIR;
    } else {
      uint16_t bid = 0;
      if ((size_t)(end - p) < 2) {
        ok = false;
        break;
      }
      memcpy(&bid, p, 2);
      p += 2;
      edits[i].id = (BlockId)bid;
    }
  }

  float pos[5] = {0};
  if (ok && (size_t)(end - p) >= SAVE_PLAYER_SIZE) {
    memcpy(pos, p, SAVE_PLAYER_SIZE);
    p += SAVE_PLAYER_SIZE;
  } else
    ok = false;

  if (ok && version == 1)
    ok = p == end;

  StateRec *states = NULL;
  uint32_t stateCount = 0;

  typedef struct {
    int32_t x, y, z;
    uint16_t aux;
  } AuxRec;

  AuxRec *auxRecs = NULL;
  uint32_t auxCount = 0;
  uint32_t pendingSectionCount = 0;
  int pendingDefs[16] = {0};
  uint32_t pendingLens[16] = {0};
  const unsigned char *pendingData[16] = {0};

  if (ok && version >= 2) {
    int32_t mic = 0, cic = 0;
    if ((size_t)(end - p) >= 8) {
      memcpy(&mic, p, 4);
      p += 4;
      memcpy(&cic, p, 4);
      p += 4;
    } else
      ok = false;

    bool (*readS)(const unsigned char **, const unsigned char *, ItemStack *) =
        (version >= 11)
            ? ReadStackV11
            : (version >= 8 ? ReadStack
                            : (version >= 5 ? ReadStackV7 : ReadStackV4));
    int readMain = mic < mainInvCount ? mic : mainInvCount;
    for (int i = 0; ok && i < mic; i++) {
      ItemStack tmp = {0};
      if (!readS(&p, end, &tmp)) {
        ok = false;
        break;
      }
      NormalizeDurability(&tmp);
      if (i < readMain && mainInv != NULL)
        mainInv[i] = tmp;
    }
    int readCraft = cic < craftInvCount ? cic : craftInvCount;
    for (int i = 0; ok && i < cic; i++) {
      ItemStack tmp = {0};
      if (!readS(&p, end, &tmp)) {
        ok = false;
        break;
      }
      NormalizeDurability(&tmp);
      if (i < readCraft && craftInv != NULL)
        craftInv[i] = tmp;
    }
    if (ok) {
      ItemStack tmp = {0};
      if (readS(&p, end, &tmp)) {
        NormalizeDurability(&tmp);
        if (cursor != NULL)
          *cursor = tmp;
      } else
        ok = false;
    }
    if (ok && (size_t)(end - p) >= 4) {
      int32_t hs;
      memcpy(&hs, p, 4);
      p += 4;
      if (hotbarSlot != NULL) {
        if (hs < 0)
          hs = 0;
        if (hs > 8)
          hs = 8;
        *hotbarSlot = hs;
      }
    } else
      ok = false;

    if (ok && (size_t)(end - p) >= 4) {
      memcpy(&stateCount, p, 4);
      p += 4;
    } else
      ok = false;

    if (ok && stateCount > 0) {
      states = calloc(stateCount, sizeof(StateRec));
      ok = states != NULL;
    }
    for (uint32_t i = 0; ok && i < stateCount; i++) {
      if ((size_t)(end - p) < 20) {
        ok = false;
        break;
      }
      memcpy(&states[i].x, p, 4);
      p += 4;
      memcpy(&states[i].y, p, 4);
      p += 4;
      memcpy(&states[i].z, p, 4);
      p += 4;
      memcpy(&states[i].progress, p, 4);
      p += 4;
      memcpy(&states[i].slotCount, p, 4);
      p += 4;
      if (states[i].slotCount < 0) {
        ok = false;
        break;
      }
      if (states[i].slotCount > 0) {
        states[i].slots =
            calloc((size_t)states[i].slotCount, sizeof(ItemStack));
        if (states[i].slots == NULL) {
          ok = false;
          break;
        }
        if (version >= 19) {
          states[i].slotKeys =
              calloc((size_t)states[i].slotCount, sizeof(*states[i].slotKeys));
          if (states[i].slotKeys == NULL) {
            ok = false;
            break;
          }
        }
        for (int s = 0; ok && s < states[i].slotCount; s++) {
          if (version >= 19)
            ok = ok && ReadStr(&p, end, states[i].slotKeys[s],
                               sizeof(states[i].slotKeys[s]));
          ok = ok && readS(&p, end, &states[i].slots[s]);
        }
      }
      if (ok && version >= 3) {
        if ((size_t)(end - p) < 4) {
          ok = false;
          break;
        }
        memcpy(&states[i].kvCount, p, 4);
        p += 4;
        if (states[i].kvCount < 0) {
          ok = false;
          break;
        }
        if (states[i].kvCount > 0) {
          states[i].kv = calloc((size_t)states[i].kvCount, sizeof(BlockKV));
          if (states[i].kv == NULL) {
            ok = false;
            break;
          }
        }
        for (int k = 0; ok && k < states[i].kvCount; k++) {
          BlockKV *e = &states[i].kv[k];
          int32_t type = 0, b = 0;
          if ((size_t)(end - p) <
              BLOCK_KV_KEY_MAX + 4 + 4 + 4 + 4 + BLOCK_KV_STR_MAX) {
            ok = false;
            break;
          }
          memcpy(e->key, p, BLOCK_KV_KEY_MAX);
          p += BLOCK_KV_KEY_MAX;
          e->key[BLOCK_KV_KEY_MAX - 1] = '\0';
          memcpy(&type, p, 4);
          p += 4;
          memcpy(&e->i, p, 4);
          p += 4;
          memcpy(&e->f, p, 4);
          p += 4;
          memcpy(&b, p, 4);
          p += 4;
          memcpy(e->s, p, BLOCK_KV_STR_MAX);
          p += BLOCK_KV_STR_MAX;
          e->s[BLOCK_KV_STR_MAX - 1] = '\0';
          e->type = type;
          e->b = b;
          if (e->type == BLOCK_KV_ITEM)
            e->i = (int32_t)Item_FromName(e->s);
          else if (e->type == BLOCK_KV_FLUID)
            e->i = (int32_t)Fluid_FromName(e->s);
        }
      }
      if (ok && version >= 4) {
        if ((size_t)(end - p) < 4) {
          ok = false;
          break;
        }
        memcpy(&states[i].schemaVersion, p, 4);
        p += 4;
      }
    }
    if (ok && version >= 6) {
      if ((size_t)(end - p) < 4)
        ok = false;
      else {
        memcpy(&auxCount, p, 4);
        p += 4;
      }
      if (ok && auxCount > 0) {
        auxRecs = calloc(auxCount, sizeof(AuxRec));
        ok = auxRecs != NULL;
      }
      for (uint32_t i = 0; ok && i < auxCount; i++) {
        if ((size_t)(end - p) < 14) {
          ok = false;
          break;
        }
        memcpy(&auxRecs[i].x, p, 4);
        p += 4;
        memcpy(&auxRecs[i].y, p, 4);
        p += 4;
        memcpy(&auxRecs[i].z, p, 4);
        p += 4;
        memcpy(&auxRecs[i].aux, p, 2);
        p += 2;
      }
      if (ok && (size_t)(end - p) >= 4) {
        uint32_t sectionCount = 0;
        memcpy(&sectionCount, p, 4);
        p += 4;
        for (uint32_t si = 0; ok && si < sectionCount; si++) {
          if ((size_t)(end - p) < 2) {
            ok = false;
            break;
          }
          uint16_t nameLen = 0;
          memcpy(&nameLen, p, 2);
          p += 2;
          if ((size_t)(end - p) < (size_t)nameLen + 4) {
            ok = false;
            break;
          }
          char sname[64];
          int defIdx = -1;
          if (nameLen < sizeof(sname)) {
            memcpy(sname, p, nameLen);
            sname[nameLen] = '\0';
            for (int di = 0; di < gSaveSectionCount; di++)
              if (strcmp(gSaveSections[di].name, sname) == 0) {
                defIdx = di;
                break;
              }
          }
          p += nameLen;
          uint32_t slen = 0;
          memcpy(&slen, p, 4);
          p += 4;
          if ((size_t)(end - p) < slen) {
            ok = false;
            break;
          }
          if (pendingSectionCount < 16) {
            pendingDefs[pendingSectionCount] = defIdx;
            pendingLens[pendingSectionCount] = slen;
            pendingData[pendingSectionCount] = p;
            pendingSectionCount++;
          }
          p += slen;
        }
      }
    }
    ok = ok && p == end;
  }

  if (!ok) {
    for (uint32_t i = 0; i < stateCount; i++) {
      free(states[i].slots);
      free(states[i].slotKeys);
      free(states[i].kv);
    }
    free(states);
    free(auxRecs);
    free(edits);
    free(buf);
    return false;
  }

  bool prevScheduling = world->schedulingEnabled;
  world->schedulingEnabled = false;
  for (uint32_t i = 0; i < editCount; i++) {
    if (edits[i].id >= Block_Count())
      continue;
    World_SetBlock(world, edits[i].x, edits[i].y, edits[i].z, edits[i].id);
  }
  world->schedulingEnabled = prevScheduling;

  WORLD_LOCK(world);
  for (int i = 0; i < world->capacity; i++) {
    Chunk *c = world->table[i];
    if (c != NULL && c->state == CHUNK_LOADED)
      SeedChunkTicksLocked(world, c);
  }
  WORLD_UNLOCK(world);

  for (uint32_t i = 0; i < stateCount; i++) {
    BlockState *st =
        World_EnsureBlockState(world, states[i].x, states[i].y, states[i].z);
    if (st != NULL) {
      st->progress = states[i].progress;
      BlockId loadId =
          (BlockId)World_GetBlock(world, states[i].x, states[i].y, states[i].z);
      ApplySavedSlots(st, states[i].slots,
                      version >= 19 ? states[i].slotKeys : NULL,
                      states[i].slotCount, Block_GetMachineDef(loadId));
      if (!BlockStateEnsureKV(st, states[i].kvCount))
        ok = false;
      st->kvCount = states[i].kvCount;
      memcpy(st->kv, states[i].kv, sizeof(BlockKV) * (size_t)states[i].kvCount);
      BlockType *loadBt = Block_GetType(loadId);
      if (loadBt->onLoad != NULL)
        loadBt->onLoad(world, states[i].x, states[i].y, states[i].z, loadId, st,
                       states[i].schemaVersion);
      World_EnsureBlockRuntimeState(world, states[i].x, states[i].y,
                                    states[i].z, loadId);
      World_MarkDirty(world, states[i].x, states[i].y, states[i].z);
    } else {
      PendingApplyEnter(world);
      if (world->pendingBlockStateCount == world->pendingBlockStateCap) {
        int nc = world->pendingBlockStateCap == 0
                     ? 16
                     : world->pendingBlockStateCap * 2;
        PendingBlockState *np = realloc(world->pendingBlockStates,
                                        (size_t)nc * sizeof(PendingBlockState));
        if (np) {
          world->pendingBlockStates = np;
          world->pendingBlockStateCap = nc;
        }
      }
      if (world->pendingBlockStateCount < world->pendingBlockStateCap) {
        PendingBlockState *ps =
            &world->pendingBlockStates[world->pendingBlockStateCount++];
        memset(ps, 0, sizeof(*ps));
        ps->x = states[i].x;
        ps->y = states[i].y;
        ps->z = states[i].z;
        ps->progress = states[i].progress;
        ps->slotCount = states[i].slotCount;
        ps->slots = states[i].slots;
        ps->slotKeys = states[i].slotKeys;
        ps->kvCount = states[i].kvCount;
        ps->kv = states[i].kv;
        ps->schemaVersion = states[i].schemaVersion;
        states[i].slots = NULL;
        states[i].slotKeys = NULL;
        states[i].kv = NULL;
        PendingApplyLeave(world);
        continue;
      }
      PendingApplyLeave(world);
    }
    free(states[i].slots);
    free(states[i].slotKeys);
    free(states[i].kv);
  }
  free(states);
  for (uint32_t i = 0; i < auxCount; i++)
    World_SetAux(world, auxRecs[i].x, auxRecs[i].y, auxRecs[i].z,
                 auxRecs[i].aux);
  free(auxRecs);
  for (uint32_t si = 0; si < pendingSectionCount; si++) {
    int di = pendingDefs[si];
    if (di < 0 || di >= gSaveSectionCount)
      continue;
    SaveSectionDef *sd = &gSaveSections[di];
    if (sd->read)
      sd->read(world, pendingData[si], pendingLens[si], sd->ud);
  }
  Item_ApplyStackSize(world->stackSizeOverride);
  World_ApplyPendingFluids(world);
  World_ApplyPendingEnergy(world);
  World_ApplyPendingBlockStates(world);

  if (world->worldgenVersion < WORLDGEN_VERSION) {
    world->worldgenVersion = WORLDGEN_VERSION;
    if (world->depositScale == 0)
      world->depositScale = OreGen_DefaultDepositScale();
    world->stateChanges++;
  }

  if (playerPos != NULL)
    *playerPos = (Vector3){pos[0], pos[1], pos[2]};
  if (yaw != NULL)
    *yaw = pos[3];
  if (pitch != NULL)
    *pitch = pos[4];

  free(edits);
  free(buf);
  return true;
}
