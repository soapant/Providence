#pragma once
#include "deps/raylib.h"
#include <stdint.h>

#define MAX_BLOCK_TYPES 1024
#define TEXTURE_SIZE 16
#define ATLAS_SIZE 256

typedef uint16_t BlockId;

typedef struct {
    float u0, v0, u1, v1;
} FaceUV;

typedef struct {
    const char *name;
    uint16_t tiles[6];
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
    BLOCK_COUNT
};

void Block_InitRegistry(void);
BlockType *Block_GetType(BlockId id);
FaceUV Block_GetFaceUV(BlockId id, int face);
void Block_UnloadRegistry(void);
Texture2D Block_GetAtlasTexture(void);
