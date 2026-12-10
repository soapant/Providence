#pragma once
#include "items.h"

// Fake item registry used by tests that link only the recipe core.
void Test_ResetItems(void);
ItemId Test_AddItem(const char *name);
