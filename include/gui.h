#pragma once
#include "items.h"

Font Ui_Font(void);
float Ui_Scale(int size);
void Ui_InitFont(void);
void Ui_UnloadFont(void);
#include "block.h"
#include "deps/raylib.h"
#include <stdbool.h>

struct MachineDef;
struct BlockState;

#define GUI_TITLE_MAX 64

typedef enum {
    GUI_SLOT_NONE = 0,
    GUI_SLOT_SHARED,
    GUI_SLOT_BLOCK,
    GUI_SLOT_OUTPUT,
    GUI_SLOT_CRAFT_INPUT,
    GUI_SLOT_CRAFT_OUTPUT,
    GUI_SLOT_CRAFT_OUTPUT_TABLE,
    GUI_SLOT_ITEM_LIST,
} GuiSlotBind;

#define GUI_MOUSE_LEFT   0
#define GUI_MOUSE_RIGHT  1
#define GUI_MOUSE_MIDDLE 2

#define ITEM_LIST_COLS 9
#define ITEM_LIST_ROWS 15
#define ITEM_LIST_MAX  (ITEM_LIST_COLS * ITEM_LIST_ROWS)

typedef struct GuiSlot GuiSlot;
typedef struct GuiScreen GuiScreen;

typedef void (*GuiSlotHoverFn)(GuiSlot *slot, GuiScreen *screen, void *user);
typedef void (*GuiSlotClickFn)(GuiSlot *slot, int button, GuiScreen *screen, void *user);

struct GuiSlot {
    Rectangle rect;
    ItemStack *stack;
    int bind;
    int index;
    bool takeOnly;
    void *user;
    GuiSlotHoverFn onHover;
    GuiSlotClickFn onClick;
    const char *acceptTag;
};

struct GuiScreen {
    GuiSlot *slots;
    int slotCount;
    int slotCap;
    int panelX, panelY, panelW, panelH;
    char title[GUI_TITLE_MAX];
    void *ctx;
    char search[64];
    bool searchActive;
    bool showSearch;
    Rectangle searchRect;
    ItemStack itemList[ITEM_LIST_MAX];
    int itemListCount;
    int itemListScroll;
    bool showItemList;
    void (*onDraw)(GuiScreen *screen, void *user);
};

void GuiScreen_Init(GuiScreen *screen, int panelX, int panelY, int panelW, int panelH, const char *title);
void GuiScreen_Clear(GuiScreen *screen);
void GuiScreen_Free(GuiScreen *screen);
int  Gui_AddSlot(GuiScreen *screen, Rectangle rect, ItemStack *stack, int bind, int index, bool takeOnly);
int  Gui_AddSlotEx(GuiScreen *screen, Rectangle rect, ItemStack *stack, int bind, int index, bool takeOnly, const char *acceptTag);
int  Gui_AddMachineSlot(GuiScreen *screen, Rectangle rect, struct BlockState *st, const struct MachineDef *m, int slotIdx);
void Gui_OpenBlock(struct GameState *game, int x, int y, int z, const char *title, int panelW, int panelH);
int  Gui_AddSlotGrid(GuiScreen *screen, int x, int y, int cols, int rows, int slotSize, int pad, ItemStack *base, int bind, int startIndex);
int  Gui_AppendInventory(GuiScreen *screen, ItemStack *mainInv, int count, int x, int y, int slotSize, int pad);
int  Gui_AddItemListPanel(GuiScreen *screen, int x, int y, int slotSize, int pad);
GuiSlot *Gui_HitTest(GuiScreen *screen, Vector2 mouse, int *outIndex);
void GuiSlot_Click(GuiSlot *slot, ItemStack *cursor, int button, GuiScreen *screen);
void Gui_MoveStackInto(ItemStack *src, GuiSlot *slots, int n, GuiSlot *skip, int bindFilter);
void DrawStackIcon(const ItemStack *st, float x, float y, float size);
void GuiScreen_Draw(GuiScreen *screen, ItemStack *cursor);
Model Drop_GetCubeModel(BlockId bid);
