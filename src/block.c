#include "block.h"
#include "world.h"
#include "game.h"
#include "gui.h"
#include "recipes.h"
#include <string.h>

#define TILES_PER_ROW (ATLAS_SIZE / TEXTURE_SIZE)

static BlockType registry[MAX_BLOCK_TYPES];
static Texture2D atlasTexture;
static BlockId blockCount = 0;


static bool CraftingTableInteract(struct World *w, int x, int y, int z, struct GameState *game);
static bool FurnaceInteract(struct World *w, int x, int y, int z, struct GameState *game);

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
    [BLOCK_CRAFTING_TABLE] = { "Crafting Table", BLOCK_TEX_TB("assets/block/crafting_table_top.png", "assets/block/crafting_table_side.png"), true, false, 2.0f, BLOCK_CRAFTING_TABLE, 0, NULL, 0, false, NULL, NULL, false, CraftingTableInteract },
    [BLOCK_FURNACE] = { "Furnace", BLOCK_TEX_TBF("assets/block/furnace_top.png", "assets/block/furnace_side.png", "assets/block/furnace_front.png"), true, false, 3.5f, BLOCK_FURNACE, 0, MachineTick, 1, true, NULL, NULL, false, FurnaceInteract, "furnace" },
    [BLOCK_COAL_ORE] = { "Coal Ore", BLOCK_TEX_ALL("assets/block/coal_ore.png"), true, false, 1.5f, BLOCK_COAL_ORE, 0 },
    [BLOCK_IRON_ORE] = { "Iron Ore", BLOCK_TEX_ALL("assets/block/iron_ore.png"), true, false, 3.0f, BLOCK_IRON_ORE, 0 },
    [BLOCK_GOLD_ORE] = { "Gold Ore", BLOCK_TEX_ALL("assets/block/gold_ore.png"), true, false, 3.0f, BLOCK_GOLD_ORE, 0 },
    [BLOCK_DIAMOND_ORE] = { "Diamond Ore", BLOCK_TEX_ALL("assets/block/diamond_ore.png"), true, false, 3.0f, BLOCK_DIAMOND_ORE, 0 },
    [BLOCK_REDSTONE_ORE] = { "Redstone Ore", BLOCK_TEX_ALL("assets/block/redstone_ore.png"), true, false, 3.0f, BLOCK_REDSTONE_ORE, 0 },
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
        registry[b].onInteract = blockDefs[b].onInteract;
        registry[b].machine = blockDefs[b].machine;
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



static bool CraftingTableInteract(struct World *w, int x, int y, int z, struct GameState *game) {
    (void)w; (void)x; (void)y; (void)z;
    game->invOpen = true;
    game->guiOpen = false;
    EnableCursor();
    return true;
}

void MachineTick(struct World *w, int x, int y, int z, BlockId id, uint64_t tickTime) {
    (void)tickTime;
    BlockType *bt = Block_GetType(id);
    const char *machineId = bt->machine != NULL ? bt->machine : "";
    const MachineDef *m = Machine_Find(machineId);

    int inputSlots = m != NULL ? m->inputSlots : 1;
    int outputSlots = m != NULL ? m->outputSlots : 1;
    bool hasFuel = m != NULL ? m->fuelSlot >= 0 : false;
    unsigned int defTime = m != NULL && m->time > 0 ? m->time : 40;
    int fuelSlot = hasFuel ? inputSlots : -1;
    int outBase = inputSlots + (hasFuel ? 1 : 0);
    int totalSlots = outBase + outputSlots;

    BlockState *st = World_GetBlockState(w, x, y, z);
    if (st == NULL) return;
    while (st->slotCount < totalSlots) BlockState_AddSlot(st, 0, 0);

    ItemStack grid[9] = {0};
    for (int i = 0; i < inputSlots && i < 9; i++) grid[i] = st->slots[i];
    const Recipe *r = Recipes_Match(machineId, grid);

    bool fuelOk = !hasFuel || (fuelSlot >= 0 && st->slots[fuelSlot].count > 0 &&
        (m == NULL || m->fuelTag == NULL || Item_HasTag(st->slots[fuelSlot].id, m->fuelTag)));

    bool canOutput = false;
    if (r != NULL) {
        for (int o = 0; o < outputSlots; o++) {
            ItemStack *out = &st->slots[outBase + o];
            int maxs = Item_Get(r->result.id)->maxStack;
            if (out->count == 0 || (out->id == r->result.id && out->count + r->result.count <= maxs)) { canOutput = true; break; }
        }
    }

    if (r != NULL && fuelOk && canOutput) {
        unsigned int time = r->time > 0 ? r->time : defTime;
        st->progress++;
        if ((unsigned int)st->progress >= time) {
            st->progress = 0;
            ItemStack inGrid[9] = {0};
            for (int i = 0; i < inputSlots && i < 9; i++) inGrid[i] = st->slots[i];
            Recipes_Consume(r, inGrid);
            for (int i = 0; i < inputSlots && i < 9; i++) st->slots[i] = inGrid[i];
            if (hasFuel) { st->slots[fuelSlot].count--; if (st->slots[fuelSlot].count == 0) st->slots[fuelSlot].id = 0; }
            for (int o = 0; o < outputSlots; o++) {
                ItemStack *out = &st->slots[outBase + o];
                int maxs = Item_Get(r->result.id)->maxStack;
                if (out->count == 0 || (out->id == r->result.id && out->count + r->result.count <= maxs)) {
                    if (out->count == 0) { out->id = r->result.id; out->count = r->result.count; }
                    else out->count = (uint8_t)(out->count + r->result.count);
                    break;
                }
            }
        }
    } else {
        st->progress = 0;
    }
    World_Remesh(w, x, y, z);
}

static bool FurnaceInteract(struct World *w, int x, int y, int z, struct GameState *game) {
    BlockState *st = World_EnsureBlockState(w, x, y, z);
    if (st != NULL) while (st->slotCount < 3) BlockState_AddSlot(st, 0, 0);

    const int slotSize = 64, pad = 4;
    int panelW = 9 * (slotSize + pad) + pad + pad * 2;
    int panelH = 4 * (slotSize + pad) + 3 * (slotSize + pad) + pad * 2 + 60;
    int panelX = (game->w - panelW) / 2;
    int panelY = (game->h - panelH) / 2;

    GuiScreen *scr = &game->gui;
    GuiScreen_Clear(scr);
    GuiScreen_Init(scr, panelX, panelY, panelW, panelH, "Furnace");
    scr->showItemList = true;

    int fx = panelX + pad + 250;
    int fy = panelY + pad - 50;
    Gui_AddSlot(scr, (Rectangle){ (float)fx, (float)(fy + slotSize + pad), (float)slotSize, (float)slotSize }, st != NULL ? &st->slots[0] : NULL, GUI_SLOT_BLOCK, 0, false);
    Gui_AddSlot(scr, (Rectangle){ (float)fx, (float)(fy + 2 * (slotSize + pad)), (float)slotSize, (float)slotSize }, st != NULL ? &st->slots[1] : NULL, GUI_SLOT_BLOCK, 1, false);
    scr->slots[scr->slotCount - 1].acceptTag = "fuel";
    Gui_AddSlot(scr, (Rectangle){ (float)(fx + slotSize + pad + 20), (float)(fy + slotSize + pad + 30), (float)slotSize, (float)slotSize }, st != NULL ? &st->slots[2] : NULL, GUI_SLOT_OUTPUT, 2, true);

    int mainX = panelX + pad;
    int mainY = fy + 3 * (slotSize + pad) + 32;
    Gui_AppendInventory(scr, game->mainInv, 36, mainX, mainY, slotSize, pad);

    game->guiOpen = true;
    game->invOpen = true;
    game->guiBlockX = x; game->guiBlockY = y; game->guiBlockZ = z;
    EnableCursor();
    return true;
}

bool MachineInteract(struct World *w, int x, int y, int z, struct GameState *game) {
    BlockId id = (BlockId)World_GetBlock(w, x, y, z);
    BlockType *bt = Block_GetType(id);
    const char *machineId = bt->machine != NULL ? bt->machine : "";
    const MachineDef *m = Machine_Find(machineId);

    int inputSlots = m != NULL ? m->inputSlots : 1;
    int outputSlots = m != NULL ? m->outputSlots : 1;
    bool hasFuel = m != NULL ? m->fuelSlot >= 0 : false;
    int fuelSlot = hasFuel ? inputSlots : -1;
    int outBase = inputSlots + (hasFuel ? 1 : 0);
    int totalSlots = outBase + outputSlots;

    BlockState *st = World_EnsureBlockState(w, x, y, z);
    if (st != NULL) while (st->slotCount < totalSlots) BlockState_AddSlot(st, 0, 0);

    const int slotSize = 64, pad = 4;
    int inCols = inputSlots > 3 ? 3 : (inputSlots > 0 ? inputSlots : 1);
    int inRows = (inputSlots + inCols - 1) / inCols;
    int panelW = inCols * (slotSize + pad) + pad + slotSize + pad + outputSlots * (slotSize + pad) + pad;
    int panelH = (inRows + (hasFuel ? 1 : 0)) * (slotSize + pad) + pad + 24;
    int panelX = (game->w - panelW) / 2;
    int panelY = (game->h - panelH) / 2;

    GuiScreen *scr = &game->gui;
    GuiScreen_Clear(scr);
    GuiScreen_Init(scr, panelX, panelY, panelW, panelH, m != NULL ? m->name : bt->name);

    int gx = panelX + pad;
    int gy = panelY + pad + 20;
    for (int i = 0; i < inputSlots; i++) {
        int c = i % inCols, r = i / inCols;
        Gui_AddSlot(scr, (Rectangle){ (float)(gx + c * (slotSize + pad)), (float)(gy + r * (slotSize + pad)), (float)slotSize, (float)slotSize },
            st != NULL ? &st->slots[i] : NULL, GUI_SLOT_BLOCK, i, false);
    }
    if (hasFuel) {
        Gui_AddSlot(scr, (Rectangle){ (float)gx, (float)(gy + inRows * (slotSize + pad)), (float)slotSize, (float)slotSize },
            st != NULL ? &st->slots[fuelSlot] : NULL, GUI_SLOT_BLOCK, fuelSlot, false);
    }
    int outX = gx + inCols * (slotSize + pad) + slotSize + pad;
    for (int o = 0; o < outputSlots; o++) {
        Gui_AddSlot(scr, (Rectangle){ (float)(outX + o * (slotSize + pad)), (float)gy, (float)slotSize, (float)slotSize },
            st != NULL ? &st->slots[outBase + o] : NULL, GUI_SLOT_OUTPUT, outBase + o, true);
    }

    game->guiOpen = true;
    game->invOpen = true;
    game->guiBlockX = x; game->guiBlockY = y; game->guiBlockZ = z;
    EnableCursor();
    return true;
}

bool Block_Interact(struct World *world, int x, int y, int z, struct GameState *game) {
    BlockId id = (BlockId)World_GetBlock(world, x, y, z);
    BlockType *bt = Block_GetType(id);
    if (bt->onInteract == NULL) return false;
    return bt->onInteract(world, x, y, z, game);
}
