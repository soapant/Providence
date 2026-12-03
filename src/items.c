#include "items.h"
#include "block.h"
#include "json.h"
#include <string.h>
#include <stdio.h>

#define TILES_PER_ROW (ITEM_ATLAS_SIZE / ITEM_ICON_SIZE)

#include <stdlib.h>

static Item registry[MAX_ITEM_TYPES];
static Texture2D atlasTexture;
static ItemId itemCount = 0;
static ItemDef pendingItemDefs[MAX_ITEM_TYPES];
static int pendingItemCount = 0;

ItemId Item_Register(ItemDef def) {
    if (pendingItemCount >= MAX_ITEM_TYPES) return ITEM_NONE;
    ItemDef copy = def;
    copy.name = def.name ? strdup(def.name) : NULL;
    copy.icon = def.icon ? strdup(def.icon) : NULL;
    copy.tags = def.tags ? strdup(def.tags) : NULL;
    pendingItemDefs[pendingItemCount++] = copy;
    return ITEM_NONE;
}

typedef struct { const char *name; const char *icon; uint8_t maxStack; ItemType type; const char *blockName; float hardnessMulti; const char *tags; } ItemSeed;

static const ItemSeed itemSeeds[] = {
    { "None", NULL, 1, ITEM_TYPE_NONE, NULL, 0, NULL },
    { "Grass", "assets/block/grass_top.png", 64, ITEM_TYPE_BLOCK, "Grass", 0, NULL },
    { "Dirt", "assets/block/dirt.png", 64, ITEM_TYPE_BLOCK, "Dirt", 0, NULL },
    { "Stone", "assets/block/stone.png", 64, ITEM_TYPE_BLOCK, "Stone", 0, NULL },
    { "Sand", "assets/block/sand.png", 64, ITEM_TYPE_BLOCK, "Sand", 0, NULL },
    { "Oak Log", "assets/block/log_oak_top.png", 64, ITEM_TYPE_BLOCK, "Oak Log", 0, "fuel" },
    { "Oak Leaves", "assets/block/leaves_oak.png", 64, ITEM_TYPE_BLOCK, "Oak Leaves", 0, NULL },
    { "Oak Planks", "assets/block/planks_oak.png", 64, ITEM_TYPE_BLOCK, "Oak Planks", 0, "fuel" },
    { "Cobblestone", "assets/block/cobblestone.png", 64, ITEM_TYPE_BLOCK, "Cobblestone", 0, NULL },
    { "Glass", "assets/block/glass.png", 64, ITEM_TYPE_BLOCK, "Glass", 0, NULL },
    { "Furnace", "assets/block/furnace_front.png", 64, ITEM_TYPE_BLOCK, "Furnace", 0, NULL },
    { "Drum", "assets/block/storage/drums/drum/top.png", 64, ITEM_TYPE_BLOCK, "Drum", 0, NULL },
    { "Stick", "assets/item/stick.png", 64, ITEM_TYPE_MATERIAL, NULL, 0, "fuel" },
    { "Wooden Pickaxe", "assets/item/wood_pickaxe.png", 1, ITEM_TYPE_TOOL, NULL, 2.0f, "fuel" },
    { "Wooden Axe", "assets/item/wood_axe.png", 1, ITEM_TYPE_TOOL, NULL, 2.0f, "fuel" },
    { "Wooden Shovel", "assets/item/wood_shovel.png", 1, ITEM_TYPE_TOOL, NULL, 2.0f, "fuel" },
    { "Wooden Sword", "assets/item/wood_sword.png", 1, ITEM_TYPE_TOOL, NULL, 1.5f, "fuel" },
    { "Wooden Hoe", "assets/item/wood_hoe.png", 1, ITEM_TYPE_TOOL, NULL, 2.0f, "fuel" },
    { "Stone Pickaxe", "assets/item/stone_pickaxe.png", 1, ITEM_TYPE_TOOL, NULL, 4.0f, NULL },
    { "Stone Axe", "assets/item/stone_axe.png", 1, ITEM_TYPE_TOOL, NULL, 4.0f, NULL },
    { "Stone Shovel", "assets/item/stone_shovel.png", 1, ITEM_TYPE_TOOL, NULL, 4.0f, NULL },
    { "Stone Sword", "assets/item/stone_sword.png", 1, ITEM_TYPE_TOOL, NULL, 2.0f, NULL },
    { "Stone Hoe", "assets/item/stone_hoe.png", 1, ITEM_TYPE_TOOL, NULL, 4.0f, NULL },
    { "Coal Ore", "assets/block/coal_ore.png", 64, ITEM_TYPE_BLOCK, "Coal Ore", 0, NULL },
    { "Iron Ore", "assets/block/iron_ore.png", 64, ITEM_TYPE_BLOCK, "Iron Ore", 0, NULL },
    { "Gold Ore", "assets/block/gold_ore.png", 64, ITEM_TYPE_BLOCK, "Gold Ore", 0, NULL },
    { "Diamond Ore", "assets/block/diamond_ore.png", 64, ITEM_TYPE_BLOCK, "Diamond Ore", 0, NULL },
    { "Redstone Ore", "assets/block/redstone_ore.png", 64, ITEM_TYPE_BLOCK, "Redstone Ore", 0, NULL },
    { "Coal", "assets/item/coal.png", 64, ITEM_TYPE_MATERIAL, NULL, 0, "fuel,coal" },
    { "Iron Ingot", "assets/item/iron_ingot.png", 64, ITEM_TYPE_MATERIAL, NULL, 0, NULL },
    { "Gold Ingot", "assets/item/gold_ingot.png", 64, ITEM_TYPE_MATERIAL, NULL, 0, NULL },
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

    typedef struct { ItemDef def; const char *blockName; } ItemBuild;
    static ItemBuild all[MAX_ITEM_TYPES];
    int allCount = 0;
    for (int i = 0; i < (int)(sizeof(itemSeeds)/sizeof(itemSeeds[0])) && allCount < MAX_ITEM_TYPES; i++) {
        all[allCount].def = (ItemDef){ itemSeeds[i].name, itemSeeds[i].icon, itemSeeds[i].maxStack, itemSeeds[i].type, 0, itemSeeds[i].hardnessMulti, NULL, itemSeeds[i].tags };
        all[allCount].blockName = itemSeeds[i].blockName;
        allCount++;
    }
    for (int i = 0; i < pendingItemCount && allCount < MAX_ITEM_TYPES; i++) {
        ItemDef d = pendingItemDefs[i];
        bool merged = false;
        for (int j = 0; j < allCount; j++) {
            if (all[j].def.name && d.name && strcmp(all[j].def.name, d.name) == 0) { all[j].def = d; all[j].blockName = NULL; merged = true; break; }
        }
        if (!merged) { all[allCount].def = d; all[allCount].blockName = NULL; allCount++; }
    }

    const char *paths[MAX_ITEM_TYPES];
    int npaths = 0;
    uint16_t tileIndex[MAX_ITEM_TYPES];
    for (int i = 0; i < allCount; i++) tileIndex[i] = (uint16_t)FindTile(paths, &npaths, all[i].def.icon);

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
        registry[i].name = all[i].def.name;
        registry[i].iconTile = tileIndex[i];
        registry[i].maxStack = all[i].def.maxStack;
        registry[i].type = all[i].def.type;
        registry[i].blockId = all[i].blockName ? Block_FromName(all[i].blockName) : all[i].def.blockId;
        registry[i].hardnessMulti = all[i].def.hardnessMulti;
        registry[i].onUse = all[i].def.onUse;
        registry[i].tags = all[i].def.tags;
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

ItemId Item_Count(void) { return itemCount; }
Texture2D Item_GetAtlasTexture(void) { return atlasTexture; }

void Item_LoadManifest(const char *path){
    Json *root=Json_ParseFile(path);
    if(!root){ fprintf(stderr,"WARN: could not load item manifest: %s\n",path); return; }
    const Json *arr = Json_Type(root)==JSON_ARRAY ? root : Json_Get(root,"items");
    if(arr && Json_Type(arr)==JSON_ARRAY){
        int n=Json_Len(arr);
        for(int i=0;i<n;i++){
            const Json *j=Json_At(arr,i); if(!j || Json_Type(j)!=JSON_OBJECT) continue;
            const char *name=Json_Str(Json_Get(j,"name")); if(!name||!name[0]) continue;
            ItemDef def={0};
            def.name=name;
            def.icon=Json_Str(Json_Get(j,"icon"));
            def.maxStack=(uint8_t)Json_Num(Json_Get(j,"maxStack"),64);
            const char *type=Json_Str(Json_Get(j,"type"));
            def.type=ITEM_TYPE_MATERIAL;
            if(type){
                if(strcasecmp(type,"block")==0) def.type=ITEM_TYPE_BLOCK;
                else if(strcasecmp(type,"tool")==0) def.type=ITEM_TYPE_TOOL;
                else if(strcasecmp(type,"consumable")==0) def.type=ITEM_TYPE_CONSUMABLE;
            }
            const char *bn=Json_Str(Json_Get(j,"block"));
            if(def.type==ITEM_TYPE_BLOCK && bn) def.blockId=Block_FromName(bn);
            else def.blockId=(uint16_t)Json_Num(Json_Get(j,"blockId"),0);
            def.hardnessMulti=(float)Json_Num(Json_Get(j,"hardnessMulti"),0.0);
            def.tags=Json_Str(Json_Get(j,"tags"));
            Item_Register(def);
        }
    }
    Json_Free(root);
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
