#include "items.h"
#include "block.h"
#include <string.h>

#define TILES_PER_ROW (ITEM_ATLAS_SIZE / ITEM_ICON_SIZE)

static Item registry[MAX_ITEM_TYPES];
static Texture2D atlasTexture;
static ItemId itemCount = 0;

static const ItemDef itemDefs[ITEM_COUNT] = {
    [ITEM_NONE] = { "None", NULL, 1, ITEM_TYPE_NONE, 0 },
    [ITEM_BLOCK_GRASS] = { "Grass", "assets/block/grass_top.png", 64, ITEM_TYPE_BLOCK, 1 },
    [ITEM_BLOCK_DIRT] = { "Dirt", "assets/block/dirt.png", 64, ITEM_TYPE_BLOCK, 2 },
    [ITEM_BLOCK_STONE] = { "Stone", "assets/block/stone.png", 64, ITEM_TYPE_BLOCK, 3 },
    [ITEM_BLOCK_SAND] = { "Sand", "assets/block/sand.png", 64, ITEM_TYPE_BLOCK, 4 },
    [ITEM_BLOCK_OAK_LOG] = { "Oak Log", "assets/block/log_oak_top.png", 64, ITEM_TYPE_BLOCK, 5 },
    [ITEM_BLOCK_OAK_LEAVES] = { "Oak Leaves", "assets/block/leaves_oak.png", 64, ITEM_TYPE_BLOCK, 6 },
    [ITEM_BLOCK_PLANKS_OAK] = { "Oak Planks", "assets/block/planks_oak.png", 64, ITEM_TYPE_BLOCK, 7 },
    [ITEM_BLOCK_COBBLESTONE] = { "Cobblestone", "assets/block/cobblestone.png", 64, ITEM_TYPE_BLOCK, BLOCK_COBBLESTONE },
    [ITEM_BLOCK_GLASS] = { "Glass", "assets/block/glass.png", 64, ITEM_TYPE_BLOCK, BLOCK_GLASS },
    [ITEM_BLOCK_CRAFTING_TABLE] = { "Crafting Table", "assets/block/crafting_table_top.png", 64, ITEM_TYPE_BLOCK, BLOCK_CRAFTING_TABLE },
    [ITEM_BLOCK_FURNACE] = { "Furnace", "assets/block/furnace_front.png", 64, ITEM_TYPE_BLOCK, BLOCK_FURNACE },
    [ITEM_STICK] = { "Stick", "assets/item/stick.png", 64, ITEM_TYPE_MATERIAL, 0 },
    [ITEM_WOODEN_PICKAXE] = { "Wooden Pickaxe", "assets/item/wood_pickaxe.png", 1, ITEM_TYPE_TOOL, 0, 2.0f, NULL },
    [ITEM_BLOCK_COAL_ORE] = { "Coal Ore", "assets/block/coal_ore.png", 64, ITEM_TYPE_BLOCK, BLOCK_COAL_ORE },
    [ITEM_BLOCK_IRON_ORE] = { "Iron Ore", "assets/block/iron_ore.png", 64, ITEM_TYPE_BLOCK, BLOCK_IRON_ORE },
    [ITEM_BLOCK_GOLD_ORE] = { "Gold Ore", "assets/block/gold_ore.png", 64, ITEM_TYPE_BLOCK, BLOCK_GOLD_ORE },
    [ITEM_BLOCK_DIAMOND_ORE] = { "Diamond Ore", "assets/block/diamond_ore.png", 64, ITEM_TYPE_BLOCK, BLOCK_DIAMOND_ORE },
    [ITEM_BLOCK_REDSTONE_ORE] = { "Redstone Ore", "assets/block/redstone_ore.png", 64, ITEM_TYPE_BLOCK, BLOCK_REDSTONE_ORE },
};

static int FindTile(const char **paths, int *npaths, const char *p) {
    if (p == NULL) return 0;
    for (int i = 0; i < *npaths; i++) {
        if (strcmp(paths[i], p) == 0) return i;
    }
    paths[*npaths] = p;
    return (*npaths)++;
}

void Item_InitRegistry(void) {
    memset(registry, 0, sizeof(registry));

    const char *paths[MAX_ITEM_TYPES];
    int npaths = 0;
    uint16_t tileIndex[ITEM_COUNT];

    for (int i = 0; i < ITEM_COUNT; i++) {
        tileIndex[i] = (uint16_t)FindTile(paths, &npaths, itemDefs[i].icon);
    }

    Image atlasImage = GenImageColor(ITEM_ATLAS_SIZE, ITEM_ATLAS_SIZE, (Color){0, 0, 0, 0});
    for (int i = 0; i < npaths; i++) {
        if (paths[i] == NULL) continue;
        Image tile = LoadImage(paths[i]);
        ImageDrawImage(&atlasImage, tile, (i % TILES_PER_ROW) * ITEM_ICON_SIZE, (i / TILES_PER_ROW) * ITEM_ICON_SIZE, WHITE);
        UnloadImage(tile);
    }
    atlasTexture = LoadTextureFromImage(atlasImage);
    UnloadImage(atlasImage);

    for (int i = 0; i < ITEM_COUNT; i++) {
        registry[i].name = itemDefs[i].name;
        registry[i].iconTile = tileIndex[i];
        registry[i].maxStack = itemDefs[i].maxStack;
        registry[i].type = itemDefs[i].type;
        registry[i].blockId = itemDefs[i].blockId;
        registry[i].hardnessMulti = itemDefs[i].hardnessMulti;
        registry[i].onUse = itemDefs[i].onUse;
    }
    itemCount = ITEM_COUNT;
}

Item *Item_Get(ItemId id) {
    if (id >= MAX_ITEM_TYPES) return &registry[0];
    return &registry[id];
}

ItemUV Item_GetIconUV(ItemId id) {
    int tile = registry[id].iconTile;
    int col = tile % TILES_PER_ROW;
    int row = tile / TILES_PER_ROW;
    float size = (float)ITEM_ICON_SIZE / (float)ITEM_ATLAS_SIZE;
    return (ItemUV){ col * size, row * size, (col + 1) * size, (row + 1) * size };
}

ItemId Item_Count(void) {
    return itemCount;
}

Texture2D Item_GetAtlasTexture(void) {
    return atlasTexture;
}

ItemId Item_FromName(const char *name) {
    if (name == NULL) return ITEM_NONE;
    for (ItemId i = 0; i < itemCount; i++) {
        if (registry[i].name != NULL && strcmp(registry[i].name, name) == 0) return i;
    }
    return ITEM_NONE;
}

ItemId Item_ForBlock(uint16_t blockId) {
    for (ItemId i = 0; i < itemCount; i++) {
        if (registry[i].type == ITEM_TYPE_BLOCK && registry[i].blockId == blockId) return i;
    }
    return ITEM_NONE;
}

bool Item_Use(Item *item, ItemStack *stack, struct GameState *game, int button, bool holding) {
    if (item == NULL || item->onUse == NULL) return false;
    return item->onUse(item, stack, game, button, holding);
}

void Item_UnloadRegistry(void) {
    UnloadTexture(atlasTexture);
}
