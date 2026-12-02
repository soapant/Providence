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

typedef struct {
    ItemStack *in;
    ItemStack *fuel;
    ItemStack *out;
} FurnaceSlots;

static bool FurnaceSlots_Get(BlockState *st, FurnaceSlots *s) {
    if (!BlockState_EnsureSlots(st, FURNACE_TOTAL_SLOTS)) return false;
    s->in = BlockState_Slot(st, FURNACE_INPUT_SLOT);
    s->fuel = BlockState_Slot(st, FURNACE_FUEL_SLOT);
    s->out = BlockState_Slot(st, FURNACE_OUTPUT_SLOT);
    return s->in != NULL && s->fuel != NULL && s->out != NULL;
}

static void FurnaceTick(struct World *w, int x, int y, int z, BlockId id, uint64_t tickTime) {
    (void)id; (void)tickTime;
    BlockState *st = World_GetBlockState(w, x, y, z);
    FurnaceSlots s;
    if (st == NULL || !FurnaceSlots_Get(st, &s)) return;

    bool changed = false;
    const Recipe *r = Recipes_MatchSlots(RECIPE_MACHINE_FURNACE, s.in, 1);
    bool fuelOk = s.fuel->count > 0 && Item_HasTag(s.fuel->id, FURNACE_FUEL_TAG);
    bool canOutput = false;
    if (r != NULL) {
        int maxs = Item_Get(r->result.id)->maxStack;
        canOutput = s.out->count == 0 || (s.out->id == r->result.id && s.out->count + r->result.count <= maxs);
    }

    if (r != NULL && fuelOk && canOutput) {
        unsigned int time = r->time > 0 ? r->time : FURNACE_TIME;
        st->progress++;
        changed = true;
        if ((unsigned int)st->progress >= time) {
            st->progress = 0;
            Recipes_ConsumeSlots(r, s.in, 1);
            if (--s.fuel->count == 0) s.fuel->id = 0;
            if (s.out->count == 0) { s.out->id = r->result.id; s.out->count = r->result.count; }
            else s.out->count = (uint8_t)(s.out->count + r->result.count);
        }
    } else if (st->progress != 0) {
        st->progress = 0;
        changed = true;
    }

    if (changed) World_Remesh(w, x, y, z);
}

static bool FurnaceInteract(struct World *w, int x, int y, int z, struct GameState *game) {
    BlockState *st = World_EnsureBlockState(w, x, y, z);
    FurnaceSlots s;
    if (st == NULL || !FurnaceSlots_Get(st, &s)) return false;

    const MachineDef *m = Machine_Find("furnace");
    const char *fuelTag = (m != NULL && FURNACE_FUEL_SLOT < m->slotCount && m->slots[FURNACE_FUEL_SLOT].acceptTag != NULL)
        ? m->slots[FURNACE_FUEL_SLOT].acceptTag : FURNACE_FUEL_TAG;

    const int slotSize = 64, pad = 4;
    int panelW = 9 * (slotSize + pad) + pad + pad * 2;
    int panelH = 4 * (slotSize + pad) + 3 * (slotSize + pad) + pad * 2 + 60;
    Gui_OpenBlock(game, x, y, z, "Furnace", panelW, panelH);
    GuiScreen *scr = &game->gui;
    scr->showItemList = true;

    int fx = scr->panelX + pad + 250;
    int fy = scr->panelY + pad - 50;
    Gui_AddSlotEx(scr, (Rectangle){ (float)fx, (float)(fy + slotSize + pad), (float)slotSize, (float)slotSize }, s.in, GUI_SLOT_BLOCK, FURNACE_INPUT_SLOT, false, NULL);
    Gui_AddSlotEx(scr, (Rectangle){ (float)fx, (float)(fy + 2 * (slotSize + pad)), (float)slotSize, (float)slotSize }, s.fuel, GUI_SLOT_BLOCK, FURNACE_FUEL_SLOT, false, fuelTag);
    Gui_AddSlotEx(scr, (Rectangle){ (float)(fx + slotSize + pad + 20), (float)(fy + slotSize + pad + 30), (float)slotSize, (float)slotSize }, s.out, GUI_SLOT_OUTPUT, FURNACE_OUTPUT_SLOT, true, NULL);

    int mainX = scr->panelX + pad;
    int mainY = fy + 3 * (slotSize + pad) + 32;
    Gui_AppendInventory(scr, game->mainInv, 36, mainX, mainY, slotSize, pad);
    return true;
}

REGISTER_MACHINE(furnace,
    BLOCK_FURNACE,
    (
        .id = "furnace",
        .name = "Furnace",
        .inputSlots = 1,
        .outputSlots = 1,
        .slotCount = 3,
        .slots = {
            [FURNACE_INPUT_SLOT]  = { .role = MACHINE_SLOT_INPUT },
            [FURNACE_FUEL_SLOT]   = { .role = MACHINE_SLOT_AUX, .acceptTag = FURNACE_FUEL_TAG },
            [FURNACE_OUTPUT_SLOT] = { .role = MACHINE_SLOT_OUTPUT, .takeOnly = true },
        }
    ),
    (
        .name = "Furnace",
        .tex = BLOCK_TEX_TBF("assets/block/furnace_top.png", "assets/block/furnace_side.png", "assets/block/furnace_front.png"),
        .solid = true,
        .hardness = 3.5f,
        .drop = BLOCK_FURNACE,
        .tick = FurnaceTick,
        .tickInterval = 1,
        .tickOnPlace = true,
        .onInteract = FurnaceInteract,
        .onBroken = MachineOnBroken,
        .machine = "furnace"
    )
);
