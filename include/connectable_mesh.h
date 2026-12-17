#pragma once
#include "block.h"
#include "world.h"
#include "deps/raylib.h"

void Connectable_PushMesh(Vector3 *vertices, Vector3 *normals, float *texcoords,
                          unsigned char *colors, int *vertCount,
                          const Chunk *nb[3][3], int x, int iy, int z,
                          BlockId blockId, float fx, float fy, float fz,
                          int tint, const uint16_t *faceModeSnap);
