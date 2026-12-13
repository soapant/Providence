#include "game.h"
#include "gui.h"
#include "machines.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

static bool RectsOverlap(Rectangle a, Rectangle b) {
  return a.x < b.x + b.width && b.x < a.x + a.width &&
         a.y < b.y + b.height && b.y < a.y + a.height;
}

static void AssertNoOverlaps(const GuiScreen *s) {
  for (int i = 0; i < s->slotCount; i++)
    for (int j = i + 1; j < s->slotCount; j++)
      assert(!RectsOverlap(s->slots[i].rect, s->slots[j].rect));
}

int main(void) {
  SetTraceLogLevel(LOG_NONE);
  SetConfigFlags(FLAG_WINDOW_HIDDEN);
  InitWindow(1, 1, "Gui Layout Test");
  Game_InitData();

  const MachineDef *assembler = Machine_Find("lv_assembler");
  assert(assembler != NULL);
  GuiLayout l = Gui_MakeLayout(1920, 1080);
  GuiLayout_FitMachine(&l, assembler, 1080);
  int leftItems = 0, leftFluids = 0;
  for (int i = 0; i < assembler->slotCount; i++) {
    if (Machine_HasProvidenceSlot(assembler) &&
        i == assembler->slotCount - 1)
      continue;
    if (assembler->slots[i].role != MACHINE_SLOT_OUTPUT)
      leftItems++;
  }
  for (int t = 0; t < assembler->fluidTankCount; t++)
    if (assembler->fluidTanks[t].input)
      leftFluids++;
  int rows = (leftItems + 2) / 3 + (leftFluids + 2) / 3;
  int expectH = 584 + (rows > 3 ? (rows - 3) * 68 : 0);
  assert(l.panelH == expectH);
  GuiScreen s = {0};
  GuiScreen_Init(&s, l.panelX, l.panelY, l.panelW, l.panelH, "t");
  s.contentY = l.contentY;
  s.mainY = l.mainY;
  Gui_AddMachineDefaultSlots(&s, &l, assembler, NULL, false);
  {
    int inputOrder[32];
    int inputN = 0;
    for (int i = 0; i < s.slotCount && inputN < 32; i++) {
      if (s.slots[i].rect.x < (float)(s.panelX + s.panelW / 2))
        inputOrder[inputN++] = i;
    }
    assert(inputN >= 4);
    GuiSlot *a = &s.slots[inputOrder[0]];
    GuiSlot *b = &s.slots[inputOrder[1]];
    GuiSlot *c = &s.slots[inputOrder[2]];
    GuiSlot *d = &s.slots[inputOrder[3]];
    assert(a->rect.x < b->rect.x && b->rect.x < c->rect.x);
    assert(fabsf(a->rect.y - b->rect.y) < 1.0f);
    assert(fabsf(b->rect.y - c->rect.y) < 1.0f);
    assert(d->rect.y > a->rect.y);
    assert(fabsf(d->rect.x - a->rect.x) < 1.0f);
  }
  int pidx = Gui_AddProvidenceSlot(&s, &l, assembler, NULL, false);
  assert(pidx >= 0);
  AssertNoOverlaps(&s);
  Rectangle prov = s.slots[pidx].rect;
  float minMachineX = 1e9f;
  for (int i = 0; i < s.slotCount; i++) {
    if (i == pidx)
      continue;
    if (s.slots[i].rect.x < minMachineX)
      minMachineX = s.slots[i].rect.x;
  }
  assert(prov.x + prov.width <= minMachineX);
  assert(prov.y + prov.height <= (float)l.mainY + 0.5f);
  Rectangle arrow = Gui_RecipeArrowRect(&s);
  float arrowCy = arrow.y + arrow.height * 0.5f;
  bool outputAligned = false;
  for (int i = 0; i < s.slotCount; i++) {
    Rectangle r = s.slots[i].rect;
    float cy = r.y + r.height * 0.5f;
    if (r.x > arrow.x && fabsf(cy - arrowCy) < 1.0f)
      outputAligned = true;
  }
  assert(outputAligned);

  const MachineDef *chem = Machine_Find("chemical_reactor");
  assert(chem != NULL);
  GuiLayout l2 = Gui_MakeLayout(1920, 1080);
  GuiLayout_FitMachine(&l2, chem, 1080);
  assert(l2.panelH == 584);

  const MachineDef *chest = Machine_Find("chest");
  assert(chest != NULL);
  GuiLayout l3 = Gui_MakeLayout(1920, 1080);
  GuiLayout_FitMachine(&l3, chest, 1080);
  assert(l3.panelH == 584);
  GuiScreen cs = {0};
  GuiScreen_Init(&cs, l3.panelX, l3.panelY, l3.panelW, l3.panelH, "chest");
  cs.contentY = l3.contentY;
  cs.mainY = l3.mainY;
  assert(chest->buildGuiSlots != NULL);
  chest->buildGuiSlots(&cs, &l3, NULL, chest, NULL, false);
  assert(cs.slotCount == 27);
  AssertNoOverlaps(&cs);

                                                                      
                                                                        
                        
  {
    GuiLayout sl = Gui_MakeLayout(1920, 1080);
    float sy = (float)(sl.panelY - 130) - 4.0f -
               (float)(sl.slotSize * 3 / 4);
    Rectangle sL = Gui_MachineStripLeftRect(&sl, sy);
    Rectangle sR = Gui_MachineStripRightRect(&sl, sy);
    assert(sL.x == (float)sl.panelX);
    assert(sR.x + sR.width == (float)(sl.panelX + sl.panelW));
    assert(sL.y == sy && sR.y == sy);
    Rectangle b0 = Gui_MachineStripBlockRect(&sl, sy, 0);
    Rectangle b1 = Gui_MachineStripBlockRect(&sl, sy, 1);
    assert(b0.x > sL.x + sL.width);
    assert(b1.x > b0.x + b0.width);
    assert(b0.width == (float)(sl.slotSize * 3 / 4) &&
           b0.height == (float)(sl.slotSize * 3 / 4));
    int vis = Gui_MachineStripVisibleCount(&sl, 1000);
    assert(vis >= 5);
    assert(Gui_MachineStripVisibleCount(&sl, 3) == 3);
    Rectangle last = Gui_MachineStripBlockRect(&sl, sy, vis - 1);
    assert(last.x + last.width <= sR.x - 8.0f);
    Rectangle beyond = Gui_MachineStripBlockRect(&sl, sy, vis);
    assert(beyond.x + beyond.width > sR.x - 8.0f);
    assert(!RectsOverlap(b0, sL));
    assert(!RectsOverlap(last, sR));
  }

  CloseWindow();
  printf("ok\n");
  return 0;
}
