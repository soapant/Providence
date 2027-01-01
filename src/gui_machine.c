#include "gui.h"
#include "block.h"
#include "block_keys.h"
#include "world.h"
#include "machines.h"
#include "providence.h"
#include "energy_tier.h"
#include "capability.h"
#include "game.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static bool GuiMachineKindIsEu(const struct MachineDef *m) {
  return m != NULL && (m->kind == MACHINE_KIND_EU_CONSUMER ||
                       m->kind == MACHINE_KIND_EU_PRODUCER);
}

static bool GuiMachineIsController(const struct MachineDef *m) {
  return m != NULL && m->multiblock != NULL;
}

static uint64_t GuiGeneratorRate(const struct MachineDef *m) {
  if (m == NULL)
    return 0;
  if (m->energyStorageCount > 0 && m->energyStorages[0].maxExtract > 0)
    return m->energyStorages[0].maxExtract;
  return VoltageTier_EuPerTick((VoltageTier)m->voltageTier);
}

static void GuiHoverGeneratorInfo(GuiSlot *slot, GuiScreen *screen,
                                  void *user) {
  (void)slot;
  (void)screen;
  const struct MachineDef *m = (const struct MachineDef *)user;
  const char *tierName = VoltageTier_Name((VoltageTier)m->voltageTier);
  uint8_t grade = 0;
  if (screen->bound) {
    MachineContext ctx = {0};
    ctx.world = screen->boundWorld;
    ctx.x = screen->boundX;
    ctx.y = screen->boundY;
    ctx.z = screen->boundZ;
    ctx.state = World_GetBlockState(screen->boundWorld, screen->boundX,
                                    screen->boundY, screen->boundZ);
    ctx.def = m;
    grade = Machine_Providence(&ctx);
  }
  uint64_t baseRate = GuiGeneratorRate(m);
  uint64_t rateMilli = baseRate * PROVIDENCE_MULT_SCALE;
  const ProvidenceTier *prov = Providence_Get((int)grade);
  if (prov != NULL && prov->euMult > 0 &&
      baseRate <= UINT64_MAX / (PROVIDENCE_MULT_SCALE * PROVIDENCE_MULT_SCALE))
    rateMilli = baseRate * PROVIDENCE_MULT_SCALE * PROVIDENCE_MULT_SCALE /
                (uint64_t)prov->euMult;
  uint64_t whole = rateMilli / PROVIDENCE_MULT_SCALE;
  uint64_t frac = (rateMilli % PROVIDENCE_MULT_SCALE) / 100u;
  char rateText[32];
  if (frac != 0)
    snprintf(rateText, sizeof(rateText), "%llu.%llu", (unsigned long long)whole,
             (unsigned long long)frac);
  else
    snprintf(rateText, sizeof(rateText), "%llu", (unsigned long long)whole);
  char buf[64];
  snprintf(buf, sizeof(buf), "%s EU/t (%s)", rateText,
           tierName != NULL ? tierName : "?");
  Vector2 mouse = GetMousePosition();
  float tsize = Ui_Scale(18);
  int tw = (int)Ui_MeasureTextMarkup(buf, tsize);
  Rectangle tip = {mouse.x + 12.0f, mouse.y - 24.0f, (float)tw + 8.0f, 24.0f};
  const char *lines[1] = {buf};
  const Color colors[1] = {WHITE};
  Gui_QueueTooltip(tip, lines, colors, 1);
}

static float GuiMachineModeWidth(int mode);

static void GuiDrawMachineEnergyBar(GuiScreen *screen,
                                    const struct MachineDef *m) {
  if (m == NULL || !screen->bound || m->energyStorageCount <= 0)
    return;
  U128 amount = 0, capacity = 0;
  if (!World_BlockStateGetEnergy(screen->boundWorld, screen->boundX,
                                 screen->boundY, screen->boundZ, 0, &amount,
                                 &capacity) ||
      capacity == 0)
    return;
  BlockState *modeState = World_GetBlockState(
      screen->boundWorld, screen->boundX, screen->boundY, screen->boundZ);
  int machineMode =
      modeState != NULL ? BlockState_GetInt(modeState, MACHINE_MODE_KEY, 0) : 0;
  int w = screen->panelW - 2 * GUI_SLOT_PAD -
          (int)GuiMachineModeWidth(machineMode) - GUI_SLOT_PAD;
  if (w < 60)
    w = 60;
  int h = 16;
  int x = screen->panelX + GUI_SLOT_PAD;
  int y = screen->panelY + GUI_SLOT_PAD;
  DrawRectangle(x, y, w, h, (Color){39, 40, 59, 255});
  int fill = (int)(((double)amount / (double)capacity) * (double)w);
  if (fill > w)
    fill = w;
  DrawRectangle(x, y, fill, h, (Color){80, 180, 80, 230});
  DrawRectangleLines(x, y, w, h, (Color){140, 140, 140, 200});
  char aText[48], cText[48];
  U128_Format(aText, sizeof(aText), amount);
  U128_Format(cText, sizeof(cText), capacity);
  char buf[128];
  snprintf(buf, sizeof(buf), "%s / %s EU", aText, cText);
  DrawTextEx(Ui_Font(), buf, (Vector2){(float)x + 4, (float)y + 1},
             Ui_Scale(18), 0, WHITE);
}

static void GuiScreenContentRange(const GuiScreen *screen, int *contentY,
                                  int *mainY) {
  int step = GUI_SLOT_SIZE + GUI_SLOT_PAD;
  if (screen->mainY > 0) {
    *contentY = screen->contentY;
    *mainY = screen->mainY;
    return;
  }
  *contentY = screen->panelY + GUI_SLOT_PAD + 20;
  *mainY = *contentY + 3 * step + 32;
}

void Gui_DrawRecipeArrow(GuiScreen *screen, void *user) {
  (void)user;
  int contentY, mainY;
  GuiScreenContentRange(screen, &contentY, &mainY);
  float cx = (float)screen->panelX + (float)screen->panelW * 0.5f;
  float cy = (float)(contentY + mainY) * 0.5f;
  Vector2 mouse = GetMousePosition();
  Rectangle arrowRect = Gui_RecipeArrowRect(screen);
  bool hot = CheckCollisionPointRec(mouse, arrowRect);
  Color col = hot ? YELLOW : (Color){39, 40, 59, 255};

  float headSide = 46.0f;
  float headHalf = headSide * 0.5f;
  float headHeight = headSide * 0.8660254f;
  float tipX = cx + 50.0f;
  float baseX = tipX - headHeight;
  float shaftStart = cx - 46.0f;
  float shaftThickness = 8.0f;

  DrawRectangle((int)shaftStart, (int)(cy - shaftThickness * 0.5f),
                (int)(baseX - shaftStart + 2.0f), (int)shaftThickness, col);
  DrawTriangle((Vector2){baseX, cy - headHalf}, (Vector2){baseX, cy + headHalf},
               (Vector2){tipX, cy}, col);

  float ratio = 0.0f;
  if (screen->bound) {
    BlockState *st = World_GetBlockState(screen->boundWorld, screen->boundX,
                                         screen->boundY, screen->boundZ);
    if (st != NULL && st->progress > 0) {
      int fullTime = BlockState_GetInt(st, MACHINE_FULL_TIME_KEY, 0);
      if (fullTime > 0) {
        ratio = (float)st->progress / (float)fullTime;
        if (ratio > 1.0f)
          ratio = 1.0f;
      }
    }
  }
  if (ratio > 0.0f) {
    float fillWidth = (tipX - shaftStart) * ratio;
    Color fill = (Color){100, 160, 255, 255};
    BeginScissorMode((int)shaftStart, (int)(cy - headHalf), (int)fillWidth,
                     (int)(headHalf * 2.0f));
    DrawRectangle((int)shaftStart, (int)(cy - shaftThickness * 0.5f),
                  (int)(baseX - shaftStart + 2.0f), (int)shaftThickness, fill);
    DrawTriangle((Vector2){baseX, cy - headHalf},
                 (Vector2){baseX, cy + headHalf}, (Vector2){tipX, cy}, fill);
    EndScissorMode();
  }

  if (hot) {
    const char *text = "Show Recipes";
    float tsize = Ui_Scale(18);
    int tw = (int)Ui_MeasureTextMarkup(text, tsize);
    Rectangle tip = {mouse.x + 12.0f, mouse.y - 24.0f, (float)tw + 8.0f, 24.0f};
    const char *lines[1] = {text};
    const Color colors[1] = {WHITE};
    Gui_QueueTooltip(tip, lines, colors, 1);
  }
}

Rectangle Gui_RecipeArrowRect(const GuiScreen *screen) {
  int contentY, mainY;
  GuiScreenContentRange(screen, &contentY, &mainY);
  float cx = (float)screen->panelX + (float)screen->panelW * 0.5f;
  float cy = (float)(contentY + mainY) * 0.5f;
  return (Rectangle){cx - 52.0f, cy - 30.0f, 108.0f, 60.0f};
}

void Gui_DrawMachineBadge(GuiScreen *screen, const char *text) {
  if (screen == NULL || text == NULL)
    return;
  float width = MeasureTextEx(Ui_Font(), text, Ui_Scale(20), 0).x + 12.0f;
  if (width < 70.0f)
    width = 70.0f;
  Rectangle r = {
      (float)(screen->panelX + screen->panelW - GUI_SLOT_PAD - (int)width),
      (float)(screen->panelY + GUI_SLOT_PAD + 28), width, 24.0f};
  Color tint = Ui_Tint(false);
  Color bg = {(unsigned char)(39 * tint.r / 255),
              (unsigned char)(40 * tint.g / 255),
              (unsigned char)(59 * tint.b / 255), 255};
  DrawRectangleRec(r, bg);
  DrawRectangleLinesEx(r, 1, (Color){120, 120, 140, 200});
  DrawTextEx(Ui_Font(), text, (Vector2){r.x + 6.0f, r.y + 2.0f}, Ui_Scale(20),
             0, WHITE);
}

static bool GuiMachineHasItemInput(const struct MachineDef *m) {
  if (m == NULL)
    return false;
  for (int i = 0; i < m->slotCount; i++) {
    if (Machine_HasProvidenceSlot(m) && i == m->slotCount - 1)
      continue;
    if (m->slots[i].role != MACHINE_SLOT_OUTPUT)
      return true;
  }
  return false;
}

static const char *GuiMachineModeLabel(int mode) {
  if (mode > 0)
    return TextFormat("Mode: %d", mode);
  return "Mode: none";
}

static float GuiMachineModeWidth(int mode) {
  float width =
      MeasureTextEx(Ui_Font(), GuiMachineModeLabel(mode), Ui_Scale(20), 0).x +
      12.0f;
  if (width < 70.0f)
    width = 70.0f;
  return width;
}

Rectangle Gui_MachineModeRect(const GuiScreen *screen, int mode) {
  float width = GuiMachineModeWidth(mode);
  return (Rectangle){
      (float)(screen->panelX + screen->panelW - GUI_SLOT_PAD - (int)width),
      (float)(screen->panelY + GUI_SLOT_PAD), width, 24.0f};
}

void Gui_DrawMachineMode(GuiScreen *screen, int mode) {
  Rectangle r = Gui_MachineModeRect(screen, mode);
  bool hot = CheckCollisionPointRec(GetMousePosition(), r);
  Color tint = Ui_Tint(hot);
  Color bg = {(unsigned char)(39 * tint.r / 255),
              (unsigned char)(40 * tint.g / 255),
              (unsigned char)(59 * tint.b / 255), 255};
  DrawRectangleRec(r, bg);
  DrawRectangleLinesEx(r, 1, (Color){120, 120, 140, 200});
  DrawTextEx(Ui_Font(), GuiMachineModeLabel(mode),
             (Vector2){r.x + 6.0f, r.y + 2.0f}, Ui_Scale(20), 0, WHITE);
}

static float GuiMachineStripSize(const GuiLayout *l) {
  float s = (float)((l->slotSize * 3) / 4);
  return s < 16.0f ? 16.0f : s;
}

Rectangle Gui_MachineStripLeftRect(const GuiLayout *l, float y) {
  float s = GuiMachineStripSize(l);
  return (Rectangle){(float)l->panelX, y, s, s};
}

Rectangle Gui_MachineStripRightRect(const GuiLayout *l, float y) {
  float s = GuiMachineStripSize(l);
  return (Rectangle){(float)(l->panelX + l->panelW) - s, y, s, s};
}

Rectangle Gui_MachineStripBlockRect(const GuiLayout *l, float y, int index) {
  float s = GuiMachineStripSize(l);
  float x = (float)l->panelX + s + 2.0f + (float)index * (s + 4.0f);
  return (Rectangle){x, y, s, s};
}

int Gui_MachineStripVisibleCount(const GuiLayout *l, int count) {
  float clipRight = Gui_MachineStripRightRect(l, 0.0f).x - 8.0f;
  int visible = 0;
  while (visible < count) {
    Rectangle r = Gui_MachineStripBlockRect(l, 0.0f, visible);
    if (r.x + r.width > clipRight)
      break;
    visible++;
  }
  return visible;
}

static void GuiDrawMachineMode(GuiScreen *screen) {
  if (!screen->bound)
    return;
  BlockState *st = World_GetBlockState(screen->boundWorld, screen->boundX,
                                       screen->boundY, screen->boundZ);
  int mode = st != NULL ? BlockState_GetInt(st, MACHINE_MODE_KEY, 0) : 0;
  Gui_DrawMachineMode(screen, mode);
}

static void GuiDrawLoneSlotProgress(GuiScreen *screen, const MachineDef *m) {
  int total = m->fluidTankCount;
  for (int i = 0; i < m->slotCount; i++) {
    if (Machine_HasProvidenceSlot(m) && i == m->slotCount - 1)
      continue;
    total++;
  }
  if (total != 1 || !screen->bound)
    return;
  float panelCx = (float)screen->panelX + (float)screen->panelW * 0.5f;
  Rectangle slotRect = {0};
  bool found = false;
  for (int i = 0; i < screen->slotCount; i++) {
    GuiSlot *sl = &screen->slots[i];
    if (sl->world == NULL || sl->wx != screen->boundX ||
        sl->wy != screen->boundY || sl->wz != screen->boundZ)
      continue;
    if (fabsf(sl->rect.x + sl->rect.width * 0.5f - panelCx) < 1.5f &&
        sl->rect.y < (float)screen->mainY) {
      slotRect = sl->rect;
      found = true;
      break;
    }
  }
  if (!found)
    return;
  BlockState *st = World_GetBlockState(screen->boundWorld, screen->boundX,
                                       screen->boundY, screen->boundZ);
  float ratio = 0.0f;
  if (st != NULL && st->progress > 0) {
    int fullTime = BlockState_GetInt(st, MACHINE_FULL_TIME_KEY, 0);
    if (fullTime > 0) {
      ratio = (float)st->progress / (float)fullTime;
      if (ratio > 1.0f)
        ratio = 1.0f;
    }
  }
  Rectangle bg = {slotRect.x, slotRect.y + slotRect.height + 4.0f,
                  slotRect.width, 6.0f};
  DrawRectangleRec(bg, (Color){39, 40, 59, 255});
  DrawRectangleLinesEx(bg, 1, (Color){120, 120, 140, 200});
  if (ratio > 0.0f)
    DrawRectangle((int)bg.x + 1, (int)bg.y + 1,
                  (int)((bg.width - 2.0f) * ratio), (int)bg.height - 2,
                  (Color){100, 160, 255, 255});
}

static bool GuiMachineHasOutput(const MachineDef *m) {
  if (m == NULL)
    return false;
  for (int i = 0; i < m->slotCount; i++)
    if (m->slots[i].role == MACHINE_SLOT_OUTPUT)
      return true;
  for (int i = 0; i < m->fluidTankCount; i++)
    if (m->fluidTanks[i].output)
      return true;
  return false;
}

static void GuiDrawMachineOverlay(GuiScreen *screen, void *user) {
  (void)user;
  const struct MachineDef *m = Machine_Get(screen->machineIndex);
  if (GuiMachineKindIsEu(m) && !GuiMachineIsController(m))
    GuiDrawMachineEnergyBar(screen, m);
  if (!m->noRecipeOverlay && GuiMachineHasItemInput(m) &&
      (m->recipeId != NULL || GuiMachineHasOutput(m)))
    Gui_DrawRecipeArrow(screen, NULL);
  if (!m->noRecipeOverlay)
    GuiDrawMachineMode(screen);
  GuiDrawLoneSlotProgress(screen, m);
  if (m->onDraw)
    m->onDraw(screen, m);
}

bool Gui_OpenMachine(struct GameState *game, struct World *w, int x, int y,
                     int z, const struct MachineDef *m) {
  if (!game || !w || !m)
    return false;
  if (m->slotCount > 0)
    World_BlockStateEnsureSlots(w, x, y, z, m->slotCount);
  if (m->fluidTankCount > 0)
    World_BlockStateEnsureFluids(w, x, y, z, m->fluidTankCount);
  GuiLayout l = Gui_MakeLayout(game->w, game->h);
  GuiLayout_FitMachine(&l, m, game->h);
  GuiScreen_Clear(&game->gui);
  GuiScreen_Init(&game->gui, l.panelX, l.panelY, l.panelW, l.panelH, m->name);
  game->gui.contentY = l.contentY;
  game->gui.mainY = l.mainY;
  GuiScreen_BindWorld(&game->gui, w, x, y, z);
  game->gui.showItemList = true;
  bool controller = GuiMachineIsController(m);
  if (m->buildGuiSlots) {
    m->buildGuiSlots(&game->gui, &l, game, m, NULL, true);
  } else if (!controller) {
    Gui_AddMachineDefaultSlots(&game->gui, &l, m, NULL, true);
    if (m->buildGuiExtras)
      m->buildGuiExtras(&game->gui, &l, game, m, NULL, true);
  }
  if (!controller)
    Gui_AddProvidenceSlot(&game->gui, &l, m, NULL, true);
  Gui_AppendInventory(&game->gui, game->mainInv, INV_SLOTS, l.mainX, l.mainY,
                      l.slotSize, l.pad);
  game->gui.machineIndex = Machine_FindIndex(m->id);
  game->gui.onDraw = m->drawOverride ? m->drawOverride : GuiDrawMachineOverlay;
  game->guiOpen = true;
  game->invOpen = true;
  game->guiBlockX = x;
  game->guiBlockY = y;
  game->guiBlockZ = z;
  return true;
}

int Gui_AddMachineSlotBound(GuiScreen *screen, Rectangle rect,
                            const struct MachineDef *m, int slotIdx) {
  if (m == NULL || slotIdx < 0 || slotIdx >= m->slotCount)
    return -1;
  const MachineSlot *ms = &m->slots[slotIdx];
  unsigned flags = 0;
  if (ms->takeOnly || ms->role == MACHINE_SLOT_OUTPUT)
    flags |= GUI_SLOT_FLAG_TAKE_ONLY;
  if (ms->role == MACHINE_SLOT_OUTPUT)
    flags |= GUI_SLOT_FLAG_OUTPUT | GUI_SLOT_FLAG_NO_QUICK;
  int idx = Gui_AddSlotEx(screen, rect, NULL, flags, slotIdx, ms->acceptTag);
  if (idx >= 0 && screen->bound) {
    GuiSlot *sl = &screen->slots[idx];
    sl->world = screen->boundWorld;
    sl->wx = screen->boundX;
    sl->wy = screen->boundY;
    sl->wz = screen->boundZ;
    sl->wslot = slotIdx;
    sl->worldBound = true;
    sl->stack = &sl->worldCache;
    Gui_GetSlotStack(sl);
  }
  return idx;
}

int Gui_AddMachineSlot(GuiScreen *screen, Rectangle rect,
                       const struct MachineDef *m, int slotIdx,
                       ItemStack *previewSlots, bool bound) {
  if (bound)
    return Gui_AddMachineSlotBound(screen, rect, m, slotIdx);
  if (!m || slotIdx < 0 || slotIdx >= m->slotCount)
    return -1;
  const MachineSlot *ms = &m->slots[slotIdx];
  unsigned flags = GUI_SLOT_FLAG_TAKE_ONLY | GUI_SLOT_FLAG_NO_QUICK;
  if (ms->role == MACHINE_SLOT_OUTPUT)
    flags |= GUI_SLOT_FLAG_OUTPUT;
  return Gui_AddSlotEx(screen, rect,
                       previewSlots ? &previewSlots[slotIdx] : NULL, flags, 0,
                       ms->acceptTag);
}

int Gui_AddMachineFluidStorages(GuiScreen *screen, GuiLayout *l,
                                const struct MachineDef *m) {
  if (!screen || !m || m->fluidTankCount <= 0)
    return 0;
  int step = l->slotSize + l->pad;
  int rowsAvail = (l->mainY - l->contentY) / step;
  if (rowsAvail < 1)
    rowsAvail = 1;
  int rows = m->fluidTankCount < rowsAvail ? m->fluidTankCount : rowsAvail;
  if (rows < 1)
    rows = 1;
  int cols = (m->fluidTankCount + rows - 1) / rows;
  int gridW = cols * step - l->pad;
  int gridH = rows * step - l->pad;
  int areaX = l->contentX + l->pad;
  int areaW = l->panelW - 2 * l->pad;
  int areaH = l->mainY - l->contentY;
  int x0 = areaX + (areaW - gridW) / 2;
  int y0 = l->contentY + (areaH - gridH) / 2;
  for (int i = 0; i < m->fluidTankCount; i++) {
    int col = i / rows, row = i % rows;
    Rectangle r = {(float)(x0 + col * step), (float)(y0 + row * step),
                   (float)l->slotSize, (float)l->slotSize};
    Gui_AddFluidStorage(screen, r, i, m->fluidTanks[i].capacity);
  }
  return m->fluidTankCount;
}

typedef struct MachineGuiCounts {
  int step;
  int cx;
  int arrowLeft;
  int arrowRight;
  int leftCols;
  int rightCols;
  int leftItems;
  int rightItems;
  int leftFluids;
  int rightFluids;
  int leftItemRows;
  int rightItemRows;
  int leftFluidRows;
  int rightFluidRows;
  int leftRows;
  int rightRows;
  int totalSlots;
} MachineGuiCounts;

static MachineGuiCounts MachineGuiCounts_Make(const GuiLayout *l,
                                              const MachineDef *m) {
  MachineGuiCounts c = {0};
  c.step = l->slotSize + l->pad;
  c.cx = l->panelX + l->panelW / 2;
  c.arrowLeft = c.cx - 46;
  c.arrowRight = c.cx + 50;
  c.leftCols =
      (c.arrowLeft - 12 - l->slotSize - (l->contentX + 12)) / c.step + 1;
  c.rightCols =
      (l->panelX + l->panelW - l->pad - l->slotSize - (c.arrowRight + 12)) /
          c.step +
      1;
  if (c.leftCols < 1)
    c.leftCols = 1;
  if (c.rightCols < 1)
    c.rightCols = 1;
  for (int i = 0; i < m->slotCount; i++) {
    if (Machine_HasProvidenceSlot(m) && i == m->slotCount - 1)
      continue;
    if (m->slots[i].role == MACHINE_SLOT_OUTPUT)
      c.rightItems++;
    else
      c.leftItems++;
  }
  for (int t = 0; t < m->fluidTankCount; t++) {
    if (m->fluidTanks[t].input)
      c.leftFluids++;
    else if (m->fluidTanks[t].output)
      c.rightFluids++;
  }
  c.leftItemRows =
      c.leftItems > 0 ? (c.leftItems + c.leftCols - 1) / c.leftCols : 0;
  c.rightItemRows =
      c.rightItems > 0 ? (c.rightItems + c.rightCols - 1) / c.rightCols : 0;
  c.leftFluidRows =
      c.leftFluids > 0 ? (c.leftFluids + c.leftCols - 1) / c.leftCols : 0;
  c.rightFluidRows =
      c.rightFluids > 0 ? (c.rightFluids + c.rightCols - 1) / c.rightCols : 0;
  c.leftRows = c.leftItemRows + c.leftFluidRows;
  c.rightRows = c.rightItemRows + c.rightFluidRows;
  c.totalSlots = c.leftItems + c.rightItems + c.leftFluids + c.rightFluids;
  return c;
}

int Gui_AddMachineDefaultSlots(GuiScreen *screen, GuiLayout *l,
                               const struct MachineDef *m,
                               ItemStack *previewSlots, bool bound) {
  if (screen == NULL || l == NULL || m == NULL)
    return 0;
  MachineGuiCounts c = MachineGuiCounts_Make(l, m);
  int step = c.step;
  int centerY = (l->contentY + l->mainY) / 2;
  int arrowLeft = c.arrowLeft;
  int arrowRight = c.arrowRight;
  int leftCols = c.leftCols;
  int rightCols = c.rightCols;
  int leftItems = c.leftItems;
  int leftFluids = c.leftFluids;
  int leftItemRows = c.leftItemRows;
  int rightItemRows = c.rightItemRows;
  int leftRows = c.leftRows;
  int rightRows = c.rightRows;
  int totalSlots = c.totalSlots;
  if (m->kind == MACHINE_KIND_EU_PRODUCER)
    totalSlots++;
  int centerX = screen->panelX + screen->panelW / 2 - l->slotSize / 2;
  int leftSeen = 0, rightSeen = 0;
  int added = 0;
  for (int i = 0; i < m->slotCount; i++) {
    if (Machine_HasProvidenceSlot(m) && i == m->slotCount - 1)
      continue;
    bool out = m->slots[i].role == MACHINE_SLOT_OUTPUT;
    int idx = out ? rightSeen++ : leftSeen++;
    int cols = out ? rightCols : leftCols;
    int rowCount = out ? rightRows : leftRows;
    int col = idx % cols;
    int row = idx / cols;
    int x;
    if (totalSlots == 1) {
      x = centerX;
    } else if (out) {
      x = arrowRight + 12 + col * step;
    } else {
      int alignCols = leftItems < cols ? leftItems : cols;
      x = arrowLeft - 12 - l->slotSize - (alignCols - 1 - col) * step;
    }
    int yTop = centerY - (rowCount * step - l->pad) / 2;
    Rectangle r = {(float)x, (float)(yTop + row * step), (float)l->slotSize,
                   (float)l->slotSize};
    if (Gui_AddMachineSlot(screen, r, m, i, previewSlots, bound) >= 0)
      added++;
  }
  leftSeen = 0;
  rightSeen = 0;
  for (int t = 0; t < m->fluidTankCount; t++) {
    bool out = !m->fluidTanks[t].input && m->fluidTanks[t].output;
    int idx = out ? rightSeen++ : leftSeen++;
    int cols = out ? rightCols : leftCols;
    int rowCount = out ? rightRows : leftRows;
    int itemRows = out ? rightItemRows : leftItemRows;
    int col = idx % cols;
    int row = itemRows + idx / cols;
    int x;
    if (totalSlots == 1) {
      x = centerX;
    } else if (out) {
      x = arrowRight + 12 + col * step;
    } else {
      int alignCols = leftFluids < cols ? leftFluids : cols;
      x = arrowLeft - 12 - l->slotSize - (alignCols - 1 - col) * step;
    }
    int yTop = centerY - (rowCount * step - l->pad) / 2;
    Rectangle r = {(float)x, (float)(yTop + row * step), (float)l->slotSize,
                   (float)l->slotSize};
    if (Gui_AddFluidStorage(screen, r, t, m->fluidTanks[t].capacity) >= 0)
      added++;
  }
  if (m->kind == MACHINE_KIND_EU_PRODUCER) {
    Rectangle r = {(float)(totalSlots == 0 ? centerX : arrowRight + 12),
                   (float)(centerY - l->slotSize / 2), (float)l->slotSize,
                   (float)l->slotSize};
    int idx = Gui_AddSlotEx(screen, r, NULL,
                            GUI_SLOT_FLAG_TAKE_ONLY | GUI_SLOT_FLAG_NO_QUICK |
                                GUI_SLOT_FLAG_INFO,
                            0, NULL);
    if (idx >= 0) {
      screen->slots[idx].onHover = GuiHoverGeneratorInfo;
      screen->slots[idx].user = (void *)m;
    }
  }
  return added;
}

void GuiLayout_FitMachine(GuiLayout *l, const struct MachineDef *m,
                          int screenH) {
  if (l == NULL || m == NULL || m->buildGuiSlots != NULL ||
      GuiMachineIsController(m))
    return;
  MachineGuiCounts c = MachineGuiCounts_Make(l, m);
  int step = c.step;
  int rows = c.leftRows > c.rightRows ? c.leftRows : c.rightRows;
  if (rows <= 3)
    return;
  int newPanelH = l->panelH + (rows - 3) * step;
  int maxPanelH = screenH - 2 * l->pad;
  if (newPanelH > maxPanelH)
    newPanelH = maxPanelH;
  int actualGrow = newPanelH - l->panelH;
  if (actualGrow <= 0)
    return;
  int oldPanelY = l->panelY;
  l->panelH = newPanelH;
  l->panelY = (screenH - newPanelH) / 2;
  l->contentY += l->panelY - oldPanelY;
  l->mainY += (l->panelY - oldPanelY) + actualGrow;
}

Rectangle Gui_ProvidenceSlotRect(GuiScreen *screen, GuiLayout *l,
                                 const struct MachineDef *m) {
  Rectangle none = {0};
  if (screen == NULL || l == NULL || m == NULL ||
      !Machine_HasProvidenceSlot(m) || m->slotCount <= 0)
    return none;
  int step = l->slotSize + l->pad;
  int centerY = (l->contentY + l->mainY) / 2;
  int cx = screen->panelX + screen->panelW / 2;
  int arrowLeft = cx - 46;
  int leftCols = (arrowLeft - 12 - l->slotSize - (l->contentX + 12)) / step + 1;
  if (leftCols < 1)
    leftCols = 1;
  int leftItems = 0, leftFluids = 0;
  for (int i = 0; i < m->slotCount - 1; i++) {
    if (m->slots[i].role != MACHINE_SLOT_OUTPUT)
      leftItems++;
  }
  for (int t = 0; t < m->fluidTankCount; t++) {
    if (m->fluidTanks[t].input)
      leftFluids++;
  }
  int leftRows = (leftItems > 0 ? (leftItems + leftCols - 1) / leftCols : 0) +
                 (leftFluids > 0 ? (leftFluids + leftCols - 1) / leftCols : 0);
  if (leftRows < 1)
    leftRows = 1;
  int x = arrowLeft - 12 - l->slotSize - (leftCols + 1) * step;
  int yTop = centerY - (leftRows * step - l->pad) / 2;
  int y = yTop + (leftRows - 1) * step;
  return (Rectangle){(float)x, (float)y, (float)l->slotSize,
                     (float)l->slotSize};
}

int Gui_AddProvidenceSlot(GuiScreen *screen, GuiLayout *l,
                          const struct MachineDef *m, ItemStack *previewSlots,
                          bool bound) {
  Rectangle r = Gui_ProvidenceSlotRect(screen, l, m);
  if (r.width <= 0.0f)
    return -1;
  return Gui_AddMachineSlot(screen, r, m, m->slotCount - 1, previewSlots,
                            bound);
}

int Gui_AddMachineSlotsScrolled(GuiScreen *screen, const struct MachineDef *m,
                                ItemStack *previewSlots, bool bound,
                                Rectangle viewport) {
  if (screen == NULL || m == NULL)
    return 0;
  Gui_BeginScrollArea(screen, viewport);
  int pad = GUI_SLOT_PAD;
  int step = GUI_SLOT_SIZE + pad;
  int maxCols = (int)((viewport.width + pad) / step);
  if (maxCols < 1)
    maxCols = 1;
  int maxRows = (int)((viewport.height + pad) / step);
  if (maxRows < 1)
    maxRows = 1;
  int n = m->slotCount;
  int cols = 1;
  while (cols * cols < n && cols < maxCols)
    cols++;
  if (n > 0 && (n + cols - 1) / cols > maxRows) {
    cols = (n + maxRows - 1) / maxRows;
    if (cols > maxCols)
      cols = maxCols;
    if (cols < 1)
      cols = 1;
  }
  int added = 0;
  int rows = (n + cols - 1) / cols;
  int gridW = cols * step - pad;
  int gridH = rows * step - pad;
  int offX = (int)((viewport.width - (float)gridW) / 2.0f);
  int offY = (int)((viewport.height - (float)gridH) / 2.0f);
  if (offX < 0)
    offX = 0;
  if (offY < 0)
    offY = 0;
  for (int i = 0; i < n; i++) {
    int x = (int)viewport.x + offX + (i % cols) * step;
    int y = (int)viewport.y + offY + (i / cols) * step;
    if (Gui_AddMachineSlot(screen,
                           (Rectangle){(float)x, (float)y, (float)GUI_SLOT_SIZE,
                                       (float)GUI_SLOT_SIZE},
                           m, i, previewSlots, bound) >= 0)
      added++;
  }
  Gui_EndScrollArea(screen);
  return added;
}

static void GuiFormatRate(double ps, char *out, size_t cap) {
  if (ps >= 10.0)
    snprintf(out, cap, "%.0f", ps);
  else if (ps >= 1.0)
    snprintf(out, cap, "%.1f", ps);
  else
    snprintf(out, cap, "%.2f", ps);
}

static void GuiDrawCenteredMarkup(const char *text, float cx, float y, float fs,
                                  Color color) {
  float w = Ui_MeasureTextMarkup(text, fs);
  Ui_DrawTextMarkup(text, (Vector2){cx - w * 0.5f, y}, fs, color);
}

static float GuiDrawWrappedText(const char *text, float cx, float y, float fs,
                                float maxWidth, Color color, float lineH) {
  if (text == NULL)
    return y;
  char line[256] = {0};
  const char *p = text;
  while (*p) {
    while (*p == ' ')
      p++;
    const char *word = p;
    while (*p && *p != ' ')
      p++;
    int wlen = (int)(p - word);
    if (wlen <= 0)
      break;
    char candidate[256];
    if (line[0])
      snprintf(candidate, sizeof(candidate), "%s %.*s", line, wlen, word);
    else
      snprintf(candidate, sizeof(candidate), "%.*s", wlen, word);
    if (line[0] && MeasureTextEx(Ui_Font(), candidate, fs, 0).x > maxWidth) {
      float lw = MeasureTextEx(Ui_Font(), line, fs, 0).x;
      DrawTextEx(Ui_Font(), line, (Vector2){cx - lw * 0.5f, y}, fs, 0, color);
      y += lineH;
      snprintf(line, sizeof(line), "%.*s", wlen, word);
    } else {
      snprintf(line, sizeof(line), "%s", candidate);
    }
  }
  if (line[0]) {
    float lw = MeasureTextEx(Ui_Font(), line, fs, 0).x;
    DrawTextEx(Ui_Font(), line, (Vector2){cx - lw * 0.5f, y}, fs, 0, color);
    y += lineH;
  }
  return y;
}

void Gui_DrawMultiblockControllerInfo(GuiScreen *screen, const MachineDef *m) {
  if (screen == NULL || m == NULL || screen->boundWorld == NULL)
    return;
  World *world = screen->boundWorld;
  int x = screen->boundX, y = screen->boundY, z = screen->boundZ;
  BlockState *st = World_GetBlockState(world, x, y, z);
  MachineContext ctx = {world, x, y, z, st, m};

  float fs = Ui_Scale(30);
  float lh = fs * 1.3f;
  float cx =
      (float)screen->panelX + (float)screen->panelW * 0.5f - Ui_Scale(146);
  float ty = (float)screen->contentY + Ui_Scale(8);
  float maxW = (float)screen->panelW - Ui_Scale(32);

  ty = GuiDrawWrappedText(m->name, cx, ty, fs, maxW,
                          (Color){170, 170, 182, 255}, lh);

  bool formed = m->multiblock != NULL && Multiblock_IsFormed(world, x, y, z);
  if (!formed) {
    char reason[96];
    if (m->multiblock != NULL &&
        Multiblock_ExplainIncomplete(world, x, y, z, m->multiblock, reason,
                                     sizeof(reason))) {
      char text[128];
      snprintf(text, sizeof(text), "Not formed: %s", reason);
      ty = GuiDrawWrappedText(text, cx, ty, fs, maxW, WHITE, lh);
    } else {
      ty = GuiDrawWrappedText("Not formed", cx, ty, fs, maxW, WHITE, lh);
    }
  }

  const Recipe *r = NULL;
  if (st != NULL && st->recipeCacheValid && st->recipeCache >= 0)
    r = Recipes_Get(st->recipeCache);
  int status = st != NULL ? BlockState_GetInt(st, MACHINE_STATUS_KEY, 0) : 0;
  const char *statusName = Machine_StatusName(status);
  const char *statusColor = Machine_StatusColor(status);
  if (statusName == NULL) {
    statusName = (formed && r == NULL) ? "No recipe" : "Idle";
    statusColor = (formed && r == NULL) ? "FF5555" : "AAAAAA";
  }
  char statusText[96];
  snprintf(statusText, sizeof(statusText), "Status: ^%s%s^r",
           statusColor != NULL ? statusColor : "FFFFFF", statusName);
  GuiDrawCenteredMarkup(statusText, cx, ty, fs, WHITE);
  ty += lh;

  if (st != NULL && st->progress > 0) {
    int fullTime = BlockState_GetInt(st, MACHINE_FULL_TIME_KEY, 0);
    if (fullTime > 0) {
      float hz = world->tickHz > 0.0f ? world->tickHz : (float)TICK_HZ;
      char progressText[96];
      snprintf(progressText, sizeof(progressText), "Progress: %.1f / %.1f s",
               (float)st->progress / hz, (float)fullTime / hz);
      GuiDrawCenteredMarkup(progressText, cx, ty, fs, WHITE);
      ty += lh;
    }
  }

  int parallel = 1;
  if (st != NULL) {
    int locked = BlockState_GetInt(st, MACHINE_PARALLEL_KEY, 0);
    parallel = locked > 0 ? locked : Machine_Parallel(&ctx);
  }
  if (parallel < 1)
    parallel = 1;

  VoltageTier tier = Machine_EffectiveTier(&ctx);
  U128 eu = r != NULL ? Machine_RecipeEuPerTick(&ctx, r, parallel) : 0;
  if (eu == 0)
    eu = U128_FromU64(VoltageTier_EuPerTick(tier));
  if (U128_ToU64(eu) > 0)
    tier = VoltageTier_FromVoltage(U128_ToU64(eu));
  const char *tierName = VoltageTier_Name(tier);
  const char *tierColor = VoltageTier_Color(tier);
  char euText[48];
  U128_Format(euText, sizeof(euText), eu);
  char line[160];
  snprintf(line, sizeof(line), "%s EU/t (^%s%s^r)", euText,
           tierColor != NULL ? tierColor : "FFFFFF",
           tierName != NULL ? tierName : "-");
  GuiDrawCenteredMarkup(line, cx, ty, fs, WHITE);
  ty += lh * 1.15f;

  if (st == NULL)
    return;
  if (r != NULL && st->progress <= 0)
    return;
  MachineOutputRate rates[8];
  int rn = Machine_GetOutputRates(&ctx, rates, 8);
  for (int i = 0; i < rn; i++) {
    const char *nm;
    if (rates[i].kind == INGREDIENT_FLUID) {
      Fluid *fl = Fluid_Get((FluidId)rates[i].id);
      nm = fl != NULL ? (fl->displayName != NULL ? fl->displayName : fl->name)
                      : "?";
    } else {
      Item *it = Item_Get((ItemId)rates[i].id);
      nm = it != NULL ? (it->displayName != NULL ? it->displayName : it->name)
                      : "?";
    }
    char per[32];
    double perSecond = (double)rates[i].perSecondMilli / 1000.0;
    if (r != NULL)
      perSecond *= (double)parallel;
    GuiFormatRate(perSecond, per, sizeof(per));
    const char *text =
        rates[i].chance >= 100
            ? TextFormat("%s (%s/s)", nm, per)
            : TextFormat("%s (%s/s) %u%%", nm, per, (unsigned)rates[i].chance);
    ty = GuiDrawWrappedText(text, cx, ty, fs, maxW, WHITE, lh);
  }
}
