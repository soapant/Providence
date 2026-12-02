#include "block.h"
#include "recipes.h"
#include "world.h"
#include "gui.h"
#include "game.h"
#include <stdbool.h>
#include <stddef.h>

static bool FurnaceInteract(struct World *w, int x, int y, int z, struct GameState *game) {
    BlockState *st = World_EnsureBlockState(w, x, y, z);
    if (st != NULL) while (st->slotCount < 3) BlockState_AddSlot(st, 0, 0);

    const int slotSize = 64, pad = 4;
    int panelW = 9 * (slotSize + pad) + pad + pad * 2;
    int panelH = 4 * (slotSize + pad) + 3 * (slotSize + pad) + pad * 2 + 60;
    int panelX = (game->w - panelW) / 2;
    int panelY = (game->h - panelH) / 2;

    GuiScreen *scr = &game->gui;
    GuiScreen_Clear(scr);
    GuiScreen_Init(scr, panelX, panelY, panelW, panelH, "Furnace");
    scr->showItemList = true;

    int fx = panelX + pad + 250;
    int fy = panelY + pad - 50;
    Gui_AddSlot(scr, (Rectangle){ (float)fx, (float)(fy + slotSize + pad), (float)slotSize, (float)slotSize }, st != NULL ? &st->slots[0] : NULL, GUI_SLOT_BLOCK, 0, false);
    Gui_AddSlot(scr, (Rectangle){ (float)fx, (float)(fy + 2 * (slotSize + pad)), (float)slotSize, (float)slotSize }, st != NULL ? &st->slots[1] : NULL, GUI_SLOT_BLOCK, 1, false);
    scr->slots[scr->slotCount - 1].acceptTag = "fuel";
    Gui_AddSlot(scr, (Rectangle){ (float)(fx + slotSize + pad + 20), (float)(fy + slotSize + pad + 30), (float)slotSize, (float)slotSize }, st != NULL ? &st->slots[2] : NULL, GUI_SLOT_OUTPUT, 2, true);

    int mainX = panelX + pad;
    int mainY = fy + 3 * (slotSize + pad) + 32;
    Gui_AppendInventory(scr, game->mainInv, 36, mainX, mainY, slotSize, pad);

    game->guiOpen = true;
    game->invOpen = true;
    game->guiBlockX = x; game->guiBlockY = y; game->guiBlockZ = z;
    EnableCursor();
    return true;
}

REGISTER_MACHINE(furnace,
    BLOCK_FURNACE,
    ((BlockDef){
        .name = "Furnace",
        .tex = BLOCK_TEX_TBF("assets/block/furnace_top.png", "assets/block/furnace_side.png", "assets/block/furnace_front.png"),
        .solid = true,
        .transparent = false,
        .hardness = 3.5f,
        .drop = BLOCK_FURNACE,
        .light = 0,
        .tick = MachineTick,
        .tickInterval = 1,
        .tickOnPlace = true,
        .randomTick = NULL,
        .onNeighborChanged = NULL,
        .tickOnNeighborChange = false,
        .onInteract = FurnaceInteract,
        .machine = "furnace",
    }),
    ((MachineDef){
        .id = "furnace",
        .name = "Furnace",
        .inputSlots = 1,
        .outputSlots = 1,
        .fuelSlot = 1,
        .fuelTag = "fuel",
        .time = 40,
        .manual = false,
    })
);
