#include "machine_tiers.h"
#include "block.h"
#include "game.h"
#include "gui.h"
#include "items.h"
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static void MachineTierLowerName(const char *in, char *out, size_t cap) {
  size_t i = 0;
  for (; in[i] != '\0' && i + 1 < cap; i++) {
    char c = in[i];
    if (c >= 'A' && c <= 'Z')
      c = (char)(c - 'A' + 'a');
    out[i] = c;
  }
  out[i] = '\0';
}

static bool MachineTierInteract(struct World *w, int x, int y, int z,
                                struct GameState *game) {
  const MachineDef *m = Block_GetMachineDef((BlockId)World_GetBlock(w, x, y, z));
  if (m == NULL)
    return false;
  return Gui_OpenMachine(game, w, x, y, z, m);
}

static void MachineTierTickEdit(MachineContext *ctx, void *ud) {
  (void)ud;
  const MachineDef *m = ctx->def;
  if (m == NULL)
    return;
  if (m->multiblock &&
      !Multiblock_TickValidateSet(ctx->world, ctx->x, ctx->y, ctx->z,
                                  m->multiblock, ctx->state))
    return;
  if (m->multiblock)
    Multiblock_PumpBuses(ctx->world, ctx->x, ctx->y, ctx->z, m->multiblock,
                         ctx->state);
  if (m->tickFn)
    m->tickFn(ctx);
  if (m->multiblock)
    Multiblock_PumpBuses(ctx->world, ctx->x, ctx->y, ctx->z, m->multiblock,
                         ctx->state);
}

static void MachineTierTickDef(struct World *w, int x, int y, int z, BlockId id,
                               uint64_t tickTime, void *def) {
  (void)id;
  (void)tickTime;
  int index = (int)(intptr_t)def - 1;
  if (index < 0)
    return;
  Machine_Edit(w, x, y, z, Machine_Get(index), MachineTierTickEdit, NULL);
}

static int MachineTierRegisterOne(const MachineTierDef *td, VoltageTier tier) {
  const char *tierName = VoltageTier_Name(tier);
  if (tierName == NULL)
    return 0;
  char lower[16];
  MachineTierLowerName(tierName, lower, sizeof(lower));

  char idBase[32];
  MachineTierLowerName(td->idBase != NULL ? td->idBase : td->baseName, idBase,
                       sizeof(idBase));

  char name[64];
  char id[64];
  snprintf(name, sizeof(name), "%s %s", tierName, td->baseName);
  snprintf(id, sizeof(id), "%s_%s", lower, idBase);
  if (strlen(id) >= RECIPE_MACHINE_NAME_MAX ||
      strlen(name) >= RECIPE_MACHINE_NAME_MAX)
    return 0;

  char casingTop[96];
  char casingSide[96];
  char casingBottom[96];
  snprintf(casingTop, sizeof(casingTop),
           "assets/block/casings/%s_machine_casing_top.png", lower);
  snprintf(casingSide, sizeof(casingSide),
           "assets/block/casings/%s_machine_casing_side.png", lower);
  snprintf(casingBottom, sizeof(casingBottom),
           "assets/block/casings/%s_machine_casing_bottom.png", lower);

  MachineDef m = td->machine;
  memcpy(m.id, id, strlen(id) + 1);
  memcpy(m.name, name, strlen(name) + 1);
  m.voltageTier = (uint8_t)tier;
  if (td->setup != NULL)
    td->setup(&m, tier, td->ud);
  if (m.slotCount > 0 && m.slots == NULL)
    return 0;
  Machine_Register(m);
  int machineIndex = Machine_FindIndex(id);
  if (machineIndex < 0)
    return 0;

  BlockDef b = {0};
  b.name = name;
  b.tex[0] = casingTop;
  b.tex[1] = casingBottom;
  for (int f = 2; f < 6; f++)
    b.tex[f] = casingSide;
  b.overlayTex = td->overlayTex;
  b.solid = true;
  b.drop = name;
  b.machine = m.id;
  b.onBroken = MachineOnBroken;
  b.onInteract = MachineTierInteract;
  if (m.tickFn != NULL) {
    b.tickDef = MachineTierTickDef;
    b.tickDefData = (void *)(intptr_t)(machineIndex + 1);
    b.tickInterval = 1;
    b.tickOnPlace = true;
  }
  BlockId bid = Block_Register(b);

  ItemDef item = {0};
  item.name = name;
  item.displayName = name;
  item.icon = td->iconTex != NULL ? td->iconTex : casingSide;
  item.maxStack = 64;
  item.type = ITEM_TYPE_BLOCK;
  item.blockId = bid;
  Item_Register(item);
  return 1;
}

int MachineTiers_Register(const MachineTierDef *def) {
  if (def == NULL || def->baseName == NULL || def->tiers == NULL)
    return 0;
  const char *recipeId = def->machine.recipeId;
  if (recipeId != NULL && recipeId[0] != '\0' &&
      Machine_FindIndex(recipeId) < 0) {
    if (strlen(recipeId) >= RECIPE_MACHINE_NAME_MAX)
      return 0;
    MachineDef logical = {0};
    memcpy(logical.id, recipeId, strlen(recipeId) + 1);
    memcpy(logical.name, recipeId, strlen(recipeId) + 1);
    Machine_Register(logical);
  }
  int registered = 0;
  for (int i = 0; i < def->tierCount; i++)
    registered += MachineTierRegisterOne(def, def->tiers[i]);
  return registered;
}
