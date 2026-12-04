#include "block.h"
#include "world.h"
#include "game.h"
#include "gui.h"
#include "recipes.h"
#include "json.h"
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <math.h>

#define TILES_PER_ROW (ATLAS_SIZE / TEXTURE_SIZE)

static BlockType registry[MAX_BLOCK_TYPES];
static BlockDef defs[MAX_BLOCK_TYPES];
static Texture2D atlasTexture;
static BlockId blockCount = 0;
static bool builtinsReady = false;

static char *StrDupOrNull(const char *s) { return s ? strdup(s) : NULL; }

static void CopyDefStrings(BlockDef *dst, BlockDef src) {
  dst->name = StrDupOrNull(src.name);
  dst->drop = StrDupOrNull(src.drop);
  dst->machine = StrDupOrNull(src.machine);
  for (int f = 0; f < 6; f++)
    dst->tex[f] = StrDupOrNull(src.tex[f]);
}

static void EnsureBuiltins(void) {
  if (builtinsReady)
    return;
  builtinsReady = true;
  static const BlockDef builtins[] = {
      {.name="Air", .tex=BLOCK_TEX_ALL(NULL), .solid=false, .transparent=true, .hardness=0.0f},
  };
  int n = (int)(sizeof(builtins) / sizeof(builtins[0]));
  for (int i = 0; i < n && blockCount < MAX_BLOCK_TYPES; i++) {
    BlockDef d = builtins[i];
    BlockDef c = {0};
    memcpy(&c, &d, sizeof(c));
    CopyDefStrings(&c, d);
    defs[blockCount++] = c;
  }
}

BlockId Block_Register(BlockDef def) {
  EnsureBuiltins();
  if (def.name == NULL)
    return BLOCK_AIR;
  if (def.hardness == 0.0f)
    def.hardness = 2.0f;
  for (BlockId i = 0; i < blockCount; i++) {
    if (defs[i].name && strcmp(defs[i].name, def.name) == 0) {
      BlockDef *d = &defs[i];
      if (def.tex[0])
        for (int f = 0; f < 6; f++) {
          if (d->tex[f])
            free((void*)d->tex[f]);
          d->tex[f] = StrDupOrNull(def.tex[f]);
        }
      d->solid = def.solid;
      d->transparent = def.transparent;
      d->hardness = def.hardness;
      d->light = def.light;
      if (def.drop) {
        if (d->drop)
          free((void*)d->drop);
        d->drop = StrDupOrNull(def.drop);
      }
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
      if (def.machine) {
        if (d->machine)
          free((void*)d->machine);
        d->machine = StrDupOrNull(def.machine);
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
        d->fluidPortCount = def.fluidPortCount > 4 ? 4 : def.fluidPortCount;
        for (int fp=0; fp<d->fluidPortCount; fp++) d->fluidPorts[fp] = def.fluidPorts[fp];
      }
      if (def.energyPortCount > 0) {
        d->energyPortCount = def.energyPortCount > 4 ? 4 : def.energyPortCount;
        for (int ep=0; ep<d->energyPortCount; ep++) d->energyPorts[ep] = def.energyPorts[ep];
      }
      return i;
    }
  }
  if (blockCount >= MAX_BLOCK_TYPES)
    return BLOCK_AIR;
  BlockDef c = {0};
  memcpy(&c, &def, sizeof(c));
  CopyDefStrings(&c, def);
  defs[blockCount] = c;
  return blockCount++;
}

static int FindTile(const char **paths, int *npaths, const char *p) {
  for (int i = 0; i < *npaths; i++) {
    if (strcmp(paths[i], p) == 0)
      return i;
  }
  paths[*npaths] = p;
  return (*npaths)++;
}

void Block_InitRegistry(void) {
  EnsureBuiltins();
  memset(registry, 0, sizeof(registry));

  const char *paths[MAX_BLOCK_TYPES * 6];
  int npaths = 0;
  uint16_t tileIndex[MAX_BLOCK_TYPES][6];
  for (BlockId b = 0; b < blockCount; b++) {
    for (int f = 0; f < 6; f++) {
      const char *p = defs[b].tex[f];
      if (p == NULL)
        p = defs[b].tex[0];
      if (p == NULL) {
        tileIndex[b][f] = 0;
        continue;
      }
      tileIndex[b][f] = (uint16_t)FindTile(paths, &npaths, p);
    }
  }

  Image atlasImage = GenImageColor(ATLAS_SIZE, ATLAS_SIZE, (Color){0, 0, 0, 0});
  for (int i = 0; i < npaths; i++) {
    Image tile = LoadImage(paths[i]);
    ImageDrawImage(&atlasImage, tile, (i % TILES_PER_ROW) * TEXTURE_SIZE,
                   (i / TILES_PER_ROW) * TEXTURE_SIZE, WHITE);
    UnloadImage(tile);
  }
  if (atlasTexture.id != 0)
    UnloadTexture(atlasTexture);
  atlasTexture = LoadTextureFromImage(atlasImage);
  UnloadImage(atlasImage);

  for (BlockId b = 0; b < blockCount; b++) {
    BlockDef *d = &defs[b];
    registry[b].name = d->name;
    for (int f = 0; f < 6; f++)
      registry[b].tiles[f] = tileIndex[b][f];
    registry[b].solid = d->solid;
    registry[b].transparent = d->transparent;
    registry[b].hardness = d->hardness;
    registry[b].drop = BLOCK_AIR;
    registry[b].light = d->light;
    registry[b].tick = d->tick;
    registry[b].tickDef = d->tickDef;
    registry[b].tickDefData = d->tickDefData;
    registry[b].tickInterval = d->tickInterval;
    registry[b].tickOnPlace = d->tickOnPlace;
    registry[b].randomTick = d->randomTick;
    registry[b].onNeighborChanged = d->onNeighborChanged;
    registry[b].tickOnNeighborChange = d->tickOnNeighborChange;
    registry[b].onInteract = d->onInteract;
    registry[b].machine = d->machine;
    registry[b].onPlaced = d->onPlaced;
    registry[b].onBroken = d->onBroken;
    registry[b].onRemoved = d->onRemoved;
    registry[b].onSave = d->onSave;
    registry[b].onLoad = d->onLoad;
    registry[b].schemaVersion = d->schemaVersion;
    registry[b].fluidPortCount = d->fluidPortCount;
    for (int fp=0; fp<4; fp++) registry[b].fluidPorts[fp] = d->fluidPorts[fp];
    registry[b].energyPortCount = d->energyPortCount;
    for (int ep=0; ep<4; ep++) registry[b].energyPorts[ep] = d->energyPorts[ep];
  }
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

BlockType *Block_GetType(BlockId id) {
  if (id >= blockCount)
    return &registry[0];
  return &registry[id];
}

BlockId Block_FromName(const char *name) {
  if (!name)
    return BLOCK_AIR;
  for (BlockId i = 0; i < blockCount; i++)
    if (registry[i].name && strcmp(registry[i].name, name) == 0)
      return i;
  for (BlockId i = 0; i < blockCount;
         i++) if (defs[i].name && strcmp(defs[i].name, name) == 0) return i;
  return BLOCK_AIR;
}

FaceUV Block_GetFaceUV(BlockId id, int face) {
  if (id >= blockCount)
    id = 0;
  int tile = registry[id].tiles[face];
  int col = tile % TILES_PER_ROW;
  int row = tile / TILES_PER_ROW;
  float size = (float)TEXTURE_SIZE / (float)ATLAS_SIZE;
  return (FaceUV){col * size, row * size, (col + 1) * size, (row + 1) * size};
}

bool Block_IsSolid(BlockId id) { return id < blockCount && registry[id].solid; }

bool Block_IsTransparent(BlockId id) {
  return id >= blockCount || registry[id].transparent;
}

uint8_t Block_GetLight(BlockId id) {
  return id < blockCount ? registry[id].light : 0;
}

BlockId Block_Count(void) { return blockCount; }

Texture2D Block_GetAtlasTexture(void) { return atlasTexture; }

void Block_LoadManifest(const char *path) {
  Json *root = Json_ParseFile(path);
  if (!root) {
    fprintf(stderr, "WARN: could not load block manifest: %s\n", path);
    return;
  }
  const Json *arr =
      Json_Type(root) == JSON_ARRAY ? root : Json_Get(root, "blocks");
  if (arr && Json_Type(arr) == JSON_ARRAY) {
    int n = Json_Len(arr);
    for (int i = 0; i < n; i++) {
      const Json *j = Json_At(arr, i);
      if (!j || Json_Type(j) != JSON_OBJECT)
        continue;
      const char *name = Json_Str(Json_Get(j, "name"));
      if (!name || !name[0])
        continue;
      BlockId existing = Block_FromName(name);
      BlockDef def = {0};
      if (existing != BLOCK_AIR || strcmp(name, "Air") == 0) {
        def = defs[existing];
        def.name = name;
      } else {
        def.name = name;
        def.solid = true;
        def.transparent = false;
        def.hardness = 2.0f;
      }
      if (Json_Get(j, "solid"))
        def.solid = Json_Bool(Json_Get(j, "solid"), def.solid);
      if (Json_Get(j, "transparent"))
        def.transparent =
            Json_Bool(Json_Get(j, "transparent"), def.transparent);
      if (Json_Get(j, "hardness"))
        def.hardness = (float)Json_Num(Json_Get(j, "hardness"), def.hardness);
      if (Json_Get(j, "drop"))
        def.drop = Json_Str(Json_Get(j, "drop"));
      if (Json_Get(j, "light"))
        def.light = (uint8_t)Json_Num(Json_Get(j, "light"), def.light);
      const char *tex = Json_Str(Json_Get(j, "tex"));
      const char *top = Json_Str(Json_Get(j, "texTop"));
      const char *bottom = Json_Str(Json_Get(j, "texBottom"));
      const char *side = Json_Str(Json_Get(j, "texSide"));
      const char *front = Json_Str(Json_Get(j, "texFront"));
      if (tex || top || bottom || side || front) {
        if (!top) top = tex;
        if (!bottom) bottom = top ? top : tex;
        if (!side) side = tex;
        if (!front) front = side;
        def.tex[0] = bottom;
        def.tex[1] = top;
        def.tex[2] = side;
        def.tex[3] = front;
        def.tex[4] = side;
        def.tex[5] = side;
      }
      Block_Register(def);
    }
  }
  Json_Free(root);
}

void Block_UnloadRegistry(void) {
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
    int scount = st->slots[s].count;
    if (sid == 0 || scount <= 0)
      continue;
    World_SpawnDrop(w, pos, sid, scount);
  }
}

bool Block_Interact(struct World *world, int x, int y, int z,
                    struct GameState *game) {
  BlockId id = (BlockId)World_GetBlock(world, x, y, z);
  BlockType *bt = Block_GetType(id);
  if (bt->onInteract == NULL)
    return false;
  bool r = bt->onInteract(world, x, y, z, game);
  EnableCursor();
  return r;
}

int BlockFacing_Normalize(int facing) { return facing & 3; }

BlockFacing BlockFacing_FromForward(Vector3 forward) {
  if (fabsf(forward.x) > fabsf(forward.z))
    return forward.x > 0.0f ? BLOCK_FACING_POS_X : BLOCK_FACING_NEG_X;
  return forward.z > 0.0f ? BLOCK_FACING_POS_Z : BLOCK_FACING_NEG_Z;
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
  static const int order[4] = {0, 3, 2, 1}; /* NEG_X, POS_Z, POS_X, NEG_Z */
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
  if (dir == BLOCK_DIR_NEG_Y || dir == BLOCK_DIR_POS_Y) return dir;
  /* order around Y: NEG_X, POS_Z, POS_X, NEG_Z (same as BlockFacing) */
  static const BlockDir order[4] = {BLOCK_DIR_NEG_X, BLOCK_DIR_POS_Z, BLOCK_DIR_POS_X, BLOCK_DIR_NEG_Z};
  int idx = 0;
  for (int i = 0; i < 4; i++) if (order[i] == dir) { idx = i; break; }
  int n = (idx + steps) % 4;
  if (n < 0) n += 4;
  return order[n];
}

BlockDir BlockDir_LocalToWorld(BlockDir local, BlockFacing facing) {
  if (local == BLOCK_DIR_NEG_Y || local == BLOCK_DIR_POS_Y) return local;
  /* facing is the block's front direction in world space (texture face mapping uses same basis).
     local NEG_Z is treated as "front" to match texture/front conventions. */
  int steps = 0;
  switch (BlockFacing_Normalize((int)facing)) {
    case BLOCK_FACING_NEG_X: steps = 0; break; /* front local NEG_Z maps to world NEG_X? need consistent basis */
    case BLOCK_FACING_POS_Z: steps = 1; break;
    case BLOCK_FACING_POS_X: steps = 2; break;
    case BLOCK_FACING_NEG_Z: steps = 3; break;
    default: steps = 0; break;
  }
  /* We define local frame: front=NEG_Z, right=POS_X, back=POS_Z, left=NEG_X at facing NEG_Z? */
  /* Easier: derive rotation by mapping local front (NEG_Z) to facing direction. */
  static const BlockDir frontOrder[4] = {BLOCK_DIR_NEG_X, BLOCK_DIR_NEG_Z, BLOCK_DIR_POS_X, BLOCK_DIR_POS_Z};
  /* find which rotation maps NEG_Z (local front) to actual facing direction */
  BlockFacing f = (BlockFacing)BlockFacing_Normalize((int)facing);
  BlockDir frontWorld = BLOCK_DIR_NEG_Z;
  if (f == BLOCK_FACING_NEG_X) frontWorld = BLOCK_DIR_NEG_X;
  else if (f == BLOCK_FACING_NEG_Z) frontWorld = BLOCK_DIR_NEG_Z;
  else if (f == BLOCK_FACING_POS_X) frontWorld = BLOCK_DIR_POS_X;
  else if (f == BLOCK_FACING_POS_Z) frontWorld = BLOCK_DIR_POS_Z;
  /* steps from NEG_Z to frontWorld in order NEG_X,NEG_Z,POS_X,POS_Z */
  int from = 1, to = 1;
  for (int i=0;i<4;i++){ if(frontOrder[i]==BLOCK_DIR_NEG_Z) from=i; if(frontOrder[i]==frontWorld) to=i; }
  int rot = to - from;
  return BlockDir_RotateY(local, rot);
}

BlockDir BlockDir_WorldToLocal(BlockDir world, BlockFacing facing) {
  if (world == BLOCK_DIR_NEG_Y || world == BLOCK_DIR_POS_Y) return world;
  /* inverse of LocalToWorld */
  static const BlockDir frontOrder[4] = {BLOCK_DIR_NEG_X, BLOCK_DIR_NEG_Z, BLOCK_DIR_POS_X, BLOCK_DIR_POS_Z};
  BlockFacing f = (BlockFacing)BlockFacing_Normalize((int)facing);
  BlockDir frontWorld = BLOCK_DIR_NEG_Z;
  if (f == BLOCK_FACING_NEG_X) frontWorld = BLOCK_DIR_NEG_X;
  else if (f == BLOCK_FACING_NEG_Z) frontWorld = BLOCK_DIR_NEG_Z;
  else if (f == BLOCK_FACING_POS_X) frontWorld = BLOCK_DIR_POS_X;
  else if (f == BLOCK_FACING_POS_Z) frontWorld = BLOCK_DIR_POS_Z;
  int from = 1, to = 1;
  for (int i=0;i<4;i++){ if(frontOrder[i]==BLOCK_DIR_NEG_Z) from=i; if(frontOrder[i]==frontWorld) to=i; }
  int rot = to - from;
  return BlockDir_RotateY(world, -rot);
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
