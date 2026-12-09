#include "block.h"
#include "recipes.h"
#include "module_init.h"
#include "energy_tier.h"
#include "gui.h"
#include "game.h"
#include "multiblock.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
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
    "Input Bus", "Output Bus", "Input Hatch", "Output Hatch",
    "Energy Input Hatch", "Energy Output Hatch"};

static const char *const kBusVariantSuffix[BUS_VARIANT_COUNT] = {
    "input_bus", "output_bus", "input_hatch", "output_hatch",
    "energy_input_hatch", "energy_output_hatch"};

static const char *const kBusVariantTexSuffix[BUS_VARIANT_COUNT] = {
    "item_input", "item_output", "fluid_input", "fluid_output",
    "energy_input", "energy_output"};

static const BusKind kBusVariantKind[BUS_VARIANT_COUNT] = {
    BUS_ITEM_INPUT, BUS_ITEM_OUTPUT, BUS_FLUID_INPUT,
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

static bool BusInteract(struct World *w, int x, int y, int z,
                        struct GameState *game) {
  const MachineDef *m = Block_GetMachineDef((BlockId)World_GetBlock(w, x, y, z));
  if (m == NULL)
    return false;
  return Gui_OpenMachine(game, w, x, y, z, m);
}

static bool EnergyHatchInteract(struct World *w, int x, int y, int z,
                                struct GameState *game) {
  (void)w;
  (void)x;
  (void)y;
  (void)z;
  (void)game;
  return false;
}

static void BusLowerName(const char *in, char *out, size_t cap) {
  size_t i = 0;
  for (; in[i] != '\0' && i + 1 < cap; i++) {
    char c = in[i];
    if (c >= 'A' && c <= 'Z')
      c = (char)(c - 'A' + 'a');
    out[i] = c;
  }
  out[i] = '\0';
}

static int BusItemSlots(VoltageTier tier) {
  int t = (int)tier;
  if (t < 0)
    t = 0;
  if (t >= 31)
    return MAX_MACHINE_SLOTS;
  uint64_t slots = 1ull << t;
  return slots > (uint64_t)MAX_MACHINE_SLOTS ? MAX_MACHINE_SLOTS : (int)slots;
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

static void BusRegisterVariant(int variant, VoltageTier tier) {
  const char *tierName = VoltageTier_Name(tier);
  if (tierName == NULL)
    return;

  char tierLower[32];
  BusLowerName(tierName, tierLower, sizeof(tierLower));

  char texPath[96];
  snprintf(texPath, sizeof(texPath), "assets/block/buses/%s_%s.png", tierLower,
           kBusVariantTexSuffix[variant]);
  char frontPath[128];
  snprintf(frontPath, sizeof(frontPath),
           "assets/block/buses/%s_%s_front.png", tierLower,
           kBusVariantTexSuffix[variant]);

  char id[RECIPE_MACHINE_NAME_MAX];
  char name[RECIPE_MACHINE_NAME_MAX];
  snprintf(id, sizeof(id), "%s_%s", tierLower, kBusVariantSuffix[variant]);
  snprintf(name, sizeof(name), "%s %s", tierName, kBusVariantLabel[variant]);

  MachineDef m = {0};
  snprintf(m.id, sizeof(m.id), "%s", id);
  snprintf(m.name, sizeof(m.name), "%s", name);
  m.voltageTier = (uint8_t)tier;

  if (variant == BUS_VARIANT_ITEM_INPUT ||
      variant == BUS_VARIANT_ITEM_OUTPUT) {
    int slots = BusItemSlots(tier);
    m.slotCount = slots;
    bool input = variant == BUS_VARIANT_ITEM_INPUT;
    if (input)
      m.inputSlots = slots;
    else
      m.outputSlots = slots;
    for (int i = 0; i < slots; i++) {
      m.slots[i].role = input ? MACHINE_SLOT_INPUT : MACHINE_SLOT_OUTPUT;
      m.slots[i].takeOnly = !input;
    }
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
    m.kind = input ? MACHINE_KIND_EU_CONSUMER : MACHINE_KIND_EU_PRODUCER;
    m.energyStorageCount = 1;
    m.energyStorages[0].capacity = eu * 4ull;
    m.energyStorages[0].maxReceive = eu * BUS_AMPS;
    m.energyStorages[0].maxExtract = eu * BUS_AMPS;
    m.energyStorages[0].input = input;
    m.energyStorages[0].output = !input;
    m.energyStorages[0].tier = tier;
    m.energyStorages[0].hasTier = true;
  }

  BlockDef b = {0};
  b.name = name;
  b.tex[0] = "assets/block/log_oak_top.png";
  b.tex[1] = "assets/block/log_oak_top.png";
  b.tex[2] = "assets/block/log_oak.png";
  b.tex[3] = frontPath;
  b.tex[4] = "assets/block/log_oak.png";
  b.tex[5] = "assets/block/log_oak.png";
  b.overlayTex = texPath;
  b.solid = true;
  b.drop = name;
  b.machine = m.id;
  b.onBroken = MachineOnBroken;
  b.onInteract = (variant == BUS_VARIANT_ENERGY_INPUT ||
                  variant == BUS_VARIANT_ENERGY_OUTPUT)
                     ? EnergyHatchInteract
                     : BusInteract;
  b.busKind = kBusVariantKind[variant];
  BlockId bid = Block_Register(b);
  Machine_Register(m);

  ItemDef item = {0};
  item.name = name;
  item.displayName = name;
  item.icon = frontPath;
  item.maxStack = 64;
  item.type = ITEM_TYPE_BLOCK;
  item.blockId = bid;
  Item_Register(item);
}

void Buses_Init(void) {
  static bool registered = false;
  if (registered)
    return;
  registered = true;
  for (int t = 0; t < VOLT_COUNT; t++)
    for (int v = 0; v < BUS_VARIANT_COUNT; v++)
      BusRegisterVariant(v, (VoltageTier)t);
}
REGISTER_MODULE(130, Buses_Init);
