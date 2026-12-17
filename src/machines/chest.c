#include "block.h"
#include "machines.h"
#include "module_init.h"
#include "gui.h"
#include "game.h"

#define CHEST_SLOT_COUNT 27

static MachineSlot chestSlots[CHEST_SLOT_COUNT + 1] = {
    [CHEST_SLOT_COUNT] = {.role = MACHINE_SLOT_NONE},
};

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

static void ChestInit(void) {
  for (int i = 0; i < CHEST_SLOT_COUNT; i++)
    chestSlots[i] = (MachineSlot){.role = MACHINE_SLOT_INPUT};
  MachineDef m = {
      .id = "chest",
      .name = "Chest",
      .slots = chestSlots,
      .buildGuiSlots = ChestBuildGuiSlots,
      .noRecipeOverlay = true,
  };
  BlockDef b = {
      .name = "Chest",
      .tex = BLOCK_TEX_TBF("assets/block/chest_top.png",
                           "assets/block/chest_side.png",
                           "assets/block/chest_front.png"),
      .solid = true,
      .drop = "Chest",
      .onInteract = MachineInteractDefault,
  };
  Machine_RegisterBlock(&m, &b, NULL);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, ChestInit);
