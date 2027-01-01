#include "ui/inv_internal.h"
#include "module_init.h"

bool IS_InsertHeld(GameState *game);
bool IS_InsertHeldButton(GameState *game, int button);
bool IS_QuickDeposit(GameState *game, GuiSlot *slot);
bool IS_TerminalGridHit(GameState *game, float x, float y);
bool IS_TerminalExtractToInv(GameState *game, GuiSlot *slot);
bool IS_SlotCraftable(GameState *game, GuiSlot *slot);
bool IS_OpenCraftPopupForSlot(GameState *game, GuiSlot *slot);
#include "colorful.h"
#include "stats.h"
#include <math.h>

static bool CraftingTableInteract(World *world, int x, int y, int z,
                                  GameState *game) {
  (void)world;
  (void)x;
  (void)y;
  (void)z;
  if (game == NULL)
    return false;
  game->invOpen = true;
  Game_EnterGuiMode(game);
  return true;
}

static void UiInventoryInit(void) {
  Block_RegisterInteractHandler("crafting_table", CraftingTableInteract);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, UiInventoryInit);

static void RecordCraftConsume(const ItemStack *before, const ItemStack *after,
                               int n, const ItemStack *output) {
  if (output != NULL && output->id != ITEM_NONE && output->count > 0)
    Stats_RecordItemProduced(output->id, U128_ToU64(output->count));
  for (int i = 0; i < n; i++) {
    if (before[i].id == ITEM_NONE || after[i].count >= before[i].count)
      continue;
    Stats_RecordItemConsumed(before[i].id,
                             U128_ToU64(before[i].count - after[i].count));
  }
}

void UiInventory_Update(GameState *game) {
  static int trackedX = 0, trackedY = 0, trackedZ = 0;
  static bool tracked = false;
  if (game->guiOpen) {
    if (!tracked || trackedX != game->guiBlockX ||
        trackedY != game->guiBlockY || trackedZ != game->guiBlockZ) {
      Machine_ResetTrackedProduction(&game->world, game->guiBlockX,
                                     game->guiBlockY, game->guiBlockZ);
      trackedX = game->guiBlockX;
      trackedY = game->guiBlockY;
      trackedZ = game->guiBlockZ;
      tracked = true;
    }
    World_TrackBlock(&game->world, game->guiBlockX, game->guiBlockY,
                     game->guiBlockZ);
  } else {
    tracked = false;
  }
  if (!game->invOpen) {
    LmbDragClear();
    game->dragBtn = 0;
    game->dragCount = 0;
    game->dragOrigin = NULL;
    return;
  }
  if (!Input_ActionDown(INPUT_BOOKMARK))
    BookmarkSweepReset();
  Vector2 m = GetMousePosition();
  GuiScreen tmp;
  GuiScreen *screen;
  if (game->guiOpen)
    screen = &game->gui;
  else {
    BuildInventoryScreen(game, &tmp);
    screen = &tmp;
  }

  Gui_UpdateScroll(screen, m);
  GuiScreen right;
  GuiScreen left;
  bool hasRight = screen->showItemList;
  if (hasRight) {
    BuildItemListScreen(game, &right);
    BuildBookmarkListScreen(game, &left);
  }
  int hovered = -1;
  GuiScreen *slScreen = screen;
  GuiSlot *sl = Gui_HitTest(screen, m, &hovered);
  if (sl == NULL && hasRight) {
    sl = Gui_HitTest(&right, m, &hovered);
    slScreen = &right;
  }
  if (sl == NULL && hasRight) {
    sl = Gui_HitTest(&left, m, &hovered);
    slScreen = &left;
  }
  if (game->recipeView.open) {
    GuiLayout l = Gui_MakeLayout(game->w, game->h);
    const MachineDef *pm = Machine_Get(game->gui.machineIndex);
    if (pm != NULL)
      GuiLayout_FitMachine(&l, pm, game->h);
    Rectangle panel = {(float)l.panelX, (float)l.panelY, (float)l.panelW,
                       (float)l.panelH};
    if (CheckCollisionPointRec(m, panel)) {
      sl = NULL;
      hovered = -1;
    }
  }
  if (sl != NULL && !game->guiSearchActive &&
      (Input_ActionPressed(INPUT_PULL_CHAIN) ||
       Input_ActionPressed(INPUT_PUSH_ITEM))) {
    FluidId targetFluid = FLUID_NONE;
    if (sl->flags & (GUI_SLOT_FLAG_FLUID_LIST | GUI_SLOT_FLAG_FLUID_TANK)) {
      FluidStack tfs = {0};
      if (GuiSlot_Fluid(sl, &tfs, NULL))
        targetFluid = tfs.id;
    }
    if (targetFluid == FLUID_NONE) {
      ItemStack hov = Gui_GetSlotStack(sl);
      if (hov.fluid.id != FLUID_NONE && hov.fluid.amount > 0)
        targetFluid = hov.fluid.id;
    }
    if (targetFluid != FLUID_NONE) {
      if (Input_ActionPressed(INPUT_PULL_CHAIN))
        PullFluidCellsFromNearby(game, targetFluid);
    } else {
      ItemStack hov = Gui_GetSlotStack(sl);
      if (hov.id != ITEM_NONE && hov.count > 0) {
        bool ctrlK = Input_ModDown(INPUT_MOD_CTRL);
        bool altK = Input_ModDown(INPUT_MOD_ALT);
        bool shiftK = Input_ModDown(INPUT_MOD_SHIFT);
        bool pKey = Input_ActionPressed(INPUT_PUSH_ITEM);
        bool bookmark =
            (sl->flags & GUI_SLOT_FLAG_BOOKMARK) && sl->listEntry >= 0;
        uint32_t amount = 1;
        if (bookmark) {
          ItemBookmarkEntry *bm = &game->world.itemBookmarks[sl->listEntry];
          if (bm->count > 0)
            amount = bm->count;
        }
        if (pKey) {
          if (ctrlK && shiftK && bookmark) {
            PullChainFromNearby(game, hov.id, amount);
            ChainCraft(game, hov.id, amount);
          }
        } else if (ctrlK && altK)
          ChainCraft(game, hov.id, amount);
        else if (ctrlK && shiftK)
          PullChainFromNearby(game, hov.id, amount);
        else
          PullItemFromNearby(game, hov.id);
      }
    }
  }

  if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && hasRight) {
    int visible = ITEM_LIST_COLS * ITEM_LIST_ROWS;
    int maxPage =
        right.itemListCount > 0 ? (right.itemListCount - 1) / visible : 0;
    Rectangle leftArrow = {(float)(right.panelX + 8), (float)(right.panelY + 4),
                           24, 20};
    Rectangle rightArrow = {(float)(right.panelX + right.panelW - 32),
                            (float)(right.panelY + 4), 24, 20};
    if (CheckCollisionPointRec(m, leftArrow)) {
      game->gui.itemListScroll--;
      if (game->gui.itemListScroll < 0)
        game->gui.itemListScroll = maxPage;
    } else if (CheckCollisionPointRec(m, rightArrow)) {
      game->gui.itemListScroll++;
      if (game->gui.itemListScroll > maxPage)
        game->gui.itemListScroll = 0;
    }
    int bmMaxPage =
        left.itemListCount > 0 ? (left.itemListCount - 1) / visible : 0;
    Rectangle bmLeftArrow = {(float)(left.panelX + 8), (float)(left.panelY + 4),
                             24, 20};
    Rectangle bmRightArrow = {(float)(left.panelX + left.panelW - 32),
                              (float)(left.panelY + 4), 24, 20};
    if (CheckCollisionPointRec(m, bmLeftArrow)) {
      game->guiBookmarkScroll--;
      if (game->guiBookmarkScroll < 0)
        game->guiBookmarkScroll = bmMaxPage;
    } else if (CheckCollisionPointRec(m, bmRightArrow)) {
      game->guiBookmarkScroll++;
      if (game->guiBookmarkScroll > bmMaxPage)
        game->guiBookmarkScroll = 0;
    }
  }
  bool clickedWidget = false;
  if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
    bool inPullBtn = hasRight && CheckCollisionPointRec(m, itemPullBtnRect);
    bool inItemSearch = hasRight && CheckCollisionPointRec(m, right.searchRect);
    bool inSlotSearch = game->guiOpen && game->gui.showSearch &&
                        CheckCollisionPointRec(m, game->gui.searchRect);
    clickedWidget = inPullBtn || inItemSearch || inSlotSearch;
    if (inPullBtn) {
      ItemId target = ResolveItemPullTarget(game->guiSearch);
      if (target != ITEM_NONE)
        PullItemFromNearby(game, target);
      game->guiSearchActive = false;
      game->guiSearchTargetSlots = false;
    } else {
      game->guiSearchActive = inItemSearch || inSlotSearch;
      game->guiSearchTargetSlots = inSlotSearch && !inItemSearch;
    }
    game->guiSearchSelectAll = false;
  }
  {
    bool altK = Input_ModDown(INPUT_MOD_ALT);
    bool ctrlK = Input_ModDown(INPUT_MOD_CTRL);
    float wheel = Ui_WheelMove();
    if (altK && wheel != 0.0f && hasRight) {
      int hv = -1;
      GuiSlot *hsl = Gui_HitTest(&left, m, &hv);
      if (hsl != NULL && hsl->listEntry >= 0) {
        ItemBookmarkEntry *bm = &game->world.itemBookmarks[hsl->listEntry];
        long step = ctrlK ? 64L : 1L;
        long v =
            (long)(bm->count > 0 ? bm->count : 1) +
            (long)(wheel > 0.0f ? 1 : -1) * step * (long)(fabsf(wheel) + 0.5f);
        if (v < 1)
          v = 1;
        if (v > 999999999L)
          v = 999999999L;
        bm->count = (uint32_t)v;
      }
    } else if (ctrlK && wheel != 0.0f && game->cursorStack.count > 0) {
      ItemId next =
          Colorful_CycleVariant(game->cursorStack.id, wheel > 0.0f ? 1 : -1);
      if (next != ITEM_NONE) {
        uint64_t maxs = (uint64_t)ItemStack_Max(next);
        game->cursorStack.id = next;
        if (game->cursorStack.count > maxs)
          game->cursorStack.count = maxs;
        game->cursorStack.fluid = (FluidStack){FLUID_NONE, 0};
        game->cursorStack.durability = Item_Get(next)->durability;
        game->cursorStack.instanceId = 0;
      }
    }
  }
  bool shift = Input_ModDown(INPUT_MOD_SHIFT);
  bool leftHeld = IsMouseButtonDown(MOUSE_BUTTON_LEFT);
  bool rightHeld = IsMouseButtonDown(MOUSE_BUTTON_RIGHT);
  bool leftPressed = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
  bool rightPressed = IsMouseButtonPressed(MOUSE_BUTTON_RIGHT);
  if (game->dragBtn == 2 && !rightHeld) {
    game->dragBtn = 0;
    game->dragCount = 0;
    game->dragOrigin = NULL;
  }
  if (game->dragBtn == 3 && !leftHeld) {
    game->dragBtn = 0;
    game->dragCount = 0;
    game->dragOrigin = NULL;
  }
  if (game->dragBtn == 1 && !leftHeld) {
    GuiScreen *dragScreens[2] = {screen, hasRight ? &right : NULL};
    LmbDragFinish(game, dragScreens, hasRight ? 2 : 1);
  }

  UpdateCraftingOutput(screen, game);

  if (!game->guiSearchActive && IsMouseButtonPressed(MOUSE_BUTTON_MIDDLE))
    UiSortForSlot(game, sl);

  if (!game->guiSearchActive && !game->recipeView.open &&
      Input_ActionDown(INPUT_BOOKMARK)) {
    ItemId bid = ITEM_NONE;
    FluidId bfid = FLUID_NONE;
    if (RecipeView_SlotTarget(sl, slScreen, &bid, &bfid) &&
        BookmarkSweepConsume(bid, bfid))
      RecipeView_BookmarkTarget(game, bid, bfid);
  }

  if (!game->guiSearchActive && !game->recipeView.open &&
      (Input_ActionPressed(INPUT_RECIPE) || Input_ActionPressed(INPUT_USES))) {
    int mode = Input_ActionPressed(INPUT_USES) ? 1 : 0;
    ItemId rid = ITEM_NONE;
    FluidId rfid = FLUID_NONE;
    RecipeView_SlotTarget(sl, slScreen, &rid, &rfid);
    RecipeView_OpenTarget(game, rid, rfid, mode);
  }

  if (leftPressed && !game->recipeView.open && game->guiOpen &&
      game->gui.machineIndex >= 0 &&
      CheckCollisionPointRec(m, Gui_RecipeArrowRect(&game->gui))) {
    RecipeView_OpenMachine(game, Machine_Get(game->gui.machineIndex));
    sl = NULL;
  }

  if ((leftPressed || rightPressed) && !game->recipeView.open &&
      game->guiOpen) {
    BlockState *modeSt = World_GetBlockState(&game->world, game->guiBlockX,
                                             game->guiBlockY, game->guiBlockZ);
    int mode =
        modeSt != NULL ? BlockState_GetInt(modeSt, MACHINE_MODE_KEY, 0) : 0;
    if (modeSt != NULL &&
        CheckCollisionPointRec(m, Gui_MachineModeRect(&game->gui, mode))) {
      int delta = shift ? 5 : 1;
      mode += leftPressed ? delta : -delta;
      if (mode < 0)
        mode = 0;
      if (mode > MACHINE_MODE_MAX)
        mode = MACHINE_MODE_MAX;
      BlockState_SetInt(modeSt, MACHINE_MODE_KEY, mode);
      clickedWidget = true;
      sl = NULL;
    }
  }

  if (sl != NULL && !game->guiSearchActive) {
    for (int n = 0; n < 9; n++) {
      if (!Input_ActionPressed((InputAction)(INPUT_HOTBAR_1 + n)))
        continue;
      unsigned flags = sl->flags;
      if (flags & (GUI_SLOT_FLAG_ITEM_LIST | GUI_SLOT_FLAG_FLUID_LIST |
                   GUI_SLOT_FLAG_FLUID_TANK | GUI_SLOT_FLAG_GHOST))
        break;
      ItemStack *hot = &game->mainInv[MAIN_INV_SLOTS + n];
      if (sl->worldBound && sl->world != NULL) {
        BlockId slotBid =
            (BlockId)World_GetBlock(sl->world, sl->wx, sl->wy, sl->wz);
        const MachineDef *slotMachine = Block_GetMachineDef(slotBid);
        if (slotMachine != NULL &&
            !Machine_SlotAccept(slotMachine, sl->wslot, hot->id, hot->count))
          break;
        ItemStack hoveredStack = Gui_GetSlotStack(sl);
        ItemCapability ic = {0};
        if (World_GetItemCapability(sl->world, sl->wx, sl->wy, sl->wz, &ic) &&
            ItemCap_Set(&ic, sl->wslot, *hot))
          *hot = hoveredStack;
      } else if (sl->stack != NULL) {
        ItemStack swap = *sl->stack;
        *sl->stack = *hot;
        *hot = swap;
      }
      break;
    }
  }

  if (sl != NULL && !game->guiSearchActive &&
      (sl->flags & (GUI_SLOT_FLAG_ITEM_LIST | GUI_SLOT_FLAG_FLUID_LIST |
                    GUI_SLOT_FLAG_FLUID_TANK | GUI_SLOT_FLAG_GHOST |
                    GUI_SLOT_FLAG_INFO)) == 0 &&
      Input_ActionDown(INPUT_DROP)) {
    static double qNextDropAt = 0.0;
    double qNow = GetTime();
    bool qPressedEdge = Input_ActionPressed(INPUT_DROP);
    bool shouldDrop = qPressedEdge || qNow >= qNextDropAt;
    if (qPressedEdge)
      qNextDropAt = qNow + 0.35;
    else if (shouldDrop)
      qNextDropAt = qNow + 0.09;
    bool ctrl = Input_ModDown(INPUT_MOD_CTRL);
    if (shouldDrop && sl->worldBound && sl->world != NULL) {
      ItemCapability ic = {sl->world, sl->wx, sl->wy, sl->wz, 0};
      ItemStack cur = {0};
      if (World_BlockStateGetSlot(sl->world, sl->wx, sl->wy, sl->wz, sl->wslot,
                                  &cur) &&
          cur.count > 0 && cur.id != ITEM_NONE) {
        ItemStack drop = cur;
        if (ctrl)
          drop.count = cur.count;
        else
          drop.count = 1;
        Game_DropGuiStack(game, &drop, ctrl);
        drop.count = cur.count - drop.count;
        if (drop.count == 0)
          drop.id = ITEM_NONE;
        ItemCap_Set(&ic, sl->wslot, drop);
      }
    } else if (shouldDrop && sl->stack != NULL && sl->stack->count > 0 &&
               sl->stack->id != ITEM_NONE) {
      Game_DropGuiStack(game, sl->stack, ctrl);
    }
    if (ctrl && Input_ActionPressed(INPUT_DROP))
      sl = NULL;
  }

  if (sl != NULL && !game->guiSearchActive &&
      (sl->flags & (GUI_SLOT_FLAG_ITEM_LIST | GUI_SLOT_FLAG_FLUID_LIST |
                    GUI_SLOT_FLAG_FLUID_TANK | GUI_SLOT_FLAG_GHOST |
                    GUI_SLOT_FLAG_INFO)) == 0 &&
      Input_ActionDown(INPUT_PUSH_ITEM)) {
    static double pNextPushAt = 0.0;
    double pNow = GetTime();
    bool pPressedEdge = Input_ActionPressed(INPUT_PUSH_ITEM);
    bool shouldPush = pPressedEdge || pNow >= pNextPushAt;
    if (pPressedEdge)
      pNextPushAt = pNow + 0.35;
    else if (shouldPush)
      pNextPushAt = pNow + 0.09;
    bool ctrl = Input_ModDown(INPUT_MOD_CTRL);
    bool shift = Input_ModDown(INPUT_MOD_SHIFT);
    if (shouldPush && !(ctrl && shift)) {
      ItemStack cur = {0};
      ItemCapability ic = {0};
      bool have = false;
      if (sl->worldBound && sl->world != NULL) {
        ic = (ItemCapability){sl->world, sl->wx, sl->wy, sl->wz, 0};
        have = World_BlockStateGetSlot(sl->world, sl->wx, sl->wy, sl->wz,
                                       sl->wslot, &cur);
      } else if (sl->stack != NULL) {
        cur = *sl->stack;
        have = true;
      }
      if (have && cur.count > 0 && cur.id != ITEM_NONE) {
        uint64_t want = ctrl ? U128_ToU64(cur.count) : 1;
        uint64_t moved = PushItemToNearby(game, cur.id, want);
        if (moved > 0) {
          cur.count -= moved;
          if (cur.count == 0)
            cur.id = ITEM_NONE;
          if (sl->worldBound && sl->world != NULL)
            ItemCap_Set(&ic, sl->wslot, cur);
          else if (sl->stack != NULL)
            *sl->stack = cur;
        }
      }
    }
    if (ctrl && Input_ActionPressed(INPUT_PUSH_ITEM))
      sl = NULL;
  }

  bool isRmbFluidHandled = false;
  if (game->guiOpen && game->gui.screenKind == 110) {
  } else {
    if (InvFluidCellClick(game, sl, leftPressed, rightPressed))
      sl = NULL;
  }
  if (isRmbFluidHandled)
    sl = NULL;
  static bool shiftSweepHeld = false;
  bool shiftHeldNow = Input_ModDown(INPUT_MOD_SHIFT) && IsMouseButtonDown(MOUSE_BUTTON_LEFT);
  if (!shiftHeldNow) shiftSweepHeld = false;
  if (sl != NULL) {
    bool isCraftOut = (!game->guiOpen) && (sl->flags & GUI_SLOT_FLAG_GHOST) &&
                      (sl->flags & GUI_SLOT_FLAG_OUTPUT);
    if (isCraftOut) {
      const Recipe *r =
          Recipes_Match(RECIPE_MACHINE_CRAFTING_TABLE, game->craftInv, 9);
      if (r != NULL && leftPressed) {
        ItemStack res = {0};
        Ingredient_ToStack(Recipe_Output(r), &res);
        if (shift) {
          const Recipe *batch = r;
          while ((r = Recipes_Match(RECIPE_MACHINE_CRAFTING_TABLE,
                                    game->craftInv, 9)) != NULL) {
            if (r != batch)
              break;
            if (!Ingredient_ToStack(Recipe_Output(r), &res))
              break;
            if (!CanAddToInventory(game->mainInv, INV_SLOTS, res))
              break;
            ItemStack before[9];
            memcpy(before, game->craftInv, sizeof(before));
            Recipes_Consume(r, game->craftInv, 9);
            RecordCraftConsume(before, game->craftInv, 9, &res);
            Inv_Add(game->mainInv, INV_SLOTS, res);
          }
        } else {
          bool canTake =
              res.count > 0 && ((game->cursorStack.count == 0) ||
                                (StacksMatch(game->cursorStack, res) &&
                                 game->cursorStack.count + res.count <=
                                     (uint64_t)ItemStack_Max(res.id)));
          if (canTake) {
            ItemStack before[9];
            memcpy(before, game->craftInv, sizeof(before));
            Recipes_Consume(r, game->craftInv, 9);
            RecordCraftConsume(before, game->craftInv, 9, &res);
            if (game->cursorStack.id == 0)
              game->cursorStack = res;
            else
              game->cursorStack.count += res.count;
          }
        }
      }
    } else if (shift && leftHeld && !(sl->flags & GUI_SLOT_FLAG_ITEM_LIST)) {
      static void *lastShiftPtr = NULL;
      static uint32_t lastShiftId = 0;
      static uint64_t lastShiftCount = 0;
      if (!shiftSweepHeld) {
        lastShiftPtr = NULL;
        lastShiftId = 0;
        lastShiftCount = 0;
      }
      shiftSweepHeld = true;
      ItemStack slStack = Gui_GetSlotStack(sl);
      ItemStack *seenPtr = sl->worldBound ? &sl->worldCache : sl->stack;
      bool sameAsLast = (seenPtr == lastShiftPtr && slStack.id == (ItemId)lastShiftId &&
                         (uint64_t)slStack.count == lastShiftCount);
      if (slStack.count > 0 && seenPtr != NULL && !sameAsLast) {
        lastShiftPtr = seenPtr;
        lastShiftId = (uint32_t)slStack.id;
        lastShiftCount = (uint64_t)slStack.count;
        game->dragBtn = 3;
        if (game->guiOpen && game->gui.screenKind == 110) {
          (void)IS_QuickDeposit(game, sl);
        } else
          QuickMove(game, sl, screen);
      } else if (slStack.count == 0 || seenPtr == NULL) {
        lastShiftPtr = NULL;
        lastShiftId = 0;
        lastShiftCount = 0;
      }
    } else if (shift && leftPressed && game->guiOpen &&
               game->gui.screenKind == 110 &&
               (sl->flags & GUI_SLOT_FLAG_ITEM_LIST) && sl->onClick != NULL &&
               IS_SlotCraftable(game, sl)) {
      (void)IS_OpenCraftPopupForSlot(game, sl);
    } else if (shift && leftHeld && game->guiOpen &&
               game->gui.screenKind == 110 &&
               (sl->flags & GUI_SLOT_FLAG_ITEM_LIST) && sl->onClick != NULL &&
               !IS_SlotCraftable(game, sl)) {
      static double isShiftNext = 0.0;
      static int isShiftSlot = -1;
      double now = GetTime();
      if (leftPressed || isShiftSlot != sl->index) {
        isShiftSlot = sl->index;
        isShiftNext = now + 0.35;
        IS_TerminalExtractToInv(game, sl);
      } else if (now >= isShiftNext) {
        if (IS_TerminalExtractToInv(game, sl))
          isShiftNext = now + 0.09;
        else
          isShiftNext = now + 0.35;
      }
    } else if (game->dragBtn == 2 && rightHeld && !rightPressed) {
      if (sl->stack != NULL && !(sl->flags & GUI_SLOT_FLAG_TAKE_ONLY) &&
          !(sl->flags & GUI_SLOT_FLAG_ITEM_LIST) &&
          game->cursorStack.count > 0) {
        uint64_t _maxs = (uint64_t)ItemStack_Max(game->cursorStack.id);
        if ((sl->stack->count == 0 ||
             StacksMatch(*sl->stack, game->cursorStack)) &&
            sl->stack->count < _maxs) {
          bool _seen = false;
          for (int _di = 0; _di < game->dragCount; _di++)
            if (game->dragStacks[_di] == sl->stack) {
              _seen = true;
              break;
            }
          if (!_seen && game->dragCount < 128) {
            if (sl->stack->count == 0)
              *sl->stack = (ItemStack){
                  game->cursorStack.id,
                  0,
                  {game->cursorStack.fluid.id, game->cursorStack.fluid.amount}};
            sl->stack->count++;
            game->cursorStack.count--;
            if (game->cursorStack.count == 0)
              game->cursorStack = (ItemStack){0, 0, {0, 0}};
            game->dragStacks[game->dragCount++] = sl->stack;
          }
        }
      }
    } else if (game->dragBtn == 1 && leftHeld && !leftPressed && !shift) {
      if (LmbDragSlotEligible(sl, game->cursorStack))
        LmbDragCapture(sl);
    } else if (sl->stack != NULL || (sl->flags & GUI_SLOT_FLAG_ITEM_LIST)) {
      if (leftPressed) {
        static double lastClickTime = 0.0;
        static GuiSlot *lastClickSlot = NULL;
        static ItemId lastClickId = ITEM_NONE;
        double now = GetTime();
        bool dbl = (now - lastClickTime) <= 0.35 && lastClickSlot == sl &&
                   game->cursorStack.count > 0 &&
                   game->cursorStack.id == lastClickId;
        if (dbl && !(sl->flags & GUI_SLOT_FLAG_ITEM_LIST) &&
            !(sl->flags & GUI_SLOT_FLAG_FLUID_TANK)) {
          uint64_t maxs = ItemMaxStack(game->cursorStack.id);
          for (int pass = 0; pass < 2 && game->cursorStack.count < maxs;
               pass++) {
            GuiScreen *screens[2] = {screen, hasRight ? &right : NULL};
            for (int si = 0; si < 2 && game->cursorStack.count < maxs; si++) {
              GuiScreen *sc = screens[si];
              if (!sc)
                continue;
              for (int i = 0;
                   i < sc->slotCount && game->cursorStack.count < maxs; i++) {
                GuiSlot *d = &sc->slots[i];
                if ((d->flags & GUI_SLOT_FLAG_ITEM_LIST) ||
                    (d->flags & GUI_SLOT_FLAG_FLUID_TANK) ||
                    (d->flags & GUI_SLOT_FLAG_GHOST))
                  continue;
                if (d == sl)
                  continue;
                ItemStack dv = Gui_GetSlotStack(d);
                if (dv.count == 0 || !StacksMatch(dv, game->cursorStack))
                  continue;
                bool full = dv.count >= maxs;
                if ((pass == 0 && full) || (pass == 1 && !full))
                  continue;
                U128 move = (U128)maxs - game->cursorStack.count;
                if (move > dv.count)
                  move = dv.count;
                dv.count -= move;
                if (dv.count == 0)
                  ItemStack_Clear(&dv);
                if (d->worldBound && d->world)
                  World_BlockStateSetSlot(d->world, d->wx, d->wy, d->wz,
                                          d->wslot, dv);
                else if (d->stack)
                  *d->stack = dv;
                game->cursorStack.count += move;
              }
            }
          }
          if (game->cursorStack.count < maxs) {
            ItemStack dv = Gui_GetSlotStack(sl);
            if (dv.count > 0 && StacksMatch(dv, game->cursorStack)) {
              U128 move = (U128)maxs - game->cursorStack.count;
              if (move > dv.count)
                move = dv.count;
              dv.count -= move;
              if (dv.count == 0)
                ItemStack_Clear(&dv);
              if (sl->worldBound && sl->world)
                World_BlockStateSetSlot(sl->world, sl->wx, sl->wy, sl->wz,
                                        sl->wslot, dv);
              else if (sl->stack)
                *sl->stack = dv;
              game->cursorStack.count += move;
            }
          }
          lastClickTime = 0.0;
          lastClickSlot = NULL;
          lastClickId = ITEM_NONE;
          game->dragBtn = 0;
          game->dragCount = 0;
          game->dragOrigin = NULL;
        } else {
          bool cursorWasEmpty = game->cursorStack.count == 0;
          if (!cursorWasEmpty && LmbDragSlotReal(sl)) {
            LmbDragStart(game, sl, true);
          } else {
            GuiSlot_Click(sl, &game->cursorStack, GUI_MOUSE_LEFT, slScreen);
            lastClickTime = now;
            lastClickSlot = sl;
            lastClickId = game->cursorStack.id;
            if (cursorWasEmpty && game->cursorStack.count > 0 &&
                LmbDragSlotReal(sl))
              LmbDragStart(game, sl, false);
            else {
              game->dragBtn = 0;
              game->dragCount = 0;
              game->dragOrigin = NULL;
            }
          }
        }
      } else if (rightPressed && !(sl->flags & GUI_SLOT_FLAG_TAKE_ONLY)) {
        if (game->guiOpen && game->gui.screenKind == 110) {
          Item *cit = Item_Get(game->cursorStack.id);
          bool heldFluidCell = cit != NULL && cit->fluidCapacity > 0 &&
                               game->cursorStack.fluid.id != FLUID_NONE &&
                               game->cursorStack.fluid.amount > 0;
          if (heldFluidCell) {
          } else {
            U128 cursorBefore = game->cursorStack.count;
            GuiSlot_Click(sl, &game->cursorStack, GUI_MOUSE_RIGHT, slScreen);
            if (game->cursorStack.count > 0) {
              game->dragBtn = 2;
              game->dragCount = 0;
              game->dragOrigin = NULL;
              if (cursorBefore > 0 && sl->stack != NULL &&
                  !(sl->flags & GUI_SLOT_FLAG_ITEM_LIST))
                game->dragStacks[game->dragCount++] = sl->stack;
            } else {
              game->dragBtn = 0;
              game->dragCount = 0;
              game->dragOrigin = NULL;
            }
          }
        } else {
          U128 cursorBefore = game->cursorStack.count;
          GuiSlot_Click(sl, &game->cursorStack, GUI_MOUSE_RIGHT, slScreen);
          if (game->cursorStack.count > 0) {
            game->dragBtn = 2;
            game->dragCount = 0;
            game->dragOrigin = NULL;
            if (cursorBefore > 0 && sl->stack != NULL &&
                !(sl->flags & GUI_SLOT_FLAG_ITEM_LIST))
              game->dragStacks[game->dragCount++] = sl->stack;
          } else {
            game->dragBtn = 0;
            game->dragCount = 0;
            game->dragOrigin = NULL;
          }
        }
      }
    }
  }

  if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && !clickedWidget &&
      game->cursorStack.count > 0 && sl == NULL && !game->recipeView.open) {
    bool handled = false;
    if (game->guiOpen && game->gui.screenKind == 110 &&
        IS_TerminalGridHit(game, m.x, m.y))
      handled = IS_InsertHeld(game);
    if (!handled)
      Game_DropGuiStack(game, &game->cursorStack, true);
  }
  if (game->guiOpen && game->gui.screenKind == 110 && !clickedWidget &&
      game->cursorStack.count > 0 && !game->recipeView.open) {
    Item *cit = Item_Get(game->cursorStack.id);
    bool heldFluidCell = cit != NULL && cit->fluidCapacity > 0 &&
                         game->cursorStack.fluid.id != FLUID_NONE &&
                         game->cursorStack.fluid.amount > 0;
    if (heldFluidCell && IsMouseButtonPressed(MOUSE_BUTTON_RIGHT) &&
        (IS_TerminalGridHit(game, m.x, m.y) || sl != NULL)) {
      (void)IS_InsertHeldButton(game, 1);
    }
  }

  if (!game->guiOpen)
    GuiScreen_Free(&tmp);
  if (hasRight) {
    GuiScreen_Free(&right);
    GuiScreen_Free(&left);
  }

  if (game->guiSearchActive) {
    char *buf =
        game->guiSearchTargetSlots ? game->guiSlotSearch : game->guiSearch;
    size_t cap = game->guiSearchTargetSlots ? sizeof(game->guiSlotSearch)
                                            : sizeof(game->guiSearch);
    if (Input_ModDown(INPUT_MOD_CTRL) &&
        Input_ActionPressed(INPUT_SELECT_ALL_TEXT))
      game->guiSearchSelectAll = true;
    int ch;
    while ((ch = GetCharPressed()) != 0) {
      if (ch >= 32 && ch < 127) {
        if (game->guiSearchSelectAll) {
          buf[0] = 0;
          game->guiSearchSelectAll = false;
        }
        int len = (int)strlen(buf);
        if (len < (int)cap - 1) {
          buf[len] = (char)ch;
          buf[len + 1] = 0;
        }
      }
    }
    if (Input_ActionPressed(INPUT_TEXT_BACKSPACE) ||
        Input_ActionPressedRepeat(INPUT_TEXT_BACKSPACE)) {
      if (game->guiSearchSelectAll) {
        buf[0] = 0;
        game->guiSearchSelectAll = false;
      } else {
        int len = (int)strlen(buf);
        if (len > 0)
          buf[len - 1] = 0;
      }
    }
    if (!game->guiSearchTargetSlots &&
        (Input_ActionPressed(INPUT_TEXT_SUBMIT) ||
         Input_ActionPressed(INPUT_TEXT_SUBMIT_KP))) {
      ItemId target = ResolveItemPullTarget(game->guiSearch);
      if (target != ITEM_NONE)
        PullItemFromNearby(game, target);
    }
  } else {
    game->guiSearchSelectAll = false;
  }
  if (Input_ActionPressed(INPUT_CYCLE_SEARCH)) {
    bool hasSlotBox = game->guiOpen && game->gui.showSearch;
    if (!game->guiSearchActive) {
      game->guiSearchActive = true;
      game->guiSearchTargetSlots = !hasRight && hasSlotBox;
    } else if (!game->guiSearchTargetSlots && hasSlotBox) {
      game->guiSearchTargetSlots = true;
    } else {
      game->guiSearchActive = false;
      game->guiSearchTargetSlots = false;
    }
    game->guiSearchSelectAll = false;
  }
  if (Input_ActionPressed(INPUT_CANCEL)) {
    if (game->recipeView.open)
      game->recipeView.open = false;
    else {
      game->invOpen = false;
      game->guiOpen = false;
      game->guiSearchActive = false;
      game->guiSearchTargetSlots = false;
      game->guiSearchSelectAll = false;
      Game_LeaveGuiMode(game);
    }
  }
  if (game->guiOpen && game->gui.showSearch) {
    snprintf(game->gui.search, sizeof(game->gui.search), "%s",
             game->guiSlotSearch);
    game->gui.searchActive =
        game->guiSearchActive && game->guiSearchTargetSlots;
    game->gui.searchSelectAll =
        game->gui.searchActive && game->guiSearchSelectAll;
  }
}

void UiInventory_Draw(GameState *game) {
  if (!game->invOpen)
    return;
  DrawRectangle(0, 0, game->w, game->h, (Color){0, 0, 0, 150});
  GuiScreen tmp;
  GuiScreen *screen;
  if (game->guiOpen)
    screen = &game->gui;
  else {
    BuildInventoryScreen(game, &tmp);
    screen = &tmp;
  }
  GuiScreen right;
  GuiScreen left;
  bool hasRight = screen->showItemList;
  if (hasRight) {
    BuildItemListScreen(game, &right);
    BuildBookmarkListScreen(game, &left);
  }
  if (!game->recipeView.open)
    GuiScreen_Draw(screen, hasRight ? NULL : &game->cursorStack);
  if (hasRight) {
    GuiScreen_Draw(&left, NULL);
    for (int i = 0; i < left.slotCount; i++) {
      GuiSlot *bs = &left.slots[i];
      if (!(bs->flags & GUI_SLOT_FLAG_BOOKMARK) || bs->listEntry < 0)
        continue;
      ItemBookmarkEntry *bm = &game->world.itemBookmarks[bs->listEntry];
      uint32_t bmCount = bm->count > 0 ? bm->count : 1;
      bool hovered = CheckCollisionPointRec(GetMousePosition(), bs->rect);
      if (!hovered && bmCount <= 1)
        continue;
      const char *txt = TextFormat("%u", bmCount);
      float fs = Ui_Scale(26);
      Vector2 ts = MeasureTextEx(Ui_Font(), txt, fs, 0);
      DrawTextEx(Ui_Font(), txt,
                 (Vector2){bs->rect.x + bs->rect.width - ts.x - 3.0f,
                           bs->rect.y + bs->rect.height - ts.y - 1.0f},
                 fs, 0, WHITE);
    }
    GuiScreen_Draw(&right, &game->cursorStack);
    {
      Vector2 mpos = GetMousePosition();
      bool ph = CheckCollisionPointRec(mpos, itemPullBtnRect);
      DrawPullButton(itemPullBtnRect, ph);
      if (ph) {
        ItemId target = ResolveItemPullTarget(game->guiSearch);
        char tip[128];
        if (target != ITEM_NONE) {
          Item *ti = Item_Get(target);
          snprintf(tip, sizeof(tip), "Pull all %s from nearby storage",
                   ti != NULL && ti->displayName != NULL ? ti->displayName
                                                         : "item");
        } else {
          snprintf(tip, sizeof(tip), "Pull from nearby storage (Enter)");
        }
        float fs = Ui_Scale(20);
        float tw = MeasureTextEx(Ui_Font(), tip, fs, 0).x;
        float tx = itemPullBtnRect.x + itemPullBtnRect.width - tw;
        float ty = itemPullBtnRect.y - fs - 8.0f;
        const char *lines[1] = {tip};
        const Color colors[1] = {WHITE};
        Gui_QueueTooltip(
            (Rectangle){tx - 4.0f, ty - 4.0f, tw + 8.0f, fs + 8.0f}, lines,
            colors, 1);
      }
    }
    int visible = ITEM_LIST_COLS * ITEM_LIST_ROWS;
    int maxPage =
        right.itemListCount > 0 ? (right.itemListCount - 1) / visible : 0;
    int page = right.itemListScroll;
    Rectangle leftArrow = {(float)(right.panelX + 8), (float)(right.panelY + 4),
                           24, 20};
    Rectangle rightArrow = {(float)(right.panelX + right.panelW - 32),
                            (float)(right.panelY + 4), 24, 20};
    Color lc =
        CheckCollisionPointRec(GetMousePosition(), leftArrow) ? YELLOW : WHITE;
    Color rc =
        CheckCollisionPointRec(GetMousePosition(), rightArrow) ? YELLOW : WHITE;
    DrawTextEx(Ui_Font(), "<", (Vector2){leftArrow.x + 4, leftArrow.y - 8},
               Ui_Scale(34), 0, maxPage > 0 ? lc : GRAY);
    DrawTextEx(Ui_Font(), ">", (Vector2){rightArrow.x + 4, rightArrow.y - 8},
               Ui_Scale(34), 0, maxPage > 0 ? rc : GRAY);
    {
      int bmVisible = ITEM_LIST_COLS * ITEM_LIST_ROWS;
      int bmMaxPage =
          left.itemListCount > 0 ? (left.itemListCount - 1) / bmVisible : 0;
      int bmPage = left.itemListScroll;
      Rectangle bmLeftArrow = {(float)(left.panelX + 8),
                               (float)(left.panelY + 4), 24, 20};
      Rectangle bmRightArrow = {(float)(left.panelX + left.panelW - 32),
                                (float)(left.panelY + 4), 24, 20};
      Color blc = CheckCollisionPointRec(GetMousePosition(), bmLeftArrow)
                      ? YELLOW
                      : WHITE;
      Color brc = CheckCollisionPointRec(GetMousePosition(), bmRightArrow)
                      ? YELLOW
                      : WHITE;
      DrawTextEx(Ui_Font(), "<",
                 (Vector2){bmLeftArrow.x + 4, bmLeftArrow.y - 8}, Ui_Scale(34),
                 0, bmMaxPage > 0 ? blc : GRAY);
      DrawTextEx(Ui_Font(), ">",
                 (Vector2){bmRightArrow.x + 4, bmRightArrow.y - 8},
                 Ui_Scale(34), 0, bmMaxPage > 0 ? brc : GRAY);
      const char *bpt = TextFormat("%d/%d", bmPage + 1, bmMaxPage + 1);
      Vector2 bts = MeasureTextEx(Ui_Font(), bpt, Ui_Scale(18), 0);
      DrawTextEx(
          Ui_Font(), bpt,
          (Vector2){left.panelX + (left.panelW - bts.x) / 2 - 6, left.panelY},
          Ui_Scale(26), 0, WHITE);
    }
    int sepY = ItemListHistoryY(right.panelY) - 9;
    DrawRectangle(right.panelX + 8, sepY, right.panelW - 16, 2,
                  (Color){160, 160, 160, 220});
    const char *pt = TextFormat("%d/%d", page + 1, maxPage + 1);
    Vector2 ts = MeasureTextEx(Ui_Font(), pt, Ui_Scale(18), 0);
    DrawTextEx(
        Ui_Font(), pt,
        (Vector2){right.panelX + (right.panelW - ts.x) / 2 - 6, right.panelY},
        Ui_Scale(26), 0, WHITE);
  }
  if (!game->recipeView.open && screen->slotCount > 0 && !game->guiOpen) {
    for (int i = 0; i < screen->slotCount; i++) {
      GuiSlot *cs = &screen->slots[i];
      if ((cs->flags & GUI_SLOT_FLAG_GHOST) &&
          (cs->flags & GUI_SLOT_FLAG_OUTPUT))
        DrawTextEx(
            Ui_Font(), ">",
            (Vector2){cs->rect.x - 24, cs->rect.y + cs->rect.height / 2 - 10},
            Ui_Scale(22), 0, WHITE);
    }
  }
  if (game->guiOpen && !game->recipeView.open) {
    const MachineDef *pm = Machine_Get(game->gui.machineIndex);
    BlockState *mst = World_GetBlockState(&game->world, game->guiBlockX,
                                          game->guiBlockY, game->guiBlockZ);
    if (pm != NULL && pm->multiblock == NULL && mst != NULL) {
      GuiLayout l = Gui_MakeLayout(game->w, game->h);
      GuiLayout_FitMachine(&l, pm, game->h);
      Rectangle anchor = Gui_ProvidenceSlotRect(screen, &l, pm);
      if (anchor.width <= 0.0f)
        anchor = (Rectangle){(float)(l.contentX + 12), (float)l.contentY,
                             (float)l.slotSize, (float)l.slotSize};
      MachineContext mctx = {&game->world,
                             game->guiBlockX,
                             game->guiBlockY,
                             game->guiBlockZ,
                             mst,
                             pm};
      MachineOutputRate rates[8];
      int rn = Machine_GetOutputRates(&mctx, rates, 8);
      float fs = Ui_Scale(26);
      float lh = fs + 2.0f;
      float yy = anchor.y - lh * (float)rn + 5.0f;
      for (int i = 0; i < rn; i++) {
        const char *nm;
        if (rates[i].kind == INGREDIENT_FLUID) {
          Fluid *fl = Fluid_Get((FluidId)rates[i].id);
          nm = fl != NULL
                   ? (fl->displayName != NULL ? fl->displayName : fl->name)
                   : "?";
        } else {
          Item *it = Item_Get((ItemId)rates[i].id);
          nm = it != NULL
                   ? (it->displayName != NULL ? it->displayName : it->name)
                   : "?";
        }
        char per[32];
        double ps = (double)rates[i].perSecondMilli / 1000.0;
        if (ps >= 10.0)
          snprintf(per, sizeof(per), "%.0f", ps);
        else if (ps >= 1.0)
          snprintf(per, sizeof(per), "%.1f", ps);
        else
          snprintf(per, sizeof(per), "%.2f", ps);
        const char *line = rates[i].chance >= 100
                               ? TextFormat("%s (%s/s)", nm, per)
                               : TextFormat("%s (%s/s) %u%%", nm, per,
                                            (unsigned)rates[i].chance);
        float tw = MeasureTextEx(Ui_Font(), line, fs, 0).x;
        DrawTextEx(Ui_Font(), line, (Vector2){(float)l.panelX - 8.0f - tw, yy},
                   fs, 0, WHITE);
        yy += lh;
      }
    }
  }
  if (game->recipeView.open)
    RecipeView_Draw(game, game->w, game->h);
  if (!game->guiOpen)
    GuiScreen_Free(&tmp);
  if (hasRight) {
    GuiScreen_Free(&right);
    GuiScreen_Free(&left);
  }
}
