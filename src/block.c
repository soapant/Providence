#include "block.h"
#include <stdlib.h>
#include <string.h>


static BlockType registry[MAX_BLOCK_TYPES];

void Block_InitRegistry(void) {
    memset(registry, 0, sizeof(registry));

    registry[0] = (BlockType){0, "Air", {0}};

    registry[1] = (BlockType){1, "Grass", {
        LoadTexture("assets/blocks/grass_top.png"),
        LoadTexture("assets/blocks/grass_side.png"),
        LoadTexture("assets/blocks/grass_side.png"),
        LoadTexture("assets/blocks/grass_side.png"),
        LoadTexture("assets/blocks/grass_side.png"),
        LoadTexture("assets/blocks/grass_side.png")
    }}; 
}

BlockType *Block_GetType(BlockId id) {
    return &registry[id];
}

void Block_UnloadRegistry(void) {
    for (int i = 0; i < MAX_BLOCK_TYPES; i++) {
        for (int f = 0; f < 6; f++) {
            if (registry[i].faces[f].id > 0) {
                UnloadTexture(registry[i].faces[f]);
            }
        }
    }
}
