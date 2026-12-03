#include "block.h"
#include "recipes.h"
#include "world.h"
#include "items.h"
#include "fluids.h"

#define TANK_CAPACITY 8000u

static void TankOnPlaced(struct World *w, int x, int y, int z, BlockId id, BlockId oldId) {
    (void)id; (void)oldId;
    World_BlockStateEnsureFluids(w, x, y, z, 1);
    World_BlockStateSetFluid(w, x, y, z, 0, FLUID_NONE, 0, TANK_CAPACITY);
}

REGISTER_MACHINE(tank,
    BLOCK_TANK,
    (
        .id = "tank",
        .name = "Tank",
        .inputSlots = 0,
        .outputSlots = 0,
        .slotCount = 0
    ),
    (
        .name = "Tank",
        .tex = BLOCK_TEX_ALL("assets/block/glass.png"),
        .solid = true,
        .transparent = true,
        .drop = BLOCK_TANK,
        .onPlaced = TankOnPlaced
    )
);
