#include "block.h"
#include "world.h"
#include "game.h"
#include "gui.h"
#include "recipes.h"
#include "json.h"
#include <string.h>
#include <stdlib.h>
#include <stdio.h>

#define TILES_PER_ROW (ATLAS_SIZE / TEXTURE_SIZE)

static BlockType registry[MAX_BLOCK_TYPES];
static BlockDef defs[MAX_BLOCK_TYPES];
static Texture2D atlasTexture;
static BlockId blockCount = 0;
static bool builtinsReady = false;

BlockId gBlockAir=0,gBlockGrass=0,gBlockDirt=0,gBlockStone=0,gBlockCobblestone=0,gBlockSand=0,gBlockOakLog=0,gBlockOakLeaves=0,gBlockPlanksOak=0,gBlockGlass=0,gBlockCraftingTable=0,gBlockFurnace=0,gBlockCoalOre=0,gBlockIronOre=0,gBlockGoldOre=0,gBlockDiamondOre=0,gBlockRedstoneOre=0,gBlockDrum=0;

static char *StrDupOrNull(const char *s){ return s ? strdup(s) : NULL; }
static void CopyDefStrings(BlockDef *dst, BlockDef src){
    dst->name = StrDupOrNull(src.name);
    dst->drop = StrDupOrNull(src.drop);
    dst->machine = StrDupOrNull(src.machine);
    for(int f=0;f<6;f++) dst->tex[f]=StrDupOrNull(src.tex[f]);
}

static void EnsureBuiltins(void){
    if(builtinsReady) return;
    builtinsReady = true;
    static const BlockDef builtins[] = {
        { "Air", BLOCK_TEX_ALL(NULL), false, true, 0.0f, NULL, 0 },
        { "Grass", { "assets/block/grass_top.png", "assets/block/grass_top.png", "assets/block/grass_side.png", "assets/block/grass_side.png", "assets/block/grass_side.png", "assets/block/grass_side.png" }, true, false, 0.6f, "Dirt", 0 },
        { "Dirt", BLOCK_TEX_ALL("assets/block/dirt.png"), true, false, 0.5f, "Dirt", 0 },
        { "Stone", BLOCK_TEX_ALL("assets/block/stone.png"), true, false, 1.5f, "Cobblestone", 0 },
        { "Cobblestone", BLOCK_TEX_ALL("assets/block/cobblestone.png"), true, false, 2.0f, "Cobblestone", 0 },
        { "Sand", BLOCK_TEX_ALL("assets/block/sand.png"), true, false, 0.5f, "Sand", 0 },
        { "Oak Log", BLOCK_TEX_TB("assets/block/log_oak_top.png", "assets/block/log_oak.png"), true, false, 2.0f, "Oak Log", 0 },
        { "Oak Leaves", BLOCK_TEX_ALL("assets/block/leaves_oak.png"), true, true, 0.2f, "Oak Leaves", 0 },
        { "Oak Planks", BLOCK_TEX_ALL("assets/block/planks_oak.png"), true, false, 2.0f, "Oak Planks", 0 },
        { "Glass", BLOCK_TEX_ALL("assets/block/glass.png"), true, true, 0.3f, "Glass", 0 },
        { "Coal Ore", BLOCK_TEX_ALL("assets/block/coal_ore.png"), true, false, 1.5f, "Coal Ore", 0 },
        { "Iron Ore", BLOCK_TEX_ALL("assets/block/iron_ore.png"), true, false, 3.0f, "Iron Ore", 0 },
        { "Gold Ore", BLOCK_TEX_ALL("assets/block/gold_ore.png"), true, false, 3.0f, "Gold Ore", 0 },
        { "Diamond Ore", BLOCK_TEX_ALL("assets/block/diamond_ore.png"), true, false, 3.0f, "Diamond Ore", 0 },
        { "Redstone Ore", BLOCK_TEX_ALL("assets/block/redstone_ore.png"), true, false, 3.0f, "Redstone Ore", 0 },
    };
    int n=(int)(sizeof(builtins)/sizeof(builtins[0]));
    for(int i=0;i<n && blockCount<MAX_BLOCK_TYPES;i++){
        BlockDef d=builtins[i];
        BlockDef c={0};
        memcpy(&c,&d,sizeof(c));
        CopyDefStrings(&c,d);
        defs[blockCount++]=c;
    }
}

BlockId Block_Register(BlockDef def) {
    EnsureBuiltins();
    if (def.name == NULL) return BLOCK_AIR;
    if (def.hardness == 0.0f) def.hardness = 2.0f;
    for (BlockId i = 0; i < blockCount; i++) {
        if (defs[i].name && strcmp(defs[i].name, def.name) == 0) {
            BlockDef c={0}; memcpy(&c,&def,sizeof(c)); CopyDefStrings(&c,def);
            /* preserve id slot, replace def; callbacks/data updated */
            defs[i]=c;
            return i;
        }
    }
    if (blockCount >= MAX_BLOCK_TYPES) return BLOCK_AIR;
    BlockDef c={0}; memcpy(&c,&def,sizeof(c)); CopyDefStrings(&c,def);
    defs[blockCount]=c;
    return blockCount++;
}

static int FindTile(const char **paths, int *npaths, const char *p) {
    for (int i = 0; i < *npaths; i++) {
        if (strcmp(paths[i], p) == 0) return i;
    }
    paths[*npaths] = p;
    return (*npaths)++;
}

static void SetGlobals(void) {
    gBlockAir = Block_FromName("Air");
    gBlockGrass = Block_FromName("Grass");
    gBlockDirt = Block_FromName("Dirt");
    gBlockStone = Block_FromName("Stone");
    gBlockCobblestone = Block_FromName("Cobblestone");
    gBlockSand = Block_FromName("Sand");
    gBlockOakLog = Block_FromName("Oak Log");
    gBlockOakLeaves = Block_FromName("Oak Leaves");
    gBlockPlanksOak = Block_FromName("Oak Planks");
    gBlockGlass = Block_FromName("Glass");
    gBlockCraftingTable = Block_FromName("Crafting Table");
    gBlockFurnace = Block_FromName("Furnace");
    gBlockCoalOre = Block_FromName("Coal Ore");
    gBlockIronOre = Block_FromName("Iron Ore");
    gBlockGoldOre = Block_FromName("Gold Ore");
    gBlockDiamondOre = Block_FromName("Diamond Ore");
    gBlockRedstoneOre = Block_FromName("Redstone Ore");
    gBlockDrum = Block_FromName("Drum");
}

void Block_InitRegistry(void) {
    EnsureBuiltins();
    memset(registry, 0, sizeof(registry));

    const char *paths[MAX_BLOCK_TYPES * 6];
    int npaths = 0;
    uint16_t tileIndex[MAX_BLOCK_TYPES][6];
    for (BlockId b = 0; b < blockCount; b++) {
        for (int f = 0; f < 6; f++) {
            const char *p = defs[b].tex[f];
            if (p == NULL) p = defs[b].tex[0];
            if (p == NULL) { tileIndex[b][f] = 0; continue; }
            tileIndex[b][f] = (uint16_t)FindTile(paths, &npaths, p);
        }
    }

    Image atlasImage = GenImageColor(ATLAS_SIZE, ATLAS_SIZE, (Color){0, 0, 0, 0});
    for (int i = 0; i < npaths; i++) {
        Image tile = LoadImage(paths[i]);
        ImageDrawImage(&atlasImage, tile, (i % TILES_PER_ROW) * TEXTURE_SIZE, (i / TILES_PER_ROW) * TEXTURE_SIZE, WHITE);
        UnloadImage(tile);
    }
    if (atlasTexture.id != 0) UnloadTexture(atlasTexture);
    atlasTexture = LoadTextureFromImage(atlasImage);
    UnloadImage(atlasImage);

    for (BlockId b = 0; b < blockCount; b++) {
        BlockDef *d = &defs[b];
        registry[b].name = d->name;
        for (int f = 0; f < 6; f++) registry[b].tiles[f] = tileIndex[b][f];
        registry[b].solid = d->solid;
        registry[b].transparent = d->transparent;
        registry[b].hardness = d->hardness;
        registry[b].drop = BLOCK_AIR;
        registry[b].light = d->light;
        registry[b].tick = d->tick;
        registry[b].tickInterval = d->tickInterval;
        registry[b].tickOnPlace = d->tickOnPlace;
        registry[b].randomTick = d->randomTick;
        registry[b].onNeighborChanged = d->onNeighborChanged;
        registry[b].tickOnNeighborChange = d->tickOnNeighborChange;
        registry[b].onInteract = d->onInteract;
        registry[b].machine = d->machine;
        registry[b].onPlaced = d->onPlaced;
        registry[b].onBroken = d->onBroken;
        registry[b].onRemoved = d->onRemoved;
        registry[b].onSave = d->onSave;
        registry[b].onLoad = d->onLoad;
        registry[b].schemaVersion = d->schemaVersion;
    }
    for (BlockId b = 0; b < blockCount; b++) {
        const char *dn = defs[b].drop;
        if (dn == NULL || dn[0] == 0) registry[b].drop = b;
        else {
            BlockId did = Block_FromName(dn);
            registry[b].drop = (did != BLOCK_AIR || strcmp(dn, "Air") == 0) ? did : b;
        }
    }
    SetGlobals();
}

BlockType *Block_GetType(BlockId id) { if (id >= blockCount) return &registry[0]; return &registry[id]; }
BlockId Block_FromName(const char *name) { if(!name) return BLOCK_AIR; for(BlockId i=0;i<blockCount;i++) if(registry[i].name && strcmp(registry[i].name,name)==0) return i; /* fallback defs during init */ for(BlockId i=0;i<blockCount;i++) if(defs[i].name && strcmp(defs[i].name,name)==0) return i; return BLOCK_AIR; }
FaceUV Block_GetFaceUV(BlockId id, int face) { if (id >= blockCount) id = 0; int tile = registry[id].tiles[face]; int col = tile % TILES_PER_ROW; int row = tile / TILES_PER_ROW; float size = (float)TEXTURE_SIZE / (float)ATLAS_SIZE; return (FaceUV){ col * size, row * size, (col + 1) * size, (row + 1) * size }; }
bool Block_IsSolid(BlockId id) { return id < blockCount && registry[id].solid; }
bool Block_IsTransparent(BlockId id) { return id >= blockCount || registry[id].transparent; }
uint8_t Block_GetLight(BlockId id) { return id < blockCount ? registry[id].light : 0; }
BlockId Block_Count(void) { return blockCount; }
Texture2D Block_GetAtlasTexture(void) { return atlasTexture; }

void Block_LoadManifest(const char *path){
    Json *root = Json_ParseFile(path);
    if(!root){ fprintf(stderr,"WARN: could not load block manifest: %s\n", path); return; }
    const Json *arr = Json_Type(root)==JSON_ARRAY ? root : Json_Get(root,"blocks");
    if(arr && Json_Type(arr)==JSON_ARRAY){
        int n=Json_Len(arr);
        for(int i=0;i<n;i++){
            const Json *j=Json_At(arr,i);
            if(!j || Json_Type(j)!=JSON_OBJECT) continue;
            const char *name=Json_Str(Json_Get(j,"name"));
            if(!name||!name[0]) continue;
            BlockDef def={0};
            def.name=name;
            def.solid=Json_Bool(Json_Get(j,"solid"), true);
            def.transparent=Json_Bool(Json_Get(j,"transparent"), false);
            def.hardness=(float)Json_Num(Json_Get(j,"hardness"), 2.0);
            def.drop=Json_Str(Json_Get(j,"drop"));
            def.light=(uint8_t)Json_Num(Json_Get(j,"light"), 0);
            const char *tex=Json_Str(Json_Get(j,"tex"));
            const char *top=Json_Str(Json_Get(j,"texTop"));
            const char *side=Json_Str(Json_Get(j,"texSide"));
            const char *front=Json_Str(Json_Get(j,"texFront"));
            if(!top) top=tex; if(!side) side=tex; if(!front) front=side;
            def.tex[0]=top; def.tex[1]=top; def.tex[2]=side; def.tex[3]=front; def.tex[4]=side; def.tex[5]=side;
            Block_Register(def);
        }
    }
    Json_Free(root);
}

void Block_UnloadRegistry(void) { if (atlasTexture.id!=0) UnloadTexture(atlasTexture); atlasTexture.id=0; }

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
