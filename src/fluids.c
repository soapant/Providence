#include "fluids.h"
#include <string.h>
#include <strings.h>

static Fluid registry[MAX_FLUID_TYPES];
static FluidDef pendingDefs[MAX_FLUID_TYPES];
static FluidId pendingIds[MAX_FLUID_TYPES];
static int pendingCount = 0;
static FluidId fluidCount = FLUID_COUNT;

static void Fluid_UnloadTextures(void) {
    for (FluidId i = 0; i < fluidCount; i++) {
        if (registry[i].hasTexture) { UnloadTexture(registry[i].texture); registry[i].hasTexture = false; }
    }
}

void Fluid_UnloadRegistry(void) { Fluid_UnloadTextures(); }

void Fluid_InitRegistry(void) {
    Fluid_UnloadTextures();
    memset(registry, 0, sizeof(registry));
    registry[FLUID_NONE].name = "none";
    fluidCount = FLUID_COUNT;
    for (int i = 0; i < pendingCount; i++) {
        FluidId id = pendingIds[i];
        if (id >= MAX_FLUID_TYPES) continue;
        registry[id].name = pendingDefs[i].name;
        if (pendingDefs[i].texture != NULL) {
            registry[id].texture = LoadTexture(pendingDefs[i].texture);
            registry[id].hasTexture = registry[id].texture.id != 0;
        }
        if (id + 1 > fluidCount) fluidCount = id + 1;
    }
}

FluidId Fluid_Register(FluidDef def) {
    if (def.name == NULL) return FLUID_NONE;
    FluidId id = Fluid_FromName(def.name);
    if (id != FLUID_NONE) return id;
    for (int i = 0; i < pendingCount; i++) if (pendingIds[i] == 0 || (pendingDefs[i].name && strcasecmp(pendingDefs[i].name, def.name) == 0)) { pendingDefs[i]=def; pendingIds[i]=i; return i; }
    id = fluidCount;
    if (id >= MAX_FLUID_TYPES) return FLUID_NONE;
    if (pendingCount < MAX_FLUID_TYPES) { pendingIds[pendingCount]=id; pendingDefs[pendingCount]=def; pendingCount++; }
    registry[id].name = def.name;
    fluidCount = id + 1;
    return id;
}

Fluid *Fluid_Get(FluidId id) {
    if (id >= MAX_FLUID_TYPES) return &registry[FLUID_NONE];
    if (registry[id].name == NULL) return &registry[FLUID_NONE];
    return &registry[id];
}

FluidId Fluid_FromName(const char *name) {
    if (name == NULL) return FLUID_NONE;
    for (FluidId i = 1; i < fluidCount; i++) {
        if (registry[i].name != NULL && strcasecmp(registry[i].name, name) == 0) return i;
    }
    return FLUID_NONE;
}

FluidId Fluid_Count(void) { return fluidCount; }
