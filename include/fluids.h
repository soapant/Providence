#pragma once
#include "deps/raylib.h"
#include <stdint.h>
#include "u128.h"
#include <stdbool.h>
#include <stddef.h>

typedef uint16_t FluidId;

typedef struct {
  FluidId id;
  U128 amount;
} FluidStack;

typedef struct {
  const char *name;
  const char *displayName;
  const char *texture;
  const char *tooltip;
  uint8_t scienceTier;
  uint32_t fuelValue;
} FluidDef;

typedef struct {
  const char *name;
  const char *displayName;
  const char *tooltip;
  Texture2D texture;
  const char *texturePath;
  bool hasTexture;
  bool texturePending;
  Color color;
  uint8_t scienceTier;
  uint32_t fuelValue;
} Fluid;

enum { FLUID_NONE = 0, FLUID_COUNT };

void Fluid_InitRegistry(void);
FluidId Fluid_Register(FluidDef def);
Fluid *Fluid_Get(FluidId id);
Color Fluid_Color(FluidId id);
FluidId Fluid_FromName(const char *name);
FluidId Fluid_Count(void);
Texture2D Fluid_Texture(FluidId id);
void Fluid_LoadCoreData(const char *fluidPath, const char *materialPath);
void Fluid_UnloadRegistry(void);

static inline bool FluidStack_IsEmpty(const FluidStack *s) {
  return s == NULL || s->id == FLUID_NONE || s->amount == 0;
}
