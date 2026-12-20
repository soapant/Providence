#pragma once
#include "ui_inventory.h"
#include "gui.h"
#include "capability.h"
#include "recipes.h"
#include "recipe_info.h"
#include "machines.h"
#include "fluids.h"
#include "game.h"
#include <string.h>
#include <strings.h>
#include <ctype.h>
#include <stdlib.h>
#include <stdio.h>

typedef struct {
  bool worldBound;
  ItemStack *stack;
  struct World *world;
  int wx, wy, wz, wslot;
} LmbDragRef;

typedef struct {
  char key[192];
  ItemId *ids;
  int count;
} TagMatchCacheEntry;

typedef bool (*TagMatchPred)(ItemId id, const void *ud);

extern Rectangle itemPullBtnRect;
extern LmbDragRef lmbDragRefs[128];
extern int lmbDragCount;
extern bool lmbDragPendingClick;

uint64_t ItemMaxStack(ItemId id);
FluidId SlotFluid(GuiSlot *sl);
bool StacksMatch(ItemStack a, ItemStack b);
bool CanAddToInventory(const ItemStack *inv, int n, ItemStack item);
void InvTransferInto(ItemStack *inv, int n, ItemStack *item);
bool AddToInventory(ItemStack *inv, int n, ItemStack item);
bool InvFluidCellClick(GameState *game, GuiSlot *sl, bool leftPressed,
                       bool rightPressed);
void QuickMove(GameState *game, GuiSlot *sl, GuiScreen *screen);
void UpdateCraftingOutput(GuiScreen *screen, GameState *game);
void BuildInventoryScreen(GameState *game, GuiScreen *screen);
ItemId ResolveItemPullTarget(const char *query);
int ItemListHistoryY(int panelY);
void BuildItemListScreen(GameState *game, GuiScreen *screen);
void BuildBookmarkListScreen(GameState *game, GuiScreen *screen);
int RecipeView_Indices(GameState *game, int *out, int max);
bool RecipeView_HistoryGo(GameState *game, int delta);
bool RecipeView_OpenMachine(GameState *game, const MachineDef *m);
void RecipeView_OpenTarget(GameState *game, ItemId item, FluidId fluid,
                           int mode);
void RecipeView_BookmarkTarget(GameState *game, ItemId item, FluidId fluid);
void BookmarkSweepReset(void);
bool BookmarkSweepConsume(ItemId item, FluidId fluid);
void UiSortForSlot(GameState *game, GuiSlot *slot);
bool RecipeView_SlotTarget(GuiSlot *sl, GuiScreen *slScreen, ItemId *item,
                           FluidId *fluid);
bool TagMatchPredIngredient(ItemId id, const void *ud);
TagMatchCacheEntry TagMatchGet(const char *key, uint8_t techTier,
                               TagMatchPred pred, const void *ud);
void IngredientMatchKey(const Ingredient *ing, char *out, size_t cap);
void RecipeViewFillSlots(const Recipe *r, const MachineDef *m, ItemStack *slots,
                         uint8_t techTier);
void RecipeViewMarkChances(const Recipe *r, const MachineDef *m,
                           GuiScreen *preview);
void RecipeViewFillTanks(const Recipe *r, const MachineDef *m,
                         GuiScreen *preview);
ItemId RecipeView_MachineBlockItem(const char *machineId);
bool RecipeViewBuildFilteredDef(const Recipe *r, const MachineDef *m,
                                const ItemStack *slots, MachineDef *outDef,
                                MachineSlot *outSlots,
                                MachineFluidTankDef *outTanks,
                                ItemStack *outStacks);
U128 RecipeView_InvCountIngredient(GameState *game, const Ingredient *ing);
ItemId RecipeView_FirstInvMatch(GameState *game, const Ingredient *ing,
                                int excludeCraftSlot);
bool RecipeView_SameIngredient(const Ingredient *a, const Ingredient *b);
void DrawPullButton(Rectangle r, bool hot);
uint64_t PullFromNearby(GameState *game, const Recipe *r, bool uncapped);
void PullChainFromNearby(GameState *game, ItemId id, uint32_t amount);
int NearbyItemsGet(GameState *game, const ItemStack **out);
bool RecipeView_CanFill(GameState *game, const Recipe *r, char *missing,
                        size_t missingCap);
bool RecipeView_FillBack(GameState *game, const Recipe *r, bool all,
                         char *missing, size_t missingCap);
void RecipeView_Draw(GameState *game, int w, int h);
bool LmbDragSlotReal(GuiSlot *sl);
bool LmbDragSlotEligible(GuiSlot *sl, ItemStack cursor);
void LmbDragClear(void);
void LmbDragCapture(GuiSlot *sl);
void LmbDragStart(GameState *game, GuiSlot *sl, bool pendingClick);
void LmbDragFinish(GameState *game, GuiScreen **screens, int nScreens);
