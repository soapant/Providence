#pragma once
#include "machines.h"

typedef void (*MachineTierSetupFn)(MachineDef *m, VoltageTier tier, void *ud);

typedef struct MachineTierDef {
  const char *baseName;
  const char *idBase;
  const char *overlayTex;
  const char *casingBlock;
  const char *iconTex;
  const VoltageTier *tiers;
  int tierCount;
  MachineDef machine;
  MachineTierSetupFn setup;
  void *ud;
} MachineTierDef;

bool MachineTiers_Register(const MachineTierDef *def);

typedef struct SimpleMachineDef {
  const char *baseName;
  const char *overlayTex;
  const char *casingBlock;
  const char *recipeId;
  const char *extraRecipeIds[MACHINE_RECIPE_IDS_MAX];
  int extraRecipeIdCount;
  VoltageTier minTier;
  MachineSlot *slots;
  MachineFluidTankDef fluidTanks[BLOCK_FLUID_TANKS_MAX];
  MachineTickFn tickFn;
  MachineDrawFn onDraw;
  MachineGuiDrawFn drawOverride;
  MachineBuildGuiSlotsFn buildGuiSlots;
  MachineBuildGuiSlotsFn buildGuiExtras;
  uint32_t defaultTime;
  bool energyOutput;
  const char *multiblockCasing;
  bool perfectOverclock;
} SimpleMachineDef;

bool Machine_RegisterSimple(const SimpleMachineDef *def);
