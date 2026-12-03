#include "block.h"
#include "recipes.h"
#include "world.h"
#include "gui.h"
#include "game.h"
#include "items.h"
#include "fluids.h"

#define DRUM_CAPACITY 8000u

static void DrumOnPlaced(struct World *w, int x, int y, int z, BlockId id,
                         BlockId oldId) {
  (void)id;
  (void)oldId;
  World_BlockStateEnsureFluids(w, x, y, z, 1);
  World_BlockStateSetFluid(w, x, y, z, 0, FLUID_NONE, 0, DRUM_CAPACITY);
}

static void DrumOnLoad(struct World *w, int x, int y, int z, BlockId id, struct BlockState *st, int savedSchemaVersion) {
  (void)w; (void)x; (void)y; (void)z; (void)id; (void)st; (void)savedSchemaVersion;
  World_BlockStateEnsureFluids(w, x, y, z, 1);
  FluidStack fs; uint32_t cap=0;
  if (World_BlockStateGetFluid(w,x,y,z,0,&fs,&cap) && cap == 0)
    World_BlockStateSetFluid(w,x,y,z,0,fs.id,fs.amount,DRUM_CAPACITY);
}

static void DrumBuildGuiSlots(GuiScreen *scr, GuiLayout *l, struct GameState *game, const MachineDef *m, struct World *w, int x, int y, int z, ItemStack *previewSlots, bool bound) {
  (void)game; (void)previewSlots;
  Gui_AddMachineFluidStorages(scr, l, bound ? w : NULL, x,y,z, m, bound);
}

static bool DrumInteract(struct World *w, int x, int y, int z, struct GameState *game) {
  const MachineDef *m = Machine_Find("drum");
  World_BlockStateEnsureFluids(w,x,y,z,1);
  GuiLayout l = Gui_MakeLayout(game->w, game->h);
  GuiScreen_Clear(&game->gui);
  GuiScreen_Init(&game->gui, l.panelX, l.panelY, l.panelW, l.panelH, m?m->name:"Drum");
  if (m && m->buildGuiSlots) m->buildGuiSlots(&game->gui, &l, game, m, w, x,y,z, NULL, true);
  Gui_AppendInventory(&game->gui, game->mainInv, 36, l.mainX, l.mainY, l.slotSize, l.pad);
  game->guiOpen = true; game->invOpen = true; game->guiBlockX=x; game->guiBlockY=y; game->guiBlockZ=z;
  return true;
}

REGISTER_MACHINE(
    drum, "Drum",
    (.id = "drum", .name = "Drum", .inputSlots = 0, .outputSlots = 0,
     .slotCount = 0, .fluidTankCount = 1,
     .fluidTanks = {{.capacity=DRUM_CAPACITY,.input=true,.output=true}},
     .buildGuiSlots = DrumBuildGuiSlots),
    (.name = "Drum",
     .tex = BLOCK_TEX_TB("assets/block/storage/drums/drum/top.png",
                         "assets/block/storage/drums/drum/side.png"),
     .solid = true, .transparent = true, .drop = "Drum",
     .onPlaced = DrumOnPlaced, .onLoad = DrumOnLoad, .onInteract = DrumInteract,
     .fluidPortCount = 1,
     .fluidPorts = {{.tank=0,.capacity=DRUM_CAPACITY,.canFill=true,.canDrain=true}}));
