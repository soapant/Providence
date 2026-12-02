#include "block.h"
#include "recipes.h"
#include "world.h"
#include "gui.h"
#include "game.h"
#include "items.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define FURNACE_INPUT_SLOT 0
#define FURNACE_FUEL_SLOT 1
#define FURNACE_OUTPUT_SLOT 2
#define FURNACE_TOTAL_SLOTS 3
#define FURNACE_FUEL_TAG "fuel"
#define FURNACE_TIME 40

static void FurnaceTick(struct World *w, int x, int y, int z, BlockId id, uint64_t tickTime) {
    (void)id; (void)tickTime;

    BlockState *st = World_GetBlockState(w, x, y, z);
    if (st == NULL) return;
    while (st->slotCount < FURNACE_TOTAL_SLOTS) BlockState_AddSlot(st, 0, 0);

    ItemStack grid[9] = {0};
    grid[0] = st->slots[FURNACE_INPUT_SLOT];
    const Recipe *r = Recipes_Match(RECIPE_MACHINE_FURNACE, grid);

    bool fuelOk = st->slots[FURNACE_FUEL_SLOT].count > 0 && Item_HasTag(st->slots[FURNACE_FUEL_SLOT].id, FURNACE_FUEL_TAG);

    bool canOutput = false;
    if (r != NULL) {
        ItemStack *out = &st->slots[FURNACE_OUTPUT_SLOT];
        int maxs = Item_Get(r->result.id)->maxStack;
        if (out->count == 0 || (out->id == r->result.id && out->count + r->result.count <= maxs)) canOutput = true;
    }

    if (r != NULL && fuelOk && canOutput) {
        unsigned int time = r->time > 0 ? r->time : FURNACE_TIME;
        st->progress++;
        if ((unsigned int)st->progress >= time) {
            st->progress = 0;
            ItemStack inGrid[9] = {0};
            inGrid[0] = st->slots[FURNACE_INPUT_SLOT];
            Recipes_Consume(r, inGrid);
            st->slots[FURNACE_INPUT_SLOT] = inGrid[0];
            st->slots[FURNACE_FUEL_SLOT].count--;
            if (st->slots[FURNACE_FUEL_SLOT].count == 0) st->slots[FURNACE_FUEL_SLOT].id = 0;
            ItemStack *out = &st->slots[FURNACE_OUTPUT_SLOT];
            int maxs = Item_Get(r->result.id)->maxStack;
            if (out->count == 0) { out->id = r->result.id; out->count = r->result.count; }
            else if (out->id == r->result.id && out->count + r->result.count <= maxs) out->count = (uint8_t)(out->count + r->result.count);
        }
    } else {
        st->progress = 0;
    }
    World_Remesh(w, x, y, z);
}

static bool FurnaceInteract(struct World *w, int x, int y, int z, struct GameState *game) {
    BlockState *st = World_EnsureBlockState(w, x, y, z);
    if (st != NULL) while (st->slotCount < FURNACE_TOTAL_SLOTS) BlockState_AddSlot(st, 0, 0);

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
    scr->slots[scr->slotCount - 1].acceptTag = FURNACE_FUEL_TAG;
    { const MachineDef *fm = Machine_Find("furnace");
      if (fm != NULL && FURNACE_FUEL_SLOT < fm->slotCount) scr->slots[scr->slotCount - 1].acceptTag = fm->slots[FURNACE_FUEL_SLOT].acceptTag != NULL ? fm->slots[FURNACE_FUEL_SLOT].acceptTag : FURNACE_FUEL_TAG; }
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
        .tick = FurnaceTick,
        .tickInterval = 1,
        .tickOnPlace = true,
        .randomTick = NULL,
        .onNeighborChanged = NULL,
        .tickOnNeighborChange = false,
        .onInteract = FurnaceInteract,
        .onBroken = MachineOnBroken,
        .onRemoved = NULL,
        .onPlaced = NULL,
        .machine = "furnace",
    }),
    ((MachineDef){
        .id = "furnace",
        .name = "Furnace",
        .inputSlots = 1,
        .outputSlots = 1,
        .slotCount = 3,
        .slots = {
            [FURNACE_INPUT_SLOT] = { .role = MACHINE_SLOT_INPUT },
            [FURNACE_FUEL_SLOT]  = { .role = MACHINE_SLOT_AUX, .acceptTag = FURNACE_FUEL_TAG },
            [FURNACE_OUTPUT_SLOT] = { .role = MACHINE_SLOT_OUTPUT, .takeOnly = true },
        },
    })
);
