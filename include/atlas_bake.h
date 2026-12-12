#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

extern bool g_bakeAtlasMode;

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
  mkdir("assets/atlas", 0755);
}

static inline bool AtlasBakeMetaMatches(const char *metaPath, uint64_t sig,
                                        int npaths, int tilesPerRow,
                                        int pixelSize) {
  FILE *f = fopen(metaPath, "r");
  if (f == NULL)
    return false;
  unsigned long long s = 0;
  int np = 0, tpr = 0, px = 0;
  bool ok = false;
  if (fscanf(f, "%llu %d %d %d", &s, &np, &tpr, &px) == 4)
    ok = (s == (unsigned long long)sig && np == npaths && tpr == tilesPerRow &&
          px == pixelSize);
  fclose(f);
  return ok;
}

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
