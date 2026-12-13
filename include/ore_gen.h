#pragma once
#include "world.h"

void OreGen_LoadData(void);
void OreGen_PlaceInChunk(World *world, Chunk *chunk);
bool OreGen_NearestVein(uint64_t seed, int x, int z, int *outEntryIdx,
                        int *outOriginX, int *outOriginZ, int *outRadius,
                        int *outCount);
bool OreGen_VeinAt(uint64_t seed, int x, int y, int z, char *outName,
                   size_t nameCap, int *outOriginX, int *outOriginY,
                   int *outOriginZ, int *outRadius, int *outCount);
