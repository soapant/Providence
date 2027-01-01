#pragma once
#include "world.h"

typedef struct {
  BlockId block;
  BlockId host;
  const char *hostName;
  int weight;
  int totalWeight;
  bool infinite;
  bool hasTier;
  uint8_t tier;
} OreGenDepositInfo;

bool OreGen_FindDepositForBlock(BlockId block, OreGenDepositInfo *out);
void OreGen_LoadData(void);
void OreGen_LoadDataFrom(const char *path);
void OreGen_PlaceInChunk(World *world, Chunk *chunk);
uint32_t OreGen_DefaultDepositScale(void);
int OreGen_DepositCount(void);
BlockId OreGen_DepositBlock(int index);
