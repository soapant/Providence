#pragma once
#include "deps/raylib.h"
#include <stdint.h>
#include <stdbool.h>

#define MAX_ITEM_TYPES 4096

#define ITEM_USE_LEFT  0
#define ITEM_USE_RIGHT 1

struct GameState;
struct Item;
#define ITEM_ICON_SIZE 16
#define ITEM_ATLAS_SIZE 256

typedef uint16_t ItemId;

typedef struct { ItemId id; uint8_t count; } ItemStack;

typedef bool (*ItemUseFn)(struct Item *item, ItemStack *stack, struct GameState *game, int button, bool holding);

typedef enum {
    ITEM_TYPE_NONE = 0,
    ITEM_TYPE_BLOCK,
    ITEM_TYPE_TOOL,
    ITEM_TYPE_MATERIAL,
    ITEM_TYPE_CONSUMABLE,
} ItemType;

typedef struct {
    float u0, v0, u1, v1;
} ItemUV;

typedef struct {
    const char *name;
    const char *icon;
    uint8_t maxStack;
    ItemType type;
    uint16_t blockId;
    float hardnessMulti;
    ItemUseFn onUse;
    const char *tags;
} ItemDef;

typedef struct Item {
    const char *name;
    uint16_t iconTile;
    uint8_t maxStack;
    ItemType type;
    uint16_t blockId;
    float hardnessMulti;
    ItemUseFn onUse;
    const char *tags;
} Item;

enum {
    ITEM_NONE = 0,
    ITEM_BLOCK_GRASS,
    ITEM_BLOCK_DIRT,
    ITEM_BLOCK_STONE,
    ITEM_BLOCK_SAND,
    ITEM_BLOCK_OAK_LOG,
    ITEM_BLOCK_OAK_LEAVES,
    ITEM_BLOCK_PLANKS_OAK,
    ITEM_BLOCK_COBBLESTONE,
    ITEM_BLOCK_GLASS,
    ITEM_BLOCK_CRAFTING_TABLE,
    ITEM_BLOCK_FURNACE,
    ITEM_STICK,
    ITEM_WOODEN_PICKAXE,
    ITEM_WOODEN_AXE,
    ITEM_WOODEN_SHOVEL,
    ITEM_WOODEN_SWORD,
    ITEM_WOODEN_HOE,
    ITEM_STONE_PICKAXE,
    ITEM_STONE_AXE,
    ITEM_STONE_SHOVEL,
    ITEM_STONE_SWORD,
    ITEM_STONE_HOE,
    ITEM_BLOCK_COAL_ORE,
    ITEM_BLOCK_IRON_ORE,
    ITEM_BLOCK_GOLD_ORE,
    ITEM_BLOCK_DIAMOND_ORE,
    ITEM_BLOCK_REDSTONE_ORE,
    ITEM_BLOCK_TANK,
    ITEM_COAL,
    ITEM_IRON_INGOT,
    ITEM_GOLD_INGOT,
    ITEM_COUNT
};

void Item_InitRegistry(void);
ItemId Item_Register(ItemDef def);
Item *Item_Get(ItemId id);
ItemUV Item_GetIconUV(ItemId id);
ItemId Item_Count(void);
void Item_UnloadRegistry(void);
ItemId Item_FromName(const char *name);
ItemId Item_ForBlock(uint16_t blockId);
bool Item_Use(Item *item, ItemStack *stack, struct GameState *game, int button, bool holding);
bool Item_HasTag(ItemId id, const char *tag);
Texture2D Item_GetAtlasTexture(void);

bool ItemStack_IsEmpty(const ItemStack *s);
void ItemStack_Clear(ItemStack *s);
int  ItemStack_Max(ItemId id);
bool ItemStack_CanMerge(const ItemStack *dst, ItemId id, uint8_t count);
bool ItemStack_Merge(ItemStack *dst, ItemId id, uint8_t count);
