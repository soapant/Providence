#include "quest_screen.h"
#include "gui.h"
#include "items.h"
#include "quests.h"
#include "world.h"
#include "input.h"

void RecipeView_BookmarkTarget(GameState *game, ItemId item, FluidId fluid);
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <ctype.h>

static int selectedChapter = -1;
static int selectedQuest = -1;
static int selectedChoice = 0;
static float graphPanX = 0.0f, graphPanY = 0.0f, graphZoom = 1.0f;
static int graphChapter = -2;
static Vector2 graphLastMouse = {0};
static bool graphPanning = false;
static bool showAllQuests = false;

static Vector2 EdgeToward(Rectangle r, Vector2 dir) {
  Vector2 c = {r.x + r.width * 0.5f, r.y + r.height * 0.5f};
  float hx = r.width * 0.5f, hy = r.height * 0.5f;
  float tx = fabsf(dir.x) > 1e-6f ? hx / fabsf(dir.x) : 1e9f;
  float ty = fabsf(dir.y) > 1e-6f ? hy / fabsf(dir.y) : 1e9f;
  float t = tx < ty ? tx : ty;
  return (Vector2){c.x + dir.x * t, c.y + dir.y * t};
}

static Color StatusColor(GameState *game, int quest) {
  if (Quests_IsClaimed(&game->world, quest))
    return (Color){110, 220, 110, 255};
  if (Quests_IsCompleted(&game->world, quest))
    return (Color){170, 170, 180, 255};
  if (Quests_IsUnlocked(&game->world, quest))
    return WHITE;
  return (Color){130, 130, 140, 255};
}

static void TagLabel(const char *tag, char *out, size_t cap) {
  if (out == NULL || cap == 0)
    return;
  out[0] = '\0';
  if (tag == NULL)
    return;
  const char *p = tag;
  const char *colon = strrchr(p, ':');
  if (colon != NULL && colon[1] != '\0')
    p = colon + 1;
  size_t n = 0;
  for (size_t i = 0; p[i] != '\0' && n + 1 < cap; i++) {
    char c = p[i];
    if (c == '_' || c == '-' || c == '.')
      c = ' ';
    if (n == 0)
      c = (char)toupper((unsigned char)c);
    out[n++] = c;
  }
  out[n] = '\0';
}

static ItemId TagIconForTier(const char *tag, uint8_t tier) {
  ItemId match = ITEM_NONE;
  ItemId fallback = ITEM_NONE;
  for (int i = 1; i < Item_Count(); i++) {
    Item *it = Item_Get((ItemId)i);
    if (it == NULL || !Item_HasTag((ItemId)i, tag))
      continue;
    if (fallback == ITEM_NONE)
      fallback = (ItemId)i;
    if (it->scienceTier <= tier)
      match = (ItemId)i;
  }
  return match != ITEM_NONE ? match : fallback;
}

static void DrawWrappedText(const char *text, float x, float *y, float maxW,
                            float fs, Color color) {
  if (text == NULL)
    return;
  char line[QUEST_DESC_MAX] = {0};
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
    char test[QUEST_DESC_MAX];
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
             : hover  ? (Color){95, 95, 140, 255}
                      : (Color){60, 60, 92, 255};
  DrawRectangleRec(r, bg);
  DrawRectangleLinesEx(r, 1, enabled ? WHITE : GRAY);
  float fs = Ui_Scale(20);
  Vector2 ts = MeasureTextEx(Ui_Font(), label, fs, 0);
  DrawTextEx(
      Ui_Font(), label,
      (Vector2){r.x + (r.width - ts.x) * 0.5f, r.y + (r.height - ts.y) * 0.5f},
      fs, 0, enabled ? WHITE : GRAY);
  return hover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}

static bool ToggleButton(Rectangle r, const char *label, bool active) {
  Vector2 mouse = GetMousePosition();
  bool hover = CheckCollisionPointRec(mouse, r);
  Color bg = active ? (hover ? (Color){90, 130, 180, 255}
                             : (Color){65, 95, 140, 255})
                    : (hover ? (Color){75, 75, 100, 255}
                             : (Color){45, 45, 60, 255});
  DrawRectangleRec(r, bg);
  DrawRectangleLinesEx(r, 1, active ? YELLOW : (Color){130, 130, 150, 255});
  float fs = Ui_Scale(18);
  Vector2 ts = MeasureTextEx(Ui_Font(), label, fs, 0);
  DrawTextEx(
      Ui_Font(), label,
      (Vector2){r.x + (r.width - ts.x) * 0.5f, r.y + (r.height - ts.y) * 0.5f},
      fs, 0, WHITE);
  return hover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}

static bool ClaimAllButton(Rectangle r, bool enabled) {
  Vector2 mouse = GetMousePosition();
  bool hover = enabled && CheckCollisionPointRec(mouse, r);
  Color bg = !enabled ? (Color){55, 55, 60, 255}
             : hover  ? (Color){90, 180, 90, 255}
                      : (Color){60, 140, 60, 255};
  DrawRectangleRec(r, bg);
  DrawRectangleLinesEx(r, 1, enabled ? (Color){180, 255, 180, 255} : GRAY);
  const char *label = "Claim All";
  float fs = Ui_Scale(20);
  Vector2 ts = MeasureTextEx(Ui_Font(), label, fs, 0);
  DrawTextEx(
      Ui_Font(), label,
      (Vector2){r.x + (r.width - ts.x) * 0.5f, r.y + (r.height - ts.y) * 0.5f},
      fs, 0, enabled ? WHITE : (Color){160, 160, 160, 255});
  return hover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}

static void QuestItemActions(GameState *game, Rectangle r, ItemId id) {
  if (id == ITEM_NONE || !CheckCollisionPointRec(GetMousePosition(), r))
    return;
  if (Input_ActionDown(INPUT_BOOKMARK))
    RecipeView_BookmarkTarget(game, id, FLUID_NONE);
  if (Input_ActionPressed(INPUT_RECIPE))
    RecipeView_OpenTarget(game, id, FLUID_NONE, 0);
  else if (Input_ActionPressed(INPUT_USES))
    RecipeView_OpenTarget(game, id, FLUID_NONE, 1);
}

static void DrawTaskRow(GameState *game, int questIndex, int taskIndex,
                        const QuestTask *task, float x, float y, float w) {
  if (task->type == QUEST_TASK_CHECKBOX) {
    bool done = Quests_TaskChecked(&game->world, questIndex, taskIndex);
    float box = Ui_Scale(30);
    Rectangle cb = {x, y, box, box};
    bool hot = !done && CheckCollisionPointRec(GetMousePosition(), cb);
    Color green = {110, 220, 110, 255};
    DrawRectangleRec(cb, done  ? green
                         : hot ? (Color){80, 80, 120, 255}
                               : (Color){38, 38, 54, 255});
    DrawRectangleLinesEx(cb, 2, done ? green : WHITE);
    if (done) {
      DrawLineEx((Vector2){cb.x + box * 0.2f, cb.y + box * 0.55f},
                 (Vector2){cb.x + box * 0.42f, cb.y + box * 0.78f}, 3.0f,
                 WHITE);
      DrawLineEx((Vector2){cb.x + box * 0.42f, cb.y + box * 0.78f},
                 (Vector2){cb.x + box * 0.82f, cb.y + box * 0.22f}, 3.0f,
                 WHITE);
    }
    DrawTextEx(Ui_Font(), "Checkbox",
               (Vector2){x + box + Ui_Scale(10), y + Ui_Scale(4)}, Ui_Scale(24),
               0, done ? green : WHITE);
    if (hot && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
      Quests_SetTaskChecked(game, questIndex, taskIndex, true);
      Quests_Evaluate(game);
    }
    return;
  }
  uint64_t have = Quests_TaskHaveCount(game->mainInv, INV_SLOTS, task);
  uint64_t need = (uint64_t)task->count;
  if (have > need)
    have = need;
  ItemId iconId = task->item;
  const char *name = "?";
  char tagName[64];
  if (task->tag[0] != '\0') {
    TagLabel(task->tag, tagName, sizeof(tagName));
    name = tagName[0] != '\0' ? tagName : task->tag;
    uint8_t tier = game->world.techTier;
    ItemId ids[256];
    int n = 0;
    for (int i = 1; i < Item_Count() && n < (int)(sizeof(ids) / sizeof(ids[0]));
         i++) {
      Item *it = Item_Get((ItemId)i);
      if (it == NULL || !Item_HasTag((ItemId)i, task->tag))
        continue;
      if (it->scienceTier <= tier)
        ids[n++] = (ItemId)i;
    }
    if (n > 0)
      iconId = ids[((int)(GetTime() * 1.5)) % n];
    else
      iconId = TagIconForTier(task->tag, tier);
  } else {
    const Item *it = Item_Get(task->item);
    if (it != NULL && it->name != NULL)
      name = it->name;
  }
  Rectangle iconRect = {x, y - Ui_Scale(4), Ui_Scale(36), Ui_Scale(36)};
  if (iconId != ITEM_NONE) {
    ItemStack st = {iconId, 1, {0, 0}};
    DrawStackIcon(&st, iconRect.x, iconRect.y, iconRect.width, false);
    QuestItemActions(game, iconRect, iconId);
  }
  char text[160];
  char needBuf[32];
  if (task->count == (double)need)
    snprintf(needBuf, sizeof(needBuf), "%llu", (unsigned long long)need);
  else
    snprintf(needBuf, sizeof(needBuf), "%g", task->count);
  if (task->tag[0] != '\0')
    snprintf(text, sizeof(text), "Any %s %llu / %s", name,
             (unsigned long long)have, needBuf);
  else
    snprintf(text, sizeof(text), "%s %llu / %s", name,
             (unsigned long long)have, needBuf);
  Color col = have >= need ? (Color){110, 220, 110, 255} : WHITE;
  DrawTextEx(Ui_Font(), text, (Vector2){x + Ui_Scale(42), y + Ui_Scale(6)},
             Ui_Scale(24), 0, col);
  if (task->type == QUEST_TASK_CONSUME)
    DrawTextEx(Ui_Font(), "(submit)",
               (Vector2){x + w - Ui_Scale(90), y + Ui_Scale(6)}, Ui_Scale(20),
               0, (Color){200, 180, 90, 255});
}

static void QuestScreenDraw(GuiScreen *scr, void *user) {
  GameState *game = user;
  if (game == NULL)
    return;

  int x0 = scr->panelX + 12;
  int y0 = scr->contentY + 8;
  int bodyH = scr->mainY - y0 - 8;
  int tabW = 180;
  int detailW = 380;
  if (detailW > scr->panelW / 2)
    detailW = scr->panelW / 2;
  int detailX = scr->panelX + scr->panelW - 12 - detailW;
  int canvasX = x0 + 14;
  int canvasW = detailX - 10 - canvasX;
  Rectangle canvas = {(float)canvasX, (float)y0, (float)canvasW, (float)bodyH};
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
  if (selectedQuest >= 0 && selectedQuest < Quests_Count()) {
    const Quest *sq = Quests_ByIndex(selectedQuest);
    if (sq->chapter == selectedChapter &&
        (showAllQuests ? (sq->minTier <= game->world.techTier)
                       : Quests_IsUnlocked(&game->world, selectedQuest)))
      questValid = true;
  }
  if (!questValid) {
    selectedQuest = -1;
    for (int i = 0; i < Quests_Count(); i++) {
      const Quest *qi = Quests_ByIndex(i);
      if (qi->chapter != selectedChapter)
        continue;
      if (showAllQuests ? (qi->minTier <= game->world.techTier)
                        : Quests_IsUnlocked(&game->world, i)) {
        selectedQuest = i;
        break;
      }
    }
  }

  float fs20 = Ui_Scale(20);

  bool chapterClick = false;
  Rectangle showAllRect = {(float)detailX - 170.0f, (float)y0 + 10.0f, 150.0f, 28.0f};
  if (showChapters && clicked) {
    int ty = y0 + 8;
    for (int i = 0; i < visibleCount; i++) {
      Rectangle r = {(float)(x0 + 10), (float)ty, (float)tabW, 40.0f};
      if (CheckCollisionPointRec(mouse, r)) {
        selectedChapter = visibleChapters[i];
        selectedQuest = -1;
        chapterClick = true;
        break;
      }
      ty += 46;
      if (ty > y0 + bodyH - 40)
        break;
    }
  }

  enum { QUEST_GRAPH_MAX = 256 };

  QuestGraphNode nodes[QUEST_GRAPH_MAX];
  int nodeCount = Quests_LayoutChapter(selectedChapter, nodes, QUEST_GRAPH_MAX);
  int shownNodes = 0;
  for (int i = 0; i < nodeCount; i++) {
    const Quest *nq = Quests_ByIndex(nodes[i].quest);
    bool show = showAllQuests ? (nq->minTier <= game->world.techTier)
                              : Quests_IsUnlocked(&game->world, nodes[i].quest);
    if (show)
      nodes[shownNodes++] = nodes[i];
  }
  nodeCount = shownNodes;

  bool inCanvas = CheckCollisionPointRec(mouse, canvas);
  if (inCanvas) {
    float wheel = Ui_WheelMove();
    if (wheel != 0.0f) {
      float oldZoom = graphZoom;
      graphZoom *= 1.0f + wheel * 0.1f;
      if (graphZoom < 0.4f)
        graphZoom = 0.4f;
      if (graphZoom > 3.0f)
        graphZoom = 3.0f;
      float mx = mouse.x - canvas.x - graphPanX;
      float my = mouse.y - canvas.y - graphPanY;
      graphPanX -= mx * (graphZoom / oldZoom - 1.0f);
      graphPanY -= my * (graphZoom / oldZoom - 1.0f);
    }
  }
  if (graphChapter != selectedChapter) {
    graphChapter = selectedChapter;
    graphZoom = 1.0f;
    int maxX = 0, maxY = 0;
    for (int i = 0; i < nodeCount; i++) {
      if (nodes[i].x > maxX)
        maxX = nodes[i].x;
      if (nodes[i].y > maxY)
        maxY = nodes[i].y;
    }
    graphPanX = (canvas.width - ((float)maxX + 40.0f)) * 0.5f;
    graphPanY = (canvas.height - ((float)maxY + 40.0f)) * 0.5f;
  }

  float baseSize = 40.0f * graphZoom;
  Rectangle nodeRects[QUEST_GRAPH_MAX];
  for (int i = 0; i < nodeCount; i++) {
    float ns = floorf(baseSize * Quests_ByIndex(nodes[i].quest)->scale);
    if (ns < 4.0f)
      ns = 4.0f;
    float cx =
        canvas.x + graphPanX + (float)nodes[i].x * graphZoom + baseSize * 0.5f;
    float cy =
        canvas.y + graphPanY + (float)nodes[i].y * graphZoom + baseSize * 0.5f;
    nodeRects[i] =
        (Rectangle){floorf(cx - ns * 0.5f), floorf(cy - ns * 0.5f), ns, ns};
  }
  int hovered = -1;
  if (inCanvas && !chapterClick && !game->guiSearchActive)
    for (int i = 0; i < nodeCount; i++)
      if (CheckCollisionPointRec(mouse, nodeRects[i])) {
        hovered = nodes[i].quest;
        break;
      }

  if (inCanvas && IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && hovered < 0 &&
      !chapterClick)
    graphPanning = true;
  if (!IsMouseButtonDown(MOUSE_BUTTON_LEFT))
    graphPanning = false;
  if (graphPanning) {
    graphPanX += mouse.x - graphLastMouse.x;
    graphPanY += mouse.y - graphLastMouse.y;
    for (int i = 0; i < nodeCount; i++) {
      float ns = floorf(baseSize * Quests_ByIndex(nodes[i].quest)->scale);
      if (ns < 4.0f)
        ns = 4.0f;
      float cx = canvas.x + graphPanX + (float)nodes[i].x * graphZoom +
                 baseSize * 0.5f;
      float cy = canvas.y + graphPanY + (float)nodes[i].y * graphZoom +
                 baseSize * 0.5f;
      nodeRects[i].x = floorf(cx - ns * 0.5f);
      nodeRects[i].y = floorf(cy - ns * 0.5f);
      nodeRects[i].width = ns;
      nodeRects[i].height = ns;
    }
  }
  graphLastMouse = mouse;
  if (clicked && hovered >= 0 && !chapterClick)
    selectedQuest = hovered;

  for (int i = 0; i < nodeCount; i++) {
    ItemStack st = {Quests_ByIndex(nodes[i].quest)->icon, 1, {0, 0}};
    DrawStackIconPrepare(&st);
  }
  BeginScissorMode((int)canvas.x, (int)canvas.y, (int)canvas.width,
                   (int)canvas.height);
  DrawRectangleRec(canvas, (Color){20, 20, 30, 255});
  if (hovered >= 0) {
    float pulse = 0.55f + 0.45f * sinf((float)GetTime() * 6.0f);
    Color lineColor = {255, 220, 90, (unsigned char)(255.0f * pulse)};
    for (int i = 0; i < nodeCount; i++) {
      const Quest *qi = Quests_ByIndex(nodes[i].quest);
      for (int d = 0; d < qi->depCount; d++) {
        int di = Quests_NodeForQuest(nodes, nodeCount, qi->depIndex[d]);
        if (di < 0)
          continue;
        if (nodes[i].quest != hovered && nodes[di].quest != hovered)
          continue;
        Vector2 from = {nodeRects[di].x + nodeRects[di].width * 0.5f,
                        nodeRects[di].y + nodeRects[di].height * 0.5f};
        Vector2 to = {nodeRects[i].x + nodeRects[i].width * 0.5f,
                      nodeRects[i].y + nodeRects[i].height * 0.5f};
        Vector2 dir = {to.x - from.x, to.y - from.y};
        float len = sqrtf(dir.x * dir.x + dir.y * dir.y);
        if (len < 1.0f)
          continue;
        dir.x /= len;
        dir.y /= len;
        Vector2 a = EdgeToward(nodeRects[di], dir);
        Vector2 b = EdgeToward(nodeRects[i], (Vector2){-dir.x, -dir.y});
        DrawLineEx(a, b, 3.0f, lineColor);
        float ah = 10.0f * graphZoom;
        Vector2 back = {-dir.x, -dir.y};
        float ca = cosf(0.5f), sa = sinf(0.5f);
        Vector2 w1 = {b.x + (back.x * ca - back.y * sa) * ah,
                      b.y + (back.x * sa + back.y * ca) * ah};
        Vector2 w2 = {b.x + (back.x * ca + back.y * sa) * ah,
                      b.y + (-back.x * sa + back.y * ca) * ah};
        DrawLineEx(b, w1, 3.0f, lineColor);
        DrawLineEx(b, w2, 3.0f, lineColor);
      }
    }
  }
  for (int i = 0; i < nodeCount; i++) {
    const Quest *q = Quests_ByIndex(nodes[i].quest);
    Color border = StatusColor(game, nodes[i].quest);
    if (nodes[i].quest == selectedQuest)
      border = YELLOW;
    DrawRectangleRec(nodeRects[i], (Color){34, 34, 48, 255});
    if (q->icon != ITEM_NONE) {
      ItemStack st = {q->icon, 1, {0, 0}};
      Rectangle ir = {nodeRects[i].x + 4, nodeRects[i].y + 4,
                      nodeRects[i].width - 8, nodeRects[i].height - 8};
      DrawStackIconSmooth(&st, ir.x, ir.y, ir.width, false);
      QuestItemActions(game, ir, q->icon);
    }
    DrawRectangleLinesEx(nodeRects[i],
                         nodes[i].quest == selectedQuest ? 3.0f : 2.0f, border);
  }
  EndScissorMode();
  if (hovered >= 0) {
    const Quest *q = Quests_ByIndex(hovered);
    float fs = Ui_Scale(18);
    Vector2 ts = MeasureTextEx(Ui_Font(), q->name, fs, 0);
    Rectangle tip = {mouse.x + 14, mouse.y + 14, ts.x + 10, ts.y + 6};
    if (tip.x + tip.width > (float)scr->panelX + scr->panelW - 4)
      tip.x = mouse.x - tip.width - 6;
    DrawRectangleRec(tip, (Color){10, 10, 16, 240});
    DrawRectangleLinesEx(tip, 1, (Color){120, 120, 140, 255});
    DrawTextEx(Ui_Font(), q->name, (Vector2){tip.x + 5, tip.y + 3}, fs, 0,
               WHITE);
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
    Rectangle panel = {(float)(x0 + 10), (float)y0, (float)tabW, (float)bodyH};
    DrawRectangleRec(panel, (Color){22, 22, 32, 245});
    DrawRectangleLinesEx(panel, 1, (Color){90, 90, 110, 255});
    int ty = y0 + 8;
    for (int i = 0; i < visibleCount; i++) {
      const QuestChapter *c = Quests_ChapterByIndex(visibleChapters[i]);
      Rectangle r = {(float)(x0 + 10), (float)ty, (float)tabW, 40.0f};
      bool sel = visibleChapters[i] == selectedChapter;
      bool hover = CheckCollisionPointRec(mouse, r);
      DrawRectangleRec(r, sel     ? (Color){80, 80, 120, 255}
                          : hover ? (Color){55, 55, 80, 255}
                                  : (Color){38, 38, 54, 255});
      DrawRectangleLinesEx(r, 1, sel ? YELLOW : (Color){90, 90, 110, 255});
      if (c->icon != ITEM_NONE) {
        ItemStack st = {c->icon, 1, {0, 0}};
        Rectangle ir = {r.x + 4, r.y + 2, 32, 32};
        DrawStackIcon(&st, ir.x, ir.y, ir.width, false);
        QuestItemActions(game, ir, c->icon);
      }
      DrawTextEx(Ui_Font(), c->name, (Vector2){r.x + 42, r.y + 10}, fs20, 0,
                 WHITE);
      ty += 46;
      if (ty > y0 + bodyH - 40)
        break;
    }
  }

  if (selectedQuest < 0 || selectedQuest >= Quests_Count())
    return;
  const Quest *q = Quests_ByIndex(selectedQuest);
  float dx = (float)detailX;
  float dy = (float)y0 + 4.0f;
  float bodyFs = Ui_Scale(24);
  DrawTextEx(Ui_Font(), q->name, (Vector2){dx, dy}, Ui_Scale(30), 0, WHITE);
  dy += Ui_Scale(42);
  if (q->desc[0] != '\0') {
    DrawWrappedText(q->desc, dx, &dy, (float)detailW, bodyFs,
                    (Color){200, 200, 210, 255});
    dy += Ui_Scale(10);
  }

  DrawTextEx(Ui_Font(), "Tasks", (Vector2){dx, dy}, bodyFs, 0, YELLOW);
  dy += Ui_Scale(34);
  for (int t = 0; t < q->taskCount; t++) {
    DrawTaskRow(game, selectedQuest, t, &q->tasks[t], dx, dy, (float)detailW);
    dy += Ui_Scale(44);
  }
  if (q->taskCount == 0)
    dy += Ui_Scale(10);

  DrawTextEx(Ui_Font(), "Rewards", (Vector2){dx, dy}, bodyFs, 0, YELLOW);
  dy += Ui_Scale(34);
  int choiceReward = -1;
  for (int r = 0; r < q->rewardCount; r++) {
    const QuestReward *rw = &q->rewards[r];
    if (rw->type == QUEST_REWARD_CHOICE) {
      choiceReward = r;
      for (int o = 0; o < rw->optionCount; o++) {
        Rectangle opt = {dx, dy, (float)detailW, 32.0f};
        bool sel = o == selectedChoice;
        DrawRectangleRec(opt, sel ? (Color){80, 80, 120, 255}
                                  : (Color){40, 40, 56, 255});
        DrawRectangleLinesEx(opt, 1, sel ? YELLOW : (Color){90, 90, 110, 255});
        ItemStack st = {rw->options[o], 1, {0, 0}};
        Rectangle ir = {opt.x + 2, opt.y + 1, 28, 28};
        DrawStackIcon(&st, ir.x, ir.y, ir.width, false);
        QuestItemActions(game, ir, rw->options[o]);
        char text[128];
        const Item *it = Item_Get(rw->options[o]);
        snprintf(text, sizeof(text), "%g %s", rw->optionCounts[o],
                 it != NULL ? it->name : "?");
        DrawTextEx(Ui_Font(), text, (Vector2){opt.x + 34, opt.y + 4}, bodyFs, 0,
                   WHITE);
        if (CheckCollisionPointRec(GetMousePosition(), opt) &&
            IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
          selectedChoice = o;
        dy += 36;
      }
    } else {
      ItemStack st = {rw->options[0], 1, {0, 0}};
      Rectangle ir = {dx, dy - Ui_Scale(4), Ui_Scale(32), Ui_Scale(32)};
      DrawStackIcon(&st, ir.x, ir.y, ir.width, false);
      QuestItemActions(game, ir, rw->options[0]);
      char text[128];
      const Item *it = Item_Get(rw->options[0]);
      snprintf(text, sizeof(text), "%g %s", rw->optionCounts[0],
               it != NULL ? it->name : "?");
      DrawTextEx(Ui_Font(), text, (Vector2){dx + Ui_Scale(38), dy + 2}, bodyFs,
                 0, WHITE);
      dy += Ui_Scale(40);
    }
  }

  dy += Ui_Scale(10);
  bool needsSubmit = false;
  for (int t = 0; t < q->taskCount; t++)
    if (q->tasks[t].type == QUEST_TASK_CONSUME)
      needsSubmit = true;
  bool completed = Quests_IsCompleted(&game->world, selectedQuest);
  bool claimed = Quests_IsClaimed(&game->world, selectedQuest);
  if (needsSubmit && (!completed || q->repeatable)) {
    if (Button((Rectangle){dx, dy, 130, 30}, "Submit", true)) {
      Quests_Submit(game, selectedQuest);
      Quests_Evaluate(game);
    }
    dy += 38;
  }
  if (choiceReward >= 0 && completed && (!claimed || q->repeatable)) {
    const QuestReward *rw = &q->rewards[choiceReward];
    if (selectedChoice < 0 || selectedChoice >= rw->optionCount)
      selectedChoice = 0;
  }
  if (Quests_CanClaim(game, selectedQuest, selectedChoice)) {
    if (Button((Rectangle){dx, dy, 130, 30}, "Claim", true)) {
      Quests_Claim(game, selectedQuest, selectedChoice);
      selectedChoice = 0;
    }
  }
  if (q->repeatable) {
    float rem = Quests_RepeatCooldownRemaining(&game->world, selectedQuest);
    char label[64];
    if (rem > 0.0f)
      snprintf(label, sizeof(label), "Repeatable (%.0fs)", rem);
    else
      snprintf(label, sizeof(label), "Repeatable");
    DrawTextEx(Ui_Font(), label,
               (Vector2){dx + Ui_Scale(140), dy + Ui_Scale(6)}, Ui_Scale(20), 0,
               (Color){180, 210, 255, 255});
  }

  if (ToggleButton(showAllRect, "Show All Quests", showAllQuests))
    showAllQuests = !showAllQuests;

  {
    int canClaimAny = 0;
    for (int i = 0; i < Quests_Count(); i++) {
      const Quest *cq = Quests_ByIndex(i);
      if (cq->chapter != selectedChapter)
        continue;
      if (Quests_CanClaim(game, i, 0)) {
        canClaimAny = 1;
        break;
      }
    }
    Rectangle claimAll = {(float)detailX - 150.0f,
                          (float)scr->panelY + (float)scr->panelH - 72.0f,
                          120.0f, 30.0f};
    if (ClaimAllButton(claimAll, canClaimAny != 0)) {
      for (int pass = 0; pass < 8; pass++) {
        bool claimedAny = false;
        for (int i = 0; i < Quests_Count(); i++) {
          const Quest *cq = Quests_ByIndex(i);
          if (cq->chapter != selectedChapter)
            continue;
          if (Quests_CanClaim(game, i, 0)) {
            if (Quests_Claim(game, i, 0))
              claimedAny = true;
          }
        }
        if (!claimedAny)
          break;
      }
      Quests_Evaluate(game);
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
