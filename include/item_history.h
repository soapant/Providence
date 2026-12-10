#pragma once
#include "items.h"

#define ITEM_HISTORY_SLOTS 18

struct World;

void ItemHistory_Push(struct World *world, ItemId id);
void ItemHistory_Clear(struct World *world);
