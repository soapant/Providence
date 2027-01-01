#pragma once
#include "items.h"
#include "fluids.h"
#include "deps/raylib.h"
#include <stdbool.h>

struct MachineDef;
struct BlockState;
struct World;

typedef enum UiPanelKind {
  UI_PANEL_MAIN = 0,
  UI_PANEL_SLOT,
  UI_PANEL_TARGET_INFO,
  UI_PANEL_SEARCH,
  UI_PANEL_FLUID_SLOT,
} UiPanelKind;

Font Ui_Font(void);
void Ui_DrawTooltipPanel(Rectangle r);
void Gui_QueueTooltip(Rectangle rect, const char *const *lines,
                      const Color *colors, int count);
void Gui_FlushTooltips(void);
float Ui_MeasureTextMarkup(const char *text, float fontSize);
void Ui_DrawTextMarkup(const char *text, Vector2 pos, float fontSize,
                       Color base);
float Ui_Scale(int size);
float Ui_WheelMove(void);
void Ui_WheelFrameReset(void);
void Ui_InitFont(void);
void Ui_UnloadFont(void);
int Search_MatchRank(const char *hay, const char *needle);
void Ui_DrawPanel(UiPanelKind kind, Rectangle dst, Color tint);
Color Ui_Tint(bool highlighted);

#define GUI_TITLE_MAX 64

#define GUI_SLOT_SIZE 64
#define GUI_SLOT_PAD 4

#define GUI_SLOT_FLAG_NONE 0u
#define GUI_SLOT_FLAG_TAKE_ONLY (1u << 0)
#define GUI_SLOT_FLAG_OUTPUT (1u << 1)
#define GUI_SLOT_FLAG_GHOST (1u << 2)
#define GUI_SLOT_FLAG_NO_QUICK (1u << 3)
#define GUI_SLOT_FLAG_ITEM_LIST (1u << 4)
#define GUI_SLOT_FLAG_FLUID_LIST (1u << 5)
#define GUI_SLOT_FLAG_FLUID_TANK (1u << 6)
#define GUI_SLOT_FLAG_HISTORY (1u << 7)
#define GUI_SLOT_FLAG_INFO (1u << 8)
#define GUI_SLOT_FLAG_CONTAINER (1u << 9)
#define GUI_SLOT_FLAG_BOOKMARK (1u << 10)

typedef struct {
  ItemId id;
  uint64_t need;
  const char *tag;
  bool tool;
} ChainRawEntry;

#define CHAIN_RAW_MAX 512
#define GUI_TOOLTIP_EXTRA_LINES 512
#define GUI_TOOLTIP_EXTRA_BYTES 8192

struct GameState;
void RecipeView_OpenTarget(struct GameState *game, ItemId item, FluidId fluid,
                           int mode);
bool ChainCraft(struct GameState *game, ItemId id, uint32_t amount);
void PullChainFromNearby(struct GameState *game, ItemId id, uint32_t amount);
uint64_t PullItemFromNearby(struct GameState *game, ItemId id);
uint64_t PullFluidCellsFromNearby(struct GameState *game, FluidId fluid);
uint64_t PullItemFromNearbyToHotbar(struct GameState *game, ItemId id);
uint64_t PushItemToNearby(struct GameState *game, ItemId id, uint64_t amount);
int ChainRawCost(ItemId id, uint64_t amount, ChainRawEntry *out, int max);
int ChainRawCostEx(ItemId id, uint64_t amount, const ItemStack *have,
                   int haveCount, const ItemStack *prefer, int preferCount,
                   ChainRawEntry *out, int max);

#define GUI_MOUSE_LEFT 0
#define GUI_MOUSE_RIGHT 1
#define GUI_MOUSE_MIDDLE 2

#define ITEM_LIST_COLS 9
#define ITEM_LIST_ROWS 12
#define ITEM_LIST_ENTRY_ITEM 0
#define ITEM_LIST_ENTRY_FLUID 1

typedef struct GuiSlot GuiSlot;
typedef struct GuiScreen GuiScreen;

typedef void (*GuiSlotHoverFn)(GuiSlot *slot, GuiScreen *screen, void *user);
typedef void (*GuiSlotClickFn)(GuiSlot *slot, ItemStack *cursor, int button,
                               GuiScreen *screen, void *user);
typedef bool (*GuiSlotWheelFn)(GuiSlot *slot, int dir, GuiScreen *screen);

struct GuiSlot {
  Rectangle rect;
  ItemStack *stack;
  ItemStack ghost;
  FluidStack ghostFluid;
  FluidId fluidEntry;
  ItemStack worldCache;
  unsigned flags;
  int index;
  int listEntry;
  void *user;
  GuiSlotHoverFn onHover;
  GuiSlotClickFn onClick;
  GuiSlotWheelFn onWheel;
  const char *acceptTag;
  struct World *world;
  int wx, wy, wz, wslot;
  bool worldBound;
  int fluidTank;
  U128 fluidCapacity;
  bool scrolled;
  const char *cornerText;
};

struct GuiScreen {
  GuiSlot *slots;
  int slotCount;
  int slotCap;
  int panelX, panelY, panelW, panelH;
  int contentY, mainY;
  char title[GUI_TITLE_MAX];
  int screenKind;
  void *ctx;
  char search[64];
  const char *searchPlaceholder;
  bool searchActive;
  bool searchSelectAll;
  bool showSearch;
  Rectangle searchRect;
  ItemStack *itemList;
  unsigned char *itemListKind;
  bool itemListBorrowed;
  int itemListCap;
  int itemListCount;
  int itemListScroll;
  bool showItemList;
  void (*onDraw)(GuiScreen *screen, void *user);
  struct World *boundWorld;
  int boundX, boundY, boundZ;
  bool bound;
  bool detached;
  int machineIndex;
  bool hasScrollArea;
  bool scrollBuilding;
  Rectangle scrollRect;
  int scrollY;
  int scrollMax;
  int scrollContentH;
};

void GuiScreen_Init(GuiScreen *screen, int panelX, int panelY, int panelW,
                    int panelH, const char *title);
void GuiScreen_Clear(GuiScreen *screen);
void GuiScreen_Free(GuiScreen *screen);
int Gui_AddSlot(GuiScreen *screen, Rectangle rect, ItemStack *stack,
                unsigned flags, int index);
int Gui_AddSlotEx(GuiScreen *screen, Rectangle rect, ItemStack *stack,
                  unsigned flags, int index, const char *acceptTag);
int Gui_AddMachineSlotBound(GuiScreen *screen, Rectangle rect,
                            const struct MachineDef *m, int slotIdx);
int Gui_AddMachineSlot(GuiScreen *screen, Rectangle rect,
                       const struct MachineDef *m, int slotIdx,
                       ItemStack *previewSlots, bool bound);
void Gui_BeginScrollArea(GuiScreen *screen, Rectangle viewport);
void Gui_EndScrollArea(GuiScreen *screen);
void Gui_UpdateScroll(GuiScreen *screen, Vector2 mouse);
int Gui_AddMachineSlotsScrolled(GuiScreen *screen, const struct MachineDef *m,
                                ItemStack *previewSlots, bool bound,
                                Rectangle viewport);

typedef struct GuiLayout {
  int slotSize;
  int pad;
  int panelX, panelY, panelW, panelH;
  int contentX, contentY;
  int mainX, mainY;
} GuiLayout;

GuiScreen *Gui_Open(struct GameState *game, const char *title);
bool Gui_OpenItemContainer(struct GameState *game, const char *title,
                           ItemStack *slots, int slotCount, int cols,
                           int screenKind);
int Gui_AddFilterGrid(GuiScreen *scr, int x, int y, int cols, int rows,
                      int slotSize, int pad, bool fluid);
GuiLayout Gui_MakeLayout(int screenW, int screenH);
void Gui_AddSearchBox(GuiScreen *screen, const GuiLayout *l);
void GuiLayout_FitMachine(GuiLayout *l, const struct MachineDef *m,
                          int screenH);
void Gui_DrawRecipeArrow(GuiScreen *screen, void *user);
Rectangle Gui_RecipeArrowRect(const GuiScreen *screen);
Rectangle Gui_MachineModeRect(const GuiScreen *screen, int mode);
Rectangle Gui_MachineStripLeftRect(const GuiLayout *l, float y);
Rectangle Gui_MachineStripRightRect(const GuiLayout *l, float y);
Rectangle Gui_MachineStripBlockRect(const GuiLayout *l, float y, int index);
int Gui_MachineStripVisibleCount(const GuiLayout *l, int count);
void Gui_DrawMachineMode(GuiScreen *screen, int mode);
void Gui_DrawMachineBadge(GuiScreen *screen, const char *text);
void Gui_DrawMultiblockControllerInfo(GuiScreen *screen,
                                      const struct MachineDef *m);
Rectangle Gui_ProvidenceSlotRect(GuiScreen *screen, GuiLayout *l,
                                 const struct MachineDef *m);
int Gui_AddProvidenceSlot(GuiScreen *screen, GuiLayout *l,
                          const struct MachineDef *m, ItemStack *previewSlots,
                          bool bound);
int Gui_AddMachineDefaultSlots(GuiScreen *screen, GuiLayout *l,
                               const struct MachineDef *m,
                               ItemStack *previewSlots, bool bound);
void GuiScreen_BindWorld(GuiScreen *screen, struct World *world, int x, int y,
                         int z);
bool GuiSlot_Fluid(GuiSlot *slot, FluidStack *out, U128 *capacity);
int Gui_AddFluidStorage(GuiScreen *screen, Rectangle rect, int tank,
                        U128 capacity);
int Gui_AddMachineFluidStorages(GuiScreen *screen, GuiLayout *l,
                                const struct MachineDef *m);
bool Gui_OpenMachine(struct GameState *game, struct World *w, int x, int y,
                     int z, const struct MachineDef *m);
int Gui_AddSlotGrid(GuiScreen *screen, int x, int y, int cols, int rows,
                    int slotSize, int pad, ItemStack *base, unsigned flags,
                    int startIndex);
int Gui_AppendInventory(GuiScreen *screen, ItemStack *mainInv, int count, int x,
                        int y, int slotSize, int pad);
GuiSlot *Gui_HitTest(GuiScreen *screen, Vector2 mouse, int *outIndex);
ItemStack Gui_GetSlotStack(GuiSlot *slot);
void GuiSlot_Click(GuiSlot *slot, ItemStack *cursor, int button,
                   GuiScreen *screen);
void FormatCount(char *buf, int cap, U128 v);
void Gui_MoveStackInto(GuiSlot *srcSlot, GuiSlot *slots, int n, GuiSlot *skip);
void DrawStackIcon(const ItemStack *st, float x, float y, float size,
                   bool allowFullDurabilityBar);
void DrawStackIconSmooth(const ItemStack *st, float x, float y, float size,
                         bool allowFullDurabilityBar);
void DrawStackIconPrepare(const ItemStack *st);
void DrawFluidIcon(FluidId id, Rectangle dst);
void DrawItemWorld(const ItemStack *st, Camera3D camera, Vector3 pos,
                   float rot);
void GuiScreen_Draw(GuiScreen *screen, ItemStack *cursor);
Model Drop_GetBlockModel(uint16_t bid);
