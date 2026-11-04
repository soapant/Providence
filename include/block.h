#pragma once
#include "deps/raylib.h"
#include <stdint.h>

#define MAX_BLOCK_TYPES 1024
#define TEXTURE_SIZE 16
#define ATLAS_SIZE 256

typedef uint8_t BlockId;

typedef struct {
    float u0, v0, u1, v1;
} FaceUV;

typedef struct {
    BlockId id;
    const char *name;
    FaceUV faces[6];
} BlockType;

void Block_InitRegistry(void);
BlockType *Block_GetType(BlockId id);
void Block_UnloadRegistry(void);
Texture2D Block_GetAtlasTexture(void);
