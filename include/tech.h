#pragma once
#include "recipes.h"

void Tech_Init(void);
int Tech_EffectiveGate(const Recipe *r);
uint8_t Tech_AuthoredItemTier(ItemId id);
uint8_t Tech_AuthoredFluidTier(FluidId id);
