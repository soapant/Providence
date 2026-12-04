#include "world_internal.h"

static const char SAVE_MAGIC[8] = {'R', 'V', 'G', 'W', 'S', 'A', 'V', 'E'};
#define SAVE_VERSION 10
#define SAVE_SECTION_BLOCK_FLUIDS 1
#define SAVE_SECTION_BLOCK_ENERGY 2

typedef struct SaveSectionDef {
  uint32_t type;
  WorldSaveSectionWriteFn write;
  WorldSaveSectionReadFn read;
  void *ud;
} SaveSectionDef;

#define MAX_SAVE_SECTIONS 16
static SaveSectionDef gSaveSections[MAX_SAVE_SECTIONS];
static int gSaveSectionCount = 0;

static bool SaveWriteBlockFluids(World *world, uint32_t *type, uint32_t *len, unsigned char **data, void *ud) {
  (void)ud;
  *type = SAVE_SECTION_BLOCK_FLUIDS; *len = 0; *data = NULL;
  uint32_t fluidStateCount = 0;
  size_t perChunk = (size_t)CHUNK_SIZE * WORLD_HEIGHT * CHUNK_SIZE;
  for (int i=0;i<world->capacity;i++) {
    Chunk *c=world->table[i];
    if (!c || !c->states) continue;
    for (size_t k=0;k<perChunk;k++) if (c->states[k] && c->states[k]->fluidCount>0) fluidStateCount++;
  }
  if (fluidStateCount == 0) return true;
  uint32_t slen = 4 + fluidStateCount * (4+4+4+4 + (uint32_t)BLOCK_FLUID_TANKS_MAX*(2+4+4));
  unsigned char *buf = (unsigned char*)malloc(slen);
  if (!buf) return false;
  unsigned char *p=buf;
  memcpy(p,&fluidStateCount,4); p+=4;
  for (int i=0;i<world->capacity;i++) {
    Chunk *c=world->table[i];
    if (!c || !c->states) continue;
    for (size_t k=0;k<perChunk;k++) {
      BlockState *st=c->states[k];
      if (!st || st->fluidCount<=0) continue;
      int lx=(int)(k/((size_t)WORLD_HEIGHT*CHUNK_SIZE));
      int ly=(int)((k/CHUNK_SIZE)%WORLD_HEIGHT);
      int lz=(int)(k%CHUNK_SIZE);
      int32_t x=c->chunkX*CHUNK_SIZE+lx;
      int32_t y=ly+WORLD_HEIGHT_BASE;
      int32_t z=c->chunkZ*CHUNK_SIZE+lz;
      int32_t fc=st->fluidCount;
      memcpy(p,&x,4); p+=4; memcpy(p,&y,4); p+=4; memcpy(p,&z,4); p+=4; memcpy(p,&fc,4); p+=4;
      for (int t=0;t<BLOCK_FLUID_TANKS_MAX;t++) {
        uint16_t fid=st->fluids[t].id; uint32_t amt=st->fluids[t].amount, cap=st->fluids[t].capacity;
        memcpy(p,&fid,2); p+=2; memcpy(p,&amt,4); p+=4; memcpy(p,&cap,4); p+=4;
      }
    }
  }
  *data=buf; *len=slen; return true;
}

static bool SaveReadBlockFluids(World *world, const unsigned char *data, uint32_t len, void *ud) {
  (void)ud;
  if (len < 4) return false;
  const unsigned char *sp=data, *se=data+len;
  uint32_t fsc=0; memcpy(&fsc,sp,4); sp+=4;
  for (uint32_t fi=0; fi<fsc; fi++) {
    if ((size_t)(se-sp) < 16 + (size_t)BLOCK_FLUID_TANKS_MAX*10) return false;
    int32_t x,y,z,fc; memcpy(&x,sp,4);sp+=4; memcpy(&y,sp,4);sp+=4; memcpy(&z,sp,4);sp+=4; memcpy(&fc,sp,4);sp+=4;
    BlockState *fst = World_EnsureBlockState(world,x,y,z);
    if (fst) {
      fst->fluidCount = fc < BLOCK_FLUID_TANKS_MAX ? fc : BLOCK_FLUID_TANKS_MAX;
      for (int t=0;t<BLOCK_FLUID_TANKS_MAX;t++) {
        memcpy(&fst->fluids[t].id,sp,2); sp+=2;
        memcpy(&fst->fluids[t].amount,sp,4); sp+=4;
        memcpy(&fst->fluids[t].capacity,sp,4); sp+=4;
      }
    } else {
      if (world->pendingFluidCount == world->pendingFluidCap) {
        int nc = world->pendingFluidCap == 0 ? 16 : world->pendingFluidCap * 2;
        PendingFluidState *np = realloc(world->pendingFluids, (size_t)nc * sizeof(PendingFluidState));
        if (np) { world->pendingFluids = np; world->pendingFluidCap = nc; }
      }
      if (world->pendingFluidCount < world->pendingFluidCap) {
        PendingFluidState *ps = &world->pendingFluids[world->pendingFluidCount++];
        ps->x=x; ps->y=y; ps->z=z; ps->fluidCount = (int16_t)(fc < BLOCK_FLUID_TANKS_MAX ? fc : BLOCK_FLUID_TANKS_MAX);
        for (int t=0;t<BLOCK_FLUID_TANKS_MAX;t++) {
          memcpy(&ps->fluids[t].id,sp,2); sp+=2;
          memcpy(&ps->fluids[t].amount,sp,4); sp+=4;
          memcpy(&ps->fluids[t].capacity,sp,4); sp+=4;
        }
      } else {
        sp += (size_t)BLOCK_FLUID_TANKS_MAX*10;
      }
    }
  }
  return true;
}

static bool SaveWriteBlockEnergy(World *world, uint32_t *type, uint32_t *len, unsigned char **data, void *ud) {
  (void)ud;
  *type = SAVE_SECTION_BLOCK_ENERGY; *len = 0; *data = NULL;
  uint32_t esc = 0;
  size_t perChunk = (size_t)CHUNK_SIZE * WORLD_HEIGHT * CHUNK_SIZE;
  for (int i=0;i<world->capacity;i++) {
    Chunk *c=world->table[i]; if (!c || !c->states) continue;
    for (size_t k=0;k<perChunk;k++) if (c->states[k] && c->states[k]->energyCount>0) esc++;
  }
  if (esc == 0) return true;
  uint32_t slen = 4 + esc * (4+4+4+4 + (uint32_t)BLOCK_ENERGY_STORAGES_MAX*(8+8+8+8));
  unsigned char *buf = (unsigned char*)malloc(slen);
  if (!buf) return false;
  unsigned char *p=buf;
  memcpy(p,&esc,4); p+=4;
  for (int i=0;i<world->capacity;i++) {
    Chunk *c=world->table[i]; if (!c || !c->states) continue;
    for (size_t k=0;k<perChunk;k++) {
      BlockState *st=c->states[k];
      if (!st || st->energyCount<=0) continue;
      int lx=(int)(k/((size_t)WORLD_HEIGHT*CHUNK_SIZE));
      int ly=(int)((k/CHUNK_SIZE)%WORLD_HEIGHT);
      int lz=(int)(k%CHUNK_SIZE);
      int32_t x=c->chunkX*CHUNK_SIZE+lx, y=ly+WORLD_HEIGHT_BASE, z=c->chunkZ*CHUNK_SIZE+lz, ec=st->energyCount;
      memcpy(p,&x,4);p+=4; memcpy(p,&y,4);p+=4; memcpy(p,&z,4);p+=4; memcpy(p,&ec,4);p+=4;
      for (int t=0;t<BLOCK_ENERGY_STORAGES_MAX;t++) {
        uint64_t amt=st->energy[t].amount, cap=st->energy[t].capacity, mr=st->energy[t].maxReceive, me=st->energy[t].maxExtract;
        memcpy(p,&amt,8);p+=8; memcpy(p,&cap,8);p+=8; memcpy(p,&mr,8);p+=8; memcpy(p,&me,8);p+=8;
      }
    }
  }
  *data=buf; *len=slen; return true;
}

static bool SaveReadBlockEnergy(World *world, const unsigned char *data, uint32_t len, void *ud) {
  (void)ud;
  if (len < 4) return false;
  const unsigned char *sp=data,*se=data+len;
  uint32_t esc=0; memcpy(&esc,sp,4); sp+=4;
  size_t rec32 = (size_t)BLOCK_ENERGY_STORAGES_MAX*16;
  size_t rec64 = (size_t)BLOCK_ENERGY_STORAGES_MAX*32;
  bool v10 = (len == 4 + esc * (16 + (uint32_t)rec64));
  bool v9  = (len == 4 + esc * (16 + (uint32_t)rec32));
  /* fallback: prefer v10 when ambiguous/unknown */
  if (!v10 && !v9) v10 = ((size_t)(se-sp) >= esc * (16 + rec64));
  for (uint32_t ei=0; ei<esc; ei++) {
    if ((size_t)(se-sp) < 16) return false;
    int32_t x,y,z,ec; memcpy(&x,sp,4);sp+=4; memcpy(&y,sp,4);sp+=4; memcpy(&z,sp,4);sp+=4; memcpy(&ec,sp,4);sp+=4;
    size_t recSize = v10 ? rec64 : rec32;
    if ((size_t)(se-sp) < recSize) return false;
    BlockState *st = World_EnsureBlockState(world,x,y,z);
    if (st) {
      st->energyCount = ec < BLOCK_ENERGY_STORAGES_MAX ? ec : BLOCK_ENERGY_STORAGES_MAX;
      for (int t=0;t<BLOCK_ENERGY_STORAGES_MAX;t++) {
        if (v10) {
          memcpy(&st->energy[t].amount,sp,8);sp+=8; memcpy(&st->energy[t].capacity,sp,8);sp+=8;
          memcpy(&st->energy[t].maxReceive,sp,8);sp+=8; memcpy(&st->energy[t].maxExtract,sp,8);sp+=8;
        } else {
          uint32_t a=0,c=0,mr=0,me=0;
          memcpy(&a,sp,4);sp+=4; memcpy(&c,sp,4);sp+=4; memcpy(&mr,sp,4);sp+=4; memcpy(&me,sp,4);sp+=4;
          st->energy[t].amount=a; st->energy[t].capacity=c; st->energy[t].maxReceive=mr; st->energy[t].maxExtract=me;
        }
      }
    } else {
      if (world->pendingEnergyCount == world->pendingEnergyCap) {
        int nc = world->pendingEnergyCap==0 ? 16 : world->pendingEnergyCap*2;
        PendingEnergyState *np = realloc(world->pendingEnergy, (size_t)nc*sizeof(PendingEnergyState));
        if (np) { world->pendingEnergy=np; world->pendingEnergyCap=nc; }
      }
      if (world->pendingEnergyCount < world->pendingEnergyCap) {
        PendingEnergyState *ps = &world->pendingEnergy[world->pendingEnergyCount++];
        ps->x=x; ps->y=y; ps->z=z; ps->energyCount=(int16_t)(ec < BLOCK_ENERGY_STORAGES_MAX ? ec : BLOCK_ENERGY_STORAGES_MAX);
        for (int t=0;t<BLOCK_ENERGY_STORAGES_MAX;t++) {
          if (v10) {
            memcpy(&ps->energy[t].amount,sp,8);sp+=8; memcpy(&ps->energy[t].capacity,sp,8);sp+=8;
            memcpy(&ps->energy[t].maxReceive,sp,8);sp+=8; memcpy(&ps->energy[t].maxExtract,sp,8);sp+=8;
          } else {
            uint32_t a=0,c=0,mr=0,me=0;
            memcpy(&a,sp,4);sp+=4; memcpy(&c,sp,4);sp+=4; memcpy(&mr,sp,4);sp+=4; memcpy(&me,sp,4);sp+=4;
            ps->energy[t].amount=a; ps->energy[t].capacity=c; ps->energy[t].maxReceive=mr; ps->energy[t].maxExtract=me;
          }
        }
      } else {
        sp += recSize;
      }
    }
  }
  return true;
}

void World_ApplyPendingFluids(World *world) {
  if (!world->pendingFluids || world->pendingFluidCount <= 0) return;
  int remain = 0;
  for (int i=0;i<world->pendingFluidCount;i++) {
    PendingFluidState *ps = &world->pendingFluids[i];
    BlockState *st = World_EnsureBlockState(world, ps->x,ps->y,ps->z);
    if (st) {
      st->fluidCount = ps->fluidCount;
      for (int t=0;t<BLOCK_FLUID_TANKS_MAX;t++) st->fluids[t] = ps->fluids[t];
    } else {
      if (remain != i) world->pendingFluids[remain] = *ps;
      remain++;
    }
  }
  world->pendingFluidCount = remain;
  if (remain == 0) { free(world->pendingFluids); world->pendingFluids=NULL; world->pendingFluidCap=0; }
}

void World_ApplyPendingEnergy(World *world) {
  if (!world->pendingEnergy || world->pendingEnergyCount <= 0) return;
  int remain = 0;
  for (int i=0;i<world->pendingEnergyCount;i++) {
    PendingEnergyState *ps = &world->pendingEnergy[i];
    BlockState *st = World_EnsureBlockState(world, ps->x,ps->y,ps->z);
    if (st) {
      st->energyCount = ps->energyCount;
      for (int t=0;t<BLOCK_ENERGY_STORAGES_MAX;t++) st->energy[t] = ps->energy[t];
    } else {
      if (remain != i) world->pendingEnergy[remain] = *ps;
      remain++;
    }
  }
  world->pendingEnergyCount = remain;
  if (remain == 0) { free(world->pendingEnergy); world->pendingEnergy=NULL; world->pendingEnergyCap=0; }
}

void World_ApplyPendingBlockStates(World *world) {
  if (!world->pendingBlockStates || world->pendingBlockStateCount <= 0) return;
  int remain = 0;
  for (int i=0;i<world->pendingBlockStateCount;i++) {
    PendingBlockState *ps = &world->pendingBlockStates[i];
    BlockState *st = World_EnsureBlockState(world, ps->x,ps->y,ps->z);
    if (st) {
      st->progress = ps->progress;
      for (int s=0;s<ps->slotCount;s++) BlockState_AddSlot(st, ps->slots[s].id, ps->slots[s].count);
      int kc = ps->kvCount < BLOCK_KV_MAX ? ps->kvCount : BLOCK_KV_MAX;
      st->kvCount = kc;
      for (int k=0;k<kc;k++) st->kv[k] = ps->kv[k];
      BlockId loadId = (BlockId)World_GetBlock(world, ps->x,ps->y,ps->z);
      BlockType *loadBt = Block_GetType(loadId);
      if (loadBt && loadBt->onLoad) loadBt->onLoad(world, ps->x,ps->y,ps->z, loadId, st, ps->schemaVersion);
      World_EnsureBlockRuntimeState(world, ps->x, ps->y, ps->z, loadId);
      World_MarkDirty(world, ps->x,ps->y,ps->z);
      free(ps->slots);
      ps->slots = NULL;
    } else {
      if (remain != i) world->pendingBlockStates[remain] = *ps;
      remain++;
    }
  }
  world->pendingBlockStateCount = remain;
  if (remain == 0) { free(world->pendingBlockStates); world->pendingBlockStates=NULL; world->pendingBlockStateCap=0; }
}

void World_InitSaveSections(void) {
  gSaveSectionCount = 0;
  World_RegisterSaveSection(SAVE_SECTION_BLOCK_FLUIDS, SaveWriteBlockFluids, SaveReadBlockFluids, NULL);
  World_RegisterSaveSection(SAVE_SECTION_BLOCK_ENERGY, SaveWriteBlockEnergy, SaveReadBlockEnergy, NULL);
}

bool World_RegisterSaveSection(uint32_t type, WorldSaveSectionWriteFn write, WorldSaveSectionReadFn read, void *ud) {
  if (type == 0 || gSaveSectionCount >= MAX_SAVE_SECTIONS) return false;
  for (int i=0;i<gSaveSectionCount;i++) if (gSaveSections[i].type == type) { gSaveSections[i]=(SaveSectionDef){type,write,read,ud}; return true; }
  gSaveSections[gSaveSectionCount++] = (SaveSectionDef){type,write,read,ud};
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
  int32_t kvCount;
  BlockKV kv[BLOCK_KV_MAX];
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

static bool WriteStack(FILE *f, const ItemStack *s) {
  const char *name =
      (s != NULL && s->id != ITEM_NONE) ? Item_Get(s->id)->name : "";
  uint8_t count = (s != NULL) ? s->count : 0;
  const char *fname = (s && s->fluidId!=0) ? Fluid_Get(s->fluidId)->name : "";
  uint32_t famt = s ? s->fluidAmount : 0;
  return WriteStr(f, name) && fwrite(&count, 1, 1, f) == 1 && WriteStr(f, fname) && fwrite(&famt,4,1,f)==1;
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
  s->fluidId = 0;
  s->fluidAmount = 0;
  *pp = p;
  return true;
}

static bool ReadStackV7(const unsigned char **pp, const unsigned char *end,
                       ItemStack *s) {
  char name[64];
  if (!ReadStr(pp, end, name, sizeof(name))) return false;
  if ((size_t)(end - *pp) < 1) return false;
  uint8_t count = **pp; (*pp)++;
  s->id = name[0] ? Item_FromName(name) : ITEM_NONE;
  s->count = (s->id == ITEM_NONE) ? 0 : count;
  s->fluidId = 0; s->fluidAmount = 0;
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
  if (!ReadStr(pp, end, fname, sizeof(fname))) return false;
  if ((size_t)(end - *pp) < 4) return false;
  memcpy(&famt, *pp, 4); (*pp)+=4;
  s->id = name[0] ? Item_FromName(name) : ITEM_NONE;
  s->count = (s->id == ITEM_NONE) ? 0 : count;
  s->fluidId = (fname[0] && s->id!=ITEM_NONE) ? Fluid_FromName(fname) : 0;
  s->fluidAmount = (s->fluidId!=0) ? famt : 0;
  return true;
}

bool World_Save(World *world, Vector3 playerPos, float yaw, float pitch,
                const char *path, const ItemStack *mainInv, int mainInvCount,
                const ItemStack *craftInv, int craftInvCount,
                const ItemStack *cursor, int hotbarSlot) {
  char tmpPath[512];
  snprintf(tmpPath, sizeof(tmpPath), "%s.tmp", path);

  WORLD_LOCK(world);
  FILE *f = fopen(tmpPath, "wb");
  if (f == NULL) {
    WORLD_UNLOCK(world);
    return false;
  }

  bool ok = true;
  uint32_t version = SAVE_VERSION;
  uint32_t editCount = (uint32_t)world->editCount;

  ok = ok && fwrite(SAVE_MAGIC, 1, 8, f) == 8;
  ok = ok && fwrite(&version, 4, 1, f) == 1;
  ok = ok && fwrite(&editCount, 4, 1, f) == 1;

  for (int i = 0; ok && i < world->editCount; i++) {
    int32_t x = world->edits[i].x;
    int32_t y = world->edits[i].y;
    int32_t z = world->edits[i].z;
    BlockType *bt = Block_GetType(world->edits[i].id);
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

  uint32_t stateCount = 0;
  size_t perChunk = (size_t)CHUNK_SIZE * WORLD_HEIGHT * CHUNK_SIZE;
  for (int i = 0; ok && i < world->capacity; i++) {
    Chunk *c = world->table[i];
    if (c == NULL || c->states == NULL)
      continue;
    for (size_t k = 0; k < perChunk; k++)
      if (c->states[k] != NULL)
        stateCount++;
  }
  ok = ok && fwrite(&stateCount, 4, 1, f) == 1;

  for (int i = 0; ok && i < world->capacity; i++) {
    Chunk *c = world->table[i];
    if (c == NULL || c->states == NULL)
      continue;
    for (size_t k = 0; ok && k < perChunk; k++) {
      BlockState *st = c->states[k];
      if (st == NULL)
        continue;
      int lx = (int)(k / ((size_t)WORLD_HEIGHT * CHUNK_SIZE));
      int ly = (int)((k / CHUNK_SIZE) % WORLD_HEIGHT);
      int lz = (int)(k % CHUNK_SIZE);
      int32_t x = c->chunkX * CHUNK_SIZE + lx;
      int32_t y = ly + WORLD_HEIGHT_BASE;
      int32_t z = c->chunkZ * CHUNK_SIZE + lz;
      int32_t progress = st->progress;
      int32_t slotCount = st->slotCount;
      int32_t kvCount = st->kvCount;
      BlockId saveId = c->blocks[lx][ly][lz];
      BlockType *saveBt = Block_GetType(saveId);
      if (world->schedulingEnabled && saveBt->onSave != NULL) {
        saveBt->onSave(world, x, y, z, saveId, st);
        kvCount = st->kvCount;
      }
      int32_t schemaVersion = saveBt->schemaVersion;
      ok = ok && fwrite(&x, 4, 1, f) == 1 && fwrite(&y, 4, 1, f) == 1 &&
           fwrite(&z, 4, 1, f) == 1 && fwrite(&progress, 4, 1, f) == 1 &&
           fwrite(&slotCount, 4, 1, f) == 1;
      for (int s = 0; ok && s < st->slotCount; s++)
        ok = ok && WriteStack(f, &st->slots[s]);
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
    }
  }

  uint32_t auxCount = 0;
  for (int i = 0; ok && i < world->capacity; i++) {
    Chunk *c = world->table[i];
    if (c == NULL || c->aux == NULL)
      continue;
    for (size_t k = 0; k < perChunk; k++)
      if (c->aux[k] != 0)
        auxCount++;
  }
  ok = ok && fwrite(&auxCount, 4, 1, f) == 1;
  for (int i = 0; ok && i < world->capacity; i++) {
    Chunk *c = world->table[i];
    if (c == NULL || c->aux == NULL)
      continue;
    for (size_t k = 0; ok && k < perChunk; k++) {
      uint16_t aux = c->aux[k];
      if (aux == 0)
        continue;
      int lx = (int)(k / ((size_t)WORLD_HEIGHT * CHUNK_SIZE));
      int ly = (int)((k / CHUNK_SIZE) % WORLD_HEIGHT);
      int lz = (int)(k % CHUNK_SIZE);
      int32_t x = c->chunkX * CHUNK_SIZE + lx;
      int32_t y = ly + WORLD_HEIGHT_BASE;
      int32_t z = c->chunkZ * CHUNK_SIZE + lz;
      ok = ok && fwrite(&x, 4, 1, f) == 1 && fwrite(&y, 4, 1, f) == 1 &&
           fwrite(&z, 4, 1, f) == 1 && fwrite(&aux, 2, 1, f) == 1;
    }
  }
  uint32_t sectionCount = 0;
  unsigned char *sectionData[MAX_SAVE_SECTIONS] = {0};
  uint32_t sectionTypes[MAX_SAVE_SECTIONS] = {0};
  uint32_t sectionLens[MAX_SAVE_SECTIONS] = {0};
  for (int i=0;i<gSaveSectionCount && sectionCount < MAX_SAVE_SECTIONS;i++) {
    SaveSectionDef *sd=&gSaveSections[i];
    if (!sd->write) continue;
    uint32_t stype=sd->type, slen=0; unsigned char *sdata=NULL;
    if (!sd->write(world,&stype,&slen,&sdata,sd->ud)) { ok=false; break; }
    if (sdata && slen>0) {
      sectionTypes[sectionCount]=stype; sectionLens[sectionCount]=slen; sectionData[sectionCount]=sdata; sectionCount++;
    } else {
      free(sdata);
    }
  }
  ok = ok && fwrite(&sectionCount,4,1,f)==1;
  for (uint32_t si=0; ok && si<sectionCount; si++) {
    ok = ok && fwrite(&sectionTypes[si],4,1,f)==1 && fwrite(&sectionLens[si],4,1,f)==1 && fwrite(sectionData[si],1,sectionLens[si],f)==sectionLens[si];
  }
  for (uint32_t si=0; si<sectionCount; si++) free(sectionData[si]);

  fclose(f);
  WORLD_UNLOCK(world);

  if (!ok) {
    remove(tmpPath);
    return false;
  }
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

  if (ok && version == 1) {
    ok = ok && p == end;
  }

  StateRec *states = NULL;
  uint32_t stateCount = 0;

  typedef struct {
    int32_t x, y, z;
    uint16_t aux;
  } AuxRec;

  AuxRec *auxRecs = NULL;
  uint32_t auxCount = 0;
  uint32_t pendingSectionCount = 0;
  uint32_t pendingTypes[16] = {0};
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
        (version >= 8) ? ReadStack : (version >= 5 ? ReadStackV7 : ReadStackV4);
    int readMain = mic < mainInvCount ? mic : mainInvCount;
    for (int i = 0; ok && i < mic; i++) {
      ItemStack tmp;
      if (!readS(&p, end, &tmp)) {
        ok = false;
        break;
      }
      if (i < readMain && mainInv != NULL)
        mainInv[i] = tmp;
    }
    int readCraft = cic < craftInvCount ? cic : craftInvCount;
    for (int i = 0; ok && i < cic; i++) {
      ItemStack tmp;
      if (!readS(&p, end, &tmp)) {
        ok = false;
        break;
      }
      if (i < readCraft && craftInv != NULL)
        craftInv[i] = tmp;
    }
    if (ok) {
      ItemStack tmp;
      if (readS(&p, end, &tmp)) {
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
        if (hs < 0) hs = 0;
        if (hs > 8) hs = 8;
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
        for (int s = 0; ok && s < states[i].slotCount; s++)
          ok = readS(&p, end, &states[i].slots[s]);
      }
      if (ok && version >= 3) {
        if ((size_t)(end - p) < 4) {
          ok = false;
          break;
        }
        memcpy(&states[i].kvCount, p, 4);
        p += 4;
        if (states[i].kvCount < 0 || states[i].kvCount > BLOCK_KV_MAX) {
          ok = false;
          break;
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
          if ((size_t)(end - p) < 8) { ok = false; break; }
          uint32_t stype = 0, slen = 0;
          memcpy(&stype, p, 4); p += 4;
          memcpy(&slen, p, 4); p += 4;
          if ((size_t)(end - p) < slen) { ok = false; break; }
          if (pendingSectionCount < 16) {
            pendingTypes[pendingSectionCount]=stype; pendingLens[pendingSectionCount]=slen; pendingData[pendingSectionCount]=p; pendingSectionCount++;
          }
          p += slen;
        }
      }
    }
    if (ok)
      ok = ok && p == end;
  }

  if (!ok) {
    for (uint32_t i = 0; i < stateCount; i++)
      free(states[i].slots);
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
      for (int s = 0; s < states[i].slotCount; s++)
        BlockState_AddSlot(st, states[i].slots[s].id, states[i].slots[s].count);
      int kc =
          states[i].kvCount < BLOCK_KV_MAX ? states[i].kvCount : BLOCK_KV_MAX;
      st->kvCount = kc;
      for (int k = 0; k < kc; k++)
        st->kv[k] = states[i].kv[k];
      BlockId loadId =
          (BlockId)World_GetBlock(world, states[i].x, states[i].y, states[i].z);
      BlockType *loadBt = Block_GetType(loadId);
      if (loadBt->onLoad != NULL)
        loadBt->onLoad(world, states[i].x, states[i].y, states[i].z, loadId, st,
                       states[i].schemaVersion);
      World_EnsureBlockRuntimeState(world, states[i].x, states[i].y, states[i].z,
                                    loadId);
      World_MarkDirty(world, states[i].x, states[i].y, states[i].z);
    } else {
      if (world->pendingBlockStateCount == world->pendingBlockStateCap) {
        int nc = world->pendingBlockStateCap == 0 ? 16 : world->pendingBlockStateCap * 2;
        PendingBlockState *np = realloc(world->pendingBlockStates, (size_t)nc * sizeof(PendingBlockState));
        if (np) { world->pendingBlockStates = np; world->pendingBlockStateCap = nc; }
      }
      if (world->pendingBlockStateCount < world->pendingBlockStateCap) {
        PendingBlockState *ps = &world->pendingBlockStates[world->pendingBlockStateCount++];
        memset(ps, 0, sizeof(*ps));
        ps->x=states[i].x; ps->y=states[i].y; ps->z=states[i].z;
        ps->progress=states[i].progress; ps->slotCount=states[i].slotCount; ps->slots=states[i].slots; ps->kvCount=states[i].kvCount; ps->schemaVersion=states[i].schemaVersion;
        int kc = ps->kvCount < BLOCK_KV_MAX ? ps->kvCount : BLOCK_KV_MAX;
        for (int k=0;k<kc;k++) ps->kv[k]=states[i].kv[k];
        states[i].slots = NULL;
        continue;
      }
    }
    free(states[i].slots);
  }
  free(states);
  for (uint32_t i = 0; i < auxCount; i++)
    World_SetAux(world, auxRecs[i].x, auxRecs[i].y, auxRecs[i].z,
                 auxRecs[i].aux);
  free(auxRecs);
  for (uint32_t si=0; si<pendingSectionCount; si++) {
    SaveSectionDef *sd=NULL;
    for (int di=0; di<gSaveSectionCount; di++) if (gSaveSections[di].type==pendingTypes[si]) { sd=&gSaveSections[di]; break; }
    if (sd && sd->read) sd->read(world, pendingData[si], pendingLens[si], sd->ud);
  }
  World_ApplyPendingFluids(world);
  World_ApplyPendingEnergy(world);
  World_ApplyPendingBlockStates(world);
  for (int i = 0; i < world->capacity; i++) {
    Chunk *c = world->table[i];
    if (!c)
      continue;
    for (int lx = 0; lx < CHUNK_SIZE; lx++)
      for (int ly = 0; ly < WORLD_HEIGHT; ly++)
        for (int lz = 0; lz < CHUNK_SIZE; lz++) {
          BlockId bid = c->blocks[lx][ly][lz];
          if (bid == BLOCK_AIR)
            continue;
          int wx = c->chunkX * CHUNK_SIZE + lx;
          int wy = ly + WORLD_HEIGHT_BASE;
          int wz = c->chunkZ * CHUNK_SIZE + lz;
          World_EnsureBlockRuntimeState(world, wx, wy, wz, bid);
        }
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
