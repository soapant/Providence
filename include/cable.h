#pragma once
#include "block.h"
#include "energy_tier.h"
#include "world.h"
#include <stdbool.h>

#define MAX_CABLES 4096

typedef struct {
  const char *name;
  const char *endTex;
  const char *sideTex;
  const char *drop;
  float hardness;
  const char *slotTex;
  uint16_t amps;
  VoltageTier maxTier;
  uint32_t euLossPerBlock;
} CableDef;

typedef struct {
  uint16_t amps;
  float thickness;
} CableRating;

int Cable_RatingCount(void);
const CableRating *Cable_GetRating(int index);
float Cable_ThicknessForAmps(uint16_t amps);

bool Cable_Register(CableDef def);
bool Cable_RegisterMaterials(const char *csvPath);
const CableDef *Cable_Find(const char *name);
int Cable_Count(void);
const CableDef *Cable_Get(int index);

void Connectable_PushMesh(Vector3 *vertices, Vector3 *normals, float *texcoords,
                    unsigned char *colors, int *vertCount,
                    const Chunk *nb[3][3], int x, int iy, int z,
                    BlockId blockId, float fx, float fy, float fz, int tint);

void Cable_PushMesh(Vector3 *vertices, Vector3 *normals, float *texcoords,
                    unsigned char *colors, int *vertCount,
                    const Chunk *nb[3][3], int x, int iy, int z,
                    BlockId blockId, float fx, float fy, float fz, int tint);

#if defined(__GNUC__)
#define CABLE_CTOR __attribute__((constructor))
#else
#define CABLE_CTOR
#endif

#define CABLE_UNWRAP(...) __VA_ARGS__
#define REGISTER_CABLE(NAME, CABLE_DEF)                                        \
  static CableDef NAME##_def;                                                  \
  static void NAME##_register(void) {                                          \
    NAME##_def = (CableDef){CABLE_UNWRAP CABLE_DEF};                           \
    Cable_Register(NAME##_def);                                                \
  }                                                                            \
  CABLE_CTOR static void NAME##_ctor(void) { NAME##_register(); }
