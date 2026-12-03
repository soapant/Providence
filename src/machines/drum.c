#include "block.h"
#include "recipes.h"
#include "world.h"
#include "items.h"
#include "fluids.h"

#define DRUM_CAPACITY 8000u

static void DrumOnPlaced(struct World *w, int x, int y, int z, BlockId id, BlockId oldId) {
    (void)id; (void)oldId;
    World_BlockStateEnsureFluids(w, x, y, z, 1);
    World_BlockStateSetFluid(w, x, y, z, 0, FLUID_NONE, 0, DRUM_CAPACITY);
}

REGISTER_MACHINE(drum,
    BLOCK_DRUM,
    (
        .id = "drum",
        .name = "Drum",
        .inputSlots = 0,
        .outputSlots = 0,
        .slotCount = 0
    ),
    (
        .name = "Drum",
        .tex = BLOCK_TEX_TB("assets/block/storage/drums/drum/top.png","assets/block/storage/drums/drum/side.png"),
        .solid = true,
        .transparent = true,
        .drop = BLOCK_DRUM,
        .onPlaced = DrumOnPlaced
    )
);
