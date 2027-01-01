#include "block.h"
#include "strbuf.h"
#include "module_init.h"
#include "world.h"
#include "game.h"
#include "gui.h"
#include "recipes.h"
#include "machines.h"
#include "capability.h"
#include "items.h"
#include "json.h"
#include "atlas_bake.h"
#include "material_data.h"
#include "platform.h"
#include "name_map.h"
#include "atlas.h"
#include "deps/stb_ds.h"
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <math.h>
#include <ctype.h>
#include <strings.h>

#define MIN_TILES_PER_ROW (ATLAS_SIZE / TEXTURE_SIZE)

/* Guards blockNameHashSlots/BlockHashSync: terrain/mesh workers call
   Block_FromName concurrently with the main thread. The mutex is only
   initialised in Block_InitRegistry (before any worker exists); lookups
   before that run single-threaded during registration and skip locking. */
static PlatformMutex blockHashMutex;
static volatile bool blockHashMutexReady = false;

static void BlockHashLock(void) {
  if (blockHashMutexReady)
    PlatformMutexLock(&blockHashMutex);
}

static void BlockHashUnlock(void) {
  if (blockHashMutexReady)
    PlatformMutexUnlock(&blockHashMutex);
}

static BlockType *registry;
static BlockDef *defs;
static Texture2D atlasTexture;
static Image pendingAtlasImage;
static bool hasPendingAtlas;
static BlockId blockCount = 0;
static bool builtinsReady = false;
static int atlasTilesPerRow = MIN_TILES_PER_ROW;
static int atlasPixelSize = ATLAS_SIZE;

static char *StrDupOrNull(const char *s) { return s ? strdup(s) : NULL; }

typedef struct {
  const char *name;
  BlockInteractFn fn;
} BlockInteractHandler;

static BlockInteractHandler *interactHandlers;

void Block_RegisterInteractHandler(const char *name, BlockInteractFn fn) {
  if (name == NULL || fn == NULL)
    return;
  for (int i = 0; i < (int)arrlen(interactHandlers); i++)
    if (strcmp(interactHandlers[i].name, name) == 0) {
      interactHandlers[i].fn = fn;
      return;
    }
  arrpush(interactHandlers, ((BlockInteractHandler){name, fn}));
}

static BlockInteractFn BlockFindInteractHandler(const char *name) {
  if (name == NULL)
    return NULL;
  for (int i = 0; i < (int)arrlen(interactHandlers); i++)
    if (strcmp(interactHandlers[i].name, name) == 0)
      return interactHandlers[i].fn;
  return NULL;
}

static void CopyDefStrings(BlockDef *dst, BlockDef src) {
  dst->name = StrDupOrNull(src.name);
  dst->drop = StrDupOrNull(src.drop);
  dst->dropItem = StrDupOrNull(src.dropItem);
  dst->bonusDrop = StrDupOrNull(src.bonusDrop);
  dst->machine = StrDupOrNull(src.machine);
  dst->interact = StrDupOrNull(src.interact);
  dst->tags = StrDupOrNull(src.tags);
  dst->slotTex = StrDupOrNull(src.slotTex);
  dst->armTex = StrDupOrNull(src.armTex);
  dst->overlayTex = StrDupOrNull(src.overlayTex);
  for (int f = 0; f < 6; f++)
    dst->tex[f] = StrDupOrNull(src.tex[f]);
}

static void EnsureBuiltins(void) {
  if (builtinsReady)
    return;
  builtinsReady = true;
  static const BlockDef builtins[] = {
      {.name = "Air",
       .tex = BLOCK_TEX_ALL(NULL),
       .solid = false,
       .transparent = true,
       .hardness = 0.0f},
  };
  int n = (int)(sizeof(builtins) / sizeof(builtins[0]));
  for (int i = 0; i < n; i++) {
    BlockDef d = builtins[i];
    BlockDef c = {0};
    memcpy(&c, &d, sizeof(c));
    CopyDefStrings(&c, d);
    arrpush(defs, c);
    BlockType empty = {0};
    arrpush(registry, empty);
    blockCount = (BlockId)arrlen(defs);
  }
}

BlockId Block_Register(BlockDef def) {
  EnsureBuiltins();
  if (def.name == NULL)
    return BLOCK_AIR;
  if (def.casingBlock != NULL) {
    BlockId src = Block_FromName(def.casingBlock);
    if (src != BLOCK_AIR)
      for (int f = 0; f < 6; f++)
        if (def.tex[f] == NULL)
          def.tex[f] = defs[src].tex[f];
  }
  if (def.hardness == 0.0f)
    def.hardness = 2.0f;
  if (def.shape == BLOCK_SHAPE_CONNECTABLE) {
    if (def.connectKindMask == 0)
      def.connectKindMask = (1u << CAP_COUNT) - 1u;
    if (def.connectThickness == 0.0f)
      def.connectThickness = def.cableThickness;
    if (def.cableThickness == 0.0f)
      def.cableThickness = def.connectThickness;
  }
  for (BlockId i = 0; i < blockCount; i++) {
    if (defs[i].name && strcmp(defs[i].name, def.name) == 0) {
      BlockDef *d = &defs[i];
      if (def.tex[0])
        for (int f = 0; f < 6; f++) {
          if (def.tex[f] != d->tex[f]) {
            if (d->tex[f])
              free((void *)d->tex[f]);
            d->tex[f] = StrDupOrNull(def.tex[f]);
          }
        }
      d->solid = def.solid;
      d->boxSize = def.boxSize;
      d->transparent = def.transparent;
      if (def.shape != BLOCK_SHAPE_CUBE)
        d->shape = def.shape;
      if (def.slotTex && def.slotTex != d->slotTex) {
        if (d->slotTex)
          free((void *)d->slotTex);
        d->slotTex = StrDupOrNull(def.slotTex);
      }
      if (def.armTex && def.armTex != d->armTex) {
        if (d->armTex)
          free((void *)d->armTex);
        d->armTex = StrDupOrNull(def.armTex);
      }
      if (def.overlayTex && def.overlayTex != d->overlayTex) {
        if (d->overlayTex)
          free((void *)d->overlayTex);
        d->overlayTex = StrDupOrNull(def.overlayTex);
      }
      if (def.cableAmps > 0) {
        d->cableAmps = def.cableAmps;
        d->cableMaxTier = def.cableMaxTier;
        d->cableThickness = def.cableThickness;
      }
      if (def.connectKindMask != 0)
        d->connectKindMask = def.connectKindMask;
      if (def.connectThickness > 0.0f)
        d->connectThickness = def.connectThickness;
      if (def.energyLossPerBlock != 0)
        d->energyLossPerBlock = def.energyLossPerBlock;
      if (def.connectInputTint.a > 0)
        d->connectInputTint = def.connectInputTint;
      if (def.connectOutputTint.a > 0)
        d->connectOutputTint = def.connectOutputTint;
      if (def.busKind != BUS_NONE)
        d->busKind = def.busKind;
      if (def.busKindMask != 0)
        d->busKindMask |= def.busKindMask;
      if (def.minTier != 0)
        d->minTier = def.minTier;
      d->hardness = def.hardness;
      d->light = def.light;
      if (def.drop && def.drop != d->drop) {
        if (d->drop)
          free((void *)d->drop);
        d->drop = StrDupOrNull(def.drop);
      }
      if (def.dropItem && def.dropItem != d->dropItem) {
        if (d->dropItem)
          free((void *)d->dropItem);
        d->dropItem = StrDupOrNull(def.dropItem);
      }
      if (def.bonusDrop && def.bonusDrop != d->bonusDrop) {
        if (d->bonusDrop)
          free((void *)d->bonusDrop);
        d->bonusDrop = StrDupOrNull(def.bonusDrop);
      }
      if (def.bonusChance != 0)
        d->bonusChance = def.bonusChance;
      if (def.tick)
        d->tick = def.tick;
      if (def.tickDef)
        d->tickDef = def.tickDef;
      if (def.tickDefData)
        d->tickDefData = def.tickDefData;
      if (def.tickInterval)
        d->tickInterval = def.tickInterval;
      d->tickOnPlace = d->tickOnPlace || def.tickOnPlace;
      if (def.randomTick)
        d->randomTick = def.randomTick;
      if (def.onNeighborChanged)
        d->onNeighborChanged = def.onNeighborChanged;
      d->tickOnNeighborChange =
          d->tickOnNeighborChange || def.tickOnNeighborChange;
      if (def.onInteract)
        d->onInteract = def.onInteract;
      if (def.onCrouchInteract)
        d->onCrouchInteract = def.onCrouchInteract;
      if (def.machine && def.machine != d->machine) {
        if (d->machine)
          free((void *)d->machine);
        d->machine = StrDupOrNull(def.machine);
      }
      if (def.interact && def.interact != d->interact) {
        if (d->interact)
          free((void *)d->interact);
        d->interact = StrDupOrNull(def.interact);
      }
      if (def.tags && def.tags != d->tags) {
        if (d->tags)
          free((void *)d->tags);
        d->tags = StrDupOrNull(def.tags);
      }
      if (def.onPlaced)
        d->onPlaced = def.onPlaced;
      if (def.onBroken)
        d->onBroken = def.onBroken;
      if (def.onRemoved)
        d->onRemoved = def.onRemoved;
      if (def.onSave)
        d->onSave = def.onSave;
      if (def.onLoad)
        d->onLoad = def.onLoad;
      if (def.schemaVersion)
        d->schemaVersion = def.schemaVersion;
      if (def.fluidPortCount > 0) {
        d->fluidPortCount = def.fluidPortCount > BLOCK_FLUID_TANKS_MAX
                                ? BLOCK_FLUID_TANKS_MAX
                                : def.fluidPortCount;
        for (int fp = 0; fp < d->fluidPortCount; fp++)
          d->fluidPorts[fp] = def.fluidPorts[fp];
      }
      if (def.energyPortCount > 0) {
        d->energyPortCount = def.energyPortCount > BLOCK_ENERGY_STORAGES_MAX
                                 ? BLOCK_ENERGY_STORAGES_MAX
                                 : def.energyPortCount;
        for (int ep = 0; ep < d->energyPortCount; ep++)
          d->energyPorts[ep] = def.energyPorts[ep];
      }
      return i;
    }
  }
  BlockDef c = {0};
  memcpy(&c, &def, sizeof(c));
  CopyDefStrings(&c, def);
  arrpush(defs, c);
  BlockType empty = {0};
  arrpush(registry, empty);
  blockCount = (BlockId)arrlen(defs);
  return (BlockId)(blockCount - 1);
}

static Color AtlasTileColor(Image img, int tile, int tilesPerRow) {
  if (img.data == NULL || img.width <= 0)
    return (Color){110, 110, 110, 255};
  int tx = (tile % tilesPerRow) * TEXTURE_SIZE;
  int ty = (tile / tilesPerRow) * TEXTURE_SIZE;
  const Color *px = (const Color *)img.data;
  uint64_t sumR = 0, sumG = 0, sumB = 0, n = 0;
  Color best = {0};
  int bestSat = -1;
  for (int y = 0; y < TEXTURE_SIZE; y++)
    for (int x = 0; x < TEXTURE_SIZE; x++) {
      int ix = tx + x, iy = ty + y;
      if (ix >= img.width || iy >= img.height)
        continue;
      Color c = px[iy * img.width + ix];
      if (c.a < 128)
        continue;
      int mx = c.r > c.g ? (c.r > c.b ? c.r : c.b) : (c.g > c.b ? c.g : c.b);
      int mn = c.r < c.g ? (c.r < c.b ? c.r : c.b) : (c.g < c.b ? c.g : c.b);
      int sat = mx - mn;
      sumR += c.r;
      sumG += c.g;
      sumB += c.b;
      n++;
      if (sat > bestSat) {
        bestSat = sat;
        best = c;
      }
    }
  if (n == 0)
    return (Color){110, 110, 110, 255};
  if (bestSat < 24)
    return (Color){(unsigned char)(sumR / n), (unsigned char)(sumG / n),
                   (unsigned char)(sumB / n), 255};
  return (Color){best.r, best.g, best.b, 255};
}

static int AtlasPathCmp(const void *a, const void *b) {
  return strcmp(*(const char *const *)a, *(const char *const *)b);
}

static uint16_t AtlasTileLookup(const uint32_t *slots, int mask,
                                const char *const *paths, const char *p) {
  int idx = (int)(NameMap_Hash(p) & (uint64_t)mask);
  for (;;) {
    uint32_t slot = slots[idx];
    if (slot == 0)
      return 0;
    if (strcmp(paths[slot - 1], p) == 0)
      return (uint16_t)(slot - 1);
    idx = (idx + 1) & mask;
  }
}

void Block_InitRegistry(void) {
  if (!blockHashMutexReady) {
    PlatformMutexInit(&blockHashMutex);
    blockHashMutexReady = true;
  }
  EnsureBuiltins();
  arrsetlen(registry, blockCount);
  memset(registry, 0, sizeof(BlockType) * (size_t)blockCount);

  const char **paths = malloc(sizeof(char *) * ((size_t)blockCount * 8 + 16));
  int tileCap = 16;
  while (tileCap < blockCount * 16 + 32)
    tileCap <<= 1;
  uint32_t *tileSlots = calloc((size_t)tileCap, sizeof(uint32_t));
  int tileMask = tileCap - 1;
  int npaths = 0;
  uint16_t (*tileIndex)[6] =
      malloc(sizeof(uint16_t[6]) * (size_t)(blockCount > 0 ? blockCount : 1));
  uint16_t *slotTileIndex =
      malloc(sizeof(uint16_t) * (size_t)(blockCount > 0 ? blockCount : 1));
  uint16_t *armTileIndex =
      malloc(sizeof(uint16_t) * (size_t)(blockCount > 0 ? blockCount : 1));
  uint16_t *overlayTileIndex =
      malloc(sizeof(uint16_t) * (size_t)(blockCount > 0 ? blockCount : 1));
  for (BlockId b = 0; b < blockCount; b++) {
    if (defs[b].casingBlock == NULL)
      continue;
    BlockId src = Block_FromName(defs[b].casingBlock);
    if (src == BLOCK_AIR || src == b)
      continue;
    for (int f = 0; f < 6; f++)
      if (defs[b].tex[f] == NULL)
        defs[b].tex[f] = defs[src].tex[f];
  }
  for (BlockId b = 0; b < blockCount; b++) {
    for (int f = 0; f < 6; f++) {
      const char *p = defs[b].tex[f] != NULL ? defs[b].tex[f] : defs[b].tex[0];
      if (p != NULL)
        Atlas_CollectTile(paths, &npaths, tileSlots, tileMask, p);
    }
    if (defs[b].slotTex != NULL)
      Atlas_CollectTile(paths, &npaths, tileSlots, tileMask, defs[b].slotTex);
    if (defs[b].armTex != NULL)
      Atlas_CollectTile(paths, &npaths, tileSlots, tileMask, defs[b].armTex);
    if (defs[b].overlayTex != NULL)
      Atlas_CollectTile(paths, &npaths, tileSlots, tileMask,
                        defs[b].overlayTex);
  }
  qsort(paths, (size_t)npaths, sizeof(char *), AtlasPathCmp);
  memset(tileSlots, 0, sizeof(uint32_t) * (size_t)tileCap);
  for (int i = 0; i < npaths; i++) {
    int idx = (int)(NameMap_Hash(paths[i]) & (uint64_t)tileMask);
    while (tileSlots[idx] != 0)
      idx = (idx + 1) & tileMask;
    tileSlots[idx] = (uint32_t)i + 1;
  }
  for (BlockId b = 0; b < blockCount; b++) {
    for (int f = 0; f < 6; f++) {
      const char *p = defs[b].tex[f] != NULL ? defs[b].tex[f] : defs[b].tex[0];
      tileIndex[b][f] = p != NULL
                            ? AtlasTileLookup(tileSlots, tileMask,
                                              (const char *const *)paths, p)
                            : 0;
    }
    slotTileIndex[b] =
        defs[b].slotTex
            ? AtlasTileLookup(tileSlots, tileMask, (const char *const *)paths,
                              defs[b].slotTex)
            : tileIndex[b][1];
    armTileIndex[b] =
        defs[b].armTex
            ? AtlasTileLookup(tileSlots, tileMask, (const char *const *)paths,
                              defs[b].armTex)
            : tileIndex[b][2];
    overlayTileIndex[b] =
        defs[b].overlayTex
            ? AtlasTileLookup(tileSlots, tileMask, (const char *const *)paths,
                              defs[b].overlayTex)
            : tileIndex[b][3];
  }

  int tilesPerRow = Atlas_TilesPerRow(npaths, MIN_TILES_PER_ROW);
  atlasTilesPerRow = tilesPerRow;
  atlasPixelSize = tilesPerRow * TEXTURE_SIZE;

  uint64_t atlasSig = Atlas_ComputeSig("blocks", (const char *const *)paths,
                                       npaths, TEXTURE_SIZE, tilesPerRow);

  AtlasEmbedded emb = {
      providence_blocks_atlas_raw,         providence_blocks_atlas_raw_len,
      providence_blocks_atlas_png,         providence_blocks_atlas_png_len,
      providence_blocks_atlas_sig,         providence_blocks_atlas_npaths,
      providence_blocks_atlas_tilesPerRow, providence_blocks_atlas_pixelSize};
  bool bakedLoaded = false;
  Image atlasImage = Atlas_LoadEmbedded(&emb, atlasSig, npaths, tilesPerRow,
                                        atlasPixelSize, &bakedLoaded);
  if (!bakedLoaded || g_bakeAtlasMode) {
    if (bakedLoaded)
      UnloadImage(atlasImage);
    atlasImage = Atlas_Compose((const char *const *)paths, npaths, TEXTURE_SIZE,
                               tilesPerRow, atlasPixelSize);
    if (g_bakeAtlasMode) {
      Atlas_Export(&atlasImage, "build/atlas", "blocks");
      AtlasBakeWriteMeta("build/atlas/blocks.meta", atlasSig, npaths,
                         tilesPerRow, atlasPixelSize);
    }
  }
  for (BlockId b = 0; b < blockCount; b++)
    registry[b].mapColor =
        AtlasTileColor(atlasImage, tileIndex[b][1], tilesPerRow);
  if (g_deferTextureUploads) {
    pendingAtlasImage = atlasImage;
    hasPendingAtlas = true;
  } else {
    atlasTexture = LoadTextureFromImage(atlasImage);
    UnloadImage(atlasImage);
  }

  for (BlockId b = 0; b < blockCount; b++) {
    BlockDef *d = &defs[b];
    registry[b].name = d->name;
    for (int f = 0; f < 6; f++)
      registry[b].tiles[f] = tileIndex[b][f];
    registry[b].solid = d->solid;
    registry[b].boxSize = d->boxSize;
    registry[b].transparent = d->transparent;
    registry[b].shape = d->shape;
    registry[b].hardness = d->hardness;
    registry[b].ctmInset = d->ctmInset > 0 ? d->ctmInset : 2;
    registry[b].drop = BLOCK_AIR;
    registry[b].bonusDrop = d->bonusDrop;
    registry[b].bonusChance = d->bonusChance;
    registry[b].light = d->light;
    registry[b].tick = d->tick;
    registry[b].tickDef = d->tickDef;
    registry[b].tickDefData = d->tickDefData;
    registry[b].tickInterval = d->tickInterval;
    registry[b].tickPriority = d->tickPriority;
    registry[b].tickOnPlace = d->tickOnPlace;
    registry[b].randomTick = d->randomTick;
    registry[b].onNeighborChanged = d->onNeighborChanged;
    registry[b].tickOnNeighborChange = d->tickOnNeighborChange;
    registry[b].onInteract = d->onInteract;
    if (registry[b].onInteract == NULL && d->interact != NULL)
      registry[b].onInteract = BlockFindInteractHandler(d->interact);
    registry[b].onCrouchInteract = d->onCrouchInteract;
    registry[b].machine = d->machine;
    registry[b].tags = d->tags;
    registry[b].tooltip = d->tooltip;
    registry[b].onPlaced = d->onPlaced;
    registry[b].onBroken = d->onBroken;
    registry[b].onRemoved = d->onRemoved;
    registry[b].onSave = d->onSave;
    registry[b].onLoad = d->onLoad;
    registry[b].schemaVersion = d->schemaVersion;
    registry[b].fluidPortCount = d->fluidPortCount;
    for (int fp = 0; fp < 4; fp++)
      registry[b].fluidPorts[fp] = d->fluidPorts[fp];
    registry[b].energyPortCount = d->energyPortCount;
    for (int ep = 0; ep < 4; ep++)
      registry[b].energyPorts[ep] = d->energyPorts[ep];
    registry[b].slotTile = slotTileIndex[b];
    registry[b].hasSlotTex = d->slotTex != NULL;
    registry[b].dropItemName = d->dropItem;
    registry[b].dropChance = d->dropChance != 0 ? d->dropChance : 100;
    registry[b].armTile = armTileIndex[b];
    registry[b].hasArmTex = d->armTex != NULL;
    registry[b].overlayTile = overlayTileIndex[b];
    registry[b].hasOverlayTex = d->overlayTex != NULL;
    registry[b].cableAmps = d->cableAmps;
    registry[b].cableMaxTier = d->cableMaxTier;
    registry[b].cableThickness = d->cableThickness;
    registry[b].connectKindMask = d->connectKindMask;
    registry[b].connectThickness = d->connectThickness;
    registry[b].energyLossPerBlock = d->energyLossPerBlock;
    registry[b].connectInputTint = d->connectInputTint;
    registry[b].connectOutputTint = d->connectOutputTint;
    registry[b].busKind = d->busKind;
    registry[b].busKindMask = d->busKindMask;
    if (d->busKind != BUS_NONE && d->busKind >= 0 && d->busKind < 32)
      registry[b].busKindMask |= 1u << d->busKind;
    registry[b].minTier = d->minTier;
    registry[b].materialIndex = d->isOreBlock ? d->materialIndex : -1;
    registry[b].machineIndex =
        d->machine != NULL ? (int16_t)Machine_FindIndex(d->machine) : -1;
  }
  free(paths);
  free(tileSlots);
  free(tileIndex);
  free(slotTileIndex);
  free(armTileIndex);
  free(overlayTileIndex);
  for (BlockId b = 0; b < blockCount; b++) {
    const char *dn = defs[b].drop;
    if (dn == NULL || dn[0] == 0)
      registry[b].drop = b;
    else {
      BlockId did = Block_FromName(dn);
      registry[b].drop = (did != BLOCK_AIR || strcmp(dn, "Air") == 0) ? did : b;
    }
  }
}

float Block_TypeBoxSize(const BlockType *bt) {
  if (bt == NULL || bt->boxSize <= 0.0f || bt->boxSize >= 1.0f)
    return 1.0f;
  return bt->boxSize;
}

bool Block_HasTag(const BlockType *bt, const char *tag) {
  if (bt == NULL || bt->tags == NULL || tag == NULL || tag[0] == '\0')
    return false;
  size_t tl = strlen(tag);
  const char *p = bt->tags;
  while (*p != '\0') {
    while (*p == ' ' || *p == ',')
      p++;
    const char *start = p;
    while (*p != '\0' && *p != ' ' && *p != ',')
      p++;
    if ((size_t)(p - start) == tl && strncmp(start, tag, tl) == 0)
      return true;
  }
  return false;
}

bool Block_IsDecor(const BlockType *bt) { return Block_HasTag(bt, "decor"); }

bool Block_IsAnyBus(const BlockType *bt) {
  return bt != NULL && bt->busKindMask != 0;
}

bool Block_ActsAsBusKind(const BlockType *bt, BusKind kind) {
  if (bt == NULL || kind == BUS_NONE || kind < 0 || kind >= 32)
    return false;
  return (bt->busKindMask & (1u << kind)) != 0;
}

bool Block_DecorConnects(const BlockType *self, BlockId neighbor) {
  if (self == NULL || neighbor == BLOCK_AIR)
    return false;
  if (!Block_IsDecor(self))
    return false;
  return self == Block_GetType(neighbor);
}

FaceUV Block_InsetFaceUV(FaceUV uv, uint8_t mask, int texels) {
  if (texels <= 0)
    texels = 1;
  float du = (uv.u1 - uv.u0) * (float)texels / (float)TEXTURE_SIZE;
  float dv = (uv.v1 - uv.v0) * (float)texels / (float)TEXTURE_SIZE;
  if (mask & 1u)
    uv.u1 -= du;
  if (mask & 2u)
    uv.u0 += du;
  if (mask & 4u)
    uv.v1 -= dv;
  if (mask & 8u)
    uv.v0 += dv;
  return uv;
}

BlockType *Block_GetType(BlockId id) {
  if (registry == NULL)
    arrsetlen(registry, 1);
  if (id >= blockCount)
    return &registry[0];
  return &registry[id];
}

const BlockDef *Block_GetDef(BlockId id) {
  if (id >= blockCount)
    return NULL;
  return &defs[id];
}

static bool MinerIsExtraBlock(BlockId id) {
  return Block_HasTag(Block_GetType(id), "miner_gatherable");
}

BlockType *Block_MinerGatherable(BlockId belowId, uint16_t *out) {
  BlockType *bt = Block_GetType(belowId);
  if (bt == NULL || bt->name == NULL)
    return NULL;
  bool isOre = strstr(bt->name, "Ore") != NULL;
  bool isExtra = MinerIsExtraBlock(belowId);
  if (!isOre && !isExtra)
    return NULL;
  uint16_t itemId;
  if (isExtra && !isOre) {
    itemId = Item_ForBlock(belowId);
  } else {
    if (bt->dropItemId == 0 && bt->dropItemName != NULL)
      bt->dropItemId = Item_FromName(bt->dropItemName);
    itemId = bt->dropItemId;
  }
  if (itemId == 0)
    return NULL;
  if (out != NULL)
    *out = itemId;
  return bt;
}

BlockType *Block_MinerGatherableBelow(struct World *world, int x, int y, int z,
                                      uint16_t *out) {
  BlockId belowId = (BlockId)World_GetBlock(world, x, y - 1, z);
  return Block_MinerGatherable(belowId, out);
}

static NameMap blockNameMap;
static BlockId blockHashIndexed = 0;

static void BlockHashSync(void) {
  if (blockHashIndexed > blockCount) {
    NameMap_Free(&blockNameMap);
    NameMap_Init(&blockNameMap, false);
    blockHashIndexed = 0;
  }
  for (BlockId i = blockHashIndexed; i < blockCount; i++)
    NameMap_Insert(&blockNameMap, defs[i].name, (uint32_t)i);
  blockHashIndexed = blockCount;
}

const char *Block_FilterSlotKey(int slot) {
  static const char *const keys[BLOCK_FILTER_SLOTS] = {
      "filter0", "filter1", "filter2", "filter3", "filter4",
      "filter5", "filter6", "filter7", "filter8"};
  return slot >= 0 && slot < BLOCK_FILTER_SLOTS ? keys[slot] : NULL;
}

BlockId Block_FromName(const char *name) {
  if (!name)
    return BLOCK_AIR;
  BlockHashLock();
  BlockId result = BLOCK_AIR;
  BlockHashSync();
  uint32_t found = NameMap_Find(&blockNameMap, name);
  if (found != NAME_MAP_NONE) {
    result = (BlockId)found;
    goto done;
  }
  for (BlockId i = 0; i < blockCount; i++)
    if (registry[i].name && strcmp(registry[i].name, name) == 0) {
      result = i;
      goto done;
    }
  for (BlockId i = 0; i < blockCount; i++)
    if (defs[i].name && strcmp(defs[i].name, name) == 0) {
      result = i;
      goto done;
    }
done:
  BlockHashUnlock();
  return result;
}

FaceUV Block_GetFaceUV(BlockId id, int face) {
  if (id >= blockCount)
    id = 0;
  int tile = registry[id].tiles[face];
  int col = tile % atlasTilesPerRow;
  int row = tile / atlasTilesPerRow;
  float size = (float)TEXTURE_SIZE / (float)atlasPixelSize;
  return (FaceUV){col * size, row * size, (col + 1) * size, (row + 1) * size};
}

bool Block_IsSolid(BlockId id) { return id < blockCount && registry[id].solid; }

bool Block_IsTransparent(BlockId id) {
  return id >= blockCount || registry[id].transparent;
}

BlockShape Block_GetShape(BlockId id) {
  return id < blockCount ? registry[id].shape : BLOCK_SHAPE_CUBE;
}

bool Block_IsConnectable(BlockId id) {
  return Block_GetShape(id) == BLOCK_SHAPE_CONNECTABLE;
}

bool Block_IsCable(BlockId id) { return Block_IsConnectable(id); }

const MachineDef *Block_GetMachineDef(BlockId id) {
  if (id >= blockCount || registry == NULL)
    return NULL;
  BlockType *bt = &registry[id];
  if (bt->machineIndex >= 0)
    return Machine_Get(bt->machineIndex);
  if (bt->machine == NULL)
    return NULL;
  int idx = Machine_FindIndex(bt->machine);
  if (idx < 0)
    return NULL;
  bt->machineIndex = (int16_t)idx;
  return Machine_Get(idx);
}

BlockDir Block_PickArmDir(BlockId id, int bx, int by, int bz, Vector3 origin,
                          Vector3 dir) {
  float thickness = Block_GetConnectThickness(id);
  if (thickness <= 0.0f)
    thickness = 6.0f / 16.0f;
  float lo = (1.0f - thickness) / 2.0f;
  float hi = 1.0f - lo;
  float mn[6][3] = {
      {(float)bx + lo, (float)by, (float)bz + lo},
      {(float)bx + lo, (float)by + hi, (float)bz + lo},
      {(float)bx, (float)by + lo, (float)bz + lo},
      {(float)bx + hi, (float)by + lo, (float)bz + lo},
      {(float)bx + lo, (float)by + lo, (float)bz},
      {(float)bx + lo, (float)by + lo, (float)bz + hi},
  };
  float mx[6][3] = {
      {(float)bx + hi, (float)by + lo, (float)bz + hi},
      {(float)bx + hi, (float)by + 1, (float)bz + hi},
      {(float)bx + lo, (float)by + hi, (float)bz + hi},
      {(float)bx + 1, (float)by + hi, (float)bz + hi},
      {(float)bx + hi, (float)by + hi, (float)bz + lo},
      {(float)bx + hi, (float)by + hi, (float)bz + 1},
  };
  float o[3] = {origin.x, origin.y, origin.z};
  float dvec[3] = {dir.x, dir.y, dir.z};
  float bestT = 1e30f;
  int best = -1;
  for (int dirIdx = 0; dirIdx < 6; dirIdx++) {
    float tmin = 0.0f, tmax = 1e30f;
    bool ok = true;
    for (int axis = 0; axis < 3; axis++) {
      if (fabsf(dvec[axis]) < 1e-8f) {
        if (o[axis] < mn[dirIdx][axis] || o[axis] > mx[dirIdx][axis])
          ok = false;
      } else {
        float inv = 1.0f / dvec[axis];
        float t1 = (mn[dirIdx][axis] - o[axis]) * inv;
        float t2 = (mx[dirIdx][axis] - o[axis]) * inv;
        if (t1 > t2) {
          float tmp = t1;
          t1 = t2;
          t2 = tmp;
        }
        if (t1 > tmin)
          tmin = t1;
        if (t2 < tmax)
          tmax = t2;
        if (tmin > tmax)
          ok = false;
      }
    }
    if (ok && tmin >= 0.0f && tmin < bestT) {
      bestT = tmin;
      best = dirIdx;
    }
  }
  return (BlockDir)best;
}

uint32_t Block_GetConnectKindMask(BlockId id) {
  return id < blockCount ? registry[id].connectKindMask : 0;
}

float Block_GetConnectThickness(BlockId id) {
  if (id >= blockCount)
    return 0.0f;
  return registry[id].connectThickness > 0.0f ? registry[id].connectThickness
                                              : registry[id].cableThickness;
}

uint32_t Block_GetEnergyLossPerBlock(BlockId id) {
  return id < blockCount ? registry[id].energyLossPerBlock : 0;
}

VoltageTier Block_GetEnergyStorageTier(BlockId id, int storage) {
  BlockType *bt = Block_GetType(id);
  if (!bt || storage < 0)
    return (VoltageTier)-1;
  const MachineDef *m = Block_GetMachineDef(id);
  if (m != NULL) {
    if (storage < m->energyStorageCount && m->energyStorages[storage].hasTier)
      return m->energyStorages[storage].tier;
    return (VoltageTier)m->voltageTier;
  }
  if (storage < bt->energyPortCount && bt->energyPorts[storage].hasTier)
    return bt->energyPorts[storage].tier;
  return (VoltageTier)-1;
}

BlockId Connectable_Register(const ConnectableDef *def) {
  if (def == NULL || def->block.name == NULL)
    return BLOCK_AIR;
  BlockDef b = def->block;
  b.shape = BLOCK_SHAPE_CONNECTABLE;
  b.solid = true;
  b.transparent = true;
  if (b.hardness <= 0.0f)
    b.hardness = 0.5f;
  if (b.drop == NULL)
    b.drop = b.name;
  if (b.slotTex == NULL)
    b.slotTex = b.tex[2];
  if (b.tick != NULL)
    b.tickOnPlace = true;
  if (b.tags == NULL)
    b.tags = def->tags;
  BlockId id = Block_Register(b);
  if (id == BLOCK_AIR)
    return id;
  ItemDef idef = {0};
  idef.name = b.name;
  idef.displayName = b.name;
  idef.icon = b.tex[2] != NULL ? b.tex[2] : b.slotTex;
  idef.maxStack = 64;
  idef.type = ITEM_TYPE_BLOCK;
  idef.blockId = id;
  idef.tags = def->tags;
  idef.tooltip = def->tooltip;
  Item_Register(idef);
  return id;
}

uint16_t Block_GetCableAmps(BlockId id) {
  return id < blockCount ? registry[id].cableAmps : 0;
}

uint8_t Block_GetCableMaxTier(BlockId id) {
  return id < blockCount ? registry[id].cableMaxTier : 0;
}

float Block_GetCableThickness(BlockId id) {
  return id < blockCount ? registry[id].cableThickness : 0.0f;
}

bool Block_HasSlotTex(BlockId id) {
  return id < blockCount && registry[id].hasSlotTex;
}

FaceUV Block_GetArmUV(BlockId id) {
  if (id >= blockCount)
    id = 0;
  if (!registry[id].hasArmTex)
    return Block_GetFaceUV(id, 2);
  int tile = registry[id].armTile;
  int col = tile % atlasTilesPerRow;
  int row = tile / atlasTilesPerRow;
  float size = (float)TEXTURE_SIZE / (float)atlasPixelSize;
  return (FaceUV){col * size, row * size, (col + 1) * size, (row + 1) * size};
}

bool Block_HasArmTex(BlockId id) {
  return id < blockCount && registry[id].hasArmTex;
}

FaceUV Block_GetOverlayUV(BlockId id) {
  if (id >= blockCount)
    id = 0;
  if (!registry[id].hasOverlayTex)
    return Block_GetFaceUV(id, 3);
  int tile = registry[id].overlayTile;
  int col = tile % atlasTilesPerRow;
  int row = tile / atlasTilesPerRow;
  float size = (float)TEXTURE_SIZE / (float)atlasPixelSize;
  return (FaceUV){col * size, row * size, (col + 1) * size, (row + 1) * size};
}

bool Block_HasOverlayTex(BlockId id) {
  return id < blockCount && registry[id].hasOverlayTex;
}

FaceUV Block_GetSlotUV(BlockId id) {
  if (id >= blockCount)
    id = 0;
  int tile = registry[id].slotTile;
  int col = tile % atlasTilesPerRow;
  int row = tile / atlasTilesPerRow;
  float size = (float)TEXTURE_SIZE / (float)atlasPixelSize;
  return (FaceUV){col * size, row * size, (col + 1) * size, (row + 1) * size};
}

uint8_t Block_GetLight(BlockId id) {
  return id < blockCount ? registry[id].light : 0;
}

Color Block_GetMapColor(BlockId id) {
  if (id >= blockCount)
    return (Color){110, 110, 110, 255};
  return registry[id].mapColor;
}

BlockId Block_Count(void) { return blockCount; }

Texture2D Block_GetAtlasTexture(void) { return atlasTexture; }

static bool Block_ParseEntry(const Json *j, BlockDef *def) {
  const char *name = Json_Str(Json_Get(j, "name"));
  if (name == NULL || name[0] == '\0')
    return false;
  memset(def, 0, sizeof(*def));
  def->name = name;
  def->solid = true;
  def->transparent = false;
  def->hardness = 2.0f;
  if (Json_Get(j, "solid"))
    def->solid = Json_Bool(Json_Get(j, "solid"), def->solid);
  if (Json_Get(j, "transparent"))
    def->transparent = Json_Bool(Json_Get(j, "transparent"), def->transparent);
  const char *shapeName = Json_Str(Json_Get(j, "shape"));
  if (shapeName == NULL)
    shapeName = Json_Str(Json_Get(j, "render"));
  if (shapeName != NULL &&
      (strcmp(shapeName, "connectable") == 0 ||
       strcmp(shapeName, "cable") == 0 || strcmp(shapeName, "conduit") == 0 ||
       strcmp(shapeName, "pipe") == 0 || strcmp(shapeName, "duct") == 0))
    def->shape = BLOCK_SHAPE_CONNECTABLE;
  else if (shapeName != NULL && strcmp(shapeName, "cube") == 0)
    def->shape = BLOCK_SHAPE_CUBE;
  const char *connectKinds = Json_Str(Json_Get(j, "connectKinds"));
  if (connectKinds != NULL) {
    uint32_t mask = 0;
    if (strstr(connectKinds, "energy") != NULL)
      mask |= CONNECT_KIND_MASK(CAP_ENERGY);
    if (strstr(connectKinds, "fluid") != NULL)
      mask |= CONNECT_KIND_MASK(CAP_FLUID);
    if (strstr(connectKinds, "item") != NULL)
      mask |= CONNECT_KIND_MASK(CAP_ITEM);
    if (mask != 0)
      def->connectKindMask = mask;
  }
  if (Json_Get(j, "connectKindMask"))
    def->connectKindMask = (uint32_t)Json_Num(Json_Get(j, "connectKindMask"),
                                              def->connectKindMask);
  if (Json_Get(j, "connectThickness"))
    def->connectThickness =
        (float)Json_Num(Json_Get(j, "connectThickness"), def->connectThickness);
  if (Json_Get(j, "energyLossPerBlock"))
    def->energyLossPerBlock = (uint32_t)Json_Num(
        Json_Get(j, "energyLossPerBlock"), def->energyLossPerBlock);
  const char *machine = Json_Str(Json_Get(j, "machine"));
  if (machine != NULL)
    def->machine = machine;
  def->interact = Json_Str(Json_Get(j, "interact"));
  const char *slotTexName = Json_Str(Json_Get(j, "slotTex"));
  if (slotTexName == NULL)
    slotTexName = Json_Str(Json_Get(j, "slotIcon"));
  if (slotTexName != NULL)
    def->slotTex = slotTexName;
  const char *armTexName = Json_Str(Json_Get(j, "armTex"));
  if (armTexName == NULL)
    armTexName = Json_Str(Json_Get(j, "connectorTex"));
  if (armTexName != NULL)
    def->armTex = armTexName;
  const char *overlayTexName = Json_Str(Json_Get(j, "overlayTex"));
  if (overlayTexName != NULL)
    def->overlayTex = overlayTexName;
  const char *tags = Json_Str(Json_Get(j, "tags"));
  if (tags != NULL)
    def->tags = tags;
  if (Json_Get(j, "ctmInset"))
    def->ctmInset = (uint8_t)Json_Num(Json_Get(j, "ctmInset"), def->ctmInset);
  if (Json_Get(j, "hardness"))
    def->hardness = (float)Json_Num(Json_Get(j, "hardness"), def->hardness);
  if (Json_Get(j, "drop"))
    def->drop = Json_Str(Json_Get(j, "drop"));
  if (Json_Get(j, "dropItem"))
    def->dropItem = Json_Str(Json_Get(j, "dropItem"));
  def->dropChance = (uint8_t)Json_Num(Json_Get(j, "dropChance"), 100);
  if (Json_Get(j, "bonusDrop"))
    def->bonusDrop = Json_Str(Json_Get(j, "bonusDrop"));
  def->bonusChance = (uint8_t)Json_Num(Json_Get(j, "bonusChance"), 0);
  if (Json_Get(j, "machine"))
    def->machine = Json_Str(Json_Get(j, "machine"));
  if (Json_Get(j, "light"))
    def->light = (uint8_t)Json_Num(Json_Get(j, "light"), def->light);
  const Json *minTierJson = Json_Get(j, "minTier");
  if (minTierJson == NULL)
    minTierJson = Json_Get(j, "tier");
  if (minTierJson != NULL) {
    if (Json_Type(minTierJson) == JSON_STRING) {
      const VoltageTierDef *td = VoltageTier_Find(Json_Str(minTierJson));
      if (td != NULL)
        def->minTier = (uint8_t)td->tier;
    } else {
      int t = (int)Json_Num(minTierJson, 0);
      if (t >= 0 && t < VOLT_COUNT)
        def->minTier = (uint8_t)t;
    }
  }
  const char *tex = Json_Str(Json_Get(j, "tex"));
  const char *top = Json_Str(Json_Get(j, "texTop"));
  const char *bottom = Json_Str(Json_Get(j, "texBottom"));
  const char *side = Json_Str(Json_Get(j, "texSide"));
  const char *front = Json_Str(Json_Get(j, "texFront"));
  if (tex || top || bottom || side || front) {
    if (!top)
      top = tex;
    if (!bottom)
      bottom = top ? top : tex;
    if (!side)
      side = tex;
    if (!front)
      front = side;
    def->tex[0] = bottom;
    def->tex[1] = top;
    def->tex[2] = side;
    def->tex[3] = front;
    def->tex[4] = side;
    def->tex[5] = side;
  }
  return true;
}

static bool BlockPathExists(const char *path) {
  FILE *f = fopen(path, "rb");
  if (f == NULL)
    return false;
  fclose(f);
  return true;
}

static int BlockDefNameCmp(const void *a, const void *b) {
  return strcmp(((const BlockDef *)a)->name, ((const BlockDef *)b)->name);
}

void Block_LoadCoreData(const char *handPath) {
  BlockDef *collected = NULL;

  Json *root = Json_ParseFile(handPath);
  if (root == NULL) {
    fprintf(stderr, "WARN: could not load block data: %s\n", handPath);
  } else {
    const Json *arr = Json_RootArray(root, "blocks");
    if (arr != NULL && Json_Type(arr) == JSON_ARRAY) {
      int n = Json_Len(arr);
      for (int i = 0; i < n; i++) {
        const Json *j = Json_At(arr, i);
        if (j == NULL || Json_Type(j) != JSON_OBJECT)
          continue;
        BlockDef def;
        if (!Block_ParseEntry(j, &def))
          continue;
        BlockDef copy = {0};
        memcpy(&copy, &def, sizeof(copy));
        CopyDefStrings(&copy, def);
        arrpush(collected, copy);
      }
    }
  }

  VoltageTier_LoadData("core/voltage_data.json");
  MaterialData_Load("core/material_data.json");
  int matCount = MaterialData_Count();
  for (int pass = 0; pass < 3; pass++) {
    for (int mi = 0; mi < matCount; mi++) {
      const MaterialData *mat = MaterialData_Get(mi);
      if (mat == NULL || mat->name[0] == '\0')
        continue;
      if (pass == 0 && !mat->hasOre)
        continue;
      char tex[512];
      snprintf(tex, sizeof(tex), "assets/block/ores/%s%s", mat->name,
               pass == 0   ? "_ore.png"
               : pass == 1 ? "_block.png"
                           : "_frame.png");
      if (!BlockPathExists(tex))
        continue;
      char color[96], name[192], dropItem[192];
      Material_ColorDisplay(mat->name, color, sizeof(color));
      snprintf(name, sizeof(name), "%s %s", color,
               pass == 0   ? "Ore"
               : pass == 1 ? "Block"
                           : "Frame Block");
      BlockDef def = {0};
      def.name = name;
      for (int f = 0; f < 6; f++)
        def.tex[f] = tex;
      def.solid = true;
      def.hardness = pass == 2 ? 2.5f : 3.0f;
      if (pass == 2)
        def.transparent = true;
      if (pass == 0) {
        const VoltageTierDef *td = VoltageTier_Find(mat->maxTier);
        int tierIdx = td != NULL ? (int)td->tier : 0;
        snprintf(dropItem, sizeof(dropItem), "Raw %s Ore", color);
        def.dropItem = dropItem;
        def.isOreBlock = true;
        def.materialIndex = mi;
        def.minTier = (uint8_t)tierIdx;
        def.hardness = 12.0f + 3.0f * (float)tierIdx;
      }
      BlockDef copy = {0};
      memcpy(&copy, &def, sizeof(copy));
      CopyDefStrings(&copy, def);
      arrpush(collected, copy);
    }
  }

  const char *overlayPath = "assets/block/hulls/overlay_energy_1a_out.png";
  bool hasOverlay = BlockPathExists(overlayPath);
  for (int t = 0; t < VOLT_COUNT; t++) {
    const VoltageTierDef *td = VoltageTier_Get((VoltageTier)t);
    if (td == NULL || td->name == NULL || td->name[0] == '\0')
      continue;
    char low[32];
    Str_ToLower(low, sizeof(low), td->name);
    char top[384], side[384], bottom[384];
    snprintf(top, sizeof(top), "assets/block/casings/%s_machine_casing_top.png",
             low);
    snprintf(side, sizeof(side),
             "assets/block/casings/%s_machine_casing_side.png", low);
    snprintf(bottom, sizeof(bottom),
             "assets/block/casings/%s_machine_casing_bottom.png", low);
    if (!BlockPathExists(top) || !BlockPathExists(side) ||
        !BlockPathExists(bottom))
      continue;
    for (int variant = 0; variant < 2; variant++) {
      char name[192];
      snprintf(name, sizeof(name), "%s Machine %s", td->name,
               variant == 0 ? "Casing" : "Hull");
      BlockDef def = {0};
      def.name = name;
      def.tex[0] = bottom;
      def.tex[1] = top;
      def.tex[2] = side;
      def.tex[3] = side;
      def.tex[4] = side;
      def.tex[5] = side;
      def.solid = true;
      def.hardness = 3.0f;
      if (variant == 1) {
        def.tags = "voltage,voltage_part:machine_hull";
        if (hasOverlay)
          def.overlayTex = overlayPath;
      } else {
        def.tags = "voltage,voltage_part:machine_casing";
      }
      BlockDef copy = {0};
      memcpy(&copy, &def, sizeof(copy));
      CopyDefStrings(&copy, def);
      arrpush(collected, copy);
    }
  }

  if (BlockPathExists("assets/block/ores/block_base.png")) {
    for (int level = 1; level <= 12; level++) {
      char ingotPath[256];
      snprintf(ingotPath, sizeof(ingotPath),
               "assets/item/providence/providence_%d.png", level);
      if (!BlockPathExists(ingotPath))
        continue;
      char name[192], tex[512];
      snprintf(name, sizeof(name), "Providence %d Block", level);
      snprintf(tex, sizeof(tex),
               "assets/block/providence/providence_block_%d.png", level);
      BlockDef def = {0};
      def.name = name;
      for (int f = 0; f < 6; f++)
        def.tex[f] = tex;
      def.solid = true;
      def.hardness = 3.0f;
      BlockDef copy = {0};
      memcpy(&copy, &def, sizeof(copy));
      CopyDefStrings(&copy, def);
      arrpush(collected, copy);
    }
  }

  int total = (int)arrlen(collected);
  if (total > 0)
    qsort(collected, (size_t)total, sizeof(BlockDef), BlockDefNameCmp);
  for (int i = 0; i < total; i++)
    Block_Register(collected[i]);
  for (int i = 0; i < total; i++) {
    free((void *)collected[i].name);
    free((void *)collected[i].drop);
    free((void *)collected[i].dropItem);
    free((void *)collected[i].machine);
    free((void *)collected[i].slotTex);
    free((void *)collected[i].armTex);
    free((void *)collected[i].overlayTex);
    for (int f = 0; f < 6; f++)
      free((void *)collected[i].tex[f]);
  }
  arrfree(collected);
  if (root)
    Json_Free(root);
}

void Block_FlushPendingAtlas(void) {
  if (!hasPendingAtlas)
    return;
  if (atlasTexture.id != 0)
    UnloadTexture(atlasTexture);
  atlasTexture = LoadTextureFromImage(pendingAtlasImage);
  UnloadImage(pendingAtlasImage);
  pendingAtlasImage = (Image){0};
  hasPendingAtlas = false;
}

void Block_UnloadRegistry(void) {
  if (hasPendingAtlas) {
    UnloadImage(pendingAtlasImage);
    pendingAtlasImage = (Image){0};
    hasPendingAtlas = false;
  }
  if (atlasTexture.id != 0)
    UnloadTexture(atlasTexture);
  atlasTexture.id = 0;
}

void MachineOnBroken(struct World *w, int x, int y, int z, BlockId id,
                     BlockId newId, struct BlockState *st) {
  (void)id;
  (void)newId;
  if (st == NULL)
    return;
  Vector3 pos = (Vector3){(float)x + 0.5f, (float)y + 0.5f, (float)z + 0.5f};
  for (int s = 0; s < st->slotCount; s++) {
    ItemId sid = st->slots[s].id;
    U128 scount = st->slots[s].count;
    if (sid == 0 || scount == 0)
      continue;
    World_SpawnDrop(w, pos, sid, U128_ToInt(scount));
  }
}

bool Block_Interact(struct World *world, int x, int y, int z,
                    struct GameState *game) {
  BlockId id = (BlockId)World_GetBlock(world, x, y, z);
  BlockType *bt = Block_GetType(id);
  if (bt == NULL)
    return false;
  if (bt->onInteract != NULL) {
    bool r = bt->onInteract(world, x, y, z, game);
    if (r)
      EnableCursor();
    return r;
  }
  int cx, cy, cz;
  if (World_ResolveBlockController(world, x, y, z, &cx, &cy, &cz)) {
    BlockType *ct = Block_GetType((BlockId)World_GetBlock(world, cx, cy, cz));
    if (ct != NULL && ct->onInteract != NULL) {
      bool r = ct->onInteract(world, cx, cy, cz, game);
      if (r)
        EnableCursor();
      return r;
    }
  }
  return false;
}

int BlockFacing_Normalize(int facing) { return facing & 3; }

BlockFacing BlockFacing_FromForward(Vector3 forward) {
  if (fabsf(forward.x) > fabsf(forward.z))
    return forward.x > 0.0f ? BLOCK_FACING_POS_X : BLOCK_FACING_NEG_X;
  return forward.z > 0.0f ? BLOCK_FACING_POS_Z : BLOCK_FACING_NEG_Z;
}

BlockDir BlockDir_FromNormal(Vector3 normal) {
  float ax = fabsf(normal.x), ay = fabsf(normal.y), az = fabsf(normal.z);
  if (ax >= ay && ax >= az)
    return normal.x >= 0.0f ? BLOCK_DIR_POS_X : BLOCK_DIR_NEG_X;
  if (ay >= az)
    return normal.y >= 0.0f ? BLOCK_DIR_POS_Y : BLOCK_DIR_NEG_Y;
  return normal.z >= 0.0f ? BLOCK_DIR_POS_Z : BLOCK_DIR_NEG_Z;
}

void BlockFacing_ToXZ(BlockFacing facing, int *dx, int *dz) {
  static const int dxs[4] = {-1, 0, 1, 0};
  static const int dzs[4] = {0, -1, 0, 1};
  int f = BlockFacing_Normalize((int)facing);
  if (dx)
    *dx = dxs[f];
  if (dz)
    *dz = dzs[f];
}

BlockFacing BlockFacing_Opposite(BlockFacing facing) {
  static const BlockFacing opp[4] = {BLOCK_FACING_POS_X, BLOCK_FACING_POS_Z,
                                     BLOCK_FACING_NEG_X, BLOCK_FACING_NEG_Z};
  return opp[BlockFacing_Normalize((int)facing)];
}

BlockFacing BlockFacing_RotateY(BlockFacing facing, int steps) {
  static const int order[4] = {0, 3, 2, 1};
  int f = BlockFacing_Normalize((int)facing);
  int idx = 0;
  for (int i = 0; i < 4; i++)
    if (order[i] == f) {
      idx = i;
      break;
    }
  int nidx = (idx + steps) % 4;
  if (nidx < 0)
    nidx += 4;
  return (BlockFacing)order[nidx];
}

int BlockFacing_TextureFace(BlockFacing facing, int geomFace) {
  static const int faceRot[4][4] = {
      {2, 3, 4, 5}, {4, 5, 3, 2}, {3, 2, 5, 4}, {5, 4, 2, 3}};
  if (geomFace < 2 || geomFace > 5)
    return geomFace;
  return faceRot[BlockFacing_Normalize((int)facing)][geomFace - 2];
}

int BlockDir_IsHorizontal(BlockDir dir) { return dir >= BLOCK_DIR_NEG_X; }

BlockDir BlockDir_RotateY(BlockDir dir, int steps) {
  if (dir == BLOCK_DIR_NEG_Y || dir == BLOCK_DIR_POS_Y)
    return dir;
  static const BlockDir order[4] = {BLOCK_DIR_NEG_X, BLOCK_DIR_NEG_Z,
                                    BLOCK_DIR_POS_X, BLOCK_DIR_POS_Z};
  int idx = 0;
  for (int i = 0; i < 4; i++)
    if (order[i] == dir) {
      idx = i;
      break;
    }
  int n = (idx + steps) % 4;
  if (n < 0)
    n += 4;
  return order[n];
}

static int BlockDirFacingRotation(BlockFacing facing) {
  static const BlockDir frontOrder[4] = {BLOCK_DIR_NEG_X, BLOCK_DIR_NEG_Z,
                                         BLOCK_DIR_POS_X, BLOCK_DIR_POS_Z};
  BlockFacing f = (BlockFacing)BlockFacing_Normalize((int)facing);
  BlockDir frontWorld = BLOCK_DIR_NEG_Z;
  if (f == BLOCK_FACING_NEG_X)
    frontWorld = BLOCK_DIR_NEG_X;
  else if (f == BLOCK_FACING_NEG_Z)
    frontWorld = BLOCK_DIR_NEG_Z;
  else if (f == BLOCK_FACING_POS_X)
    frontWorld = BLOCK_DIR_POS_X;
  else if (f == BLOCK_FACING_POS_Z)
    frontWorld = BLOCK_DIR_POS_Z;
  int from = 1, to = 1;
  for (int i = 0; i < 4; i++) {
    if (frontOrder[i] == BLOCK_DIR_NEG_Z)
      from = i;
    if (frontOrder[i] == frontWorld)
      to = i;
  }
  return to - from;
}

BlockDir BlockDir_LocalToWorld(BlockDir local, BlockFacing facing) {
  if (local == BLOCK_DIR_NEG_Y || local == BLOCK_DIR_POS_Y)
    return local;
  return BlockDir_RotateY(local, BlockDirFacingRotation(facing));
}

BlockDir BlockDir_WorldToLocal(BlockDir world, BlockFacing facing) {
  if (world == BLOCK_DIR_NEG_Y || world == BLOCK_DIR_POS_Y)
    return world;
  return BlockDir_RotateY(world, -BlockDirFacingRotation(facing));
}

void BlockDir_ToOffset(BlockDir dir, int *dx, int *dy, int *dz) {
  int ox = 0, oy = 0, oz = 0;
  switch (dir) {
  case BLOCK_DIR_NEG_Y:
    oy = -1;
    break;
  case BLOCK_DIR_POS_Y:
    oy = 1;
    break;
  case BLOCK_DIR_NEG_X:
    ox = -1;
    break;
  case BLOCK_DIR_POS_X:
    ox = 1;
    break;
  case BLOCK_DIR_NEG_Z:
    oz = -1;
    break;
  case BLOCK_DIR_POS_Z:
    oz = 1;
    break;
  default:
    break;
  }
  if (dx)
    *dx = ox;
  if (dy)
    *dy = oy;
  if (dz)
    *dz = oz;
}

static void BlockManifestModule(void) {
  Block_LoadCoreData("core/blocks_data.json");
}

REGISTER_MODULE(MODULE_PRIO_BLOCK_MANIFEST, BlockManifestModule);

static void BlockRegistryModule(void) { Block_InitRegistry(); }

REGISTER_MODULE(MODULE_PRIO_BLOCK_REGISTRY, BlockRegistryModule);
