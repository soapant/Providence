#pragma once
#include "deps/raylib.h"
#include <stdint.h>
#include <stdbool.h>
#include "block.h"
#include "items.h"

#define CHUNK_SIZE 16
#define WORLD_HEIGHT 256
#define WORLD_HEIGHT_BASE (-WORLD_HEIGHT / 2)

#define TICK_HZ 40
#define TICK_DT (1.0f / (float)TICK_HZ)

#define RANDOM_TICK_SPEED 3
#define MAX_SCHEDULED_PER_TICK 4096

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

typedef struct BlockState {
    ItemStack *slots;
    int slotCount;
    int slotCap;
    int progress;
} BlockState;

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
    struct WorldStream *stream;

    float tickAccum;
    uint64_t tickTime;
    ScheduledTick *ticks;
    int tickCount;
    int tickCap;
    uint64_t tickOrder;
    bool schedulingEnabled;
} World;

void World_Init(World *world);
void World_Update(World *world, Vector3 playerPos);
void World_Draw(World *world, Camera3D camera, Shader shader);
int World_GetBlock(World *world, int x, int y, int z);
void World_SetBlock(World *world, int x, int y, int z, BlockId id);
bool World_Save(World *world, Vector3 playerPos, float yaw, float pitch, const char *path,
                const ItemStack *mainInv, int mainInvCount,
                const ItemStack *craftInv, int craftInvCount,
                const ItemStack *cursor, int hotbarSlot);
bool World_Load(World *world, Vector3 *playerPos, float *yaw, float *pitch, const char *path,
                ItemStack *mainInv, int mainInvCount,
                ItemStack *craftInv, int craftInvCount,
                ItemStack *cursor, int *hotbarSlot);
int World_Raycast(World *world, Vector3 origin, Vector3 dir, Vector3 *outBlock, Vector3 *outNormal);
void World_Unload(World *world);

void World_Tick(World *world);
void World_AdvanceTicks(World *world, float dt);
void World_ScheduleTick(World *world, int x, int y, int z, uint32_t delayTicks);
void World_ScheduleTickFor(World *world, int x, int y, int z, BlockId type, uint32_t delayTicks);
void World_ScheduleTickPriority(World *world, int x, int y, int z, BlockId type, uint32_t delayTicks, int priority);
int World_GetTint(World *world, int x, int y, int z);
BlockState *World_GetBlockState(World *world, int x, int y, int z);
BlockState *World_EnsureBlockState(World *world, int x, int y, int z);
void World_ClearBlockState(World *world, int x, int y, int z);
ItemStack *BlockState_AddSlot(BlockState *state, ItemId id, uint8_t count);
void World_SetTint(World *world, int x, int y, int z, uint8_t tint);
void World_Remesh(World *world, int x, int y, int z);
