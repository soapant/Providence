#include "connectable_mesh.h"
#include "capability.h"
#include "world_internal.h"
#include "recipes.h"
#include "machines.h"

bool Block_ConnectsTo(BlockId selfId, BlockId nid) {
  if (nid == BLOCK_AIR)
    return false;
  BlockType *bt = Block_GetType(nid);
  if (!bt)
    return false;
  uint32_t selfMask = Block_GetConnectKindMask(selfId);
  if (selfMask == 0)
    selfMask = (1u << CAP_COUNT) - 1u;
  BlockType *selfBt = Block_GetType(selfId);
  bool selfIs = selfBt != NULL && Block_HasTag(selfBt, "integrated_storage");
  bool nbIs = Block_HasTag(bt, "integrated_storage");
  bool selfIsCable = selfIs && selfBt->shape == BLOCK_SHAPE_CONNECTABLE;
  bool nbIsCable = nbIs && bt->shape == BLOCK_SHAPE_CONNECTABLE;
  if (selfIsCable || nbIsCable)
    return selfIs && nbIs && ((selfMask & Block_GetConnectKindMask(nid)) != 0);
  if ((selfMask & Block_GetConnectKindMask(nid)) != 0)
    return true;
  const MachineDef *m = Block_GetMachineDef(nid);
  if ((selfMask & CONNECT_KIND_MASK(CAP_ENERGY)) != 0) {
    if (m != NULL && m->energyStorageCount > 0)
      return true;
    if (bt->energyPortCount > 0)
      return true;
  }
  if ((selfMask & CONNECT_KIND_MASK(CAP_FLUID)) != 0) {
    if (m != NULL && m->fluidTankCount > 0)
      return true;
    if (bt->fluidPortCount > 0)
      return true;
  }
  if ((selfMask & CONNECT_KIND_MASK(CAP_ITEM)) != 0) {
    if (m != NULL && m->slotCount > 0)
      return true;
  }
  return false;
}

static void PushConnectableBox(Vector3 *vertices, Vector3 *normals,
                               float *texcoords, unsigned char *colors,
                               int *vertCount, float x0, float y0, float z0,
                               float x1, float y1, float z1, const bool draw[6],
                               const FaceUV fuv[6], Color tint) {
  static const float shade[6] = {0.5f, 1.0f, 0.72f, 0.72f, 0.88f, 0.88f};
  if (draw[BLOCK_DIR_POS_Y])
    PushFaceTinted(vertices, normals, texcoords, colors, vertCount,
                   (Vector3){x0, y1, z1}, (Vector3){x1, y1, z1},
                   (Vector3){x1, y1, z0}, (Vector3){x0, y1, z0},
                   (Vector3){0, 1, 0}, fuv[BLOCK_DIR_POS_Y], 3, 3, 3, 3,
                   shade[BLOCK_DIR_POS_Y], tint.r, tint.g, tint.b);
  if (draw[BLOCK_DIR_NEG_Y])
    PushFaceTinted(vertices, normals, texcoords, colors, vertCount,
                   (Vector3){x0, y0, z0}, (Vector3){x1, y0, z0},
                   (Vector3){x1, y0, z1}, (Vector3){x0, y0, z1},
                   (Vector3){0, -1, 0}, fuv[BLOCK_DIR_NEG_Y], 3, 3, 3, 3,
                   shade[BLOCK_DIR_NEG_Y], tint.r, tint.g, tint.b);
  if (draw[BLOCK_DIR_NEG_X])
    PushFaceTinted(vertices, normals, texcoords, colors, vertCount,
                   (Vector3){x0, y0, z0}, (Vector3){x0, y0, z1},
                   (Vector3){x0, y1, z1}, (Vector3){x0, y1, z0},
                   (Vector3){-1, 0, 0}, fuv[BLOCK_DIR_NEG_X], 3, 3, 3, 3,
                   shade[BLOCK_DIR_NEG_X], tint.r, tint.g, tint.b);
  if (draw[BLOCK_DIR_POS_X])
    PushFaceTinted(vertices, normals, texcoords, colors, vertCount,
                   (Vector3){x1, y0, z1}, (Vector3){x1, y0, z0},
                   (Vector3){x1, y1, z0}, (Vector3){x1, y1, z1},
                   (Vector3){1, 0, 0}, fuv[BLOCK_DIR_POS_X], 3, 3, 3, 3,
                   shade[BLOCK_DIR_POS_X], tint.r, tint.g, tint.b);
  if (draw[BLOCK_DIR_POS_Z])
    PushFaceTinted(vertices, normals, texcoords, colors, vertCount,
                   (Vector3){x0, y0, z1}, (Vector3){x1, y0, z1},
                   (Vector3){x1, y1, z1}, (Vector3){x0, y1, z1},
                   (Vector3){0, 0, 1}, fuv[BLOCK_DIR_POS_Z], 3, 3, 3, 3,
                   shade[BLOCK_DIR_POS_Z], tint.r, tint.g, tint.b);
  if (draw[BLOCK_DIR_NEG_Z])
    PushFaceTinted(vertices, normals, texcoords, colors, vertCount,
                   (Vector3){x1, y0, z0}, (Vector3){x0, y0, z0},
                   (Vector3){x0, y1, z0}, (Vector3){x1, y1, z0},
                   (Vector3){0, 0, -1}, fuv[BLOCK_DIR_NEG_Z], 3, 3, 3, 3,
                   shade[BLOCK_DIR_NEG_Z], tint.r, tint.g, tint.b);
}

void Connectable_PushMesh(Vector3 *vertices, Vector3 *normals, float *texcoords,
                          unsigned char *colors, int *vertCount,
                          const Chunk *nb[3][3], int x, int iy, int z,
                          BlockId blockId, float fx, float fy, float fz,
                          int tint, const uint16_t *faceModeSnap) {
  static const int ddx[6] = {0, 0, -1, 1, 0, 0};
  static const int ddy[6] = {-1, 1, 0, 0, 0, 0};
  static const int ddz[6] = {0, 0, 0, 0, -1, 1};
  static const int opposite[6] = {1, 0, 3, 2, 5, 4};
  float typeThickness = Block_GetConnectThickness(blockId);
  float thickness = typeThickness > 0.0f ? typeThickness : 6.0f / 16.0f;
  const float lo = (1.0f - thickness) / 2.0f;
  const float hi = 1.0f - lo;
  bool connects[6];
  for (int d = 0; d < 6; d++)
    connects[d] = Block_ConnectsTo(
        blockId, BlockAtRel(nb, x + ddx[d], iy + ddy[d], z + ddz[d]));

  FaceUV endUV = Block_GetFaceUV(blockId, 1);
  FaceUV sideUV = Block_GetFaceUV(blockId, 2);
  if (typeThickness > 0.0f) {
    float inset = (1.0f - thickness) / 2.0f;
    float span = sideUV.v1 - sideUV.v0;
    sideUV.v0 += inset * span;
    sideUV.v1 -= inset * span;
  }

  uint16_t faceMode = 0;
  if (faceModeSnap != NULL) {
    faceMode = faceModeSnap[BlockStateIndex(x, iy, z)];
  } else if (nb[1][1] != NULL && nb[1][1]->states != NULL) {
    BlockState *selfState = nb[1][1]->states[BlockStateIndex(x, iy, z)];
    if (selfState != NULL) {
      int out = BlockState_GetInt(selfState, BLOCK_FACE_MODE_KEY, 0);
      int off = BlockState_GetInt(selfState, BLOCK_FACE_OFF_KEY, 0);
      for (int d = 0; d < 6; d++) {
        if ((out >> d) & 1)
          faceMode |= (uint16_t)(1u << (2 * d));
        if ((off >> d) & 1)
          faceMode |= (uint16_t)(2u << (2 * d));
      }
    }
  }
  for (int d = 0; d < 6; d++)
    if ((faceMode >> (2 * d + 1)) & 1)
      connects[d] = false;
  BlockType *bt = Block_GetType(blockId);
  Color inTint = bt->connectInputTint.a > 0 ? bt->connectInputTint
                                            : (Color){255, 255, 255, 255};
  Color outTint = bt->connectOutputTint.a > 0 ? bt->connectOutputTint
                                              : (Color){255, 255, 255, 255};
  Color baseTint = {(unsigned char)tint, (unsigned char)tint,
                    (unsigned char)tint, 255};

  bool anyConnect = false;
  for (int d = 0; d < 6; d++)
    anyConnect = anyConnect || connects[d];
  bool coreDraw[6];
  FaceUV coreUV[6];
  for (int d = 0; d < 6; d++) {
    coreDraw[d] = !connects[d];
    coreUV[d] = (!anyConnect || connects[opposite[d]]) ? endUV : sideUV;
  }
  PushConnectableBox(vertices, normals, texcoords, colors, vertCount, fx + lo,
                     fy + lo, fz + lo, fx + hi, fy + hi, fz + hi, coreDraw,
                     coreUV, baseTint);

  for (int d = 0; d < 6; d++) {
    if (!connects[d])
      continue;
    float x0 = fx + lo, y0 = fy + lo, z0 = fz + lo;
    float x1 = fx + hi, y1 = fy + hi, z1 = fz + hi;
    if (d == BLOCK_DIR_NEG_Y) {
      y0 = fy;
      y1 = fy + lo;
    } else if (d == BLOCK_DIR_POS_Y) {
      y0 = fy + hi;
      y1 = fy + 1.0f;
    } else if (d == BLOCK_DIR_NEG_X) {
      x0 = fx;
      x1 = fx + lo;
    } else if (d == BLOCK_DIR_POS_X) {
      x0 = fx + hi;
      x1 = fx + 1.0f;
    } else if (d == BLOCK_DIR_NEG_Z) {
      z0 = fz;
      z1 = fz + lo;
    } else if (d == BLOCK_DIR_POS_Z) {
      z0 = fz + hi;
      z1 = fz + 1.0f;
    }
    bool draw[6] = {true, true, true, true, true, true};
    draw[d] = false;
    draw[opposite[d]] = false;
    FaceUV armFaceUV =
        Block_HasArmTex(blockId) ? Block_GetArmUV(blockId) : sideUV;
    FaceUV armUV[6];
    for (int a = 0; a < 6; a++)
      armUV[a] = armFaceUV;
    Color faceTint = ((faceMode >> (2 * d)) & 1) ? outTint : inTint;
    if (Block_HasTag(
            Block_GetType(BlockAtRel(nb, x + ddx[d], iy + ddy[d], z + ddz[d])),
            "conduit"))
      faceTint = (Color){255, 255, 255, 255};
    Color armTint = {(unsigned char)(faceTint.r * tint / 255),
                     (unsigned char)(faceTint.g * tint / 255),
                     (unsigned char)(faceTint.b * tint / 255), 255};
    PushConnectableBox(vertices, normals, texcoords, colors, vertCount, x0, y0,
                       z0, x1, y1, z1, draw, armUV, armTint);
  }
}
