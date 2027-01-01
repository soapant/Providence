#include "machine_tiers.h"
#include "strbuf.h"
#include "block.h"
#include "block_keys.h"
#include "game.h"
#include <ctype.h>
#include "gui.h"
#include "items.h"
#include "multiblock.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
  const Multiblock *pattern;
  int rot;
} MbTickUd;

static void MachineTierTickEdit(MachineContext *ctx, void *ud) {
  const MachineDef *m = ctx->def;
  if (m == NULL)
    return;
  const MbTickUd *mbUd = ud;
  bool pumpedOnce = false;
  if (m->multiblock != NULL && mbUd != NULL && mbUd->pattern != NULL) {
    if (!Multiblock_PumpBusesEx(ctx->world, ctx->x, ctx->y, ctx->z,
                                mbUd->pattern, mbUd->rot, ctx->state))
      return;
    pumpedOnce = true;
  } else if (m->multiblock != NULL) {
    if (!Multiblock_TickValidateSet(ctx->world, ctx->x, ctx->y, ctx->z,
                                    m->multiblock, ctx->state))
      return;
    Multiblock_PumpBuses(ctx->world, ctx->x, ctx->y, ctx->z, m->multiblock,
                         ctx->state);
  }
  if (ctx->state != NULL && m->defaultTime > 0)
    BlockState_SetInt(ctx->state, MACHINE_FULL_TIME_KEY, (int)m->defaultTime);
  if (m->tickFn)
    Machine_RunTrackedTick(ctx, m);
  if (m->multiblock != NULL && !pumpedOnce)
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
  const MachineDef *m = Machine_Get(index);
  MbTickUd ud = {NULL, -1};
  if (m != NULL && m->multiblock &&
      !Multiblock_TickValidateSetEx(w, x, y, z, m->multiblock, NULL,
                                    &ud.pattern, &ud.rot))
    return;
  Machine_AutoIo(w, x, y, z, m);
  Machine_Edit(w, x, y, z, m, MachineTierTickEdit, &ud);
}

BlockId Machine_RegisterBlock(MachineDef *m, BlockDef *b, const char *iconTex) {
  if (m == NULL || b == NULL || m->id[0] == '\0')
    return BLOCK_AIR;
  if (b->name == NULL)
    b->name = m->name[0] != '\0' ? m->name : m->id;
  if (b->machine == NULL)
    b->machine = m->id;
  if (b->onBroken == NULL)
    b->onBroken = MachineOnBroken;
  if (!Machine_Register(*m))
    return BLOCK_AIR;
  int machineIndex = Machine_FindIndex(m->id);
  if (machineIndex < 0)
    return BLOCK_AIR;
  if (m->tickFn != NULL || m->slotCount > 0 || m->fluidTankCount > 0 ||
      m->energyStorageCount > 0) {
    b->tickDef = MachineTierTickDef;
    b->tickDefData = (void *)(intptr_t)(machineIndex + 1);
    b->tickInterval = 1;
    b->tickOnPlace = true;
  }
  BlockId bid = Block_Register(*b);
  if (bid == BLOCK_AIR)
    return BLOCK_AIR;
  const char *icon = iconTex;
  if (icon == NULL) {
    icon = b->tex[3];
    if (icon == NULL || (b->tex[2] != NULL && strcmp(icon, b->tex[2]) == 0))
      icon = b->tex[1] ? b->tex[1] : b->tex[0];
  }
  if (icon == NULL && b->casingBlock != NULL) {
    BlockId src = Block_FromName(b->casingBlock);
    const BlockDef *sd = src != BLOCK_AIR ? Block_GetDef(src) : NULL;
    if (sd != NULL)
      icon = sd->tex[3] ? sd->tex[3] : (sd->tex[1] ? sd->tex[1] : sd->tex[0]);
  }
  ItemDef item = {0};
  item.name = b->name;
  item.displayName = m->name[0] != '\0' ? m->name : b->name;
  item.icon = icon;
  item.maxStack = 64;
  item.type = ITEM_TYPE_BLOCK;
  item.blockId = bid;
  item.tooltip = b->tooltip;
  Item_Register(item);
  return bid;
}

static void MachineTierScaleTankCapacities(MachineDef *m, VoltageTier tier) {
  if (m->fluidTankCount <= 0)
    return;
  uint64_t mult = 1ull;
  for (int step = 0; step < (int)tier; step++) {
    mult *= 4ull;
    if (mult > (uint64_t)UINT32_MAX) {
      mult = (uint64_t)UINT32_MAX;
      break;
    }
  }
  for (int i = 0; i < m->fluidTankCount; i++) {
    uint32_t base = m->fluidTanks[i].capacity != 0
                        ? m->fluidTanks[i].capacity
                        : MACHINE_DEFAULT_TANK_CAPACITY;
    uint64_t cap = (uint64_t)base * mult;
    m->fluidTanks[i].capacity = cap > UINT32_MAX ? UINT32_MAX : (uint32_t)cap;
  }
}

static int MachineTierRegisterOne(const MachineTierDef *td, VoltageTier tier) {
  const char *tierName = VoltageTier_Name(tier);
  if (tierName == NULL)
    return 0;
  char lower[16];
  Str_ToLower(lower, sizeof(lower), tierName);

  char idBase[32];
  Str_ToLower(idBase, sizeof(idBase),
              td->idBase != NULL ? td->idBase : td->baseName);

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
  MachineTierScaleTankCapacities(&m, tier);
  if (td->setup != NULL)
    td->setup(&m, tier, td->ud);
  if (m.slotCount > 0 && m.slots == NULL)
    return 0;

  BlockDef b = {0};
  b.name = name;
  b.tex[0] = casingTop;
  b.tex[1] = casingBottom;
  for (int f = 2; f < 6; f++)
    b.tex[f] = casingSide;
  b.overlayTex = td->overlayTex;
  if (td->casingBlock != NULL) {
    for (int f = 0; f < 6; f++)
      b.tex[f] = NULL;
    b.casingBlock = td->casingBlock;
  }
  b.solid = true;
  b.drop = name;
  b.onInteract = MachineInteractDefault;
  return Machine_RegisterBlock(&m, &b, td->iconTex) != BLOCK_AIR ? 1 : 0;
}

bool MachineTiers_Register(const MachineTierDef *def) {
  if (def == NULL || def->baseName == NULL || def->tiers == NULL)
    return false;
  const char *recipeId = def->machine.recipeId;
  if (recipeId != NULL && recipeId[0] != '\0' &&
      Machine_FindIndex(recipeId) < 0) {
    if (strlen(recipeId) >= RECIPE_MACHINE_NAME_MAX)
      return false;
    VoltageTier minTier = VOLT_COUNT;
    for (int i = 0; i < def->tierCount; i++)
      if (def->tiers[i] < minTier)
        minTier = def->tiers[i];
    MachineDef logical = def->machine;
    memcpy(logical.id, recipeId, strlen(recipeId) + 1);
    snprintf(logical.name, sizeof(logical.name), "%s", def->baseName);
    logical.voltageTier = minTier < VOLT_COUNT ? (uint8_t)minTier : 0;
    logical.providenceSlot = MACHINE_PROVIDENCE_SLOT_NEVER;
    MachineTierScaleTankCapacities(&logical,
                                   minTier < VOLT_COUNT ? minTier : VOLT_ULV);
    Machine_Register(logical);
  }
  bool ok = false;
  for (int i = 0; i < def->tierCount; i++)
    if (MachineTierRegisterOne(def, def->tiers[i]))
      ok = true;
  return ok;
}

static void SimpleMachineTick(MachineContext *ctx) {
  uint32_t time = ctx->def != NULL && ctx->def->defaultTime > 0
                      ? ctx->def->defaultTime
                      : 20;
  Machine_ProcessRecipe(ctx, -1, NULL, time);
}

bool Machine_RegisterSimple(const SimpleMachineDef *d) {
  if (d == NULL || d->baseName == NULL)
    return false;
  static const char *done[128];
  static int doneCount = 0;
  for (int i = 0; i < doneCount; i++)
    if (strcmp(done[i], d->baseName) == 0)
      return false;
  if (doneCount < (int)(sizeof(done) / sizeof(done[0])))
    done[doneCount++] = d->baseName;

  VoltageTier tiers[VOLT_COUNT];
  int tierCount = 0;
  for (int t = (int)d->minTier; t < VOLT_COUNT; t++)
    tiers[tierCount++] = (VoltageTier)t;

  MachineTierDef def = {0};
  def.baseName = d->baseName;
  def.overlayTex = d->overlayTex;
  def.casingBlock = d->casingBlock;
  def.tiers = tiers;
  def.tierCount = tierCount;
  def.machine.kind =
      d->energyOutput ? MACHINE_KIND_EU_PRODUCER : MACHINE_KIND_EU_CONSUMER;
  def.machine.slots = d->slots;
  def.machine.slotCount = 0;
  if (d->slots != NULL) {
    int n = 0;
    while (n < 256 && d->slots[n].role != MACHINE_SLOT_NONE)
      n++;
    def.machine.slotCount = n;
  }
  def.machine.fluidTankCount = 0;
  while (def.machine.fluidTankCount < BLOCK_FLUID_TANKS_MAX &&
         (d->fluidTanks[def.machine.fluidTankCount].input ||
          d->fluidTanks[def.machine.fluidTankCount].output ||
          d->fluidTanks[def.machine.fluidTankCount].capacity != 0))
    def.machine.fluidTankCount++;
  for (int i = 0; i < def.machine.fluidTankCount; i++)
    def.machine.fluidTanks[i] = d->fluidTanks[i];
  def.machine.energyStorageCount = 1;
  def.machine.energyStorages[0].input = !d->energyOutput;
  def.machine.energyStorages[0].output = d->energyOutput;
  def.machine.recipeId = d->recipeId;
  def.machine.extraRecipeIdCount =
      d->extraRecipeIdCount < MACHINE_RECIPE_IDS_MAX ? d->extraRecipeIdCount
                                                     : MACHINE_RECIPE_IDS_MAX;
  for (int i = 0; i < def.machine.extraRecipeIdCount; i++)
    def.machine.extraRecipeIds[i] = d->extraRecipeIds[i];
  def.machine.defaultTime = d->defaultTime;
  def.machine.tickFn = d->tickFn != NULL ? d->tickFn : SimpleMachineTick;
  def.machine.onDraw = d->onDraw;
  def.machine.drawOverride = d->drawOverride;
  def.machine.buildGuiSlots = d->buildGuiSlots;
  def.machine.buildGuiExtras = d->buildGuiExtras;

  if (d->multiblockCasing != NULL) {
    char mbName[128];
    snprintf(mbName, sizeof(mbName), "Large %s", d->baseName);
    char mbId[128];
    snprintf(mbId, sizeof(mbId), "large_%s",
             d->recipeId != NULL ? d->recipeId : "machine");

    VoltageTier mbTier = d->minTier < VOLT_LV ? VOLT_LV : d->minTier;
    MachineDef mbDef = def.machine;
    snprintf(mbDef.id, sizeof(mbDef.id), "%s", mbId);
    snprintf(mbDef.name, sizeof(mbDef.name), "%s", mbName);
    mbDef.voltageTier = mbTier;
    mbDef.noRecipeOverlay = true;
    mbDef.onDraw = Gui_DrawMultiblockControllerInfo;

    static const char *const defaultLayers[][3] = {
        {"CCC", "CCC", "CCC"},
        {"CCC", "C C", "CMC"},
        {"CCC", "CCC", "CCC"},
    };
    MbLegendEntry legend[] = {
        MB_MAP('C', .name = d->multiblockCasing),
        MB_MAP('M', .name = mbName, .controller = true),
    };
    Multiblock *pat = calloc(1, sizeof(Multiblock));
    MultiblockSet *set = calloc(1, sizeof(MultiblockSet));
    if (Multiblock_FromLayers(&defaultLayers[0][0], 3, 3, legend, 2, pat)) {
      pat->perfectOverclock = d->perfectOverclock;
      set->patterns = pat;
      set->patternCount = 1;
      mbDef.multiblock = set;
    }

    BlockDef b = {0};
    b.name = mbName;
    b.casingBlock = (char *)d->multiblockCasing;
    b.overlayTex = d->overlayTex;
    b.solid = true;
    b.minTier = mbTier;
    b.drop = strdup(mbName);
    b.onInteract = MachineInteractDefault;
    Machine_RegisterBlock(&mbDef, &b, NULL);
  }

  return MachineTiers_Register(&def);
}
