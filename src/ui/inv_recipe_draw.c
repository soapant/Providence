#include "inv_internal.h"

bool IS_TerminalPatternModeActive(GameState *game);
bool IS_PatternFillFromRecipe(GameState *game, const Recipe *r);

#define RECIPE_PREVIEW_SLOTS_MAX 1024

static void RecipeView_DrawInfoLines(const GuiLayout *l,
                                     const RecipeInfoPage *info) {
  float cx = (float)l->panelX + (float)l->panelW * 0.5f;
  float y = (float)l->contentY + 8.0f;
  for (int i = 0; i < info->lineCount; i++) {
    Vector2 ts = MeasureTextEx(Ui_Font(), info->lines[i], Ui_Scale(22), 0);
    DrawTextEx(Ui_Font(), info->lines[i], (Vector2){cx - ts.x * 0.5f, y},
               Ui_Scale(22), 0, WHITE);
    y += Ui_Scale(30);
  }
}

typedef struct {
  GameState *game;
  const RecipeInfoPage *page;
} RecipeInfoDrawCtx;

static void RecipeView_InfoOnDraw(GuiScreen *scr, void *user) {
  RecipeInfoDrawCtx *ctx = user;
  if (ctx != NULL && ctx->page != NULL && ctx->page->onDraw != NULL)
    ctx->page->onDraw(scr, ctx->game, ctx->page->user);
}

typedef struct {
  GuiLayout l;
  GuiLayout lBase;
  int w, h;
  int headerH;
  float cx;
  float machineY;
  float pageY;
  float stripY;
  int drawPanelY;
  int drawPanelH;
  Rectangle mLeft, mRight, pLeft, pRight, sLeft, sRight;
} RecipeHeader;

static void RecipeHeaderRects(RecipeHeader *hd) {
  hd->cx = (float)hd->l.panelX + (float)hd->l.panelW * 0.5f;
  hd->machineY = (float)hd->l.panelY - 88.0f;
  hd->pageY = (float)hd->l.panelY - 46.0f;
  hd->drawPanelY = hd->l.panelY - hd->headerH;
  hd->drawPanelH = hd->l.panelH + hd->headerH;
  hd->mLeft = (Rectangle){hd->cx - 170.0f, hd->machineY, 32.0f, 32.0f};
  hd->mRight = (Rectangle){hd->cx + 138.0f, hd->machineY, 32.0f, 32.0f};
  hd->pLeft = (Rectangle){hd->cx - 96.0f, hd->pageY, 32.0f, 32.0f};
  hd->pRight = (Rectangle){hd->cx + 64.0f, hd->pageY, 32.0f, 32.0f};
  float stripSize = Gui_MachineStripBlockRect(&hd->l, 0.0f, 0).height;
  hd->stripY = (float)hd->drawPanelY - 4.0f - stripSize;
  hd->sLeft = Gui_MachineStripLeftRect(&hd->l, hd->stripY);
  hd->sRight = Gui_MachineStripRightRect(&hd->l, hd->stripY);
}

static void RecipeHeaderLayout(RecipeHeader *hd, int w, int h,
                               const char *machine) {
  memset(hd, 0, sizeof(*hd));
  hd->w = w;
  hd->h = h;
  hd->headerH = 130;
  hd->l = Gui_MakeLayout(w, h);
  hd->lBase = hd->l;
  const MachineDef *curM = Machine_Find(machine);
  if (curM != NULL)
    GuiLayout_FitMachine(&hd->l, curM, h);
  RecipeHeaderRects(hd);
}

static void RecipeHeaderRefit(RecipeHeader *hd, const MachineDef *filteredM) {
  hd->l = hd->lBase;
  GuiLayout_FitMachine(&hd->l, filteredM, hd->h);
  RecipeHeaderRects(hd);
}

typedef struct RecipeTab {
  bool info;
  int index;
} RecipeTab;

typedef struct RecipeViewNav {
  int infoCount;
  const int *indices;
  int count;
  const char *const *machines;
  int machineCount;
  int machineIndex;
  int *pageIndices;
  int pageCount;
  int page;
  int index;
  const RecipeTab *tabs;
  int tabCount;
} RecipeViewNav;

static int RecipeViewNavTab(const RecipeViewNav *nav) {
  if (nav->index < nav->infoCount) {
    for (int t = 0; t < nav->tabCount; t++)
      if (nav->tabs[t].info && nav->tabs[t].index == nav->index)
        return t;
  } else {
    for (int t = 0; t < nav->tabCount; t++)
      if (!nav->tabs[t].info && nav->tabs[t].index == nav->machineIndex)
        return t;
  }
  return 0;
}

static void RecipeViewNavSync(RecipeViewNav *nav) {
  if (nav->index < nav->infoCount) {
    nav->page = 0;
    nav->pageCount = 1;
    return;
  }
  int ri = nav->indices[nav->index - nav->infoCount];
  const Recipe *cur = Recipes_Get(ri);
  nav->machineIndex = 0;
  for (int k = 0; k < nav->machineCount; k++)
    if (cur != NULL && strcmp(nav->machines[k], cur->machine) == 0) {
      nav->machineIndex = k;
      break;
    }
  nav->pageCount = 0;
  for (int i = 0; i < nav->count; i++) {
    const Recipe *rr = Recipes_Get(nav->indices[i]);
    if (rr != NULL &&
        strcmp(rr->machine, nav->machines[nav->machineIndex]) == 0)
      nav->pageIndices[nav->pageCount++] = nav->indices[i];
  }
  nav->page = 0;
  for (int i = 0; i < nav->pageCount; i++)
    if (nav->pageIndices[i] == ri) {
      nav->page = i;
      break;
    }
}

static int RecipeViewNavIndexFor(const RecipeViewNav *nav, int recipeIdx) {
  for (int i = 0; i < nav->count; i++)
    if (nav->indices[i] == recipeIdx)
      return nav->infoCount + i;
  return nav->index;
}

static bool RecipeMachineSupportsRecipeId(const char *machineId,
                                          const char *recipeId) {
  if (machineId == NULL || recipeId == NULL)
    return false;
  if (strcmp(machineId, recipeId) == 0)
    return true;
  const MachineDef *md = Machine_Find(machineId);
  if (md == NULL)
    return false;
  for (int j = 0; j < Machine_RecipeIdCount(md); j++) {
    const char *id = Machine_RecipeIdAt(md, j);
    if (id != NULL && strcmp(id, recipeId) == 0)
      return true;
  }
  return false;
}

static int RecipeView_CollectProcessors(const char *recipeId, const char **out,
                                        int maxOut) {
  int count = 0;
  if (recipeId == NULL || recipeId[0] == '\0' || out == NULL || maxOut <= 0)
    return 0;
  if (strcmp(recipeId, RECIPE_MACHINE_CRAFTING_TABLE) == 0) {
    out[count++] = RECIPE_MACHINE_CRAFTING_TABLE;
    return count;
  }
  int machineCount = Machine_Count();
  for (int i = 0; i < machineCount && count < maxOut; i++) {
    const MachineDef *m = Machine_Get(i);
    if (m == NULL || !RecipeMachineSupportsRecipeId(m->id, recipeId))
      continue;
    bool dup = false;
    for (int j = 0; j < count; j++) {
      if (strcmp(out[j], m->id) == 0) {
        dup = true;
        break;
      }
    }
    if (!dup)
      out[count++] = m->id;
  }
  int minTier = VOLT_COUNT;
  for (int i = 0; i < count; i++) {
    const MachineDef *m = Machine_Find(out[i]);
    if (m != NULL && m->multiblock == NULL && (int)m->voltageTier < minTier)
      minTier = (int)m->voltageTier;
  }
  int write = 0;
  for (int i = 0; i < count; i++) {
    const MachineDef *m = Machine_Find(out[i]);
    if (m != NULL && m->multiblock == NULL && (int)m->voltageTier <= minTier)
      continue;
    out[write++] = out[i];
  }
  count = write;
  for (int i = 1; i < count; i++) {
    const char *keep = out[i];
    const MachineDef *km = Machine_Find(keep);
    int kmMb = (km != NULL && km->multiblock != NULL) ? 1 : 0;
    int kmTier = km != NULL ? (int)km->voltageTier : 255;
    int j = i - 1;
    while (j >= 0) {
      const MachineDef *jm = Machine_Find(out[j]);
      int jmMb = (jm != NULL && jm->multiblock != NULL) ? 1 : 0;
      int jmTier = jm != NULL ? (int)jm->voltageTier : 255;
      bool swap = false;
      if (jmMb != kmMb)
        swap = jmMb > kmMb;
      else if (jmTier != kmTier)
        swap = jmTier > kmTier;
      if (!swap)
        break;
      out[j + 1] = out[j];
      j--;
    }
    out[j + 1] = keep;
  }
  return count;
}

typedef struct {
  Rectangle panel;
  float icon;
  float pad;
  int rows;
  float startY;
} RecipeMachineStrip;

static RecipeMachineStrip RecipeMachineStrip_Make(Rectangle panel) {
  RecipeMachineStrip s = {0};
  s.panel = panel;
  s.icon = 48.0f;
  s.pad = 6.0f;
  s.startY = panel.y + 4.0f;
  float avail = (panel.y + panel.height) - s.startY - 8.0f;
  int rows = (int)((avail + s.pad) / (s.icon + s.pad));
  s.rows = rows < 1 ? 1 : rows;
  return s;
}

static Rectangle RecipeMachineStrip_Rect(const RecipeMachineStrip *s,
                                         int index) {
  int col = index / s->rows;
  int row = index % s->rows;
  float x =
      s->panel.x - s->pad - (float)(col + 1) * (s->icon + s->pad) + s->pad;
  float y = s->startY + (float)row * (s->icon + s->pad);
  return (Rectangle){x, y, s->icon, s->icon};
}

static int RecipeMachineStrip_Hit(const RecipeMachineStrip *s, int count,
                                  Vector2 mouse) {
  for (int i = 0; i < count; i++) {
    if (CheckCollisionPointRec(mouse, RecipeMachineStrip_Rect(s, i)))
      return i;
  }
  return -1;
}

static void RecipeViewNavClick(const RecipeHeader *hd, RecipeViewNav *nav) {
  Vector2 mouse = GetMousePosition();
  int tab = RecipeViewNavTab(nav);
  int tabCount = nav->tabCount;
  if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && tabCount > 1) {
    int newTab = tab;
    if (CheckCollisionPointRec(mouse, hd->mLeft) ||
        CheckCollisionPointRec(mouse, hd->sLeft))
      newTab = (tab - 1 + tabCount) % tabCount;
    else if (CheckCollisionPointRec(mouse, hd->mRight) ||
             CheckCollisionPointRec(mouse, hd->sRight))
      newTab = (tab + 1) % tabCount;
    else {
      int vis = Gui_MachineStripVisibleCount(&hd->l, tabCount);
      for (int k = 0; k < vis; k++)
        if (CheckCollisionPointRec(
                mouse, Gui_MachineStripBlockRect(&hd->l, hd->stripY, k))) {
          newTab = k;
          break;
        }
    }
    if (newTab != tab) {
      if (nav->tabs[newTab].info) {
        nav->index = nav->tabs[newTab].index;
      } else {
        int mi = nav->tabs[newTab].index;
        for (int i = 0; i < nav->count; i++) {
          const Recipe *rr = Recipes_Get(nav->indices[i]);
          if (rr != NULL && strcmp(rr->machine, nav->machines[mi]) == 0) {
            nav->index = nav->infoCount + i;
            break;
          }
        }
      }
      RecipeViewNavSync(nav);
      return;
    }
  }
  if (nav->index >= nav->infoCount && nav->pageCount > 1 &&
      IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
    if (CheckCollisionPointRec(mouse, hd->pLeft))
      nav->page = (nav->page - 1 + nav->pageCount) % nav->pageCount;
    else if (CheckCollisionPointRec(mouse, hd->pRight))
      nav->page = (nav->page + 1) % nav->pageCount;
    else
      return;
    nav->index = RecipeViewNavIndexFor(nav, nav->pageIndices[nav->page]);
    RecipeViewNavSync(nav);
  }
}

static void RecipeViewHeaderDraw(const RecipeHeader *hd, const char *title,
                                 const ItemId *icons, int iconCount,
                                 int iconIndex, int page, int pageCount) {
  Vector2 mouse = GetMousePosition();
  bool canMachine = iconCount > 1;
  bool canPage = pageCount > 1;
  Color mlc = canMachine && CheckCollisionPointRec(mouse, hd->mLeft)
                  ? YELLOW
                  : (canMachine ? WHITE : GRAY);
  Color mrc = canMachine && CheckCollisionPointRec(mouse, hd->mRight)
                  ? YELLOW
                  : (canMachine ? WHITE : GRAY);
  Color plc = canPage && CheckCollisionPointRec(mouse, hd->pLeft)
                  ? YELLOW
                  : (canPage ? WHITE : GRAY);
  Color prc = canPage && CheckCollisionPointRec(mouse, hd->pRight)
                  ? YELLOW
                  : (canPage ? WHITE : GRAY);
  Color slc = canMachine && CheckCollisionPointRec(mouse, hd->sLeft)
                  ? YELLOW
                  : (canMachine ? WHITE : GRAY);
  Color src2 = canMachine && CheckCollisionPointRec(mouse, hd->sRight)
                   ? YELLOW
                   : (canMachine ? WHITE : GRAY);
  DrawTextEx(Ui_Font(), "<",
             (Vector2){hd->sLeft.x + 6,
                       hd->sLeft.y + (hd->sLeft.height - 34.0f) * 0.5f},
             Ui_Scale(34), 0, slc);
  DrawTextEx(Ui_Font(), ">",
             (Vector2){hd->sRight.x + 4,
                       hd->sRight.y + (hd->sRight.height - 34.0f) * 0.5f},
             Ui_Scale(34), 0, src2);
  int vis = Gui_MachineStripVisibleCount(&hd->l, iconCount);
  for (int k = 0; k < vis; k++) {
    Rectangle br = Gui_MachineStripBlockRect(&hd->l, hd->stripY, k);
    if (icons[k] != ITEM_NONE) {
      ItemStack st = {0};
      st.id = icons[k];
      st.count = 1;
      DrawStackIcon(&st, br.x, br.y, br.width, false);
    }
    if (k == iconIndex)
      DrawRectangleLinesEx(br, 3, YELLOW);
    else if (CheckCollisionPointRec(mouse, br))
      DrawRectangleLinesEx(br, 2, WHITE);
  }
  DrawRectangleRec(
      (Rectangle){hd->mLeft.x - 4, hd->machineY - 6,
                  (hd->mRight.x + hd->mRight.width) - (hd->mLeft.x - 4) + 4,
                  30},
      (Color){39, 40, 59, 255});
  DrawRectangleRec(
      (Rectangle){hd->pLeft.x - 4, hd->pageY - 6,
                  (hd->pRight.x + hd->pRight.width) - (hd->pLeft.x - 4) + 4,
                  30},
      (Color){39, 40, 59, 255});
  DrawTextEx(Ui_Font(), "<", (Vector2){hd->mLeft.x + 6, hd->mLeft.y - 8},
             Ui_Scale(34), 0, mlc);
  DrawTextEx(Ui_Font(), ">", (Vector2){hd->mRight.x + 4, hd->mRight.y - 8},
             Ui_Scale(34), 0, mrc);
  Vector2 mts = MeasureTextEx(Ui_Font(), title, Ui_Scale(30), 0);
  DrawTextEx(Ui_Font(), title,
             (Vector2){hd->cx - mts.x * 0.5f, hd->machineY - 6.0f},
             Ui_Scale(30), 0, WHITE);
  DrawTextEx(Ui_Font(), "<", (Vector2){hd->pLeft.x + 4, hd->pLeft.y - 9},
             Ui_Scale(34), 0, plc);
  DrawTextEx(Ui_Font(), ">", (Vector2){hd->pRight.x + 12, hd->pRight.y - 9},
             Ui_Scale(34), 0, prc);
  const char *pt = TextFormat("Page %d of %d", page + 1, pageCount);
  Vector2 ts = MeasureTextEx(Ui_Font(), pt, Ui_Scale(28), 0);
  DrawTextEx(Ui_Font(), pt, (Vector2){hd->cx - ts.x * 0.5f, hd->pageY - 5.0f},
             Ui_Scale(28), 0, WHITE);
}

static void RecipeView_DrawMachineStrip(const RecipeMachineStrip *s,
                                        const ItemId *icons, int count,
                                        int selected) {
  Vector2 mouse = GetMousePosition();
  for (int i = 0; i < count; i++) {
    Rectangle br = RecipeMachineStrip_Rect(s, i);
    bool hot = CheckCollisionPointRec(mouse, br);
    if (icons[i] != ITEM_NONE) {
      ItemStack st = {0};
      st.id = icons[i];
      st.count = 1;
      DrawStackIcon(&st, br.x, br.y, br.width, false);
    }
    if (i == selected)
      DrawRectangleLinesEx(br, 3, YELLOW);
    else if (hot)
      DrawRectangleLinesEx(br, 2, WHITE);
    if (hot && icons[i] != ITEM_NONE) {
      Item *it = Item_Get(icons[i]);
      const char *name = (it != NULL && it->displayName && it->displayName[0])
                             ? it->displayName
                             : (it != NULL && it->name[0] ? it->name : "?");
      int boxW = (int)Ui_MeasureTextMarkup(name, Ui_Scale(20)) + 8;
      Color tipColor = WHITE;
      Gui_QueueTooltip((Rectangle){mouse.x + 14, mouse.y - 10, (float)boxW, 26},
                       &name, &tipColor, 1);
    }
  }
}

void RecipeView_Draw(GameState *game, int w, int h) {
  if (!game->recipeView.open)
    return;
  bool machineMode = game->recipeView.machine[0] != '\0';
  if (!machineMode && game->recipeView.item == ITEM_NONE &&
      game->recipeView.fluid == FLUID_NONE)
    return;

  RecipeInfoPage infos[RECIPE_INFO_MAX_PAGES];
  int infoCount =
      RecipeInfo_BuildAll(game, game->recipeView.item, game->recipeView.fluid,
                          game->recipeView.mode, infos, RECIPE_INFO_MAX_PAGES);
  int max = Recipes_Count();
  int *indices = max > 0 ? malloc((size_t)max * sizeof(int)) : NULL;
  int count = indices != NULL ? RecipeView_Indices(game, indices, max) : 0;
  int total = infoCount + count;
  if (total <= 0) {
    free(indices);
    game->recipeView.open = false;
    return;
  }
  if (game->recipeView.index < 0)
    game->recipeView.index = 0;
  if (game->recipeView.index >= total)
    game->recipeView.index = total - 1;

  const char *machines[count > 0 ? count : 1];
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
  for (int k = 1; k < machineCount; k++) {
    if (strcmp(machines[k], RECIPE_MACHINE_CRAFTING_TABLE) == 0) {
      const char *ct = machines[k];
      memmove(&machines[1], &machines[0], (size_t)k * sizeof(machines[0]));
      machines[0] = ct;
      break;
    }
  }

  int tabCount = infoCount + machineCount;
  RecipeTab tabs[tabCount > 0 ? tabCount : 1];
  int tabN = 0;
  for (int i = 0; i < infoCount; i++)
    if (!infos[i].lastTab)
      tabs[tabN++] = (RecipeTab){true, i};
  for (int k = 0; k < machineCount; k++)
    tabs[tabN++] = (RecipeTab){false, k};
  for (int i = 0; i < infoCount; i++)
    if (infos[i].lastTab)
      tabs[tabN++] = (RecipeTab){true, i};

  int pageIndices[count > 0 ? count : 1];
  RecipeViewNav nav = {
      .infoCount = infoCount,
      .indices = indices,
      .count = count,
      .machines = machines,
      .machineCount = machineCount,
      .machineIndex = 0,
      .pageIndices = pageIndices,
      .pageCount = 0,
      .page = 0,
      .index = game->recipeView.index,
      .tabs = tabs,
      .tabCount = tabN,
  };
  RecipeViewNavSync(&nav);

  const char *fitName = nav.index >= infoCount && machineCount > 0
                            ? machines[nav.machineIndex]
                            : "";
  RecipeHeader hd;
  RecipeHeaderLayout(&hd, w, h, fitName);
  bool clickHandled = false;
  if (nav.index < infoCount) {
    RecipeViewNavClick(&hd, &nav);
    clickHandled = true;
    game->recipeView.index = nav.index;
    if (nav.index >= infoCount && machineCount > 0)
      RecipeHeaderLayout(&hd, w, h, machines[nav.machineIndex]);
  }

  ItemId icons[tabCount > 0 ? tabCount : 1];
  for (int k = 0; k < tabN; k++) {
    if (tabs[k].info)
      icons[k] = infos[tabs[k].index].iconItem;
    else
      icons[k] = RecipeView_MachineBlockItem(machines[tabs[k].index]);
  }
  const char *title;
  if (nav.index < infoCount) {
    title = infos[nav.index].header;
  } else {
    const MachineDef *md = Machine_Find(machines[nav.machineIndex]);
    title = md != NULL && md->name[0] != '\0' ? md->name
                                              : machines[nav.machineIndex];
  }
  int tab = RecipeViewNavTab(&nav);

  if (nav.index < infoCount) {
    GuiLayout l = hd.l;
    RecipeInfoPage *info = &infos[nav.index];
    DrawRectangle(0, 0, w, h, (Color){0, 0, 0, 120});
    Ui_DrawPanel(UI_PANEL_MAIN,
                 (Rectangle){(float)l.panelX, (float)hd.drawPanelY,
                             (float)l.panelW, (float)hd.drawPanelH},
                 WHITE);
    RecipeViewHeaderDraw(&hd, title, icons, tabCount, tab, nav.page,
                         nav.pageCount);
    GuiScreen preview = {0};
    GuiScreen_Init(&preview, l.panelX, l.panelY, l.panelW, l.panelH,
                   info->title);
    preview.contentY = l.contentY;
    preview.mainY = l.mainY;
    if (info->buildContent != NULL)
      info->buildContent(&preview, &l, game, info->user);
    else
      Gui_AppendInventory(&preview, game->mainInv, INV_SLOTS, l.mainX, l.mainY,
                          l.slotSize, l.pad);
    RecipeInfoDrawCtx drawCtx = {game, info};
    preview.onDraw = RecipeView_InfoOnDraw;
    preview.ctx = &drawCtx;
    GuiScreen_Draw(&preview, NULL);
    if (info->drawOverride != NULL)
      info->drawOverride(&preview, game, info->user);
    else
      RecipeView_DrawInfoLines(&l, info);
    if (!game->guiSearchActive && Input_ModDown(INPUT_MOD_SHIFT)) {
      if (Input_ActionPressed(INPUT_RECIPE_HISTORY_NEXT))
        RecipeView_HistoryGo(game, 1);
      else if (Input_ActionPressed(INPUT_RECIPE_HISTORY_PREV))
        RecipeView_HistoryGo(game, -1);
    }
    free(indices);
    return;
  }

  const Recipe *r = Recipes_Get(indices[nav.index - infoCount]);
  if (!r) {
    free(indices);
    return;
  }

  const MachineDef *m = Machine_Find(r->machine);
  int genericCount = r->inputCount + r->outputCount;
  MachineSlot genericSlots[RECIPE_PREVIEW_SLOTS_MAX];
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
  if (slotTotal > RECIPE_PREVIEW_SLOTS_MAX)
    slotTotal = RECIPE_PREVIEW_SLOTS_MAX;
  ItemStack slots[RECIPE_PREVIEW_SLOTS_MAX];
  memset(slots, 0, (size_t)slotTotal * sizeof(ItemStack));
  MachineSlot filteredSlots[RECIPE_PREVIEW_SLOTS_MAX];
  MachineFluidTankDef filteredTanks[BLOCK_FLUID_TANKS_MAX];
  ItemStack filteredStacks[RECIPE_PREVIEW_SLOTS_MAX];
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
      RecipeHeaderRefit(&hd, &filteredM);
    }
  }
  if (!clickHandled)
    RecipeViewNavClick(&hd, &nav);
  game->recipeView.index = nav.index;
  tab = RecipeViewNavTab(&nav);
  if (nav.index < infoCount) {
    title = infos[nav.index].header;
  } else {
    const MachineDef *md = Machine_Find(machines[nav.machineIndex]);
    title = md != NULL && md->name[0] != '\0' ? md->name
                                              : machines[nav.machineIndex];
  }
  r = Recipes_Get(indices[nav.index - infoCount]);
  if (!r) {
    free(indices);
    return;
  }
  GuiLayout l = hd.l;
  const char *procMachines[256];
  int procMachineCount = 0;
  ItemId procIcons[256];
  int procSelected = -1;
  if (r != NULL) {
    procMachineCount = RecipeView_CollectProcessors(
        r->machine, procMachines,
        (int)(sizeof(procMachines) / sizeof(procMachines[0])));
    for (int i = 0; i < procMachineCount; i++) {
      procIcons[i] = RecipeView_MachineBlockItem(procMachines[i]);
      const char *sel =
          nav.machineCount > 0 ? nav.machines[nav.machineIndex] : r->machine;
      if (procSelected < 0 &&
          (strcmp(procMachines[i], sel) == 0 ||
           RecipeMachineSupportsRecipeId(procMachines[i], sel) ||
           RecipeMachineSupportsRecipeId(sel, procMachines[i])))
        procSelected = i;
    }
  }
  Rectangle panel = {(float)l.panelX, (float)hd.drawPanelY, (float)l.panelW,
                     (float)hd.drawPanelH};
  RecipeMachineStrip vstrip = RecipeMachineStrip_Make(panel);
  DrawRectangle(0, 0, w, h, (Color){0, 0, 0, 120});
  Ui_DrawPanel(UI_PANEL_MAIN, panel, WHITE);
  RecipeView_DrawMachineStrip(&vstrip, procIcons, procMachineCount,
                              procSelected);
  if (nav.index < infoCount) {
    RecipeInfoPage *info = &infos[nav.index];
    RecipeViewHeaderDraw(&hd, info->header, icons, tabCount, tab, 0, 1);
    RecipeView_DrawInfoLines(&l, info);
    free(indices);
    return;
  }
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
    if (m != NULL && m->buildGuiExtras)
      m->buildGuiExtras(&preview, &l, game, m, slots, false);
    Gui_AppendInventory(&preview, game->mainInv, INV_SLOTS, l.mainX, l.mainY,
                        l.slotSize, l.pad);
  }

  RecipeViewHeaderDraw(&hd, title, icons, tabCount, tab, nav.page,
                       nav.pageCount);
  RecipeViewFillTanks(r, tankM, &preview);
  RecipeViewMarkChances(r, m, &preview);
  if (strcasecmp(r->machine, RECIPE_MACHINE_CRAFTING_TABLE) != 0)
    preview.onDraw = Gui_DrawRecipeArrow;
  GuiScreen_Draw(&preview, NULL);
  Gui_DrawMachineMode(&preview, (int)r->mode);
  bool fluidCellClick = false;
  if (!game->guiSearchActive && (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) ||
                                 IsMouseButtonPressed(MOUSE_BUTTON_RIGHT))) {
    bool lp = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
    bool rp = IsMouseButtonPressed(MOUSE_BUTTON_RIGHT);
    Vector2 mouse = GetMousePosition();
    for (int i = 0; i < preview.slotCount; i++) {
      GuiSlot *gs = &preview.slots[i];
      if (!CheckCollisionPointRec(mouse, gs->rect))
        continue;
      fluidCellClick = InvFluidCellClick(game, gs, lp, rp);
      break;
    }
  }
  ItemId hoverRecipeItem = ITEM_NONE;
  FluidId hoverRecipeFluid = FLUID_NONE;
  int hoverRecipeMode = 0;
  bool hoverRecipeAction = false;
  bool hoverRecipeBookmark = false;
  bool historyNav = false;
  if (!game->guiSearchActive && game->recipeView.open &&
      Input_ModDown(INPUT_MOD_SHIFT)) {
    if (Input_ActionPressed(INPUT_RECIPE_HISTORY_NEXT)) {
      historyNav = RecipeView_HistoryGo(game, 1);
    } else if (Input_ActionPressed(INPUT_RECIPE_HISTORY_PREV)) {
      historyNav = RecipeView_HistoryGo(game, -1);
    }
  }
  if (!game->guiSearchActive && !historyNav && !fluidCellClick) {
    if (Input_ActionPressed(INPUT_RECIPE) ||
        IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
      hoverRecipeAction = true;
      hoverRecipeMode = 0;
    } else if (Input_ActionPressed(INPUT_USES) ||
               IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) {
      hoverRecipeAction = true;
      hoverRecipeMode = 1;
    } else if (Input_ActionDown(INPUT_BOOKMARK)) {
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
    if (hoverRecipeItem == ITEM_NONE && hoverRecipeFluid == FLUID_NONE) {
      int hit = RecipeMachineStrip_Hit(&vstrip, procMachineCount, mouse);
      if (hit >= 0 && hit < procMachineCount) {
        hoverRecipeItem = procIcons[hit];
      } else if (Input_ActionPressed(INPUT_RECIPE) ||
                 Input_ActionPressed(INPUT_USES) ||
                 Input_ActionDown(INPUT_BOOKMARK)) {
        int vis = Gui_MachineStripVisibleCount(&l, tabCount);
        for (int k = 0; k < vis; k++) {
          Rectangle br = Gui_MachineStripBlockRect(&l, hd.stripY, k);
          if (!CheckCollisionPointRec(mouse, br))
            continue;
          hoverRecipeItem = icons[k];
          break;
        }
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
    VoltageTier volts = steps > 0 ? machineTier : (VoltageTier)r->voltageFloor;
    const char *tierName = VoltageTier_Name(volts);
    const char *tierColor = VoltageTier_Color(volts);
    if (tierName == NULL)
      tierName = "-";
    if (tierColor == NULL)
      tierColor = "FFFFFF";
    char line[256];
    char euText[48];
    U128_Format(euText, sizeof(euText), (U128)eu * (U128)time);
    float seconds =
        (float)time /
        (game->world.tickHz > 0.0f ? game->world.tickHz : (float)TICK_HZ);
    snprintf(line, sizeof(line),
             "Time: %.1f s   Total EU: %s   Voltage: ^%s%s^r", seconds, euText,
             tierColor, tierName);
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
    bool shift = Input_ModDown(INPUT_MOD_SHIFT);
    if (!game->guiSearchActive &&
        (Input_ActionPressed(INPUT_RECIPE_PULL) ||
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
    bool patMode = IS_TerminalPatternModeActive(game);
    bool fillMatches = false;
    if (patMode) {
      fillMatches = true;
    } else if (strcasecmp(r->machine, RECIPE_MACHINE_CRAFTING_TABLE) == 0) {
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
      bool canFillNow = patMode ? true : RecipeView_CanFill(game, r, NULL, 0);
      Ui_DrawPanel(UI_PANEL_SLOT, fillBtn,
                   canFillNow ? Ui_Tint(hot) : (Color){255, 90, 90, 255});
      DrawRectangleLinesEx(fillBtn, 2,
                           canFillNow ? (hot ? YELLOW : LIGHTGRAY) : RED);
      DrawTextEx(Ui_Font(), "+", (Vector2){fillBtn.x + 7, fillBtn.y - 6},
                 Ui_Scale(36), 0, hot ? YELLOW : WHITE);
      if (hot) {
        bool shift = Input_ModDown(INPUT_MOD_SHIFT);
        char missing[512];
        missing[0] = '\0';
        bool canFill =
            patMode ? true
                    : RecipeView_CanFill(game, r, missing, sizeof(missing));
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
          if (patMode) {
            if (IS_PatternFillFromRecipe(game, r)) {
              game->recipeView.open = false;
              return;
            }
          } else {
            char miss2[512];
            if (RecipeView_FillBack(game, r, shift, miss2, sizeof(miss2)))
              return;
          }
        }
      }
    }
  }
  free(indices);
}

LmbDragRef lmbDragRefs[128];
int lmbDragCount;
bool lmbDragPendingClick;
