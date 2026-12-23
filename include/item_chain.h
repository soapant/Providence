#pragma once
#include "items.h"
#include "fluids.h"
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#define CHAIN_KIND_ITEM 0
#define CHAIN_KIND_FLUID 1
#define CHAIN_KIND_TAG 2

#define CHAIN_UPSTREAM 1
#define CHAIN_DOWNSTREAM 2

#define CHAIN_DEFAULT_DEPTH 128
#define CHAIN_MAX_NODES 16384
#define CHAIN_MAX_RECIPES 65536

typedef struct {
  uint8_t kind;
  uint32_t id;
  int depth;
  char tag[64];
} ChainNode;

typedef struct {
  int recipeIndex;
  int depth;
} ChainRecipeRef;

typedef struct {
  uint8_t targetKind;
  ItemId targetItem;
  FluidId targetFluid;
  int direction;
  int maxDepth;
  bool truncated;
  ChainNode *nodes;
  int *producerRecipe;
  double *amount;
  int nodeCount;
  int nodeCap;
  ChainRecipeRef *recipes;
  int recipeCount;
  int recipeCap;
} ChainGraph;

typedef bool (*ChainScanFn)(int recipeIndex, const ChainGraph *graph,
                            void *user);

bool ItemChain_Build(uint8_t targetKind, ItemId targetItem, FluidId targetFluid,
                     int direction, int maxDepth, ChainGraph *out);
int ItemChain_ScanDepth(int depth, ChainScanFn fn, void *user);
void ItemChain_Free(ChainGraph *graph);
int ItemChain_Resolve(const char *name, uint8_t *kindOut, ItemId *itemOut,
                      FluidId *fluidOut);
void ItemChain_SlugName(const char *in, char *out, size_t cap);
void ItemChain_WriteJson(FILE *f, const ChainGraph *graph);
bool ItemChain_IsFundamental(uint8_t kind, uint32_t id);
