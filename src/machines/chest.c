#include "block.h"
#include "machines.h"
#include "module_init.h"
#include "gui.h"
#include "game.h"
#include <stdlib.h>

static void ChestBuildGuiSlots(GuiScreen *scr, GuiLayout *l,
                               struct GameState *game, const MachineDef *m,
                               ItemStack *previewSlots, bool bound) {
  (void)game;
  Gui_AddSearchBox(scr, l);
  Rectangle viewport = {(float)l->contentX, (float)l->contentY,
                        (float)(l->panelW - l->pad * 2),
                        (float)(l->mainY - l->contentY)};
  Gui_AddMachineSlotsScrolled(scr, m, previewSlots, bound, viewport);
}

static void ChestRegister(const char *id, const char *name, const char *top,
                          const char *side, const char *front, int slotCount) {
  MachineSlot *slots = calloc((size_t)slotCount, sizeof(MachineSlot));
  if (slots == NULL)
    return;
  for (int i = 0; i < slotCount; i++)
    slots[i] = (MachineSlot){.role = MACHINE_SLOT_INPUT};
  MachineDef m = {
      .id = "",
      .name = "",
      .slots = slots,
      .slotCount = slotCount,
      .buildGuiSlots = ChestBuildGuiSlots,
      .noRecipeOverlay = true,
  };
  snprintf(m.id, sizeof(m.id), "%s", id);
  snprintf(m.name, sizeof(m.name), "%s", name);
  BlockDef b = {
      .name = name,
      .tex = BLOCK_TEX_TBF(top, side, front),
      .solid = true,
      .drop = name,
      .onInteract = MachineInteractDefault,
  };
  Machine_RegisterBlock(&m, &b, NULL);
  free(slots);
}

static void ChestInit(void) {
  ChestRegister("chest", "Chest", "assets/block/chest_top.png",
                "assets/block/chest_side.png", "assets/block/chest_front.png",
                27);
  ChestRegister("iron_chest", "Iron Chest", "assets/block/chest_iron_top.png",
                "assets/block/chest_iron_side.png",
                "assets/block/chest_iron_front.png", 27 * 3);
  ChestRegister("steel_chest", "Steel Chest",
                "assets/block/chest_steel_top.png",
                "assets/block/chest_steel_side.png",
                "assets/block/chest_steel_front.png", 27 * 5);
  ChestRegister("bismuth_chest", "Bismuth Chest",
                "assets/block/chest_bismuth_top.png",
                "assets/block/chest_bismuth_side.png",
                "assets/block/chest_bismuth_front.png", 27 * 8);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, ChestInit);
