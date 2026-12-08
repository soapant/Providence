#include "block.h"
#include "recipes.h"
#include "energy_tier.h"
#include "gui.h"
#include "game.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define BUS_ITEM_SLOTS 4
#define BUS_FLUID_CAPACITY 16000u
#define BUS_ENERGY_CAPACITY 100000ull
#define BUS_ENERGY_RATE 32ull

static void BusBuildGuiSlots(GuiScreen *scr, GuiLayout *l, struct GameState *game, const MachineDef *m, ItemStack *previewSlots, bool bound) {
  (void)game;
  int gx = l->contentX + 250;
  int gy = l->contentY + l->slotSize + l->pad;
  for (int i = 0; i < BUS_ITEM_SLOTS; i++) {
    int x = gx + (i % 2) * (l->slotSize + l->pad);
    int y = gy + (i / 2) * (l->slotSize + l->pad);
    Gui_AddMachineSlot(scr, (Rectangle){(float)x, (float)y, (float)l->slotSize, (float)l->slotSize}, m, i, previewSlots, bound);
  }
}

static void FluidBusBuildGuiSlots(GuiScreen *scr, GuiLayout *l, struct GameState *game, const MachineDef *m, ItemStack *previewSlots, bool bound) {
  (void)game;
  (void)previewSlots;
  (void)bound;
  Gui_AddMachineFluidStorages(scr, l, m);
}

static bool BusInteract(struct World *w, int x, int y, int z, struct GameState *game) {
  const MachineDef *m = Block_GetMachineDef((BlockId)World_GetBlock(w, x, y, z));
  if (m == NULL)
    return false;
  return Gui_OpenMachine(game, w, x, y, z, m);
}

static bool EnergyHatchInteract(struct World *w, int x, int y, int z, struct GameState *game) {
  (void)w;
  (void)x;
  (void)y;
  (void)z;
  (void)game;
  return false;
}

REGISTER_MACHINE(item_input_bus, "Item Input Bus",
                 (.id = "item_input_bus", .name = "Item Input Bus",
                  .inputSlots = BUS_ITEM_SLOTS, .slotCount = BUS_ITEM_SLOTS,
                  .slots = {[0] = {.role = MACHINE_SLOT_INPUT},
                            [1] = {.role = MACHINE_SLOT_INPUT},
                            [2] = {.role = MACHINE_SLOT_INPUT},
                            [3] = {.role = MACHINE_SLOT_INPUT}},
                  .buildGuiSlots = BusBuildGuiSlots),
                 (.name = "Item Input Bus",
                  .tex = BLOCK_TEX_TBF("assets/block/bus_item_input.png",
                                       "assets/block/bus_item_input.png",
                                       "assets/block/bus_item_input.png"),
                  .solid = true, .drop = "Item Input Bus",
                  .onInteract = BusInteract,
                  .busKind = BUS_ITEM_INPUT));

REGISTER_MACHINE(item_output_bus, "Item Output Bus",
                 (.id = "item_output_bus", .name = "Item Output Bus",
                  .outputSlots = BUS_ITEM_SLOTS, .slotCount = BUS_ITEM_SLOTS,
                  .slots = {[0] = {.role = MACHINE_SLOT_OUTPUT,
                                   .takeOnly = true},
                            [1] = {.role = MACHINE_SLOT_OUTPUT,
                                   .takeOnly = true},
                            [2] = {.role = MACHINE_SLOT_OUTPUT,
                                   .takeOnly = true},
                            [3] = {.role = MACHINE_SLOT_OUTPUT,
                                   .takeOnly = true}},
                  .buildGuiSlots = BusBuildGuiSlots),
                 (.name = "Item Output Bus",
                  .tex = BLOCK_TEX_TBF("assets/block/bus_item_output.png",
                                       "assets/block/bus_item_output.png",
                                       "assets/block/bus_item_output.png"),
                  .solid = true, .drop = "Item Output Bus",
                  .onInteract = BusInteract,
                  .busKind = BUS_ITEM_OUTPUT));

REGISTER_MACHINE(fluid_input_hatch, "Fluid Input Hatch",
                 (.id = "fluid_input_hatch", .name = "Fluid Input Hatch",
                  .fluidTankCount = 1,
                  .fluidTanks = {{.capacity = BUS_FLUID_CAPACITY,
                                  .input = true}},
                  .buildGuiSlots = FluidBusBuildGuiSlots),
                 (.name = "Fluid Input Hatch",
                  .tex = BLOCK_TEX_TBF("assets/block/bus_fluid_input.png",
                                       "assets/block/bus_fluid_input.png",
                                       "assets/block/bus_fluid_input.png"),
                  .solid = true, .drop = "Fluid Input Hatch",
                  .onInteract = BusInteract,
                  .busKind = BUS_FLUID_INPUT));

REGISTER_MACHINE(fluid_output_hatch, "Fluid Output Hatch",
                 (.id = "fluid_output_hatch", .name = "Fluid Output Hatch",
                  .fluidTankCount = 1,
                  .fluidTanks = {{.capacity = BUS_FLUID_CAPACITY,
                                  .output = true}},
                  .buildGuiSlots = FluidBusBuildGuiSlots),
                 (.name = "Fluid Output Hatch",
                  .tex = BLOCK_TEX_TBF("assets/block/bus_fluid_output.png",
                                       "assets/block/bus_fluid_output.png",
                                       "assets/block/bus_fluid_output.png"),
                  .solid = true, .drop = "Fluid Output Hatch",
                  .onInteract = BusInteract,
                  .busKind = BUS_FLUID_OUTPUT));

REGISTER_MACHINE(energy_input_hatch, "Energy Input Hatch",
                 (.id = "energy_input_hatch", .name = "Energy Input Hatch",
                  .kind = MACHINE_KIND_EU_CONSUMER, .voltageTier = VOLT_LV,
                  .energyStorageCount = 1,
                  .energyStorages = {{.capacity = BUS_ENERGY_CAPACITY,
                                      .maxReceive = BUS_ENERGY_RATE,
                                      .input = true}}),
                 (.name = "Energy Input Hatch",
                  .tex = BLOCK_TEX_TBF("assets/block/bus_energy_input.png",
                                       "assets/block/bus_energy_input.png",
                                       "assets/block/bus_energy_input.png"),
                  .solid = true, .drop = "Energy Input Hatch",
                  .onInteract = EnergyHatchInteract,
                  .busKind = BUS_ENERGY_INPUT));

REGISTER_MACHINE(energy_output_hatch, "Energy Output Hatch",
                 (.id = "energy_output_hatch", .name = "Energy Output Hatch",
                  .kind = MACHINE_KIND_EU_PRODUCER, .voltageTier = VOLT_LV,
                  .energyStorageCount = 1,
                  .energyStorages = {{.capacity = BUS_ENERGY_CAPACITY,
                                      .maxExtract = BUS_ENERGY_RATE,
                                      .output = true}}),
                 (.name = "Energy Output Hatch",
                  .tex = BLOCK_TEX_TBF("assets/block/bus_energy_output.png",
                                       "assets/block/bus_energy_output.png",
                                       "assets/block/bus_energy_output.png"),
                  .solid = true, .drop = "Energy Output Hatch",
                  .onInteract = EnergyHatchInteract,
                  .busKind = BUS_ENERGY_OUTPUT));
