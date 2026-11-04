#pragma once
#include "deps/raylib.h"
#include <stdint.h>

#define MAX_BLOCK_TYPES 256

typedef uint8_t BlockId;

typedef struct {
    BlockId id;
    const char *name;
    Texture2D faces[6]; // Top, Bottom, Left, Right, Front, Back
} BlockType;

void Block_InitRegistry(void);
BlockType *Block_GetType(BlockId id);
void Block_UnloadRegistry(void);
