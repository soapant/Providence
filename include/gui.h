#pragma once
#include "items.h"
#include "block.h"
#include "deps/raylib.h"
#include <stdbool.h>

#define GUI_TITLE_MAX 64

typedef enum {
    GUI_SLOT_NONE = 0,
    GUI_SLOT_SHARED,
    GUI_SLOT_BLOCK,
    GUI_SLOT_OUTPUT,
    GUI_SLOT_CRAFT_INPUT,
    GUI_SLOT_CRAFT_OUTPUT,
    GUI_SLOT_CRAFT_OUTPUT_TABLE,
} GuiSlotBind;

typedef struct {
    Rectangle rect;
    ItemStack *stack;
    int bind;
    int index;
    bool takeOnly;
} GuiSlot;

typedef struct GuiScreen {
    GuiSlot *slots;
    int slotCount;
    int slotCap;
    int panelX, panelY, panelW, panelH;
    char title[GUI_TITLE_MAX];
    void *ctx;
} GuiScreen;

void GuiScreen_Init(GuiScreen *screen, int panelX, int panelY, int panelW, int panelH, const char *title);
void GuiScreen_Clear(GuiScreen *screen);
void GuiScreen_Free(GuiScreen *screen);
int  Gui_AddSlot(GuiScreen *screen, Rectangle rect, ItemStack *stack, int bind, int index, bool takeOnly);
int  Gui_AddSlotGrid(GuiScreen *screen, int x, int y, int cols, int rows, int slotSize, int pad, ItemStack *base, int bind, int startIndex);
int  Gui_AppendInventory(GuiScreen *screen, ItemStack *mainInv, int count, int x, int y, int slotSize, int pad);
GuiSlot *Gui_HitTest(GuiScreen *screen, Vector2 mouse, int *outIndex);
void GuiSlot_Click(GuiSlot *slot, ItemStack *cursor);
void DrawStackIcon(const ItemStack *st, float x, float y, float size);
void GuiScreen_Draw(GuiScreen *screen, ItemStack *cursor);
Model Drop_GetCubeModel(BlockId bid);
