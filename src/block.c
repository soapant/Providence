#include "block.h"
#include <string.h>

#define TILES_PER_ROW (ATLAS_SIZE / TEXTURE_SIZE)

typedef enum {
    TILE_GRASS_TOP,
    TILE_GRASS_SIDE,
    TILE_STONE_SIDE,
    TILE_DIRT_SIDE,
    TILE_SAND_SIDE,
    TILE_LOG_OAK_SIDE,
    TILE_LOG_OAK_TOP,
    TILE_LEAVES_OAK_SIDE,
    TILE_PLANKS_OAK_SIDE,
    TILE_COUNT
} TileId;

typedef struct {
    const char *name;
    uint16_t tiles[6];
} BlockDef;

static BlockType registry[MAX_BLOCK_TYPES];
static Texture2D atlasTexture;

static const char *tilePaths[TILE_COUNT] = {
    [TILE_GRASS_TOP]     = "assets/block/grass_top.png",
    [TILE_GRASS_SIDE]    = "assets/block/grass_side.png",
    [TILE_STONE_SIDE]    = "assets/block/stone.png",
    [TILE_DIRT_SIDE]     = "assets/block/dirt.png",
    [TILE_SAND_SIDE]     = "assets/block/sand.png",
    [TILE_LOG_OAK_SIDE]  = "assets/block/log_oak.png",
    [TILE_LOG_OAK_TOP]   = "assets/block/log_oak_top.png",
    [TILE_LEAVES_OAK_SIDE] = "assets/block/leaves_oak.png",
    [TILE_PLANKS_OAK_SIDE] = "assets/block/planks_oak.png",
};

static const BlockDef blockDefs[BLOCK_COUNT] = {
    [BLOCK_AIR]   = { "Air",   {0, 0, 0, 0, 0, 0} },
    [BLOCK_GRASS] = { "Grass", {TILE_GRASS_TOP, TILE_GRASS_SIDE, TILE_GRASS_SIDE, TILE_GRASS_SIDE, TILE_GRASS_SIDE, TILE_GRASS_SIDE} },
    [BLOCK_STONE] = { "Stone", {TILE_STONE_SIDE, TILE_STONE_SIDE, TILE_STONE_SIDE, TILE_STONE_SIDE, TILE_STONE_SIDE, TILE_STONE_SIDE} },
    [BLOCK_DIRT] = { "Dirt", {TILE_DIRT_SIDE, TILE_DIRT_SIDE, TILE_DIRT_SIDE, TILE_DIRT_SIDE, TILE_DIRT_SIDE, TILE_DIRT_SIDE} },
    [BLOCK_SAND] = { "Sand", {TILE_SAND_SIDE, TILE_SAND_SIDE, TILE_SAND_SIDE, TILE_SAND_SIDE, TILE_SAND_SIDE, TILE_SAND_SIDE} },
    [BLOCK_OAK_LOG] = { "Oak Log", {TILE_LOG_OAK_TOP, TILE_LOG_OAK_TOP, TILE_LOG_OAK_SIDE, TILE_LOG_OAK_SIDE, TILE_LOG_OAK_SIDE, TILE_LOG_OAK_SIDE} },
    [BLOCK_OAK_LEAVES] = { "Oak Leaves", {TILE_LEAVES_OAK_SIDE, TILE_LEAVES_OAK_SIDE, TILE_LEAVES_OAK_SIDE, TILE_LEAVES_OAK_SIDE, TILE_LEAVES_OAK_SIDE, TILE_LEAVES_OAK_SIDE} },
    [BLOCK_PLANKS_OAK] = { "Oak Planks", {TILE_PLANKS_OAK_SIDE, TILE_PLANKS_OAK_SIDE, TILE_PLANKS_OAK_SIDE, TILE_PLANKS_OAK_SIDE, TILE_PLANKS_OAK_SIDE, TILE_PLANKS_OAK_SIDE} },
};

void Block_InitRegistry(void) {
    memset(registry, 0, sizeof(registry));

    Image atlasImage = GenImageColor(ATLAS_SIZE, ATLAS_SIZE, (Color){0, 0, 0, 0});

    for (int i = 0; i < TILE_COUNT; i++) {
        Image tile = LoadImage(tilePaths[i]);
        ImageDrawImage(&atlasImage, tile, (i % TILES_PER_ROW) * TEXTURE_SIZE, (i / TILES_PER_ROW) * TEXTURE_SIZE, WHITE);
        UnloadImage(tile);
    }

    atlasTexture = LoadTextureFromImage(atlasImage);
    UnloadImage(atlasImage);

    for (int i = 0; i < BLOCK_COUNT; i++) {
        registry[i].name = blockDefs[i].name;
        memcpy(registry[i].tiles, blockDefs[i].tiles, sizeof(registry[i].tiles));
    }
}

BlockType *Block_GetType(BlockId id) {
    return &registry[id];
}

FaceUV Block_GetFaceUV(BlockId id, int face) {
    int tile = registry[id].tiles[face];
    int col = tile % TILES_PER_ROW;
    int row = tile / TILES_PER_ROW;
    float size = (float)TEXTURE_SIZE / (float)ATLAS_SIZE;
    return (FaceUV){ col * size, row * size, (col + 1) * size, (row + 1) * size };
}

Texture2D Block_GetAtlasTexture(void) {
    return atlasTexture;
}

void Block_UnloadRegistry(void) {
    UnloadTexture(atlasTexture);
}
