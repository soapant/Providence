#include "block.h"
#include "strbuf.h"
#include "recipes.h"
#include "machines.h"
#include "module_init.h"
#include "energy_tier.h"
#include "gui.h"
#include "game.h"
#include "multiblock.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BUS_BASE_FLUID_CAPACITY 8000u
#define BUS_AMPS 2u

enum {
  BUS_VARIANT_ITEM_INPUT = 0,
  BUS_VARIANT_ITEM_OUTPUT,
  BUS_VARIANT_FLUID_INPUT,
  BUS_VARIANT_FLUID_OUTPUT,
  BUS_VARIANT_ENERGY_INPUT,
  BUS_VARIANT_ENERGY_OUTPUT,
  BUS_VARIANT_COUNT
};

static const char *const kBusVariantLabel[BUS_VARIANT_COUNT] = {
    "Input Bus",    "Output Bus",         "Input Hatch",
    "Output Hatch", "Energy Input Hatch", "Energy Output Hatch"};

static const char *const kBusVariantSuffix[BUS_VARIANT_COUNT] = {
    "input_bus",    "output_bus",         "input_hatch",
    "output_hatch", "energy_input_hatch", "energy_output_hatch"};

static const char *const kBusVariantOverlay[BUS_VARIANT_COUNT] = {
    "assets/block/buses/bus_item_input.png",
    "assets/block/buses/bus_item_output.png",
    "assets/block/buses/bus_fluid_input.png",
    "assets/block/buses/bus_fluid_output.png",
    "assets/block/buses/bus_energy_input.png",
    "assets/block/buses/bus_energy_output.png"};

static const BusKind kBusVariantKind[BUS_VARIANT_COUNT] = {
    BUS_ITEM_INPUT,   BUS_ITEM_OUTPUT,  BUS_FLUID_INPUT,
    BUS_FLUID_OUTPUT, BUS_ENERGY_INPUT, BUS_ENERGY_OUTPUT};

static void BusBuildGuiSlots(GuiScreen *scr, GuiLayout *l,
                             struct GameState *game, const MachineDef *m,
                             ItemStack *previewSlots, bool bound) {
  int panelRight = l->panelX + l->panelW;
  if (game != NULL && game->w > 0) {
    int listLeft = game->w - (ITEM_LIST_COLS * (l->slotSize + l->pad) + l->pad);
    if (listLeft < panelRight)
      panelRight = listLeft;
  }
  int width = panelRight - l->contentX - l->pad;
  int height = l->mainY - l->contentY;
  if (width < l->slotSize)
    width = l->slotSize;
  if (height < l->slotSize)
    height = l->slotSize;
  Rectangle viewport = {(float)l->contentX, (float)l->contentY, (float)width,
                        (float)height};
  Gui_AddMachineSlotsScrolled(scr, m, previewSlots, bound, viewport);
}

static void FluidBusBuildGuiSlots(GuiScreen *scr, GuiLayout *l,
                                  struct GameState *game, const MachineDef *m,
                                  ItemStack *previewSlots, bool bound) {
  (void)game;
  (void)previewSlots;
  (void)bound;
  Gui_AddMachineFluidStorages(scr, l, m);
}

static bool NoGuiHatchInteract(struct World *w, int x, int y, int z,
                               struct GameState *game) {
  (void)w;
  (void)x;
  (void)y;
  (void)z;
  (void)game;
  return false;
}

static int BusItemSlots(VoltageTier tier) {
  int t = (int)tier;
  if (t < 0)
    t = 0;
  if (t >= 31)
    return BUS_MAX_ITEM_SLOTS;
  uint64_t slots = 1ull << t;
  return slots > (uint64_t)BUS_MAX_ITEM_SLOTS ? BUS_MAX_ITEM_SLOTS : (int)slots;
}

static uint32_t BusFluidCapacity(VoltageTier tier) {
  int t = (int)tier;
  if (t < 0)
    t = 0;
  if (t >= 32)
    return UINT32_MAX;
  uint64_t cap = (uint64_t)BUS_BASE_FLUID_CAPACITY << t;
  return cap > UINT32_MAX ? UINT32_MAX : (uint32_t)cap;
}

static void BusCasingPaths(const char *tierLower, char *top, size_t topCap,
                           char *side, size_t sideCap, char *bottom,
                           size_t bottomCap) {
  snprintf(top, topCap, "assets/block/casings/%s_machine_casing_top.png",
           tierLower);
  snprintf(side, sideCap, "assets/block/casings/%s_machine_casing_side.png",
           tierLower);
  snprintf(bottom, bottomCap,
           "assets/block/casings/%s_machine_casing_bottom.png", tierLower);
}

static void BusRegisterVariant(int variant, VoltageTier tier, uint32_t amps) {
  const char *tierName = VoltageTier_Name(tier);
  if (tierName == NULL)
    return;

  char tierLower[16];
  Str_ToLower(tierLower, sizeof(tierLower), tierName);

  char casingTop[96];
  char casingSide[96];
  char casingBottom[96];
  BusCasingPaths(tierLower, casingTop, sizeof(casingTop), casingSide,
                 sizeof(casingSide), casingBottom, sizeof(casingBottom));

  bool energy = variant == BUS_VARIANT_ENERGY_INPUT ||
                variant == BUS_VARIANT_ENERGY_OUTPUT;
  bool ampVariant = energy && amps != BUS_AMPS;
  char ampSuffix[16] = "";
  if (ampVariant)
    snprintf(ampSuffix, sizeof(ampSuffix), "_%ua", amps);
  char id[64];
  char name[64];
  snprintf(id, sizeof(id), "%s_%s%s", tierLower, kBusVariantSuffix[variant],
           ampSuffix);
  if (ampVariant)
    snprintf(name, sizeof(name), "%s %uA %s", tierName, amps,
             kBusVariantLabel[variant]);
  else
    snprintf(name, sizeof(name), "%s %s", tierName, kBusVariantLabel[variant]);
  if (strlen(id) >= RECIPE_MACHINE_NAME_MAX ||
      strlen(name) >= RECIPE_MACHINE_NAME_MAX)
    return;

  MachineDef m = {0};
  MachineSlot *ownedSlots = NULL;
  snprintf(m.id, sizeof(m.id), "%s", id);
  snprintf(m.name, sizeof(m.name), "%s", name);
  m.voltageTier = (uint8_t)tier;

  if (variant == BUS_VARIANT_ITEM_INPUT || variant == BUS_VARIANT_ITEM_OUTPUT) {
    int slots = BusItemSlots(tier);
    ownedSlots = calloc((size_t)slots, sizeof(MachineSlot));
    if (ownedSlots == NULL)
      return;
    m.slotCount = slots;
    bool input = variant == BUS_VARIANT_ITEM_INPUT;
    if (input)
      m.inputSlots = slots;
    else
      m.outputSlots = slots;
    for (int i = 0; i < slots; i++) {
      ownedSlots[i].role = input ? MACHINE_SLOT_INPUT : MACHINE_SLOT_OUTPUT;
      ownedSlots[i].takeOnly = !input;
    }
    m.slots = ownedSlots;
    m.buildGuiSlots = BusBuildGuiSlots;
  } else if (variant == BUS_VARIANT_FLUID_INPUT ||
             variant == BUS_VARIANT_FLUID_OUTPUT) {
    m.fluidTankCount = 1;
    m.fluidTanks[0].capacity = BusFluidCapacity(tier);
    m.fluidTanks[0].input = variant == BUS_VARIANT_FLUID_INPUT;
    m.fluidTanks[0].output = variant == BUS_VARIANT_FLUID_OUTPUT;
    m.buildGuiSlots = FluidBusBuildGuiSlots;
  } else {
    uint64_t eu = VoltageTier_EuPerTick(tier);
    bool input = variant == BUS_VARIANT_ENERGY_INPUT;
    uint64_t ampFactor = amps / BUS_AMPS;
    uint64_t capFactor = ampFactor * ampFactor;
    m.kind = input ? MACHINE_KIND_EU_CONSUMER : MACHINE_KIND_EU_PRODUCER;
    m.energyStorageCount = 1;
    m.energyStorages[0].capacity = eu * 32ull * capFactor;
    m.energyStorages[0].maxReceive = eu * amps;
    m.energyStorages[0].maxExtract = eu * amps;
    m.energyStorages[0].input = input;
    m.energyStorages[0].output = !input;
    m.energyStorages[0].tier = tier;
    m.energyStorages[0].hasTier = true;
  }

  BlockDef b = {0};
  b.name = name;
  b.tex[0] = casingTop;
  b.tex[1] = casingBottom;
  b.tex[2] = casingSide;
  b.tex[3] = casingSide;
  b.tex[4] = casingSide;
  b.tex[5] = casingSide;
  const char *overlay = kBusVariantOverlay[variant];
  char ampOverlay[96];
  if (ampVariant) {
    snprintf(ampOverlay, sizeof(ampOverlay), "assets/block/buses/%s_%ua.png",
             variant == BUS_VARIANT_ENERGY_INPUT ? "bus_energy_input"
                                                 : "bus_energy_output",
             amps);
    overlay = ampOverlay;
  }
  b.overlayTex = overlay;
  b.solid = true;
  b.drop = name;
  b.machine = m.id;
  b.onBroken = MachineOnBroken;
  b.onInteract = (variant == BUS_VARIANT_ENERGY_INPUT ||
                  variant == BUS_VARIANT_ENERGY_OUTPUT)
                     ? NoGuiHatchInteract
                     : MachineInteractDefault;
  b.busKind = kBusVariantKind[variant];
  BlockId bid = Block_Register(b);
  Machine_Register(m);
  free(ownedSlots);

  ItemDef item = {0};
  item.name = name;
  item.displayName = name;
  item.icon = casingSide;
  item.maxStack = 64;
  item.type = ITEM_TYPE_BLOCK;
  item.blockId = bid;
  Item_Register(item);
}

static void ProvidenceHatchRegister(int level) {
  char name[32];
  char id[32];
  char blockTex[96];
  snprintf(name, sizeof(name), "Providence %d Hatch", level);
  snprintf(id, sizeof(id), "providence_hatch_%d", level);
  snprintf(blockTex, sizeof(blockTex),
           "assets/block/providence/providence_block_%d.png", level);

  MachineDef m = {0};
  snprintf(m.id, sizeof(m.id), "%s", id);
  snprintf(m.name, sizeof(m.name), "%s", name);
  MachineSlot *ownedSlots = calloc(1, sizeof(MachineSlot));
  if (ownedSlots == NULL)
    return;
  ownedSlots[0].role = MACHINE_SLOT_AUX;
  ownedSlots[0].acceptTag = "providence_core";
  m.slotCount = 1;
  m.slots = ownedSlots;
  m.voltageTier = VOLT_UV;

  BlockDef b = {0};
  b.name = name;
  for (int f = 0; f < 6; f++)
    b.tex[f] = blockTex;
  b.overlayTex = "assets/block/providence/machine_core_base.png";
  b.solid = true;
  b.drop = name;
  b.machine = m.id;
  b.onBroken = MachineOnBroken;
  b.onInteract = MachineInteractDefault;
  b.busKind = BUS_PROVIDENCE;
  BlockId bid = Block_Register(b);
  Machine_Register(m);
  free(ownedSlots);

  ItemDef item = {0};
  item.name = name;
  item.displayName = name;
  item.icon = blockTex;
  item.maxStack = 64;
  item.type = ITEM_TYPE_BLOCK;
  item.blockId = bid;
  item.scienceTier = (uint8_t)VOLT_UV;
  Item_Register(item);
}

static void ParallelHatchRegister(VoltageTier tier) {
  if ((int)tier < (int)VOLT_LV)
    return;
  const char *tierName = VoltageTier_Name(tier);
  if (tierName == NULL)
    return;

  char tierLower[16];
  Str_ToLower(tierLower, sizeof(tierLower), tierName);

  char casingTop[96];
  char casingSide[96];
  char casingBottom[96];
  BusCasingPaths(tierLower, casingTop, sizeof(casingTop), casingSide,
                 sizeof(casingSide), casingBottom, sizeof(casingBottom));

  char overlay[96];
  snprintf(overlay, sizeof(overlay), "assets/block/buses/%s_bus_parallel.png",
           tierLower);

  char id[64];
  char name[64];
  snprintf(id, sizeof(id), "%s_parallel_hatch", tierLower);
  snprintf(name, sizeof(name), "%s Parallel Hatch", tierName);
  if (strlen(id) >= RECIPE_MACHINE_NAME_MAX ||
      strlen(name) >= RECIPE_MACHINE_NAME_MAX)
    return;

  MachineDef m = {0};
  snprintf(m.id, sizeof(m.id), "%s", id);
  snprintf(m.name, sizeof(m.name), "%s", name);
  m.voltageTier = (uint8_t)tier;
  int shift = (int)tier - (int)VOLT_LV;
  uint64_t cap = shift < 31 ? (8ull << shift) : UINT32_MAX;
  m.parallelCapacity = cap > INT32_MAX ? INT32_MAX : (int)cap;

  BlockDef b = {0};
  b.name = name;
  b.tex[0] = casingTop;
  b.tex[1] = casingBottom;
  for (int f = 2; f < 6; f++)
    b.tex[f] = casingSide;
  b.overlayTex = overlay;
  b.solid = true;
  b.drop = name;
  b.machine = m.id;
  b.onBroken = MachineOnBroken;
  b.onInteract = NoGuiHatchInteract;
  b.busKind = BUS_PARALLEL;
  BlockId bid = Block_Register(b);
  Machine_Register(m);

  ItemDef item = {0};
  item.name = name;
  item.displayName = name;
  item.icon = casingSide;
  item.maxStack = 64;
  item.type = ITEM_TYPE_BLOCK;
  item.blockId = bid;
  char tooltip[64];
  snprintf(tooltip, sizeof(tooltip), "Max %d Parallels", m.parallelCapacity);
  item.tooltip = tooltip;
  Item_Register(item);
}

void Buses_Init(void) {
  static bool registered = false;
  if (registered)
    return;
  registered = true;
  static const uint32_t energyAmps[] = {2,   4,   16,   64,  128,
                                        256, 512, 1024, 2048};
  for (int t = 1; t < VOLT_COUNT; t++)
    for (int v = 0; v < BUS_VARIANT_COUNT; v++) {
      if (v == BUS_VARIANT_ENERGY_INPUT || v == BUS_VARIANT_ENERGY_OUTPUT) {
        for (size_t a = 0; a < sizeof(energyAmps) / sizeof(energyAmps[0]); a++)
          BusRegisterVariant(v, (VoltageTier)t, energyAmps[a]);
      } else {
        BusRegisterVariant(v, (VoltageTier)t, 0);
      }
    }
  for (int level = 1; level <= 12; level++)
    ProvidenceHatchRegister(level);
  for (int t = 0; t < VOLT_COUNT; t++)
    ParallelHatchRegister((VoltageTier)t);
}

REGISTER_MODULE(MODULE_PRIO_BUS_CONTENT, Buses_Init);
