#pragma once
#include "deps/raylib.h"
#include <stdint.h>
#include <stdbool.h>

#define MAX_BLOCK_TYPES 1024
#define TEXTURE_SIZE 16
#define ATLAS_SIZE 256

typedef uint16_t BlockId;

struct World;
struct BlockState;
struct GameState;
typedef void (*BlockTickFn)(struct World *world, int x, int y, int z, BlockId id, uint64_t tickTime);
typedef void (*BlockRandomTickFn)(struct World *world, int x, int y, int z, BlockId id, uint64_t tickTime);
typedef void (*BlockNeighborFn)(struct World *world, int x, int y, int z, int nx, int ny, int nz, BlockId nid, uint64_t tickTime);
typedef bool (*BlockInteractFn)(struct World *world, int x, int y, int z, struct GameState *game);
typedef void (*BlockPlacedFn)(struct World *world, int x, int y, int z, BlockId id, BlockId oldId);
typedef void (*BlockBrokenFn)(struct World *world, int x, int y, int z, BlockId id, BlockId newId, struct BlockState *state);
typedef void (*BlockRemovedFn)(struct World *world, int x, int y, int z, BlockId id, BlockId newId);
typedef void (*BlockSaveFn)(struct World *world, int x, int y, int z, BlockId id, struct BlockState *state);
typedef void (*BlockLoadFn)(struct World *world, int x, int y, int z, BlockId id, struct BlockState *state, int savedSchemaVersion);

typedef struct {
    float u0, v0, u1, v1;
} FaceUV;

typedef struct {
    const char *name;
    const char *tex[6];
    bool solid;
    bool transparent;
    float hardness;
    BlockId drop;
    uint8_t light;
    BlockTickFn tick;
    uint16_t tickInterval;
    bool tickOnPlace;
    BlockRandomTickFn randomTick;
    BlockNeighborFn onNeighborChanged;
    bool tickOnNeighborChange;
    BlockInteractFn onInteract;
    const char *machine;
    BlockPlacedFn onPlaced;
    BlockBrokenFn onBroken;
    BlockRemovedFn onRemoved;
    BlockSaveFn onSave;
    BlockLoadFn onLoad;
    int schemaVersion;
} BlockDef;

typedef struct {
    const char *name;
    uint16_t tiles[6];
    bool solid;
    bool transparent;
    float hardness;
    BlockId drop;
    uint8_t light;
    BlockTickFn tick;
    uint16_t tickInterval;
    bool tickOnPlace;
    BlockRandomTickFn randomTick;
    BlockNeighborFn onNeighborChanged;
    bool tickOnNeighborChange;
    BlockInteractFn onInteract;
    const char *machine;
    BlockPlacedFn onPlaced;
    BlockBrokenFn onBroken;
    BlockRemovedFn onRemoved;
    BlockSaveFn onSave;
    BlockLoadFn onLoad;
    int schemaVersion;
} BlockType;

enum {
    BLOCK_AIR = 0,
    BLOCK_GRASS,
    BLOCK_DIRT,
    BLOCK_STONE,
    BLOCK_SAND,
    BLOCK_OAK_LOG,
    BLOCK_OAK_LEAVES,
    BLOCK_PLANKS_OAK,
    BLOCK_GLASS,
    BLOCK_CRAFTING_TABLE,
    BLOCK_FURNACE,
    BLOCK_COBBLESTONE,
    BLOCK_COAL_ORE,
    BLOCK_IRON_ORE,
    BLOCK_GOLD_ORE,
    BLOCK_DIAMOND_ORE,
    BLOCK_REDSTONE_ORE,
    BLOCK_COUNT
};

#define BLOCK_TEX_ALL(p) { (p), (p), (p), (p), (p), (p) }
#define BLOCK_TEX_TB(top, side) { (top), (top), (side), (side), (side), (side) }
#define BLOCK_TEX_TBF(top, side,front) { (top), (top), (front), (side), (side), (side) }

void Block_InitRegistry(void);
void Block_RegisterAt(BlockId id, BlockDef def);
BlockId Block_Register(BlockDef def);
BlockType *Block_GetType(BlockId id);
FaceUV Block_GetFaceUV(BlockId id, int face);
bool Block_IsSolid(BlockId id);
bool Block_IsTransparent(BlockId id);
uint8_t Block_GetLight(BlockId id);
BlockId Block_Count(void);
void Block_UnloadRegistry(void);
Texture2D Block_GetAtlasTexture(void);
bool Block_Interact(struct World *world, int x, int y, int z, struct GameState *game);
bool MachineInteract(struct World *world, int x, int y, int z, struct GameState *game);
void MachineOnBroken(struct World *w, int x, int y, int z, BlockId id, BlockId newId, struct BlockState *st);
