#pragma once
#include "deps/raylib.h"
#include <stdint.h>
#include <stdbool.h>
#include "block.h"
#include "block_keys.h"
#include "item_history.h"
#include "items.h"
#include "fluids.h"

#define CHUNK_SIZE 16
#define WORLD_HEIGHT 256
#define WORLD_HEIGHT_BASE (-WORLD_HEIGHT / 2)
#define WORLD_FLAT_Y 0
#define WORLD_FLAT_THICKNESS 64

#define TICK_HZ 20
#define TICK_DT (1.0f / (float)TICK_HZ)
#define WORLDGEN_VERSION 3

#define RANDOM_TICK_SPEED 3
#define MAX_SCHEDULED_PER_TICK 65536

#define WORLD_HOME_SLOTS 64
#define WORLD_HOME_NAME_MAX 48

typedef struct {
  char name[WORLD_HOME_NAME_MAX];
  float x, y, z;
} WorldHome;

typedef struct World World;
struct BlockState;
struct EditIndex;
struct Multiblock;
struct QuestProgress;
typedef bool (*WorldSaveSectionWriteFn)(World *world, uint32_t *len,
                                        unsigned char **data, void *ud);
typedef bool (*WorldSaveSectionReadFn)(World *world, const unsigned char *data,
                                       uint32_t len, void *ud);
bool World_RegisterSaveSection(const char *name, WorldSaveSectionWriteFn write,
                               WorldSaveSectionReadFn read, void *ud);

typedef enum {
  CHUNK_QUEUED = 0,
  CHUNK_TERRAIN_READY,
  CHUNK_LOADED,
} ChunkState;

typedef struct {
  BlockId blocks[CHUNK_SIZE][WORLD_HEIGHT][CHUNK_SIZE];
  int chunkX;
  int chunkZ;
  Model model;
  uint64_t blockVersion;
  uint8_t state;
  bool meshQueued;
  bool meshing;
  uint32_t *tickables;
  int tickableCount;
  int tickableCap;
  uint8_t *tint;
  uint16_t *aux;
  struct BlockState **states;
} Chunk;

typedef struct Edit {
  int x, y, z;
  BlockId id;
} Edit;

typedef struct {
  int32_t x, y, z;
  uint64_t time;
  uint64_t order;
  uint16_t type;
  int8_t priority;
} ScheduledTick;

#define BLOCK_KV_KEY_MAX 32
#define BLOCK_KV_STR_MAX 64

typedef enum BlockKVType {
  BLOCK_KV_INT = 0,
  BLOCK_KV_FLOAT = 1,
  BLOCK_KV_BOOL = 2,
  BLOCK_KV_STRING = 3,
  BLOCK_KV_ITEM = 4,
  BLOCK_KV_FLUID = 5,
} BlockKVType;

typedef struct BlockKV {
  char key[BLOCK_KV_KEY_MAX];
  int type;
  int32_t i;
  float f;
  int b;
  char s[BLOCK_KV_STR_MAX];
} BlockKV;

typedef struct BlockFluidTank {
  FluidId id;
  U128 amount;
  U128 capacity;
} BlockFluidTank;

typedef struct BlockEnergyStorage {
  U128 amount;
  U128 capacity;
  U128 maxReceive;
  U128 maxExtract;
} BlockEnergyStorage;

typedef struct BlockState {
  ItemStack *slots;
  int slotCount;
  int slotCap;
  int progress;
  BlockKV *kv;
  int kvCount;
  int kvCap;
  uint64_t recipeSig;
  int32_t recipeCache;
  bool recipeCacheValid;
  uint64_t version;
  BlockFluidTank *fluids;
  int fluidCount;
  int fluidCap;
  BlockEnergyStorage *energy;
  int energyCount;
  int energyCap;
} BlockState;

typedef struct PendingFluidState {
  int32_t x, y, z;
  int fluidCount;
  BlockFluidTank *fluids;
} PendingFluidState;

typedef struct PendingEnergyState {
  int32_t x, y, z;
  int energyCount;
  BlockEnergyStorage *energy;
} PendingEnergyState;

#define SAVE_SLOT_KEY_MAX 128

typedef struct PendingBlockState {
  int32_t x, y, z;
  int32_t progress;
  int32_t slotCount;
  ItemStack *slots;
  char (*slotKeys)[SAVE_SLOT_KEY_MAX];
  int32_t kvCount;
  BlockKV *kv;
  int32_t schemaVersion;
} PendingBlockState;

typedef struct DetachedBlockState {
  int32_t index;
  BlockId id;
  BlockState *state;
} DetachedBlockState;

typedef struct DetachedChunk {
  int32_t cx, cz;
  DetachedBlockState *entries;
  int count;
  int cap;
} DetachedChunk;

typedef struct SaveStateRef {
  int32_t x, y, z;
  BlockId id;
  BlockState *state;
  const PendingBlockState *pending;
} SaveStateRef;

typedef struct SaveAuxRef {
  int32_t x, y, z;
  uint16_t aux;
} SaveAuxRef;

#define MULTIBLOCK_CACHE_SIZE 256
#define MULTIBLOCK_CACHE_MAX_BUS_HITS 32

typedef struct MbBusHit MbBusHit;

typedef struct MultiblockCacheEntry {
  int x, y, z;
  const struct Multiblock *pattern;
  uint64_t hash;
  int8_t status;
  int8_t rot;
  bool valid;
  bool formed;
  int busCount;
} MultiblockCacheEntry;

typedef void (*WorldPostTickFn)(struct World *world, uint64_t tickTime,
                                void *ctx);

typedef struct OreRegrow {
  int x, y, z;
  BlockId block;
  uint64_t due;
} OreRegrow;

typedef struct World {
  Chunk **table;
  int capacity;
  int count;
  int render_distance;
  Chunk **drawList;
  int drawCap;
  int lastPlayerCX;
  int lastPlayerCZ;
  bool hasPlayerChunk;
  Edit *edits;
  int editCount;
  int editCap;
  uint64_t editCounter;
  struct EditIndex *editIndex;
  struct WorldStream *stream;

  float tickAccum;
  float tickHz;
  bool trackActive;
  int trackX, trackY, trackZ;
  uint64_t trackPredictTime;
  uint64_t tickTime;
  uint32_t worldgenVersion;
  uint32_t depositScale;
  bool profileTicks;
  uint64_t profileTickUsLast;
  uint64_t profileMachineUsLast;
  uint64_t profileTickUsMax;
  uint64_t profileMachineUsMax;
  uint64_t profileTickUsTotal;
  uint64_t profileMachineUsTotal;
  uint64_t profileTickCount;
  uint32_t profileScheduledLast;
  uint32_t profileExecutedLast;
  uint64_t playTicks;
  double playSeconds;
  uint64_t playSessionStartUs;
  uint64_t stateChanges;
  Chunk **randomSnap;
  int randomSnapCap;
  ScheduledTick *ticks;
  int tickCount;
  int tickCap;
  ScheduledTick *tickDue;
  int tickDueCount;
  int tickDueCap;
  int tickDuePos;
  bool tickDueActive;
  uint64_t tickOrder;
  uint64_t *tickSet;
  uint8_t *tickSetOcc;
  int tickSetCap;
  OreRegrow *oreRegrows;
  int oreRegrowCount;
  int oreRegrowCap;
  bool schedulingEnabled;
  uint8_t techTier;
  uint32_t stackSizeOverride;
  ItemId itemHistory[ITEM_HISTORY_SLOTS];
  int itemHistoryCount;
  ItemBookmarkEntry itemBookmarks[ITEM_BOOKMARK_SLOTS];
  int itemBookmarkCount;
  uint32_t itemBookmarkVersion;
  struct QuestProgress *questProgress;
  int questProgressCount;
  int questProgressCap;
  WorldHome homes[WORLD_HOME_SLOTS];
  int homeCount;
  void (*dropFn)(struct World *world, Vector3 pos, ItemId id, int count,
                 void *ctx);
  void *dropCtx;
  WorldPostTickFn postTickFn;
  void *postTickCtx;
  PendingFluidState *pendingFluids;
  int pendingFluidCount;
  int pendingFluidCap;
  PendingEnergyState *pendingEnergy;
  int pendingEnergyCount;
  int pendingEnergyCap;
  PendingBlockState *pendingBlockStates;
  int pendingBlockStateCount;
  int pendingBlockStateCap;
  PendingFluidState *savePendingFluids;
  int savePendingFluidCount;
  PendingEnergyState *savePendingEnergy;
  int savePendingEnergyCount;
  int pendingApplying;
  DetachedChunk *detachedChunks;
  int detachedChunkCount;
  int detachedChunkCap;
  SaveStateRef *saveStates;
  int saveStateCount;
  SaveAuxRef *saveAuxRefs;
  int saveAuxCount;
  uint64_t seed;
  MultiblockCacheEntry mbCache[MULTIBLOCK_CACHE_SIZE];
  MbBusHit *mbCacheHits;
} World;

void World_Init(World *world, uint64_t seed);
void World_InitDeferred(World *world, uint64_t seed);
uint8_t World_GetTechTier(World *world);
bool World_SetTechTier(World *world, uint8_t tier);
bool World_RaiseTechTier(World *world, uint8_t tier);
bool World_SetHome(World *world, const char *name, Vector3 pos);
bool World_GetHome(World *world, const char *name, Vector3 *out);

static inline bool World_TechUnlocked(const World *world, uint8_t tier) {
  return world == NULL || tier <= world->techTier;
}

void World_Update(World *world, Vector3 playerPos);
void World_Draw(World *world, Camera3D camera, Shader shader);
int World_GetBlock(World *world, int x, int y, int z);
void World_SetBlock(World *world, int x, int y, int z, BlockId id);
void World_EnsureBlockRuntimeState(World *world, int x, int y, int z,
                                   BlockId id);
uint32_t World_SaveWriteVersion(void);
void World_SaveSetWriteVersion(uint32_t version);
uint32_t World_SaveLoadVersion(void);
double World_RealPlaySeconds(const World *world);
bool World_Save(World *world, Vector3 playerPos, float yaw, float pitch,
                const char *path, const ItemStack *mainInv, int mainInvCount,
                const ItemStack *craftInv, int craftInvCount,
                const ItemStack *cursor, int hotbarSlot);
bool World_Load(World *world, Vector3 *playerPos, float *yaw, float *pitch,
                const char *path, ItemStack *mainInv, int mainInvCount,
                ItemStack *craftInv, int craftInvCount, ItemStack *cursor,
                int *hotbarSlot);

typedef struct {
  Vector3 min;
  Vector3 max;
} BlockBox;

int World_BlockBoxes(World *world, int x, int y, int z, BlockBox *out, int max);
void World_TrackBlock(World *world, int x, int y, int z);
void World_UntrackBlock(World *world);
int World_Raycast(World *world, Vector3 origin, Vector3 dir, Vector3 *outBlock,
                  Vector3 *outNormal);
void World_Unload(World *world);

void World_Tick(World *world);
void World_ScheduleOreRegrow(World *world, int x, int y, int z, BlockId block);
void World_AdvanceTicks(World *world, float dt);
void World_SetPostTickHook(World *world, WorldPostTickFn fn, void *ctx);
void World_ResetTickProfile(World *world);
void World_ScheduleTick(World *world, int x, int y, int z, uint32_t delayTicks);
void World_ScheduleTickFor(World *world, int x, int y, int z, BlockId type,
                           uint32_t delayTicks);
void World_ScheduleTickPriority(World *world, int x, int y, int z, BlockId type,
                                uint32_t delayTicks, int priority);
int World_GetTint(World *world, int x, int y, int z);

BlockState *World_GetBlockState(World *world, int x, int y, int z);
BlockState *World_EnsureBlockState(World *world, int x, int y, int z);
void World_ClearBlockState(World *world, int x, int y, int z);
bool World_BlockStateSetInt(World *world, int x, int y, int z, const char *key,
                            int32_t value);
bool World_FilterModeGet(World *world, int x, int y, int z);
bool World_FilterModeSet(World *world, int x, int y, int z, bool blacklist);
uint32_t World_FilterGet(World *world, int x, int y, int z, bool fluid,
                         int slot);
bool World_FilterSet(World *world, int x, int y, int z, bool fluid, int slot,
                     uint32_t id);
bool BlockState_FilterAllows(BlockState *state, bool fluid, uint32_t id);
bool World_FilterAllows(World *world, int x, int y, int z, bool fluid,
                        uint32_t id);
int World_FaceMode(World *world, int x, int y, int z);
int World_FaceOff(World *world, int x, int y, int z);
bool World_SetFaceMode(World *world, int x, int y, int z, int mode, int off);
bool World_CycleFaceMode(World *world, int x, int y, int z, BlockDir face);
typedef bool (*FacePlaneFn)(void *user, int x, int y, int z);
int World_ForEachFacePlane(World *world, int x, int y, int z, BlockDir normal,
                           BlockId planeBlock, int limit, FacePlaneFn fn,
                           void *user);
int32_t World_BlockStateGetInt(World *world, int x, int y, int z,
                               const char *key, int32_t fallback);
bool World_BlockStateEnsureSlots(World *world, int x, int y, int z, int count);
bool World_BlockStateGetSlot(World *world, int x, int y, int z, int slot,
                             ItemStack *out);
bool World_BlockStateSetSlot(World *world, int x, int y, int z, int slot,
                             ItemStack stack);
int World_BlockStateSlotCount(World *world, int x, int y, int z);
bool World_BlockStateSetProgress(World *world, int x, int y, int z,
                                 int progress);
int World_BlockStateGetProgress(World *world, int x, int y, int z);
bool World_BlockStateEdit(World *world, int x, int y, int z,
                          void (*fn)(BlockState *st, void *ud), void *ud);
bool World_BlockStateEnsureFluids(World *world, int x, int y, int z, int count);
bool World_BlockStateGetFluid(World *world, int x, int y, int z, int tank,
                              FluidStack *out, U128 *capacity);
bool World_BlockStateSetFluid(World *world, int x, int y, int z, int tank,
                              FluidId id, U128 amount, U128 capacity);
U128 World_BlockStateAddFluid(World *world, int x, int y, int z, int tank,
                              FluidId id, U128 amount);
U128 World_BlockStateRemoveFluid(World *world, int x, int y, int z, int tank,
                                 FluidId id, U128 amount);
uint64_t FluidCell_MoveStack(BlockFluidTank *tank, ItemStack *cells,
                             ItemStack *out);
U128 World_BlockStateTransferFluid(World *world, int sx, int sy, int sz,
                                   int sTank, int dx, int dy, int dz, int dTank,
                                   U128 amount);
bool World_BlockStateEnsureEnergy(World *world, int x, int y, int z, int count);
bool World_BlockStateGetEnergy(World *world, int x, int y, int z, int storage,
                               U128 *amount, U128 *capacity);
bool World_BlockStateGetEnergyEx(World *world, int x, int y, int z, int storage,
                                 U128 *amount, U128 *capacity, U128 *maxReceive,
                                 U128 *maxExtract);
bool World_BlockStateSetEnergy(World *world, int x, int y, int z, int storage,
                               U128 amount, U128 capacity);
bool World_BlockStateSetEnergyEx(World *world, int x, int y, int z, int storage,
                                 U128 amount, U128 capacity, U128 maxReceive,
                                 U128 maxExtract);
U128 World_BlockStateAddEnergy(World *world, int x, int y, int z, int storage,
                               U128 amount);
U128 World_BlockStateRemoveEnergy(World *world, int x, int y, int z,
                                  int storage, U128 amount);
U128 World_BlockStateTransferEnergy(World *world, int sx, int sy, int sz,
                                    int sStorage, int dx, int dy, int dz,
                                    int dStorage, U128 amount);
U128 World_BlockStateAddEnergyInternal(World *world, int x, int y, int z,
                                       int storage, U128 amount);
U128 World_BlockStateRemoveEnergyInternal(World *world, int x, int y, int z,
                                          int storage, U128 amount);
U128 World_BlockStateTransferEnergyInternal(World *world, int sx, int sy,
                                            int sz, int sStorage, int dx,
                                            int dy, int dz, int dStorage,
                                            U128 amount);
U128 World_BlockStateTransferEnergyBurst(World *world, int sx, int sy, int sz,
                                         int sStorage, int dx, int dy, int dz,
                                         int dStorage, U128 amount,
                                         uint32_t srcBurst, uint32_t dstBurst);
void World_SpawnDrop(World *world, Vector3 pos, ItemId id, int count);
ItemStack *BlockState_AddSlot(BlockState *state, ItemId id, U128 count);
bool BlockState_EnsureSlots(BlockState *state, int count);
ItemStack *BlockState_Slot(BlockState *state, int index);
int BlockState_SlotCount(const BlockState *state);
int BlockState_GetProgress(const BlockState *state);
bool BlockState_SetProgress(BlockState *state, int progress);
bool BlockState_EnsureEnergy(BlockState *state, int count);

BlockKV *BlockState_KVFind(BlockState *state, const char *key);
int32_t BlockState_GetInt(BlockState *state, const char *key, int32_t fallback);
float BlockState_GetFloat(BlockState *state, const char *key, float fallback);
int BlockState_GetBool(BlockState *state, const char *key, int fallback);
const char *BlockState_GetString(BlockState *state, const char *key,
                                 const char *fallback);
ItemId BlockState_GetItem(BlockState *state, const char *key, ItemId fallback);
FluidId BlockState_GetFluid(BlockState *state, const char *key,
                            FluidId fallback);
bool BlockState_SetInt(BlockState *state, const char *key, int32_t value);
bool BlockState_SetFloat(BlockState *state, const char *key, float value);
bool BlockState_SetBool(BlockState *state, const char *key, int value);
bool BlockState_SetString(BlockState *state, const char *key,
                          const char *value);
bool BlockState_SetItem(BlockState *state, const char *key, ItemId id);
bool BlockState_SetFluid(BlockState *state, const char *key, FluidId id);
bool BlockState_Clear(BlockState *state, const char *key);
void World_SetTint(World *world, int x, int y, int z, uint8_t tint);
void World_Remesh(World *world, int x, int y, int z);
void World_MarkDirty(World *world, int x, int y, int z);
int World_GetBlockFacing(World *world, int x, int y, int z);
void World_SetBlockFacing(World *world, int x, int y, int z, int facing);
uint16_t World_GetAux(World *world, int x, int y, int z);
void World_SetAux(World *world, int x, int y, int z, uint16_t aux);
