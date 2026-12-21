#pragma once
#include "deps/raylib.h"
#include "fluids.h"
#include "save_io.h"
#include "u128.h"
#include <stdint.h>
#include <stdbool.h>

#define ITEM_USE_LEFT 0
#define ITEM_USE_RIGHT 1

struct GameState;
struct Item;
#define ITEM_ICON_SIZE 16
#define ITEM_ATLAS_SIZE 4096

typedef uint16_t ItemId;

typedef struct {
  ItemId id;
  U128 count;
  FluidStack fluid;
  uint16_t durability;
  uint32_t instanceId;
} ItemStack;

typedef bool (*ItemUseFn)(struct Item *item, ItemStack *stack,
                          struct GameState *game, int button, bool holding);
typedef bool (*ItemUseMatchFn)(const struct Item *item, void *user);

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
  const char *displayName;
  const char *icon;
  const char *overlayIcon;
  uint32_t maxStack;
  ItemType type;
  uint16_t blockId;
  float hardnessMulti;
  uint8_t breakRadius;
  ItemUseFn onUse;
  const char *tags;
  const char *tooltip;
  uint32_t fluidCapacity;
  uint16_t durability;
  const char *slotIcon;
  uint8_t scienceTier;
  const char *instanceKind;
  uint32_t fuelValue;
} ItemDef;

typedef struct ItemInstanceKind {
  const char *name;
  size_t payloadSize;
  int stackCount;
  void (*serialize)(const void *payload, SaveBuf *buf);
  void (*deserialize)(void *payload, SaveCursor *cursor);
} ItemInstanceKind;

bool ItemInstance_RegisterKind(const ItemInstanceKind *kind);
const ItemInstanceKind *ItemInstance_FindKind(const char *name);
void *ItemInstance_Get(const char *kindName, ItemStack *stack);
bool ItemInstance_Add(const char *kindName, uint32_t id, void **payloadOut);
void ItemInstance_ClearAll(void);
int ItemInstance_Count(void);
const ItemInstanceKind *ItemInstance_KindAt(int index);
uint32_t ItemInstance_IdAt(int index);
void *ItemInstance_PayloadAt(int index);

typedef struct Item {
  const char *name;
  const char *displayName;
  uint16_t iconTile;
  uint16_t overlayTile;
  bool hasOverlay;
  uint32_t maxStack;
  ItemType type;
  uint16_t blockId;
  float hardnessMulti;
  uint8_t breakRadius;
  ItemUseFn onUse;
  const char *tags;
  const char *tooltip;
  uint32_t fluidCapacity;
  uint16_t durability;
  uint16_t slotIconTile;
  bool hasSlotIcon;
  uint8_t scienceTier;
  const char *instanceKind;
  uint32_t fuelValue;
  char **parsedTags;
  int parsedTagCount;
  bool tagsParsed;
} Item;

#define ITEM_NONE ((ItemId)0)

void Item_InitRegistry(void);
void Item_FlushPendingAtlas(void);
void Item_Register(ItemDef def);
Item *Item_Get(ItemId id);
ItemUV Item_GetIconUV(ItemId id);
ItemUV Item_GetSlotIconUV(ItemId id);
ItemId Item_Count(void);
void Item_LoadManifest(const char *path);
void Item_LoadDusts(const char *path);
void Item_LoadTools(const char *toolsPath);
void Item_LoadVoltageParts(const char *voltagePath);
void Item_LoadOres(const char *dirPath);
void Item_LoadMisc(const char *dirPath);
void Item_LoadVoltageMaterials(const char *dirPath);
void Item_LoadProvidence(void);
void Item_UnloadRegistry(void);
ItemId Item_FromName(const char *name);
ItemId Item_ForBlock(uint16_t blockId);
bool Item_Use(Item *item, ItemStack *stack, struct GameState *game, int button,
              bool holding);
void Item_RegisterUseRule(ItemUseMatchFn match, void *user, ItemUseFn fn);
void Item_RegisterUseRuleNamed(const char *name, ItemUseFn fn);
void Item_RegisterUseRuleKind(const char *instanceKind, ItemUseFn fn);
void Item_RegisterUseRuleFluid(ItemUseFn fn);
void Item_BindUseHandlers(void);
bool Item_HasTag(ItemId id, const char *tag);
bool Item_IsWorldObtainable(ItemId id);
const char *Item_FindTagPrefix(ItemId id, const char *prefix);
const ItemId *Item_TagItems(const char *tag, int *count);
Texture2D Item_GetAtlasTexture(void);

bool ItemStack_IsEmpty(const ItemStack *s);
void ItemStack_Clear(ItemStack *s);
void ItemStack_SaveToBuf(SaveBuf *buf, const ItemStack *stack);
bool ItemStack_LoadFromBuf(SaveCursor *cursor, ItemStack *stack);
int ItemStack_Max(ItemId id);
#define MAIN_INV_SLOTS 45
#define HOTBAR_SLOTS 9
#define INV_SLOTS (MAIN_INV_SLOTS + HOTBAR_SLOTS)
void Item_ApplyStackSize(uint32_t size);
bool ItemStack_CanMerge(const ItemStack *dst, ItemId id, U128 count);
bool ItemStack_CanMergeStack(const ItemStack *dst, const ItemStack *src);
U128 ItemStack_MergeStack(ItemStack *dst, ItemStack *src, U128 limit);
bool ItemStack_Merge(ItemStack *dst, ItemId id, U128 count);
bool ItemStack_Wear(ItemStack *stack);
U128 Inv_Count(const ItemStack *inv, int count, ItemId id);
U128 Inv_Take(ItemStack *inv, int count, ItemId id, U128 amount);
bool Inv_Add(ItemStack *inv, int count, ItemStack item);
