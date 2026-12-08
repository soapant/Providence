#pragma once
#include "world.h"

void OreGen_LoadData(const char *csvPath);
void OreGen_PlaceInChunk(World *world, Chunk *chunk);
