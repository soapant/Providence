#include "inv_internal.h"

static void RecipeView_DrawInfo(GameState *game, int w, int h,
                                const RecipeInfoPage *info) {
  GuiLayout l = Gui_MakeLayout(w, h);
  int headerH = 130;
  float cx = (float)l.panelX + (float)l.panelW * 0.5f;
  float machineY = (float)l.panelY - 88.0f;
  int drawPanelY = l.panelY - headerH;
  int drawPanelH = l.panelH + headerH;
  float stripSize = Gui_MachineStripBlockRect(&l, 0.0f, 0).height;
  float stripY = (float)drawPanelY - 4.0f - stripSize;

  DrawRectangle(0, 0, w, h, (Color){0, 0, 0, 120});
  Ui_DrawPanelTex(Ui_TexMainPanel(),
                  (Rectangle){(float)l.panelX, (float)drawPanelY,
                              (float)l.panelW, (float)drawPanelH},
                  WHITE);
  GuiScreen preview = {0};
  GuiScreen_Init(&preview, l.panelX, l.panelY, l.panelW, l.panelH, info->title);
  preview.contentY = l.contentY;
  preview.mainY = l.mainY;
  Gui_AppendInventory(&preview, game->mainInv, INV_SLOTS, l.mainX, l.mainY,
                      l.slotSize, l.pad);
  GuiScreen_Draw(&preview, NULL);

  Rectangle br = Gui_MachineStripBlockRect(&l, stripY, 0);
  if (info->iconItem != ITEM_NONE) {
    ItemStack st = {0};
    st.id = info->iconItem;
    st.count = 1;
    DrawStackIcon(&st, br.x, br.y, br.width, false);
  }
  DrawRectangleLinesEx(br, 3, YELLOW);
  Vector2 hts = MeasureTextEx(Ui_Font(), info->header, Ui_Scale(30), 0);
  DrawRectangleRec(
      (Rectangle){cx - hts.x * 0.5f - 8, machineY - 6, hts.x + 16, 30},
      (Color){39, 40, 59, 255});
  DrawTextEx(Ui_Font(), info->header,
             (Vector2){cx - hts.x * 0.5f, machineY - 6.0f}, Ui_Scale(30), 0,
             WHITE);

  float y = (float)l.contentY + 8.0f;
  for (int i = 0; i < info->lineCount; i++) {
    Vector2 ts = MeasureTextEx(Ui_Font(), info->lines[i], Ui_Scale(22), 0);
    DrawTextEx(Ui_Font(), info->lines[i], (Vector2){cx - ts.x * 0.5f, y},
               Ui_Scale(22), 0, WHITE);
    y += Ui_Scale(30);
  }

  if (!game->guiSearchActive && game->recipeView.open &&
      (IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT))) {
    if (IsKeyPressed(KEY_R))
      RecipeView_HistoryGo(game, 1);
    else if (IsKeyPressed(KEY_U))
      RecipeView_HistoryGo(game, -1);
  }
}

void RecipeView_Draw(GameState *game, int w, int h) {
  if (!game->recipeView.open)
    return;
  bool machineMode = game->recipeView.machine[0] != '\0';
  if (!machineMode && game->recipeView.item == ITEM_NONE &&
      game->recipeView.fluid == FLUID_NONE)
    return;
  int max = Recipes_Count();
  int *indices = max > 0 ? malloc((size_t)max * sizeof(int)) : NULL;
  int count = indices != NULL ? RecipeView_Indices(game, indices, max) : 0;
  if (count <= 0) {
    RecipeInfoPage info;
    if (RecipeInfo_Build(game, &info)) {
      RecipeView_DrawInfo(game, w, h, &info);
      free(indices);
      return;
    }
    free(indices);
    game->recipeView.open = false;
    return;
  }

  const char *machines[count];
  int machineCount = 0;
  for (int i = 0; i < count; i++) {
    const Recipe *rr = Recipes_Get(indices[i]);
    if (rr == NULL)
      continue;
    bool dup = false;
    for (int k = 0; k < machineCount; k++)
      if (strcmp(machines[k], rr->machine) == 0) {
        dup = true;
        break;
      }
    if (!dup)
      machines[machineCount++] = rr->machine;
  }
  if (machineCount <= 0) {
    free(indices);
    game->recipeView.open = false;
    return;
  }
  for (int k = 1; k < machineCount; k++) {
    if (strcmp(machines[k], RECIPE_MACHINE_CRAFTING_TABLE) == 0) {
      const char *ct = machines[k];
      memmove(&machines[1], &machines[0], (size_t)k * sizeof(machines[0]));
      machines[0] = ct;
      break;
    }
  }

  if (game->recipeView.index < 0)
    game->recipeView.index = 0;
  if (game->recipeView.index >= count)
    game->recipeView.index = count - 1;
  int currentGlobal = indices[game->recipeView.index];
  const Recipe *cur = Recipes_Get(currentGlobal);
  const char *curMachine = (cur != NULL) ? cur->machine : machines[0];
  int machineIndex = 0;
  for (int k = 0; k < machineCount; k++)
    if (strcmp(machines[k], curMachine) == 0) {
      machineIndex = k;
      break;
    }

  int pageIndices[count > 0 ? count : 1];
  int pageCount = 0;
  for (int i = 0; i < count; i++) {
    const Recipe *rr = Recipes_Get(indices[i]);
    if (rr != NULL && strcmp(rr->machine, machines[machineIndex]) == 0)
      pageIndices[pageCount++] = indices[i];
  }
  if (pageCount <= 0) {
    free(indices);
    game->recipeView.open = false;
    return;
  }
  int page;

  GuiLayout l = Gui_MakeLayout(w, h);
  GuiLayout lBase = l;
  const MachineDef *curM = Machine_Find(curMachine);
  if (curM != NULL)
    GuiLayout_FitMachine(&l, curM, h);
  int headerH = 130;
  float cx = (float)l.panelX + (float)l.panelW * 0.5f;
  float machineY = (float)l.panelY - 88.0f;
  float pageY = (float)l.panelY - 46.0f;
  int drawPanelY = l.panelY - headerH;
  int drawPanelH = l.panelH + headerH;
  Rectangle mLeft = {cx - 170.0f, machineY, 32.0f, 32.0f};
  Rectangle mRight = {cx + 138.0f, machineY, 32.0f, 32.0f};
  Rectangle pLeft = {cx - 96.0f, pageY, 32.0f, 32.0f};
  Rectangle pRight = {cx + 64.0f, pageY, 32.0f, 32.0f};
  float stripSize = Gui_MachineStripBlockRect(&l, 0.0f, 0).height;
  float stripY = (float)drawPanelY - 4.0f - stripSize;
  Rectangle sLeft = Gui_MachineStripLeftRect(&l, stripY);
  Rectangle sRight = Gui_MachineStripRightRect(&l, stripY);
  page = 0;
  for (int i = 0; i < pageCount; i++)
    if (pageIndices[i] == indices[game->recipeView.index])
      page = i;
  const Recipe *r = Recipes_Get(pageIndices[page]);
  if (!r) {
    free(indices);
    return;
  }

  const MachineDef *m = Machine_Find(r->machine);
  int genericCount = r->inputCount + r->outputCount;
  MachineSlot genericSlots[genericCount > 0 ? genericCount : 1];
  MachineDef generic = {0};
  generic.slotCount = genericCount;
  generic.slots = genericSlots;
  for (int i = 0; i < r->inputCount; i++)
    genericSlots[i].role = MACHINE_SLOT_INPUT;
  for (int i = 0; i < r->outputCount; i++) {
    genericSlots[r->inputCount + i].role = MACHINE_SLOT_OUTPUT;
    genericSlots[r->inputCount + i].takeOnly = true;
  }
  uint8_t techTier = World_GetTechTier(&game->world);
  const MachineDef *layoutM =
      (m != NULL && (m->slotCount > 0 || m->fluidTankCount > 0)) ? m : &generic;
  int slotTotal = layoutM->slotCount > 0 ? layoutM->slotCount : 1;
  if (strcasecmp(r->machine, RECIPE_MACHINE_CRAFTING_TABLE) == 0 &&
      slotTotal < 10)
    slotTotal = 10;
  ItemStack slots[slotTotal];
  memset(slots, 0, (size_t)slotTotal * sizeof(ItemStack));
  MachineSlot filteredSlots[slotTotal];
  MachineFluidTankDef
      filteredTanks[m != NULL && m->fluidTankCount > 0 ? m->fluidTankCount : 1];
  ItemStack filteredStacks[slotTotal];
  MachineDef filteredM;
  const MachineDef *drawM = layoutM;
  const MachineDef *tankM = m;
  ItemStack *drawSlots = slots;
  bool preFilled = false;
  if (m != NULL && m->slotCount > 0 && !m->buildGuiSlots) {
    RecipeViewFillSlots(r, m, slots, techTier);
    preFilled = true;
    if (RecipeViewBuildFilteredDef(r, m, slots, &filteredM, filteredSlots,
                                   filteredTanks, filteredStacks)) {
      drawM = &filteredM;
      drawSlots = filteredStacks;
      tankM = &filteredM;
      l = lBase;
      GuiLayout_FitMachine(&l, &filteredM, h);
      machineY = (float)l.panelY - 88.0f;
      pageY = (float)l.panelY - 46.0f;
      drawPanelY = l.panelY - headerH;
      drawPanelH = l.panelH + headerH;
      mLeft = (Rectangle){cx - 170.0f, machineY, 32.0f, 32.0f};
      mRight = (Rectangle){cx + 138.0f, machineY, 32.0f, 32.0f};
      pLeft = (Rectangle){cx - 96.0f, pageY, 32.0f, 32.0f};
      pRight = (Rectangle){cx + 64.0f, pageY, 32.0f, 32.0f};
      stripY = (float)drawPanelY - 4.0f - stripSize;
      sLeft = Gui_MachineStripLeftRect(&l, stripY);
      sRight = Gui_MachineStripRightRect(&l, stripY);
    }
  }
  {
    Vector2 mouse = GetMousePosition();
    if (machineCount > 1 && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
      int newMachine = machineIndex;
      if (CheckCollisionPointRec(mouse, mLeft) ||
          CheckCollisionPointRec(mouse, sLeft))
        newMachine = (machineIndex - 1 + machineCount) % machineCount;
      else if (CheckCollisionPointRec(mouse, mRight) ||
               CheckCollisionPointRec(mouse, sRight))
        newMachine = (machineIndex + 1) % machineCount;
      if (newMachine == machineIndex) {
        int vis = Gui_MachineStripVisibleCount(&l, machineCount);
        for (int k = 0; k < vis; k++) {
          if (k != machineIndex &&
              CheckCollisionPointRec(
                  mouse, Gui_MachineStripBlockRect(&l, stripY, k))) {
            newMachine = k;
            break;
          }
        }
      }
      if (newMachine != machineIndex) {
        for (int i = 0; i < count; i++) {
          const Recipe *rr = Recipes_Get(indices[i]);
          if (rr != NULL && strcmp(rr->machine, machines[newMachine]) == 0) {
            game->recipeView.index = i;
            machineIndex = newMachine;
            break;
          }
        }
      }
    }
    pageCount = 0;
    for (int i = 0; i < count; i++) {
      const Recipe *rr = Recipes_Get(indices[i]);
      if (rr != NULL && strcmp(rr->machine, machines[machineIndex]) == 0)
        pageIndices[pageCount++] = indices[i];
    }
    if (pageCount <= 0) {
      free(indices);
      game->recipeView.open = false;
      return;
    }
    page = 0;
    for (int i = 0; i < pageCount; i++)
      if (pageIndices[i] == indices[game->recipeView.index]) {
        page = i;
        break;
      }
    if (pageCount > 1 && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
      if (CheckCollisionPointRec(mouse, pLeft))
        page = (page - 1 + pageCount) % pageCount;
      else if (CheckCollisionPointRec(mouse, pRight))
        page = (page + 1) % pageCount;
    }
    for (int i = 0; i < count; i++)
      if (indices[i] == pageIndices[page]) {
        game->recipeView.index = i;
        break;
      }
  }

  r = Recipes_Get(pageIndices[page]);
  DrawRectangle(0, 0, w, h, (Color){0, 0, 0, 120});
  Ui_DrawPanelTex(Ui_TexMainPanel(),
                  (Rectangle){(float)l.panelX, (float)drawPanelY,
                              (float)l.panelW, (float)drawPanelH},
                  WHITE);
  GuiScreen preview = {0};
  GuiScreen_Init(&preview, l.panelX, l.panelY, l.panelW, l.panelH,
                 (m && m->name[0]) ? m->name : r->machine);
  preview.contentY = l.contentY;
  preview.mainY = l.mainY;
  bool built = false;
  if (m && m->buildGuiSlots) {
    RecipeViewFillSlots(r, m, slots, techTier);
    if (RecipeViewBuildFilteredDef(r, m, slots, &filteredM, filteredSlots,
                                   filteredTanks, filteredStacks)) {
      drawM = &filteredM;
      drawSlots = filteredStacks;
      tankM = &filteredM;
    }
    m->buildGuiSlots(&preview, &l, game, drawM, drawSlots, false);
    Gui_AddProvidenceSlot(&preview, &l, m, slots, false);
    Gui_AppendInventory(&preview, game->mainInv, INV_SLOTS, l.mainX, l.mainY,
                        l.slotSize, l.pad);
    built = true;
  } else if (strcasecmp(r->machine, RECIPE_MACHINE_CRAFTING_TABLE) == 0) {
    int craftGroupW = 3 * (l.slotSize + l.pad) + l.slotSize;
    int craftX = l.panelX + (l.panelW - craftGroupW) / 2 + 30;
    int craftY = l.contentY;
    int craftInputs = r->inputCount < 9 ? r->inputCount : 9;
    for (int i = 0; i < craftInputs; i++) {
      Ingredient_ToStack(&r->inputs[i], &slots[i]);
      if (r->inputs[i].kind == INGREDIENT_TAG) {
        const Ingredient *ing = &r->inputs[i];
        char key[192];
        IngredientMatchKey(ing, key, sizeof(key));
        TagMatchCacheEntry tm =
            TagMatchGet(key, techTier, TagMatchPredIngredient, ing);
        if (tm.count <= 0) {
          slots[i] = (ItemStack){0};
        } else {
          int pick = (int)(GetTime() * 1.0) % tm.count;
          slots[i] = (ItemStack){tm.ids[pick], ing->amount, {0, 0}};
          Item *pickItem = Item_Get(tm.ids[pick]);
          slots[i].durability = pickItem != NULL ? pickItem->durability : 0;
        }
      }
    }
    Ingredient_ToStack(Recipe_Output(r), &slots[9]);
    for (int yy = 0; yy < 3; yy++)
      for (int xx = 0; xx < 3; xx++) {
        int i = yy * 3 + xx;
        Gui_AddSlotEx(&preview,
                      (Rectangle){(float)(craftX + xx * (l.slotSize + l.pad)),
                                  (float)(craftY + yy * (l.slotSize + l.pad)),
                                  (float)l.slotSize, (float)l.slotSize},
                      &slots[i],
                      GUI_SLOT_FLAG_TAKE_ONLY | GUI_SLOT_FLAG_NO_QUICK, i,
                      NULL);
      }
    int outX = craftX + 3 * (l.slotSize + l.pad) + 30,
        outY = craftY + (3 * l.slotSize + 2 * l.pad) / 2 - l.slotSize / 2;
    Gui_AddSlotEx(&preview,
                  (Rectangle){(float)outX, (float)outY, (float)l.slotSize,
                              (float)l.slotSize},
                  &slots[9],
                  GUI_SLOT_FLAG_TAKE_ONLY | GUI_SLOT_FLAG_OUTPUT |
                      GUI_SLOT_FLAG_NO_QUICK,
                  9, NULL);
    Gui_AppendInventory(&preview, game->mainInv, INV_SLOTS, l.mainX, l.mainY,
                        l.slotSize, l.pad);
    built = true;
  }
  if (!built) {
    if (!preFilled)
      RecipeViewFillSlots(r, layoutM, slots, techTier);
    Gui_AddMachineDefaultSlots(&preview, &l, drawM, drawSlots, false);
    if (m != NULL) {
      if (m->buildGuiExtras)
        m->buildGuiExtras(&preview, &l, game, m, slots, false);
      Gui_AddProvidenceSlot(&preview, &l, m, slots, false);
    }
    Gui_AppendInventory(&preview, game->mainInv, INV_SLOTS, l.mainX, l.mainY,
                        l.slotSize, l.pad);
  }

  {
    Vector2 mouse = GetMousePosition();
    bool canMachine = machineCount > 1;
    bool canPage = pageCount > 1;
    Color mlc = canMachine && CheckCollisionPointRec(mouse, mLeft)
                    ? YELLOW
                    : (canMachine ? WHITE : GRAY);
    Color mrc = canMachine && CheckCollisionPointRec(mouse, mRight)
                    ? YELLOW
                    : (canMachine ? WHITE : GRAY);
    Color plc = canPage && CheckCollisionPointRec(mouse, pLeft)
                    ? YELLOW
                    : (canPage ? WHITE : GRAY);
    Color prc = canPage && CheckCollisionPointRec(mouse, pRight)
                    ? YELLOW
                    : (canPage ? WHITE : GRAY);
    Color slc = canMachine && CheckCollisionPointRec(mouse, sLeft)
                    ? YELLOW
                    : (canMachine ? WHITE : GRAY);
    Color src2 = canMachine && CheckCollisionPointRec(mouse, sRight)
                     ? YELLOW
                     : (canMachine ? WHITE : GRAY);
    DrawTextEx(Ui_Font(), "<",
               (Vector2){sLeft.x + 6, sLeft.y + (sLeft.height - 34.0f) * 0.5f},
               Ui_Scale(34), 0, slc);
    DrawTextEx(
        Ui_Font(), ">",
        (Vector2){sRight.x + 4, sRight.y + (sRight.height - 34.0f) * 0.5f},
        Ui_Scale(34), 0, src2);
    int vis = Gui_MachineStripVisibleCount(&l, machineCount);
    for (int k = 0; k < vis; k++) {
      Rectangle br = Gui_MachineStripBlockRect(&l, stripY, k);
      ItemId iconId = RecipeView_MachineBlockItem(machines[k]);
      if (iconId != ITEM_NONE) {
        ItemStack st = {0};
        st.id = iconId;
        st.count = 1;
        DrawStackIcon(&st, br.x, br.y, br.width, false);
      }
      if (k == machineIndex)
        DrawRectangleLinesEx(br, 3, YELLOW);
      else if (CheckCollisionPointRec(mouse, br))
        DrawRectangleLinesEx(br, 2, WHITE);
    }
    DrawRectangleRec((Rectangle){mLeft.x - 4, machineY - 6,
                                 (mRight.x + mRight.width) - (mLeft.x - 4) + 4,
                                 30},
                     (Color){39, 40, 59, 255});
    DrawRectangleRec((Rectangle){pLeft.x - 4, pageY - 6,
                                 (pRight.x + pRight.width) - (pLeft.x - 4) + 4,
                                 30},
                     (Color){39, 40, 59, 255});
    DrawTextEx(Ui_Font(), "<", (Vector2){mLeft.x + 6, mLeft.y - 8},
               Ui_Scale(34), 0, mlc);
    DrawTextEx(Ui_Font(), ">", (Vector2){mRight.x + 4, mRight.y - 8},
               Ui_Scale(34), 0, mrc);
    const MachineDef *mnDef = Machine_Find(r->machine);
    const char *mn = (mnDef && mnDef->name[0])
                         ? mnDef->name
                         : ((m && m->name[0]) ? m->name : r->machine);
    Vector2 mts = MeasureTextEx(Ui_Font(), mn, Ui_Scale(30), 0);
    DrawTextEx(Ui_Font(), mn, (Vector2){cx - mts.x * 0.5f, machineY - 6.0f},
               Ui_Scale(30), 0, WHITE);
    DrawTextEx(Ui_Font(), "<", (Vector2){pLeft.x + 4, pLeft.y - 9},
               Ui_Scale(34), 0, plc);
    DrawTextEx(Ui_Font(), ">", (Vector2){pRight.x + 12, pRight.y - 9},
               Ui_Scale(34), 0, prc);
    const char *pt = TextFormat("Page %d of %d", page + 1, pageCount);
    Vector2 ts = MeasureTextEx(Ui_Font(), pt, Ui_Scale(28), 0);
    DrawTextEx(Ui_Font(), pt, (Vector2){cx - ts.x * 0.5f, pageY - 5.0f},
               Ui_Scale(28), 0, WHITE);
  }

  RecipeViewFillTanks(r, tankM, &preview);
  RecipeViewMarkChances(r, m, &preview);
  if (strcasecmp(r->machine, RECIPE_MACHINE_CRAFTING_TABLE) != 0)
    preview.onDraw = Gui_DrawRecipeArrow;
  GuiScreen_Draw(&preview, NULL);
  Gui_DrawMachineMode(&preview, (int)r->mode);
  ItemId hoverRecipeItem = ITEM_NONE;
  FluidId hoverRecipeFluid = FLUID_NONE;
  int hoverRecipeMode = 0;
  bool hoverRecipeAction = false;
  bool hoverRecipeBookmark = false;
  bool historyNav = false;
  if (!game->guiSearchActive && game->recipeView.open &&
      (IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT))) {
    if (IsKeyPressed(KEY_R)) {
      historyNav = RecipeView_HistoryGo(game, 1);
    } else if (IsKeyPressed(KEY_U)) {
      historyNav = RecipeView_HistoryGo(game, -1);
    }
  }
  if (!game->guiSearchActive && !historyNav) {
    if (IsKeyPressed(KEY_R) || IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
      hoverRecipeAction = true;
      hoverRecipeMode = 0;
    } else if (IsKeyPressed(KEY_U) ||
               IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) {
      hoverRecipeAction = true;
      hoverRecipeMode = 1;
    } else if (IsKeyDown(KEY_A)) {
      hoverRecipeAction = true;
      hoverRecipeBookmark = true;
    }
  }
  if (hoverRecipeAction) {
    Vector2 mouse = GetMousePosition();
    for (int i = 0; i < preview.slotCount; i++) {
      GuiSlot *gs = &preview.slots[i];
      if (!CheckCollisionPointRec(mouse, gs->rect))
        continue;
      if (RecipeView_SlotTarget(gs, &preview, &hoverRecipeItem,
                                &hoverRecipeFluid))
        break;
    }
    if (hoverRecipeItem == ITEM_NONE && hoverRecipeFluid == FLUID_NONE &&
        (IsKeyPressed(KEY_R) || IsKeyPressed(KEY_U) || IsKeyDown(KEY_A))) {
      int vis = Gui_MachineStripVisibleCount(&l, machineCount);
      for (int k = 0; k < vis; k++) {
        Rectangle br = Gui_MachineStripBlockRect(&l, stripY, k);
        if (!CheckCollisionPointRec(mouse, br))
          continue;
        hoverRecipeItem = RecipeView_MachineBlockItem(machines[k]);
        break;
      }
    }
  }
  GuiScreen_Free(&preview);
  if (hoverRecipeBookmark) {
    if (BookmarkSweepConsume(hoverRecipeItem, hoverRecipeFluid))
      RecipeView_BookmarkTarget(game, hoverRecipeItem, hoverRecipeFluid);
  } else
    RecipeView_OpenTarget(game, hoverRecipeItem, hoverRecipeFluid,
                          hoverRecipeMode);
  if (r->energyType == RECIPE_ENERGY_EU) {
    VoltageTier machineTier =
        m != NULL ? (VoltageTier)m->voltageTier : (VoltageTier)r->voltageFloor;
    int steps =
        VoltageTier_OverclockSteps(machineTier, (VoltageTier)r->voltageFloor);
    uint32_t baseTime =
        r->time > 0 ? r->time
                    : (m != NULL && m->defaultTime > 0 ? m->defaultTime
                                                       : (uint32_t)TICK_HZ);
    unsigned time = VoltageTier_OcMinTicks(baseTime, steps);
    uint64_t eu = VoltageTier_OcEuPerTick((VoltageTier)r->voltageFloor, steps);
    if (eu == 0)
      eu = r->euPerTick;
    if (eu > UINT32_MAX)
      eu = UINT32_MAX;
    VoltageTier volts = steps > 0 ? machineTier : (VoltageTier)r->voltageFloor;
    const char *tierName = VoltageTier_Name(volts);
    const char *tierColor = VoltageTier_Color(volts);
    if (tierName == NULL)
      tierName = "-";
    if (tierColor == NULL)
      tierColor = "FFFFFF";
    char line[256];
    float seconds = (float)time / (game->world.tickHz > 0.0f
                                       ? game->world.tickHz
                                       : (float)TICK_HZ);
    snprintf(line, sizeof(line),
             "Time: %.1f s   Total EU: %llu   Voltage: ^%s%s^r", seconds,
             (unsigned long long)eu * (unsigned long long)time, tierColor,
             tierName);
    float fontSize = Ui_Scale(20);
    float lineW = Ui_MeasureTextMarkup(line, fontSize);
    Ui_DrawTextMarkup(line,
                      (Vector2){(float)preview.panelX +
                                    ((float)preview.panelW - lineW) * 0.5f,
                                (float)preview.panelY + 8.0f},
                      fontSize, WHITE);
  }
  {
    float btnSize = 28.0f;
    Rectangle pullBtn = {(float)(l.panelX + l.panelW - btnSize - 14),
                         (float)(l.mainY - 2 * btnSize - 18), btnSize, btnSize};
    Vector2 mouse = GetMousePosition();
    bool hot = CheckCollisionPointRec(mouse, pullBtn);
    DrawPullButton(pullBtn, hot);
    bool shift = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
    if (!game->guiSearchActive &&
        (IsKeyPressed(KEY_C) ||
         (hot && IsMouseButtonPressed(MOUSE_BUTTON_LEFT))))
      PullFromNearby(game, r, shift);
    if (hot) {
      const char *tip = shift ? "Pull all matching items into inventory"
                              : "Pull one craft from nearby storage (Shift: "
                                "pull all)";
      float fs = Ui_Scale(20);
      float tw = MeasureTextEx(Ui_Font(), tip, fs, 0).x;
      float tx = pullBtn.x - tw - 8.0f;
      float ty = pullBtn.y + 2.0f;
      DrawRectangle((int)tx - 4, (int)ty - 2, (int)tw + 8, (int)fs + 8,
                    (Color){0, 0, 0, 200});
      DrawTextEx(Ui_Font(), tip, (Vector2){tx, ty}, fs, 0, WHITE);
    }
  }
  {
    float btnSize = 28.0f;
    Rectangle fillBtn = {(float)(l.panelX + l.panelW - btnSize - 14),
                         (float)(l.mainY - btnSize - 12), btnSize, btnSize};
    Vector2 mouse = GetMousePosition();
    bool hot = CheckCollisionPointRec(mouse, fillBtn);
    bool fillMatches = false;
    if (strcasecmp(r->machine, RECIPE_MACHINE_CRAFTING_TABLE) == 0) {
      fillMatches = true;
    } else {
      BlockId bid = (BlockId)World_GetBlock(&game->world, game->guiBlockX,
                                            game->guiBlockY, game->guiBlockZ);
      const MachineDef *bm = bid != BLOCK_AIR ? Block_GetMachineDef(bid) : NULL;
      if (bm != NULL) {
        const char *rid = bm->recipeId != NULL && bm->recipeId[0] != '\0'
                              ? bm->recipeId
                              : bm->id;
        fillMatches = strcmp(rid, r->machine) == 0;
      }
    }
    if (fillMatches) {
      bool canFillNow = RecipeView_CanFill(game, r, NULL, 0);
      Texture2D slotTex = Ui_TexSlot();
      if (slotTex.id != 0)
        Ui_DrawPanelTex(slotTex, fillBtn,
                        canFillNow ? Ui_Tint(hot) : (Color){255, 90, 90, 255});
      else {
        DrawRectangleRec(fillBtn,
                         canFillNow ? (hot ? YELLOW : LIGHTGRAY) : RED);
        DrawRectangleLinesEx(fillBtn, 2,
                             canFillNow ? (hot ? YELLOW : LIGHTGRAY) : RED);
      }
      DrawTextEx(Ui_Font(), "+", (Vector2){fillBtn.x + 6, fillBtn.y - 6},
                 Ui_Scale(36), 0, hot ? YELLOW : WHITE);
      if (hot) {
        bool shift = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
        char missing[512];
        bool canFill = RecipeView_CanFill(game, r, missing, sizeof(missing));
        if (missing[0] != '\0') {
          float fontSize = Ui_Scale(20);
          float lineH = fontSize * 1.35f;
          int lineCount = 1;
          for (const char *p = missing; *p; p++)
            if (*p == '\n')
              lineCount++;
          float maxW = 0.0f;
          {
            const char *lineStart = missing;
            for (const char *p = missing;; p++) {
              if (*p == '\n' || *p == '\0') {
                char tmp[256];
                size_t len = (size_t)(p - lineStart);
                if (len >= sizeof(tmp))
                  len = sizeof(tmp) - 1;
                memcpy(tmp, lineStart, len);
                tmp[len] = '\0';
                Vector2 ts = MeasureTextEx(Ui_Font(), tmp, fontSize, 0);
                if (ts.x > maxW)
                  maxW = ts.x;
                if (*p == '\0')
                  break;
                lineStart = p + 1;
              }
            }
          }
          float padX = 8.0f, padY = 6.0f;
          float boxW = maxW + padX * 2.0f;
          float boxH =
              (float)lineCount * lineH + padY * 2.0f - (lineH - fontSize);
          float tx = mouse.x + 14.0f;
          float ty = mouse.y + 18.0f;
          if (tx + boxW > (float)w - 4.0f)
            tx = (float)w - 4.0f - boxW;
          if (ty + boxH > (float)h - 4.0f)
            ty = (float)h - 4.0f - boxH;
          if (tx < 4.0f)
            tx = 4.0f;
          if (ty < 4.0f)
            ty = 4.0f;
          DrawRectangleRec((Rectangle){tx, ty, boxW, boxH},
                           (Color){20, 20, 28, 235});
          DrawRectangleLinesEx((Rectangle){tx, ty, boxW, boxH}, 1,
                               (Color){120, 40, 40, 255});
          for (int pass = 0; pass < 2; pass++) {
            const char *lineStart = missing;
            float ly = ty + padY + (float)pass;
            for (const char *p = missing;; p++) {
              if (*p == '\n' || *p == '\0') {
                char tmp[256];
                size_t len = (size_t)(p - lineStart);
                if (len >= sizeof(tmp))
                  len = sizeof(tmp) - 1;
                memcpy(tmp, lineStart, len);
                tmp[len] = '\0';
                float lx = tx + padX + (float)pass;
                DrawTextEx(Ui_Font(), tmp, (Vector2){lx, ly}, fontSize, 0,
                           pass == 0 ? BLACK : RED);
                ly += lineH;
                if (*p == '\0')
                  break;
                lineStart = p + 1;
              }
            }
          }
        }
        (void)canFill;
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
          char miss2[512];
          if (RecipeView_FillBack(game, r, shift, miss2, sizeof(miss2)))
            return;
        }
      }
    }
  }
  free(indices);
}

LmbDragRef lmbDragRefs[128];
int lmbDragCount;
bool lmbDragPendingClick;
