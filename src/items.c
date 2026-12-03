#include "items.h"
#include "block.h"
#include <string.h>

#define TILES_PER_ROW (ITEM_ATLAS_SIZE / ITEM_ICON_SIZE)

static Item registry[MAX_ITEM_TYPES];
static Texture2D atlasTexture;
static ItemId itemCount = 0;
static ItemDef pendingItemDefs[MAX_ITEM_TYPES];
static ItemId pendingItemIds[MAX_ITEM_TYPES];
static int pendingItemCount = 0;

ItemId Item_Register(ItemDef def) {
    if (pendingItemCount >= MAX_ITEM_TYPES) return 0;
    ItemId id = ITEM_COUNT;
    for (int i = 0; i < pendingItemCount; i++) if (pendingItemIds[i] + 1 > id) id = pendingItemIds[i] + 1;
    pendingItemIds[pendingItemCount] = id;
    pendingItemDefs[pendingItemCount] = def;
    pendingItemCount++;
    return id;
}

static const ItemDef itemDefs[ITEM_COUNT] = {
    [ITEM_NONE] = { "None", NULL, 1, ITEM_TYPE_NONE, 0 },
    [ITEM_BLOCK_GRASS] = { "Grass", "assets/block/grass_top.png", 64, ITEM_TYPE_BLOCK, 1 },
    [ITEM_BLOCK_DIRT] = { "Dirt", "assets/block/dirt.png", 64, ITEM_TYPE_BLOCK, 2 },
    [ITEM_BLOCK_STONE] = { "Stone", "assets/block/stone.png", 64, ITEM_TYPE_BLOCK, 3 },
    [ITEM_BLOCK_SAND] = { "Sand", "assets/block/sand.png", 64, ITEM_TYPE_BLOCK, 4 },
    [ITEM_BLOCK_OAK_LOG] = { "Oak Log", "assets/block/log_oak_top.png", 64, ITEM_TYPE_BLOCK, 5, 0.0f, NULL, "fuel" },
    [ITEM_BLOCK_OAK_LEAVES] = { "Oak Leaves", "assets/block/leaves_oak.png", 64, ITEM_TYPE_BLOCK, 6 },
    [ITEM_BLOCK_PLANKS_OAK] = { "Oak Planks", "assets/block/planks_oak.png", 64, ITEM_TYPE_BLOCK, 7, 0.0f, NULL, "fuel" },
    [ITEM_BLOCK_COBBLESTONE] = { "Cobblestone", "assets/block/cobblestone.png", 64, ITEM_TYPE_BLOCK, BLOCK_COBBLESTONE },
    [ITEM_BLOCK_GLASS] = { "Glass", "assets/block/glass.png", 64, ITEM_TYPE_BLOCK, BLOCK_GLASS },
    [ITEM_BLOCK_FURNACE] = { "Furnace", "assets/block/furnace_front.png", 64, ITEM_TYPE_BLOCK, BLOCK_FURNACE },
    [ITEM_STICK] = { "Stick", "assets/item/stick.png", 64, ITEM_TYPE_MATERIAL, 0, 0.0f, NULL, "fuel" },
    [ITEM_WOODEN_PICKAXE] = { "Wooden Pickaxe", "assets/item/wood_pickaxe.png", 1, ITEM_TYPE_TOOL, 0, 2.0f, NULL, "fuel" },
    [ITEM_WOODEN_AXE] = { "Wooden Axe", "assets/item/wood_axe.png", 1, ITEM_TYPE_TOOL, 0, 2.0f, NULL, "fuel" },
    [ITEM_WOODEN_SHOVEL] = { "Wooden Shovel", "assets/item/wood_shovel.png", 1, ITEM_TYPE_TOOL, 0, 2.0f, NULL, "fuel" },
    [ITEM_WOODEN_SWORD] = { "Wooden Sword", "assets/item/wood_sword.png", 1, ITEM_TYPE_TOOL, 0, 1.5f, NULL, "fuel" },
    [ITEM_WOODEN_HOE] = { "Wooden Hoe", "assets/item/wood_hoe.png", 1, ITEM_TYPE_TOOL, 0, 2.0f, NULL, "fuel" },
    [ITEM_STONE_PICKAXE] = { "Stone Pickaxe", "assets/item/stone_pickaxe.png", 1, ITEM_TYPE_TOOL, 0, 4.0f },
    [ITEM_STONE_AXE] = { "Stone Axe", "assets/item/stone_axe.png", 1, ITEM_TYPE_TOOL, 0, 4.0f },
    [ITEM_STONE_SHOVEL] = { "Stone Shovel", "assets/item/stone_shovel.png", 1, ITEM_TYPE_TOOL, 0, 4.0f },
    [ITEM_STONE_SWORD] = { "Stone Sword", "assets/item/stone_sword.png", 1, ITEM_TYPE_TOOL, 0, 2.0f },
    [ITEM_STONE_HOE] = { "Stone Hoe", "assets/item/stone_hoe.png", 1, ITEM_TYPE_TOOL, 0, 4.0f },
    [ITEM_BLOCK_COAL_ORE] = { "Coal Ore", "assets/block/coal_ore.png", 64, ITEM_TYPE_BLOCK, BLOCK_COAL_ORE },
    [ITEM_BLOCK_IRON_ORE] = { "Iron Ore", "assets/block/iron_ore.png", 64, ITEM_TYPE_BLOCK, BLOCK_IRON_ORE },
    [ITEM_BLOCK_GOLD_ORE] = { "Gold Ore", "assets/block/gold_ore.png", 64, ITEM_TYPE_BLOCK, BLOCK_GOLD_ORE },
    [ITEM_BLOCK_DIAMOND_ORE] = { "Diamond Ore", "assets/block/diamond_ore.png", 64, ITEM_TYPE_BLOCK, BLOCK_DIAMOND_ORE },
    [ITEM_BLOCK_REDSTONE_ORE] = { "Redstone Ore", "assets/block/redstone_ore.png", 64, ITEM_TYPE_BLOCK, BLOCK_REDSTONE_ORE },
    [ITEM_BLOCK_TANK] = { "Tank", "assets/block/glass.png", 64, ITEM_TYPE_BLOCK, BLOCK_TANK },
    [ITEM_COAL] = { "Coal", "assets/item/coal.png", 64, ITEM_TYPE_MATERIAL, 0, 0.0f, NULL, "fuel,coal" },
    [ITEM_IRON_INGOT] = { "Iron Ingot", "assets/item/iron_ingot.png", 64, ITEM_TYPE_MATERIAL, 0 },
    [ITEM_GOLD_INGOT] = { "Gold Ingot", "assets/item/gold_ingot.png", 64, ITEM_TYPE_MATERIAL, 0 },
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

    static ItemDef all[MAX_ITEM_TYPES];
    memset(all, 0, sizeof(all));
    int allCount = ITEM_COUNT;
    for (int i = 0; i < ITEM_COUNT; i++) all[i] = itemDefs[i];
    for (int i = 0; i < pendingItemCount; i++) {
        ItemId id = pendingItemIds[i];
        all[id] = pendingItemDefs[i];
        if ((int)id + 1 > allCount) allCount = (int)id + 1;
    }

    const char *paths[MAX_ITEM_TYPES];
    int npaths = 0;
    uint16_t tileIndex[MAX_ITEM_TYPES];

    for (int i = 0; i < allCount; i++) {
        tileIndex[i] = (uint16_t)FindTile(paths, &npaths, all[i].icon);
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

    for (int i = 0; i < allCount; i++) {
        registry[i].name = all[i].name;
        registry[i].iconTile = tileIndex[i];
        registry[i].maxStack = all[i].maxStack;
        registry[i].type = all[i].type;
        registry[i].blockId = all[i].blockId;
        registry[i].hardnessMulti = all[i].hardnessMulti;
        registry[i].onUse = all[i].onUse;
        registry[i].tags = all[i].tags;
    }
    itemCount = (ItemId)allCount;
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

bool Item_HasTag(ItemId id, const char *tag) {
    if (tag == NULL || tag[0] == 0) return false;
    Item *it = Item_Get(id);
    const char *tags = it->tags;
    if (tags == NULL) return false;
    size_t tl = strlen(tag);
    const char *p = tags;
    while (*p) {
        const char *start = p;
        while (*p && *p != ',' && *p != ' ') p++;
        size_t len = (size_t)(p - start);
        if (len == tl && strncmp(start, tag, tl) == 0) return true;
        while (*p == ',' || *p == ' ') p++;
    }
    return false;
}

bool ItemStack_IsEmpty(const ItemStack *s) {
    return s == NULL || s->id == ITEM_NONE || s->count == 0;
}

void ItemStack_Clear(ItemStack *s) {
    if (s == NULL) return;
    s->id = ITEM_NONE;
    s->count = 0;
}

int ItemStack_Max(ItemId id) {
    if (id == ITEM_NONE) return 0;
    int m = Item_Get(id)->maxStack;
    return m > 0 ? m : 1;
}

bool ItemStack_CanMerge(const ItemStack *dst, ItemId id, uint8_t count) {
    if (dst == NULL || id == ITEM_NONE || count == 0) return false;
    if (ItemStack_IsEmpty(dst)) return count <= (uint8_t)ItemStack_Max(id);
    if (dst->id != id) return false;
    return dst->count + count <= (uint8_t)ItemStack_Max(id);
}

bool ItemStack_Merge(ItemStack *dst, ItemId id, uint8_t count) {
    if (!ItemStack_CanMerge(dst, id, count)) return false;
    if (ItemStack_IsEmpty(dst)) dst->id = id;
    dst->count = (uint8_t)(dst->count + count);
    return true;
}

void Item_UnloadRegistry(void) {
    UnloadTexture(atlasTexture);
}
