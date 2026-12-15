#pragma once
#include "platform.h"
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

extern bool g_bakeAtlasMode;
extern bool g_deferTextureUploads;

static inline uint64_t AtlasBakeSigAdd(uint64_t h, const char *s) {
  if (s != NULL) {
    for (; *s; s++) {
      h ^= (unsigned char)*s;
      h *= 1099511628211ULL;
    }
  }
  h ^= 0xFF;
  h *= 1099511628211ULL;
  return h;
}

static inline void AtlasBakeEnsureDir(void) {
  Platform_MakeDirectory("build/atlas");
}

extern const unsigned char *providence_items_atlas_png;
extern const unsigned int providence_items_atlas_png_len;
extern const unsigned char *providence_items_atlas_raw;
extern const unsigned int providence_items_atlas_raw_len;
extern const unsigned long long providence_items_atlas_sig;
extern const int providence_items_atlas_npaths;
extern const int providence_items_atlas_tilesPerRow;
extern const int providence_items_atlas_pixelSize;
extern const unsigned char *providence_blocks_atlas_png;
extern const unsigned int providence_blocks_atlas_png_len;
extern const unsigned char *providence_blocks_atlas_raw;
extern const unsigned int providence_blocks_atlas_raw_len;
extern const unsigned long long providence_blocks_atlas_sig;
extern const int providence_blocks_atlas_npaths;
extern const int providence_blocks_atlas_tilesPerRow;
extern const int providence_blocks_atlas_pixelSize;

static inline void AtlasBakeWriteMeta(const char *metaPath, uint64_t sig,
                                      int npaths, int tilesPerRow,
                                      int pixelSize) {
  FILE *f = fopen(metaPath, "w");
  if (f == NULL)
    return;
  fprintf(f, "%llu %d %d %d\n", (unsigned long long)sig, npaths, tilesPerRow,
          pixelSize);
  fclose(f);
}
