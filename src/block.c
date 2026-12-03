#include "block.h"
#include "world.h"
#include "game.h"
#include "gui.h"
#include "recipes.h"
#include <string.h>

#define TILES_PER_ROW (ATLAS_SIZE / TEXTURE_SIZE)

static BlockType registry[MAX_BLOCK_TYPES];
static BlockDef pendingDefs[MAX_BLOCK_TYPES];
static BlockId pendingIds[MAX_BLOCK_TYPES];
static int pendingCount = 0;
static Texture2D atlasTexture;
static BlockId blockCount = 0;

void Block_RegisterAt(BlockId id, BlockDef def) {
    if (id >= MAX_BLOCK_TYPES) return;
    if (pendingCount >= MAX_BLOCK_TYPES) return;
    if (def.hardness == 0.0f) def.hardness = 2.0f;
    pendingIds[pendingCount] = id;
    pendingDefs[pendingCount] = def;
    pendingCount++;
}

BlockId Block_Register(BlockDef def) {
    BlockId id = 0;
    for (int i = 0; i < pendingCount; i++) if (pendingIds[i] + 1 > id) id = pendingIds[i] + 1;
    if (id < BLOCK_COUNT) id = BLOCK_COUNT;
    Block_RegisterAt(id, def);
    return id;
}



static const BlockDef blockDefs[BLOCK_COUNT] = {
    [BLOCK_AIR] = { "Air", BLOCK_TEX_ALL(NULL), false, true, 0.0f, BLOCK_AIR, 0 },
    [BLOCK_GRASS] = { "Grass", { "assets/block/grass_top.png", "assets/block/grass_top.png", "assets/block/grass_side.png", "assets/block/grass_side.png", "assets/block/grass_side.png", "assets/block/grass_side.png" }, true, false, 0.6f, BLOCK_DIRT, 0 },
    [BLOCK_DIRT] = { "Dirt", BLOCK_TEX_ALL("assets/block/dirt.png"), true, false, 0.5f, BLOCK_DIRT, 0 },
    [BLOCK_STONE] = { "Stone", BLOCK_TEX_ALL("assets/block/stone.png"), true, false, 1.5f, BLOCK_COBBLESTONE, 0 },
    [BLOCK_COBBLESTONE] = { "Cobblestone", BLOCK_TEX_ALL("assets/block/cobblestone.png"), true, false, 2.0f, BLOCK_COBBLESTONE, 0 },
    [BLOCK_SAND] = { "Sand", BLOCK_TEX_ALL("assets/block/sand.png"), true, false, 0.5f, BLOCK_SAND, 0 },
    [BLOCK_OAK_LOG] = { "Oak Log", BLOCK_TEX_TB("assets/block/log_oak_top.png", "assets/block/log_oak.png"), true, false, 2.0f, BLOCK_OAK_LOG, 0 },
    [BLOCK_OAK_LEAVES] = { "Oak Leaves", BLOCK_TEX_ALL("assets/block/leaves_oak.png"), true, true, 0.2f, BLOCK_OAK_LEAVES, 0 },
    [BLOCK_PLANKS_OAK] = { "Oak Planks", BLOCK_TEX_ALL("assets/block/planks_oak.png"), true, false, 2.0f, BLOCK_PLANKS_OAK, 0 },
    [BLOCK_GLASS] = { "Glass", BLOCK_TEX_ALL("assets/block/glass.png"), true, true, 0.3f, BLOCK_GLASS, 0 },
    [BLOCK_COAL_ORE] = { "Coal Ore", BLOCK_TEX_ALL("assets/block/coal_ore.png"), true, false, 1.5f, BLOCK_COAL_ORE, 0 },
    [BLOCK_IRON_ORE] = { "Iron Ore", BLOCK_TEX_ALL("assets/block/iron_ore.png"), true, false, 3.0f, BLOCK_IRON_ORE, 0 },
    [BLOCK_GOLD_ORE] = { "Gold Ore", BLOCK_TEX_ALL("assets/block/gold_ore.png"), true, false, 3.0f, BLOCK_GOLD_ORE, 0 },
    [BLOCK_DIAMOND_ORE] = { "Diamond Ore", BLOCK_TEX_ALL("assets/block/diamond_ore.png"), true, false, 3.0f, BLOCK_DIAMOND_ORE, 0 },
    [BLOCK_REDSTONE_ORE] = { "Redstone Ore", BLOCK_TEX_ALL("assets/block/redstone_ore.png"), true, false, 3.0f, BLOCK_REDSTONE_ORE, 0 },
    [BLOCK_TANK] = { "Tank", BLOCK_TEX_ALL("assets/block/glass.png"), true, true, 2.0f, BLOCK_TANK, 0 },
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

    static BlockDef all[MAX_BLOCK_TYPES];
    memset(all, 0, sizeof(all));
    int allCount = BLOCK_COUNT;
    for (int b = 0; b < BLOCK_COUNT; b++) all[b] = blockDefs[b];
    for (int i = 0; i < pendingCount; i++) {
        BlockId id = pendingIds[i];
        all[id] = pendingDefs[i];
        if ((int)id + 1 > allCount) allCount = (int)id + 1;
    }

    const char *paths[MAX_BLOCK_TYPES * 6];
    int npaths = 0;

    uint16_t tileIndex[MAX_BLOCK_TYPES][6];
    for (int b = 0; b < allCount; b++) {
        for (int f = 0; f < 6; f++) {
            const char *p = all[b].tex[f];
            if (p == NULL) p = all[b].tex[0];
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

    for (int b = 0; b < allCount; b++) {
        registry[b].name = all[b].name;
        for (int f = 0; f < 6; f++) registry[b].tiles[f] = tileIndex[b][f];
        registry[b].solid = all[b].solid;
        registry[b].transparent = all[b].transparent;
        registry[b].hardness = all[b].hardness;
        registry[b].drop = all[b].drop;
        registry[b].light = all[b].light;
        registry[b].tick = all[b].tick;
        registry[b].tickInterval = all[b].tickInterval;
        registry[b].tickOnPlace = all[b].tickOnPlace;
        registry[b].randomTick = all[b].randomTick;
        registry[b].onNeighborChanged = all[b].onNeighborChanged;
        registry[b].tickOnNeighborChange = all[b].tickOnNeighborChange;
        registry[b].onInteract = all[b].onInteract;
        registry[b].machine = all[b].machine;
        registry[b].onPlaced = all[b].onPlaced;
        registry[b].onBroken = all[b].onBroken;
        registry[b].onRemoved = all[b].onRemoved;
        registry[b].onSave = all[b].onSave;
        registry[b].onLoad = all[b].onLoad;
        registry[b].schemaVersion = all[b].schemaVersion;
    }
    blockCount = (BlockId)allCount;
}

BlockType *Block_GetType(BlockId id) {
    if (id >= MAX_BLOCK_TYPES) return &registry[0];
    return &registry[id];
}

BlockId Block_FromName(const char *name) {
    if (name == NULL) return BLOCK_AIR;
    for (BlockId i = 0; i < blockCount; i++) {
        if (registry[i].name != NULL && strcmp(registry[i].name, name) == 0) return i;
    }
    return BLOCK_AIR;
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



void MachineOnBroken(struct World *w, int x, int y, int z, BlockId id, BlockId newId, struct BlockState *st) {
    (void)id; (void)newId;
    if (st == NULL) return;
    Vector3 pos = (Vector3){ (float)x + 0.5f, (float)y + 0.5f, (float)z + 0.5f };
    for (int s = 0; s < st->slotCount; s++) {
        ItemId sid = st->slots[s].id;
        int scount = st->slots[s].count;
        if (sid == 0 || scount <= 0) continue;
        World_SpawnDrop(w, pos, sid, scount);
    }
}



bool Block_Interact(struct World *world, int x, int y, int z, struct GameState *game) {
    BlockId id = (BlockId)World_GetBlock(world, x, y, z);
    BlockType *bt = Block_GetType(id);
    if (bt->onInteract == NULL) return false;
    bool r = bt->onInteract(world, x, y, z, game);
    EnableCursor();
    return r;
}
