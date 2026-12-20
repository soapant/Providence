#pragma once
#include "items.h"

int Colorful_ColorCount(void);
int Colorful_ColorIndex(const char *id);
const char *Colorful_ColorId(int index);
ItemId Colorful_CycleVariant(ItemId id, int dir);
