#pragma once
#include "machines.h"

typedef void (*MachineTierSetupFn)(MachineDef *m, VoltageTier tier, void *ud);

typedef struct MachineTierDef {
  const char *baseName;
  const char *idBase;
  const char *overlayTex;
  const char *iconTex;
  const VoltageTier *tiers;
  int tierCount;
  MachineDef machine;
  MachineTierSetupFn setup;
  void *ud;
} MachineTierDef;

int MachineTiers_Register(const MachineTierDef *def);
