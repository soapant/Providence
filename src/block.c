#include "block.h"
#include <stdlib.h>
#include <string.h>

static BlockType registry[MAX_BLOCK_TYPES];
static Texture2D atlasTexture;

static FaceUV GetTileUV(int col, int row) {
    float tileSize = (float)TEXTURE_SIZE / (float)ATLAS_SIZE;
    float u0 = col * tileSize;
    float v0 = row * tileSize;
    float u1 = u0 + tileSize;
    float v1 = v0 + tileSize;
    return (FaceUV){ u0, v0, u1, v1 };
}

void Block_InitRegistry(void) {
    memset(registry, 0, sizeof(registry));

    Image atlasImage = GenImageColor(ATLAS_SIZE, ATLAS_SIZE, (Color){0, 0, 0, 0});

    Image grassTop = LoadImage("assets/blocks/grass_top.png");
    Image grassSide = LoadImage("assets/blocks/grass_side.png");

    ImageDrawImage(&atlasImage, grassTop, 0, 0, WHITE);

    ImageDrawImage(&atlasImage, grassSide, TEXTURE_SIZE, 0, WHITE);

    atlasTexture = LoadTextureFromImage(atlasImage);

    UnloadImage(grassTop);
    UnloadImage(grassSide);
    UnloadImage(atlasImage);

    registry[0] = (BlockType){0, "Air", { {0,0,0,0}, {0,0,0,0}, {0,0,0,0}, {0,0,0,0}, {0,0,0,0}, {0,0,0,0} }};

    FaceUV topUV  = GetTileUV(0, 0); 
    FaceUV sideUV = GetTileUV(1, 0); 
    registry[1] = (BlockType){1, "Grass", { topUV, sideUV, sideUV, sideUV, sideUV, sideUV }};
}

BlockType *Block_GetType(BlockId id) {
    return &registry[id];
}

Texture2D Block_GetAtlasTexture(void) {
    return atlasTexture;
}

void Block_UnloadRegistry(void) {
    UnloadTexture(atlasTexture);
}
