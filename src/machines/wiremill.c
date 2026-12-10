#include "block.h"
#include "machines.h"
#include "module_init.h"
#include "energy_tier.h"
#include "gui.h"
#include "game.h"
#include "items.h"
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define WIREMILL_IN_SLOT 0
#define WIREMILL_OUT_SLOT 1
#define WIREMILL_RECIPE_ID "wiremill"

static const char *const kWiremillOverlay =
    "assets/block/machines/wiremill_overlay.png";

static void WiremillTickEdit(MachineContext *ctx, void *ud) {
  (void)ud;
  Machine_ProcessRecipe(ctx, -1, NULL, 20);
}

static void WiremillTickDef(struct World *w, int x, int y, int z, BlockId id,
                            uint64_t tickTime, void *def) {
  (void)id;
  (void)tickTime;
  int index = (int)(intptr_t)def - 1;
  if (index < 0)
    return;
  Machine_Edit(w, x, y, z, Machine_Get(index), WiremillTickEdit, NULL);
}

static bool WiremillInteract(struct World *w, int x, int y, int z,
                             struct GameState *game) {
  const MachineDef *m = Block_GetMachineDef((BlockId)World_GetBlock(w, x, y, z));
  if (m == NULL)
    return false;
  return Gui_OpenMachine(game, w, x, y, z, m);
}

static void WiremillLowerName(const char *in, char *out, size_t cap) {
  size_t i = 0;
  for (; in[i] != '\0' && i + 1 < cap; i++) {
    char c = in[i];
    if (c >= 'A' && c <= 'Z')
      c = (char)(c - 'A' + 'a');
    out[i] = c;
  }
  out[i] = '\0';
}

static void WiremillRegister(VoltageTier tier) {
  const char *tierName = VoltageTier_Name(tier);
  if (tierName == NULL)
    return;
  char lower[16];
  WiremillLowerName(tierName, lower, sizeof(lower));

  char casingTop[96];
  char casingSide[96];
  char casingBottom[96];
  snprintf(casingTop, sizeof(casingTop),
           "assets/block/casings/%s_machine_casing_top.png", lower);
  snprintf(casingSide, sizeof(casingSide),
           "assets/block/casings/%s_machine_casing_side.png", lower);
  snprintf(casingBottom, sizeof(casingBottom),
           "assets/block/casings/%s_machine_casing_bottom.png", lower);

  char name[64];
  char id[64];
  snprintf(name, sizeof(name), "%s Wiremill", tierName);
  snprintf(id, sizeof(id), "%s_wiremill", lower);

  MachineSlot *ownedSlots = calloc(2, sizeof(MachineSlot));
  if (ownedSlots == NULL)
    return;
  ownedSlots[WIREMILL_IN_SLOT].role = MACHINE_SLOT_INPUT;
  ownedSlots[WIREMILL_OUT_SLOT].role = MACHINE_SLOT_OUTPUT;
  ownedSlots[WIREMILL_OUT_SLOT].takeOnly = true;

  if (strlen(id) >= RECIPE_MACHINE_NAME_MAX ||
      strlen(name) >= RECIPE_MACHINE_NAME_MAX)
    return;
  MachineDef m = {0};
  memcpy(m.id, id, strlen(id) + 1);
  memcpy(m.name, name, strlen(name) + 1);
  m.inputSlots = 1;
  m.outputSlots = 1;
  m.slotCount = 2;
  m.slots = ownedSlots;
  m.kind = MACHINE_KIND_EU_CONSUMER;
  m.voltageTier = (uint8_t)tier;
  m.energyStorageCount = 1;
  m.energyStorages[0].input = true;
  m.energyStorages[0].tier = tier;
  m.energyStorages[0].hasTier = true;
  m.recipeId = WIREMILL_RECIPE_ID;
  Machine_Register(m);
  int machineIndex = Machine_FindIndex(id);
  free(ownedSlots);

  BlockDef b = {0};
  b.name = name;
  b.tex[0] = casingTop;
  b.tex[1] = casingBottom;
  b.tex[2] = casingSide;
  b.tex[3] = casingSide;
  b.tex[4] = casingSide;
  b.tex[5] = casingSide;
  b.overlayTex = kWiremillOverlay;
  b.solid = true;
  b.drop = name;
  b.machine = m.id;
  b.onBroken = MachineOnBroken;
  b.onInteract = WiremillInteract;
  b.tickDef = WiremillTickDef;
  b.tickDefData = (void *)(intptr_t)(machineIndex + 1);
  b.tickInterval = 1;
  b.tickOnPlace = true;
  BlockId bid = Block_Register(b);

  ItemDef item = {0};
  item.name = name;
  item.displayName = name;
  item.icon = casingSide;
  item.maxStack = 64;
  item.type = ITEM_TYPE_BLOCK;
  item.blockId = bid;
  Item_Register(item);
}

static void WiremillInit(void) {
  static bool registered = false;
  if (registered)
    return;
  registered = true;
  for (int t = 0; t < VOLT_COUNT; t++)
    WiremillRegister((VoltageTier)t);
}
REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, WiremillInit);
