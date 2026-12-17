#include "atlas.h"
#include "atlas_bake.h"
#include "name_map.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int Atlas_CollectTile(const char **paths, int *npaths, uint32_t *slots,
                      int mask, const char *p) {
  if (p == NULL)
    return 0;
  int idx = (int)(NameMap_Hash(p) & (uint64_t)mask);
  for (;;) {
    uint32_t slot = slots[idx];
    if (slot == 0) {
      paths[*npaths] = p;
      slots[idx] = (uint32_t)(*npaths) + 1;
      return (*npaths)++;
    }
    if (strcmp(paths[slot - 1], p) == 0)
      return (int)(slot - 1);
    idx = (idx + 1) & mask;
  }
}

int Atlas_TilesPerRow(int npaths, int minTilesPerRow) {
  int tpr = (int)ceilf(sqrtf((float)npaths));
  return tpr < minTilesPerRow ? minTilesPerRow : tpr;
}

uint64_t Atlas_ComputeSig(const char *kind, const char *const *paths,
                          int npaths, int tileSize, int tilesPerRow) {
  uint64_t sig = 1469598103934665603ULL;
  sig = AtlasBakeSigAdd(sig, kind);
  char buf[64];
  snprintf(buf, sizeof(buf), "%d:%d:%d", npaths, tilesPerRow, tileSize);
  sig = AtlasBakeSigAdd(sig, buf);
  for (int i = 0; i < npaths; i++)
    sig = AtlasBakeSigAdd(sig, paths[i]);
  return sig;
}

Image Atlas_LoadEmbedded(const AtlasEmbedded *emb, uint64_t sig, int npaths,
                         int tilesPerRow, int pixelSize, bool *outBaked) {
  Image img = {0};
  if (outBaked != NULL)
    *outBaked = false;
  if (emb == NULL || g_bakeAtlasMode || emb->sig != sig ||
      emb->npaths != npaths || emb->tilesPerRow != tilesPerRow ||
      emb->pixelSize != pixelSize)
    return img;
  if (emb->raw != NULL) {
    size_t need = (size_t)pixelSize * (size_t)pixelSize * 4;
    if ((size_t)emb->rawLen >= need) {
      img.data = malloc(need);
      memcpy(img.data, emb->raw, need);
      img.width = pixelSize;
      img.height = pixelSize;
      img.mipmaps = 1;
      img.format = PIXELFORMAT_UNCOMPRESSED_R8G8B8A8;
      if (outBaked != NULL)
        *outBaked = true;
    }
  }
  if ((outBaked == NULL || !*outBaked) && emb->png != NULL) {
    img = LoadImageFromMemory(".png", emb->png, (int)emb->pngLen);
    if (img.width == pixelSize && img.height == pixelSize) {
      if (outBaked != NULL)
        *outBaked = true;
    } else if (img.data != NULL) {
      UnloadImage(img);
      img = (Image){0};
    }
  }
  return img;
}

Image Atlas_Compose(const char *const *paths, int npaths, int tileSize,
                    int tilesPerRow, int pixelSize) {
  Image atlas = GenImageColor(pixelSize, pixelSize, (Color){0, 0, 0, 0});
  for (int i = 0; i < npaths; i++) {
    if (paths[i] == NULL)
      continue;
    Image tile = LoadImage(paths[i]);
    if (tile.width > tileSize || tile.height > tileSize) {
      Rectangle crop = {0, 0,
                        (float)(tile.width < tileSize ? tile.width : tileSize),
                        (float)(tile.height < tileSize ? tile.height : tileSize)};
      ImageCrop(&tile, crop);
    }
    int tileX = (i % tilesPerRow) * tileSize;
    int tileY = (i / tilesPerRow) * tileSize;
    int offX = (tileSize - tile.width) / 2;
    int offY = (tileSize - tile.height) / 2;
    if (offX < 0)
      offX = 0;
    if (offY < 0)
      offY = 0;
    ImageDrawImage(&atlas, tile, tileX + offX, tileY + offY, WHITE);
    UnloadImage(tile);
  }
  return atlas;
}

void Atlas_Export(const Image *img, const char *dir, const char *name) {
  if (img == NULL || dir == NULL || name == NULL)
    return;
  AtlasBakeEnsureDir();
  char path[512];
  snprintf(path, sizeof(path), "%s/%s.png", dir, name);
  ExportImage(*img, path);
  if (img->format != PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 || img->data == NULL)
    return;
  snprintf(path, sizeof(path), "%s/%s.raw", dir, name);
  FILE *rf = fopen(path, "wb");
  if (rf == NULL)
    return;
  fwrite(img->data, 1, (size_t)img->width * (size_t)img->height * 4, rf);
  fclose(rf);
}
