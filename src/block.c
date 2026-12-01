#include "block.h"
#include "world.h"
#include <string.h>

#define TILES_PER_ROW (ATLAS_SIZE / TEXTURE_SIZE)

static BlockType registry[MAX_BLOCK_TYPES];
static Texture2D atlasTexture;
static BlockId blockCount = 0;


static const BlockDef blockDefs[BLOCK_COUNT] = {
    [BLOCK_AIR] = { "Air", BLOCK_TEX_ALL(NULL), false, true, 0.0f, BLOCK_AIR, 0 },
    [BLOCK_GRASS] = { "Grass", { "assets/block/grass_top.png", "assets/block/grass_top.png", "assets/block/grass_side.png", "assets/block/grass_side.png", "assets/block/grass_side.png", "assets/block/grass_side.png" }, true, false, 0.6f, BLOCK_DIRT, 0 },
    [BLOCK_DIRT] = { "Dirt", BLOCK_TEX_ALL("assets/block/dirt.png"), true, false, 0.5f, BLOCK_DIRT, 0 },
    [BLOCK_STONE] = { "Stone", BLOCK_TEX_ALL("assets/block/stone.png"), true, false, 1.5f, BLOCK_STONE, 0 },
    [BLOCK_SAND] = { "Sand", BLOCK_TEX_ALL("assets/block/sand.png"), true, false, 0.5f, BLOCK_SAND, 0 },
    [BLOCK_OAK_LOG] = { "Oak Log", BLOCK_TEX_TB("assets/block/log_oak_top.png", "assets/block/log_oak.png"), true, false, 2.0f, BLOCK_OAK_LOG, 0 },
    [BLOCK_OAK_LEAVES] = { "Oak Leaves", BLOCK_TEX_ALL("assets/block/leaves_oak.png"), true, true, 0.2f, BLOCK_OAK_LEAVES, 0 },
    [BLOCK_PLANKS_OAK] = { "Oak Planks", BLOCK_TEX_ALL("assets/block/planks_oak.png"), true, false, 2.0f, BLOCK_PLANKS_OAK, 0 },
    [BLOCK_WATER] = { "Water", BLOCK_TEX_ALL("assets/block/water_still.png"), false, true, 0.0f, BLOCK_WATER, 0, false, 1, true },
};

static int FindTile(const char **paths, int *npaths, const char *p) {
    for (int i = 0; i < *npaths; i++) {
        if (strcmp(paths[i], p) == 0) return i;
    }
    paths[*npaths] = p;
    return (*npaths)++;
}

void Block_InitRegistry(void) {
    memset(registry, 0, sizeof(registry));

    const char *paths[MAX_BLOCK_TYPES * 6];
    int npaths = 0;

    uint16_t tileIndex[BLOCK_COUNT][6];
    for (int b = 0; b < BLOCK_COUNT; b++) {
        for (int f = 0; f < 6; f++) {
            const char *p = blockDefs[b].tex[f];
            if (p == NULL) p = blockDefs[b].tex[0];
            if (p == NULL) { tileIndex[b][f] = 0; continue; }
            tileIndex[b][f] = (uint16_t)FindTile(paths, &npaths, p);
        }
    }

    Image atlasImage = GenImageColor(ATLAS_SIZE, ATLAS_SIZE, (Color){0, 0, 0, 0 });
    for (int i = 0; i < npaths; i++) {
        Image tile = LoadImage(paths[i]);
        ImageDrawImage(&atlasImage, tile, (i % TILES_PER_ROW) * TEXTURE_SIZE, (i / TILES_PER_ROW) * TEXTURE_SIZE, WHITE);
        UnloadImage(tile);
    }
    atlasTexture = LoadTextureFromImage(atlasImage);
    UnloadImage(atlasImage);

    for (int b = 0; b < BLOCK_COUNT; b++) {
        registry[b].name = blockDefs[b].name;
        for (int f = 0; f < 6; f++) registry[b].tiles[f] = tileIndex[b][f];
        registry[b].solid = blockDefs[b].solid;
        registry[b].transparent = blockDefs[b].transparent;
        registry[b].hardness = blockDefs[b].hardness;
        registry[b].drop = blockDefs[b].drop;
        registry[b].light = blockDefs[b].light;
        registry[b].tick = blockDefs[b].tick;
        registry[b].tickInterval = blockDefs[b].tickInterval;
        registry[b].tickOnPlace = blockDefs[b].tickOnPlace;
        registry[b].randomTick = blockDefs[b].randomTick;
        registry[b].onNeighborChanged = blockDefs[b].onNeighborChanged;
        registry[b].tickOnNeighborChange = blockDefs[b].tickOnNeighborChange;
    }
    blockCount = BLOCK_COUNT;
}

BlockType *Block_GetType(BlockId id) {
    if (id >= MAX_BLOCK_TYPES) return &registry[0];
    return &registry[id];
}

FaceUV Block_GetFaceUV(BlockId id, int face) {
    int tile = registry[id].tiles[face];
    int col = tile % TILES_PER_ROW;
    int row = tile / TILES_PER_ROW;
    float size = (float)TEXTURE_SIZE / (float)ATLAS_SIZE;
    return (FaceUV){ col * size, row * size, (col + 1) * size, (row + 1) * size };
}

bool Block_IsSolid(BlockId id) {
    if (id >= MAX_BLOCK_TYPES) return false;
    return registry[id].solid;
}

bool Block_IsTransparent(BlockId id) {
    if (id >= MAX_BLOCK_TYPES) return true;
    return registry[id].transparent;
}

uint8_t Block_GetLight(BlockId id) {
    if (id >= MAX_BLOCK_TYPES) return 0;
    return registry[id].light;
}

BlockId Block_Count(void) {
    return blockCount;
}

Texture2D Block_GetAtlasTexture(void) {
    return atlasTexture;
}

void Block_UnloadRegistry(void) {
    UnloadTexture(atlasTexture);
}
