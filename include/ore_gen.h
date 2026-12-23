#pragma once
#include "world.h"

void OreGen_LoadData(void);
void OreGen_PlaceInChunk(World *world, Chunk *chunk);
uint32_t OreGen_DefaultDepositScale(void);
