#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "fluids.h"
#include "gas_gen.h"

static void InitGas(void) {
  SetTraceLogLevel(LOG_NONE);
  SetConfigFlags(FLAG_WINDOW_HIDDEN);
  InitWindow(1, 1, "t");
  Fluid_InitRegistry();
  Fluid_LoadCoreData("core/fluid_data.json", "core/material_data.json");
  GasGen_LoadData("core/gas_nodes.json");
}

int main(void) {
  InitGas();

  const char *expected[] = {"natural_gas",    "sour_gas", "helium_rich_gas",
                            "carbon_dioxide", "methane",  "steam",
                            "hydrogen",         "oil",
                            "salt_water"};
  const int expectedCount = 9;
  int seen[9] = {0};
  int present = 0, total = 0, rich1 = 0, rich2 = 0, rich4 = 0;
  bool seedDiffers = false;
  for (int cx = -50; cx < 50; cx++) {
    for (int cz = -50; cz < 50; cz++) {
      GasNodeInfo a, b;
      bool hasA = GasGen_NodeAt(12345, cx, cz, &a);
      bool hasAgain = GasGen_NodeAt(12345, cx, cz, &b);
      assert(hasA == hasAgain);
      if (hasA) {
        assert(a.fluid == b.fluid);
        assert(a.richness == b.richness);
        assert(a.richness == 1 || a.richness == 2 || a.richness == 4);
        Fluid *f = Fluid_Get(a.fluid);
        assert(f != NULL && f->name != NULL);
        for (int i = 0; i < expectedCount; i++)
          if (strcmp(f->name, expected[i]) == 0)
            seen[i]++;
        if (a.richness == 1)
          rich1++;
        else if (a.richness == 2)
          rich2++;
        else
          rich4++;
      }
      GasNodeInfo other;
      bool hasOther = GasGen_NodeAt(999, cx, cz, &other);
      if (hasA != hasOther ||
          (hasA && (a.fluid != other.fluid || a.richness != other.richness)))
        seedDiffers = true;
      if (hasA)
        present++;
      total++;
    }
  }
  double frac = (double)present / (double)total;
  assert(frac > 0.25 && frac < 0.45);
  for (int i = 0; i < expectedCount; i++)
    assert(seen[i] > 0);
  assert(rich1 > rich2 && rich2 > rich4);
  assert(rich4 > 0);
  assert(seedDiffers);

  CloseWindow();
  printf("ok\n");
  return 0;
}
