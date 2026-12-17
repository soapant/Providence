#pragma once
#include "deps/raylib.h"
#include <stdbool.h>
#include <stdint.h>

typedef struct AtlasEmbedded {
  const unsigned char *raw;
  unsigned int rawLen;
  const unsigned char *png;
  unsigned int pngLen;
  unsigned long long sig;
  int npaths;
  int tilesPerRow;
  int pixelSize;
} AtlasEmbedded;

int Atlas_CollectTile(const char **paths, int *npaths, uint32_t *slots,
                      int mask, const char *p);
int Atlas_TilesPerRow(int npaths, int minTilesPerRow);
uint64_t Atlas_ComputeSig(const char *kind, const char *const *paths,
                          int npaths, int tileSize, int tilesPerRow);
Image Atlas_LoadEmbedded(const AtlasEmbedded *emb, uint64_t sig, int npaths,
                         int tilesPerRow, int pixelSize, bool *outBaked);
Image Atlas_Compose(const char *const *paths, int npaths, int tileSize,
                    int tilesPerRow, int pixelSize);
void Atlas_Export(const Image *img, const char *dir, const char *name);
