#pragma once
#include "items.h"
#include "fluids.h"
#include <stdint.h>

#define ITEM_HISTORY_SLOTS 18

#define ITEM_BOOKMARK_SLOTS 1024
#define ITEM_BOOKMARK_ENTRY_ITEM 0
#define ITEM_BOOKMARK_ENTRY_FLUID 1

typedef struct {
  uint16_t id;
  uint8_t kind;
  uint32_t count;
} ItemBookmarkEntry;

struct World;

void ItemHistory_Push(struct World *world, ItemId id);
void ItemHistory_PushFluid(struct World *world, FluidId id);
bool ItemHistory_IsFluid(ItemId stored);
FluidId ItemHistory_FluidOf(ItemId stored);
void ItemHistory_Clear(struct World *world);
bool ItemBookmark_Contains(struct World *world, uint8_t kind, uint16_t id);
bool ItemBookmark_Toggle(struct World *world, uint8_t kind, uint16_t id);
void ItemBookmark_Clear(struct World *world);
