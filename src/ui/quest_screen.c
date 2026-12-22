#include "quest_screen.h"
#include "gui.h"
#include "items.h"
#include "quests.h"
#include "world.h"
#include <stdio.h>
#include <string.h>

static int selectedChapter = -1;
static int selectedQuest = -1;
static int selectedChoice = 0;

static Color StatusColor(GameState *game, int quest) {
  if (Quests_IsCompleted(&game->world, quest))
    return (Color){110, 220, 110, 255};
  if (Quests_IsUnlocked(&game->world, quest))
    return WHITE;
  return (Color){130, 130, 140, 255};
}

static void DrawWrappedText(const char *text, float x, float *y, float maxW,
                            float fs, Color color) {
  if (text == NULL)
    return;
  char line[768] = {0};
  const char *p = text;
  while (*p != '\0') {
    while (*p == ' ')
      p++;
    if (*p == '\0')
      break;
    const char *end = p;
    while (*end != '\0' && *end != ' ')
      end++;
    char word[128];
    size_t n = (size_t)(end - p);
    if (n >= sizeof(word))
      n = sizeof(word) - 1;
    memcpy(word, p, n);
    word[n] = '\0';
    char test[768];
    snprintf(test, sizeof(test), "%s%s%s", line, line[0] != '\0' ? " " : "",
             word);
    if (line[0] != '\0' && MeasureTextEx(Ui_Font(), test, fs, 0).x > maxW) {
      DrawTextEx(Ui_Font(), line, (Vector2){x, *y}, fs, 0, color);
      *y += fs * 1.3f;
      snprintf(line, sizeof(line), "%s", word);
    } else {
      snprintf(line, sizeof(line), "%s", test);
    }
    p = end;
  }
  if (line[0] != '\0') {
    DrawTextEx(Ui_Font(), line, (Vector2){x, *y}, fs, 0, color);
    *y += fs * 1.3f;
  }
}

static bool Button(Rectangle r, const char *label, bool enabled) {
  Vector2 mouse = GetMousePosition();
  bool hover = enabled && CheckCollisionPointRec(mouse, r);
  Color bg = !enabled ? (Color){40, 40, 50, 255}
                     : hover ? (Color){95, 95, 140, 255}
                             : (Color){60, 60, 92, 255};
  DrawRectangleRec(r, bg);
  DrawRectangleLinesEx(r, 1, enabled ? WHITE : GRAY);
  float fs = Ui_Scale(20);
  Vector2 ts = MeasureTextEx(Ui_Font(), label, fs, 0);
  DrawTextEx(Ui_Font(), label,
             (Vector2){r.x + (r.width - ts.x) * 0.5f,
                       r.y + (r.height - ts.y) * 0.5f},
             fs, 0, enabled ? WHITE : GRAY);
  return hover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}

static void DrawTaskRow(GameState *game, const QuestTask *task, float x,
                        float y, float w) {
  uint64_t have = Quests_HaveCount(game->mainInv, INV_SLOTS, task->item);
  if (have > task->count)
    have = task->count;
  ItemStack st = {task->item, 1, {0, 0}};
  DrawStackIcon(&st, x, y, Ui_Scale(32), false);
  char text[160];
  const Item *it = Item_Get(task->item);
  snprintf(text, sizeof(text), "%s %llu / %llu", it != NULL ? it->name : "?",
           (unsigned long long)have, (unsigned long long)task->count);
  Color col = have >= task->count ? (Color){110, 220, 110, 255} : WHITE;
  DrawTextEx(Ui_Font(), text, (Vector2){x + Ui_Scale(38), y + Ui_Scale(4)},
             Ui_Scale(20), 0, col);
  if (task->type == QUEST_TASK_CONSUME)
    DrawTextEx(Ui_Font(), "(submit)", (Vector2){x + w - Ui_Scale(80),
                                               y + Ui_Scale(4)},
               Ui_Scale(18), 0, (Color){200, 180, 90, 255});
}

static void QuestScreenDraw(GuiScreen *scr, void *user) {
  GameState *game = user;
  if (game == NULL)
    return;

  int x0 = scr->panelX + 12;
  int y0 = scr->contentY + 8;
  int bodyH = scr->mainY - y0 - 8;
  int tabW = 180;
  int listW = 230;
  int listX = x0 + 14;
  int detailX = listX + listW + 10;
  int detailW = scr->panelX + scr->panelW - 12 - detailX;
  Vector2 mouse = GetMousePosition();
  bool showChapters = mouse.x < (float)(x0 + tabW + 6);
  bool clicked = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);

  int visibleChapters[64];
  int visibleCount = 0;
  for (int i = 0; i < Quests_ChapterCount() && visibleCount < 64; i++) {
    const QuestChapter *c = Quests_ChapterByIndex(i);
    if (Quests_ChapterVisible(&game->world, c))
      visibleChapters[visibleCount++] = i;
  }

  bool chapterValid = false;
  for (int i = 0; i < visibleCount; i++)
    if (visibleChapters[i] == selectedChapter)
      chapterValid = true;
  if (!chapterValid)
    selectedChapter = visibleCount > 0 ? visibleChapters[0] : -1;

  bool questValid = false;
  if (selectedQuest >= 0 && selectedQuest < Quests_Count() &&
      Quests_ByIndex(selectedQuest)->chapter == selectedChapter)
    questValid = true;
  if (!questValid) {
    selectedQuest = -1;
    for (int i = 0; i < Quests_Count(); i++)
      if (Quests_ByIndex(i)->chapter == selectedChapter) {
        selectedQuest = i;
        break;
      }
  }

  float fs20 = Ui_Scale(20);

  bool chapterClick = false;
  if (showChapters && clicked) {
    int ty = y0 + 8;
    for (int i = 0; i < visibleCount; i++) {
      Rectangle r = {(float)(x0 + 10), (float)ty, (float)tabW, 32.0f};
      if (CheckCollisionPointRec(mouse, r)) {
        selectedChapter = visibleChapters[i];
        selectedQuest = -1;
        chapterClick = true;
        break;
      }
      ty += 38;
      if (ty > y0 + bodyH - 32)
        break;
    }
  }

  int qy = y0;
  for (int i = 0; i < Quests_Count(); i++) {
    const Quest *q = Quests_ByIndex(i);
    if (q->chapter != selectedChapter)
      continue;
    Rectangle r = {(float)listX, (float)qy, (float)listW, 30.0f};
    bool sel = i == selectedQuest;
    bool hover = CheckCollisionPointRec(mouse, r);
    DrawRectangleRec(r, sel ? (Color){80, 80, 120, 255}
                            : hover ? (Color){55, 55, 80, 255}
                                    : (Color){32, 32, 46, 255});
    if (q->icon != ITEM_NONE) {
      ItemStack st = {q->icon, 1, {0, 0}};
      DrawStackIcon(&st, r.x + 3, r.y + 1, 26, false);
    }
    DrawTextEx(Ui_Font(), q->name, (Vector2){r.x + 34, r.y + 5}, fs20, 0,
               StatusColor(game, i));
    if (hover && clicked && !chapterClick)
      selectedQuest = i;
    qy += 34;
    if (qy > y0 + bodyH - 30)
      break;
  }

  {
    Rectangle handle = {(float)x0, (float)y0, 10.0f, (float)bodyH};
    DrawRectangleRec(handle, (Color){40, 40, 56, 255});
    DrawRectangleLinesEx(handle, 1, (Color){90, 90, 110, 255});
    const char *sym = showChapters ? "<" : ">";
    Vector2 ts = MeasureTextEx(Ui_Font(), sym, Ui_Scale(18), 0);
    DrawTextEx(Ui_Font(), sym,
               (Vector2){handle.x + (handle.width - ts.x) * 0.5f,
                         handle.y + handle.height * 0.5f},
               Ui_Scale(18), 0, WHITE);
  }
  if (showChapters) {
    Rectangle panel = {(float)(x0 + 10), (float)y0, (float)tabW,
                       (float)bodyH};
    DrawRectangleRec(panel, (Color){22, 22, 32, 245});
    DrawRectangleLinesEx(panel, 1, (Color){90, 90, 110, 255});
    int ty = y0 + 8;
    for (int i = 0; i < visibleCount; i++) {
      const QuestChapter *c = Quests_ChapterByIndex(visibleChapters[i]);
      Rectangle r = {(float)(x0 + 10), (float)ty, (float)tabW, 32.0f};
      bool sel = visibleChapters[i] == selectedChapter;
      bool hover = CheckCollisionPointRec(mouse, r);
      DrawRectangleRec(r, sel ? (Color){80, 80, 120, 255}
                              : hover ? (Color){55, 55, 80, 255}
                                      : (Color){38, 38, 54, 255});
      DrawRectangleLinesEx(r, 1, sel ? YELLOW : (Color){90, 90, 110, 255});
      if (c->icon != ITEM_NONE) {
        ItemStack st = {c->icon, 1, {0, 0}};
        DrawStackIcon(&st, r.x + 4, r.y + 2, 28, false);
      }
      DrawTextEx(Ui_Font(), c->name, (Vector2){r.x + 38, r.y + 6}, fs20, 0,
                 WHITE);
      ty += 38;
      if (ty > y0 + bodyH - 32)
        break;
    }
  }

  if (selectedQuest < 0 || selectedQuest >= Quests_Count())
    return;
  const Quest *q = Quests_ByIndex(selectedQuest);
  float dx = (float)detailX;
  float dy = (float)y0 + 4.0f;
  DrawTextEx(Ui_Font(), q->name, (Vector2){dx, dy}, Ui_Scale(28), 0, WHITE);
  dy += Ui_Scale(40);
  if (q->desc[0] != '\0') {
    DrawWrappedText(q->desc, dx, &dy, (float)detailW, fs20,
                    (Color){200, 200, 210, 255});
    dy += Ui_Scale(10);
  }

  DrawTextEx(Ui_Font(), "Tasks", (Vector2){dx, dy}, fs20, 0, YELLOW);
  dy += Ui_Scale(30);
  for (int t = 0; t < q->taskCount; t++) {
    DrawTaskRow(game, &q->tasks[t], dx, dy, (float)detailW);
    dy += Ui_Scale(38);
  }
  if (q->taskCount == 0)
    dy += Ui_Scale(10);

  DrawTextEx(Ui_Font(), "Rewards", (Vector2){dx, dy}, fs20, 0, YELLOW);
  dy += Ui_Scale(30);
  int choiceReward = -1;
  for (int r = 0; r < q->rewardCount; r++) {
    const QuestReward *rw = &q->rewards[r];
    if (rw->type == QUEST_REWARD_CHOICE) {
      choiceReward = r;
      for (int o = 0; o < rw->optionCount; o++) {
        Rectangle opt = {dx, dy, (float)detailW, 28.0f};
        bool sel = o == selectedChoice;
        DrawRectangleRec(opt, sel ? (Color){80, 80, 120, 255}
                                  : (Color){40, 40, 56, 255});
        DrawRectangleLinesEx(opt, 1, sel ? YELLOW : (Color){90, 90, 110, 255});
        ItemStack st = {rw->options[o], 1, {0, 0}};
        DrawStackIcon(&st, opt.x + 2, opt.y + 1, 24, false);
        char text[128];
        const Item *it = Item_Get(rw->options[o]);
        snprintf(text, sizeof(text), "%llu %s",
                 (unsigned long long)rw->optionCounts[o],
                 it != NULL ? it->name : "?");
        DrawTextEx(Ui_Font(), text, (Vector2){opt.x + 30, opt.y + 4}, fs20, 0,
                   WHITE);
        if (CheckCollisionPointRec(GetMousePosition(), opt) &&
            IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
          selectedChoice = o;
        dy += 32;
      }
    } else {
      ItemStack st = {rw->options[0], 1, {0, 0}};
      DrawStackIcon(&st, dx, dy, Ui_Scale(28), false);
      char text[128];
      const Item *it = Item_Get(rw->options[0]);
      snprintf(text, sizeof(text), "%llu %s",
               (unsigned long long)rw->optionCounts[0],
               it != NULL ? it->name : "?");
      DrawTextEx(Ui_Font(), text, (Vector2){dx + Ui_Scale(34), dy + 2}, fs20,
                 0, WHITE);
      dy += Ui_Scale(34);
    }
  }

  dy += Ui_Scale(10);
  bool needsSubmit = false;
  for (int t = 0; t < q->taskCount; t++)
    if (q->tasks[t].type == QUEST_TASK_CONSUME)
      needsSubmit = true;
  bool completed = Quests_IsCompleted(&game->world, selectedQuest);
  bool claimed = Quests_IsClaimed(&game->world, selectedQuest);
  if (needsSubmit && !completed) {
    if (Button((Rectangle){dx, dy, 130, 30}, "Submit", true)) {
      Quests_Submit(game, selectedQuest);
      Quests_Evaluate(game);
    }
    dy += 38;
  }
  if (completed && !claimed) {
    if (choiceReward >= 0) {
      const QuestReward *rw = &q->rewards[choiceReward];
      if (selectedChoice < 0 || selectedChoice >= rw->optionCount)
        selectedChoice = 0;
    }
    if (Button((Rectangle){dx, dy, 130, 30}, "Claim", true)) {
      Quests_Claim(game, selectedQuest, selectedChoice);
      selectedChoice = 0;
    }
  }
}

bool QuestScreen_Open(GameState *game) {
  if (game == NULL)
    return false;
  int pw = game->w;
  int ph = game->h;
  int px = 0;
  int py = 0;

  GuiScreen_Clear(&game->gui);
  GuiScreen_Init(&game->gui, px, py, pw, ph, "Quests");
  game->gui.screenKind = GUI_SCREEN_KIND_QUESTS;
  game->gui.contentY = py + 16;
  game->gui.mainY = py + ph - 16;
  game->gui.detached = true;
  game->gui.onDraw = QuestScreenDraw;
  game->gui.ctx = game;
  game->guiOpen = true;
  game->invOpen = true;
  Game_EnterGuiMode(game);
  return true;
}

void QuestScreen_Close(GameState *game) {
  if (game == NULL)
    return;
  GuiScreen_Clear(&game->gui);
  game->guiOpen = false;
  game->invOpen = false;
  Game_LeaveGuiMode(game);
}
