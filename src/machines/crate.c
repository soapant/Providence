#include "block.h"
#include "machines.h"
#include "module_init.h"
#include "gui.h"
#include "game.h"
#include <stdlib.h>

static void CrateBuildGuiSlots(GuiScreen *scr, GuiLayout *l,
                               struct GameState *game, const MachineDef *m,
                               ItemStack *previewSlots, bool bound) {
  (void)game;
  Gui_AddSearchBox(scr, l);
  Rectangle viewport = {(float)l->contentX, (float)l->contentY,
                        (float)(l->panelW - l->pad * 2),
                        (float)(l->mainY - l->contentY)};
  Gui_AddMachineSlotsScrolled(scr, m, previewSlots, bound, viewport);
}

static void CrateRegister(const char *id, const char *name, const char *top,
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
      .buildGuiSlots = CrateBuildGuiSlots,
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

static void CrateInit(void) {
  CrateRegister("crate", "Crate", "assets/block/crate_top.png",
                "assets/block/crate_side.png", "assets/block/crate_front.png",
                27);
  CrateRegister("iron_crate", "Iron Crate", "assets/block/crate_iron_top.png",
                "assets/block/crate_iron_side.png",
                "assets/block/crate_iron_front.png", 27 * 3);
  CrateRegister("steel_crate", "Steel Crate",
                "assets/block/crate_steel_top.png",
                "assets/block/crate_steel_side.png",
                "assets/block/crate_steel_front.png", 27 * 5);
  CrateRegister("bismuth_crate", "Bismuth Crate",
                "assets/block/crate_bismuth_top.png",
                "assets/block/crate_bismuth_side.png",
                "assets/block/crate_bismuth_front.png", 27 * 8);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, CrateInit);
