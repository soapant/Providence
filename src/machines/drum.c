#include "block.h"
#include "recipes.h"
#include "gui.h"
#include "game.h"

#define DRUM_CAPACITY 8000u

static void DrumBuildGuiSlots(GuiScreen *scr, GuiLayout *l, struct GameState *game, const MachineDef *m, ItemStack *previewSlots, bool bound) {
  (void)game; (void)previewSlots; (void)m; (void)bound;
  Gui_AddMachineFluidStorages(scr, l, m);
}

static bool DrumInteract(struct World *w, int x, int y, int z, struct GameState *game) {
  const MachineDef *m = Machine_Find("drum");
  return Gui_OpenMachine(game, w, x, y, z, m);
}

REGISTER_MACHINE(
    drum, "Drum",
    (.id = "drum", .name = "Drum", .fluidTankCount = 1,
     .fluidTanks = {{.capacity=DRUM_CAPACITY,.input=true,.output=true}},
     .buildGuiSlots = DrumBuildGuiSlots),
    (.name = "Drum",
     .tex = BLOCK_TEX_TB("assets/block/storage/drums/drum/top.png",
                         "assets/block/storage/drums/drum/side.png"),
     .solid = true, .transparent = true, .drop = "Drum",
     .onInteract = DrumInteract,
     .fluidPortCount = 1,
     .fluidPorts = {{.tank=0,.capacity=DRUM_CAPACITY,.canFill=true,.canDrain=true}}));
