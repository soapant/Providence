#include "block.h"
#include "recipes.h"
#include "machines.h"
#include "gui.h"
#include "game.h"

#define DRUM_CAPACITY 8000u

REGISTER_MACHINE(
    drum, "Drum",
    (.id = "drum", .name = "Drum", .fluidTankCount = 1,
     .fluidTanks = {{.capacity=DRUM_CAPACITY,.input=true,.output=true}}),
    (.name = "Drum",
     .tex = BLOCK_TEX_TB("assets/block/storage/drums/drum/top.png",
                         "assets/block/storage/drums/drum/side.png"),
     .solid = true, .transparent = true, .drop = "Drum",
     .onInteract = MachineInteractDefault,
     .fluidPortCount = 1,
     .fluidPorts = {{.tank=0,.capacity=DRUM_CAPACITY,.canFill=true,.canDrain=true}}));
