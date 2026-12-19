#include "stats_panel.h"
#include "commands.h"
#include "game.h"
#include "gui.h"
#include "fluids.h"
#include "items.h"
#include "minimap.h"
#include "stats.h"
#include "deps/raylib.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PANEL_MAX_ROWS 4096
#define PANEL_ROW_H 30
#define PANEL_HEADER_H 26
#define FILTER_MAX 64

static const Color ColProduced = {96, 200, 104, 255};
static const Color ColConsumed = {222, 96, 84, 255};
static const Color ColText = {228, 228, 234, 255};
static const Color ColDim = {148, 148, 158, 255};
static const Color ColButton = {38, 38, 46, 255};
static const Color ColButtonHover = {52, 52, 62, 255};
static const Color ColButtonActive = {58, 92, 140, 255};
static const Color ColBorder = {80, 80, 92, 255};

typedef struct {
  uint16_t id;
  uint64_t produced;
  uint64_t consumed;
  double prodRate;
  double consRate;
} PanelEntry;

typedef struct {
  Rectangle panel;
  Rectangle search;
  Rectangle tabs[2];
  Rectangle windows[STATS_WINDOW_COUNT];
  Rectangle graph;
  Rectangle reset;
  Rectangle prodList;
  Rectangle consList;
  Rectangle prodRows;
  Rectangle consRows;
  int visibleRows;
} PanelLayout;

static bool gOpen;
static StatsKind gKind = STATS_KIND_ITEM;
static StatsWindow gWindow = STATS_WINDOW_1M;
static char gSearch[64];
static bool gSearchActive;
static int gProdScroll;
static int gConsScroll;
static uint16_t gFilter[FILTER_MAX];
static int gFilterCount;
static StatsKind gFilterKind = STATS_KIND_ITEM;
static PanelEntry gProdEntries[PANEL_MAX_ROWS];
static PanelEntry gConsEntries[PANEL_MAX_ROWS];
static int gProdCount;
static int gConsCount;

static const char *WindowLabel(StatsWindow window) {
  switch (window) {
  case STATS_WINDOW_5S:
    return "5s";
  case STATS_WINDOW_1M:
    return "1m";
  case STATS_WINDOW_10M:
    return "10m";
  case STATS_WINDOW_ALL:
  default:
    return "All";
  }
}

static Rectangle MinimapButtonRect(GameState *game) {
  Rectangle map = Minimap_Rect(game);
  float size = 28.0f;
  return (Rectangle){map.x + map.width - size, map.y + map.height + 6.0f, size,
                     size};
}

static PanelLayout MakeLayout(GameState *game) {
  PanelLayout l = {0};
  float w = (float)game->w;
  float h = (float)game->h;
  float pw = w * 0.78f;
  float ph = h * 0.86f;
  l.panel = (Rectangle){(w - pw) * 0.5f, (h - ph) * 0.5f, pw, ph};
  float pad = 14.0f;
  float x = l.panel.x + pad;
  float top = l.panel.y + 10.0f;
  l.search = (Rectangle){l.panel.x + l.panel.width - pad - 240.0f, top, 240.0f,
                         30.0f};
  float tabsY = top + 40.0f;
  l.tabs[0] = (Rectangle){x, tabsY, 84.0f, 30.0f};
  l.tabs[1] = (Rectangle){x + 90.0f, tabsY, 84.0f, 30.0f};
  float bw = 56.0f, gap = 6.0f;
  float wx = l.panel.x + l.panel.width - pad -
             (bw * STATS_WINDOW_COUNT + gap * (STATS_WINDOW_COUNT - 1));
  for (int i = 0; i < STATS_WINDOW_COUNT; i++)
    l.windows[i] =
        (Rectangle){wx + (float)i * (bw + gap), tabsY, bw, 30.0f};
  float graphY = tabsY + 30.0f + 14.0f;
  float graphH = ph * 0.30f;
  l.graph = (Rectangle){x, graphY, l.panel.width - pad * 2, graphH};
  l.reset = (Rectangle){l.graph.x + l.graph.width - 22.0f, l.graph.y + 6.0f,
                        16.0f, 16.0f};
  float listY = graphY + graphH + 14.0f;
  float listH = l.panel.y + l.panel.height - 12.0f - listY;
  float colW = (l.panel.width - pad * 3.0f) * 0.5f;
  l.prodList = (Rectangle){x, listY, colW, listH};
  l.consList = (Rectangle){x + colW + pad, listY, colW, listH};
  l.prodRows = (Rectangle){l.prodList.x, l.prodList.y + PANEL_HEADER_H,
                           l.prodList.width, l.prodList.height - PANEL_HEADER_H};
  l.consRows = (Rectangle){l.consList.x, l.consList.y + PANEL_HEADER_H,
                           l.consList.width, l.consList.height - PANEL_HEADER_H};
  l.visibleRows = (int)(l.prodRows.height / PANEL_ROW_H);
  if (l.visibleRows < 1)
    l.visibleRows = 1;
  return l;
}

static void PanelOpen(GameState *game) {
  gOpen = true;
  gSearchActive = false;
  EnableCursor();
  game->skipMouseDelta = true;
}

static void PanelClose(GameState *game) {
  gOpen = false;
  gSearchActive = false;
  DisableCursor();
  GetMouseDelta();
  game->skipMouseDelta = true;
}

bool StatsPanel_IsOpen(void) { return gOpen; }

static void ResetView(void) {
  gFilterCount = 0;
  gProdScroll = 0;
  gConsScroll = 0;
}

static bool SearchMatches(const char *name) {
  if (gSearch[0] == '\0')
    return true;
  if (name == NULL)
    return false;
  size_t needleLen = strlen(gSearch);
  for (const char *p = name; *p; p++) {
    size_t i = 0;
    while (i < needleLen && p[i] != '\0' && tolower((unsigned char)p[i]) ==
                                               tolower((unsigned char)gSearch[i]))
      i++;
    if (i == needleLen)
      return true;
  }
  return false;
}

static const char *EntryName(StatsKind kind, uint16_t id) {
  if (kind == STATS_KIND_ITEM) {
    Item *item = Item_Get((ItemId)id);
    return item != NULL ? item->displayName : "?";
  }
  Fluid *fluid = Fluid_Get((FluidId)id);
  return fluid != NULL ? fluid->displayName : "?";
}

static double WindowValue(uint64_t sum) {
  if (gWindow == STATS_WINDOW_ALL)
    return (double)sum;
  int buckets = Stats_WindowBuckets(gWindow);
  return (double)sum * 60.0 / (double)buckets;
}

static bool FilterHas(uint16_t id) {
  if (gFilterKind != gKind)
    return false;
  for (int i = 0; i < gFilterCount; i++)
    if (gFilter[i] == id)
      return true;
  return false;
}

static void FilterToggle(uint16_t id) {
  if (gFilterKind != gKind) {
    gFilterKind = gKind;
    gFilterCount = 0;
  }
  for (int i = 0; i < gFilterCount; i++)
    if (gFilter[i] == id) {
      gFilter[i] = gFilter[--gFilterCount];
      return;
    }
  if (gFilterCount < FILTER_MAX)
    gFilter[gFilterCount++] = id;
}

static int CompareProd(const void *a, const void *b) {
  const PanelEntry *ea = (const PanelEntry *)a;
  const PanelEntry *eb = (const PanelEntry *)b;
  if (ea->prodRate != eb->prodRate)
    return ea->prodRate < eb->prodRate ? 1 : -1;
  return (int)ea->id - (int)eb->id;
}

static int CompareCons(const void *a, const void *b) {
  const PanelEntry *ea = (const PanelEntry *)a;
  const PanelEntry *eb = (const PanelEntry *)b;
  if (ea->consRate != eb->consRate)
    return ea->consRate < eb->consRate ? 1 : -1;
  return (int)ea->id - (int)eb->id;
}

static void BuildEntries(void) {
  gProdCount = 0;
  gConsCount = 0;
  int n = Stats_SeriesCount(gKind);
  for (int i = 0; i < n; i++) {
    uint16_t id = Stats_SeriesId(gKind, i);
    if (!SearchMatches(EntryName(gKind, id)))
      continue;
    uint64_t produced = Stats_SeriesWindow(gKind, i, gWindow, false);
    uint64_t consumed = Stats_SeriesWindow(gKind, i, gWindow, true);
    if (produced == 0 && consumed == 0)
      continue;
    PanelEntry e = {id, produced, consumed, WindowValue(produced),
                    WindowValue(consumed)};
    if (produced > 0 && gProdCount < PANEL_MAX_ROWS)
      gProdEntries[gProdCount++] = e;
    if (consumed > 0 && gConsCount < PANEL_MAX_ROWS)
      gConsEntries[gConsCount++] = e;
  }
  qsort(gProdEntries, (size_t)gProdCount, sizeof(gProdEntries[0]), CompareProd);
  qsort(gConsEntries, (size_t)gConsCount, sizeof(gConsEntries[0]), CompareCons);
}

static void ClampScrolls(const PanelLayout *l) {
  int maxProd = gProdCount - l->visibleRows;
  int maxCons = gConsCount - l->visibleRows;
  if (maxProd < 0)
    maxProd = 0;
  if (maxCons < 0)
    maxCons = 0;
  if (gProdScroll > maxProd)
    gProdScroll = maxProd;
  if (gConsScroll > maxCons)
    gConsScroll = maxCons;
  if (gProdScroll < 0)
    gProdScroll = 0;
  if (gConsScroll < 0)
    gConsScroll = 0;
}

static int RowAt(Rectangle rows, int scroll, int count, Vector2 mouse) {
  if (!CheckCollisionPointRec(mouse, rows))
    return -1;
  int row = (int)((mouse.y - rows.y) / (float)PANEL_ROW_H) + scroll;
  return row >= 0 && row < count ? row : -1;
}

bool StatsPanel_Update(GameState *game) {
  Vector2 mouse = GetMousePosition();
  if (!gOpen) {
    bool canOpen = !game->invOpen && !game->guiOpen && !game->paused &&
                   !game->guiSearchActive && !Commands_IsOpen() &&
                   !Minimap_IsOpen();
    if (!canOpen)
      return false;
    if (IsKeyPressed(KEY_P)) {
      PanelOpen(game);
      return true;
    }
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) &&
        CheckCollisionPointRec(mouse, MinimapButtonRect(game))) {
      PanelOpen(game);
      return true;
    }
    return false;
  }

  if (!gSearchActive && (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_P))) {
    PanelClose(game);
    return true;
  }
  if (gSearchActive) {
    int c;
    while ((c = GetCharPressed()) > 0) {
      size_t len = strlen(gSearch);
      if (c >= 32 && c < 127 && len + 1 < sizeof(gSearch)) {
        gSearch[len] = (char)c;
        gSearch[len + 1] = '\0';
      }
    }
    if (IsKeyPressed(KEY_BACKSPACE)) {
      size_t len = strlen(gSearch);
      if (len > 0)
        gSearch[len - 1] = '\0';
    }
    if (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_ENTER))
      gSearchActive = false;
  }

  PanelLayout l = MakeLayout(game);
  if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
    if (CheckCollisionPointRec(mouse, l.search)) {
      gSearchActive = true;
    } else {
      gSearchActive = false;
      if (CheckCollisionPointRec(mouse, l.tabs[0]) &&
          gKind != STATS_KIND_ITEM) {
        gKind = STATS_KIND_ITEM;
        ResetView();
      } else if (CheckCollisionPointRec(mouse, l.tabs[1]) &&
                 gKind != STATS_KIND_FLUID) {
        gKind = STATS_KIND_FLUID;
        ResetView();
      }
      for (int i = 0; i < STATS_WINDOW_COUNT; i++)
        if (CheckCollisionPointRec(mouse, l.windows[i]))
          gWindow = (StatsWindow)i;
      if (gFilterCount > 0 && gFilterKind == gKind &&
          CheckCollisionPointRec(mouse, l.reset))
        gFilterCount = 0;
    }
  }

  BuildEntries();
  ClampScrolls(&l);

  if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
    int row = RowAt(l.prodRows, gProdScroll, gProdCount, mouse);
    if (row >= 0)
      FilterToggle(gProdEntries[row].id);
    row = RowAt(l.consRows, gConsScroll, gConsCount, mouse);
    if (row >= 0)
      FilterToggle(gConsEntries[row].id);
  }

  float wheel = GetMouseWheelMove();
  if (wheel != 0) {
    if (CheckCollisionPointRec(mouse, l.prodRows))
      gProdScroll -= (int)wheel;
    else if (CheckCollisionPointRec(mouse, l.consRows))
      gConsScroll -= (int)wheel;
  }
  ClampScrolls(&l);
  return false;
}

static void DrawButton(Rectangle r, const char *label, bool active) {
  bool hover = CheckCollisionPointRec(GetMousePosition(), r);
  Color bg = active ? ColButtonActive : (hover ? ColButtonHover : ColButton);
  DrawRectangleRec(r, bg);
  DrawRectangleLinesEx(r, 1.0f,
                       active ? (Color){120, 170, 220, 255} : ColBorder);
  Vector2 ts = MeasureTextEx(Ui_Font(), label, 18, 0);
  DrawTextEx(Ui_Font(), label,
             (Vector2){r.x + (r.width - ts.x) * 0.5f,
                       r.y + (r.height - ts.y) * 0.5f},
             18, 0, active ? WHITE : ColText);
}

static void DrawSearchBox(const PanelLayout *l) {
  Rectangle s = l->search;
  DrawRectangleRec(s, (Color){24, 24, 30, 255});
  DrawRectangleLinesEx(s, 1.0f, gSearchActive ? YELLOW : ColBorder);
  BeginScissorMode((int)s.x + 4, (int)s.y, (int)s.width - 8, (int)s.height);
  float tx = s.x + 8.0f;
  float ty = s.y + (s.height - 18.0f) * 0.5f;
  if (gSearch[0] == '\0' && !gSearchActive) {
    DrawTextEx(Ui_Font(), "Search...", (Vector2){tx, ty}, 18, 0, ColDim);
  } else {
    DrawTextEx(Ui_Font(), gSearch, (Vector2){tx, ty}, 18, 0, WHITE);
    if (gSearchActive && ((int)(GetTime() * 2.0) % 2) == 0) {
      float cw = MeasureTextEx(Ui_Font(), gSearch, 18, 0).x;
      DrawRectangle((int)(tx + cw + 1.0f), (int)ty, 2, 18, WHITE);
    }
  }
  EndScissorMode();
}

static void DrawSeriesLine(const double *values, int len, float x, float y,
                           float w, float h, double maxValue, Color color) {
  if (len <= 0)
    return;
  if (len == 1) {
    float py = y + h - (float)(values[0] / maxValue) * h;
    DrawCircleV((Vector2){x, py}, 3.0f, color);
    return;
  }
  Vector2 prev = {x, y + h - (float)(values[0] / maxValue) * h};
  for (int t = 1; t < len; t++) {
    Vector2 cur = {x + (float)t / (float)(len - 1) * w,
                   y + h - (float)(values[t] / maxValue) * h};
    DrawLineEx(prev, cur, 2.0f, color);
    prev = cur;
  }
}

static void FormatValue(char *buf, size_t n, double v, bool perMinute) {
  const char *suffix = perMinute ? "/m" : "";
  if (v >= 1e9)
    snprintf(buf, n, "%.2fG%s", v / 1e9, suffix);
  else if (v >= 1e6)
    snprintf(buf, n, "%.2fM%s", v / 1e6, suffix);
  else if (v >= 1e4)
    snprintf(buf, n, "%.1fk%s", v / 1e3, suffix);
  else if (v >= 1e3)
    snprintf(buf, n, "%.2fk%s", v / 1e3, suffix);
  else if (v >= 100)
    snprintf(buf, n, "%.0f%s", v, suffix);
  else
    snprintf(buf, n, "%.1f%s", v, suffix);
}

static void DrawGraph(const PanelLayout *l) {
  Rectangle g = l->graph;
  DrawRectangleRec(g, (Color){16, 16, 22, 230});
  DrawRectangleLinesEx(g, 1.0f, ColBorder);

  int len = Stats_WindowBuckets(gWindow);
  if (len > STATS_BUCKETS)
    len = STATS_BUCKETS;
  double prod[STATS_BUCKETS];
  double cons[STATS_BUCKETS];
  double maxValue = 0.0;
  bool filtered = gFilterCount > 0 && gFilterKind == gKind;
  int seriesCount = Stats_SeriesCount(gKind);
  for (int t = 0; t < len; t++) {
    int back = len - 1 - t;
    uint64_t p = 0, c = 0;
    if (filtered) {
      for (int f = 0; f < gFilterCount; f++) {
        int idx = Stats_FindSeries(gKind, gFilter[f]);
        if (idx < 0)
          continue;
        p += Stats_SeriesBucket(gKind, idx, back, false);
        c += Stats_SeriesBucket(gKind, idx, back, true);
      }
    } else {
      for (int i = 0; i < seriesCount; i++) {
        p += Stats_SeriesBucket(gKind, i, back, false);
        c += Stats_SeriesBucket(gKind, i, back, true);
      }
    }
    prod[t] = (double)p;
    cons[t] = (double)c;
    if (prod[t] > maxValue)
      maxValue = prod[t];
    if (cons[t] > maxValue)
      maxValue = cons[t];
  }
  if (maxValue <= 0.0)
    maxValue = 1.0;

  float plotX = g.x + 6.0f;
  float plotY = g.y + 22.0f;
  float plotW = g.width - 12.0f;
  float plotH = g.height - 30.0f;
  for (int i = 1; i < 4; i++) {
    float y = plotY + plotH * (float)i / 4.0f;
    DrawLineEx((Vector2){plotX, y}, (Vector2){plotX + plotW, y}, 1.0f,
               (Color){255, 255, 255, 14});
  }
  char maxLabel[32];
  FormatValue(maxLabel, sizeof(maxLabel), maxValue, false);
  DrawTextEx(Ui_Font(), maxLabel, (Vector2){g.x + 6.0f, g.y + 3.0f}, 16, 0,
             ColDim);

  DrawSeriesLine(prod, len, plotX, plotY, plotW, plotH, maxValue, ColProduced);
  DrawSeriesLine(cons, len, plotX, plotY, plotW, plotH, maxValue, ColConsumed);

  Vector2 mouse = GetMousePosition();
  if (CheckCollisionPointRec(mouse, g) && len > 1) {
    int t = (int)((mouse.x - plotX) / plotW * (float)(len - 1));
    if (t < 0)
      t = 0;
    if (t >= len)
      t = len - 1;
    float x = plotX + (float)t / (float)(len - 1) * plotW;
    DrawLineEx((Vector2){x, plotY}, (Vector2){x, plotY + plotH}, 1.0f,
               (Color){255, 255, 255, 80});
    char pbuf[32], cbuf[32], info[96];
    FormatValue(pbuf, sizeof(pbuf), prod[t], false);
    FormatValue(cbuf, sizeof(cbuf), cons[t], false);
    snprintf(info, sizeof(info), "Produced %s   Consumed %s", pbuf, cbuf);
    DrawTextEx(Ui_Font(), info, (Vector2){g.x + 80.0f, g.y + 3.0f}, 16, 0,
               ColText);
  }

  if (gFilterCount > 0 && gFilterKind == gKind) {
    bool hover = CheckCollisionPointRec(mouse, l->reset);
    DrawRectangleRec(l->reset, hover ? (Color){160, 60, 50, 255}
                                     : (Color){120, 40, 34, 255});
    DrawRectangleLinesEx(l->reset, 1.0f, (Color){220, 120, 110, 255});
    Vector2 xs = MeasureTextEx(Ui_Font(), "x", 14, 0);
    DrawTextEx(Ui_Font(), "x",
               (Vector2){l->reset.x + (l->reset.width - xs.x) * 0.5f,
                         l->reset.y + (l->reset.height - xs.y) * 0.5f},
               14, 0, WHITE);
  }
}

static void DrawEntryList(const PanelLayout *l, Rectangle list, Rectangle rows,
                          const PanelEntry *entries, int count, int scroll,
                          const char *title, bool consumed, int *hoverOut) {
  (void)l;
  DrawRectangleRec(list, (Color){22, 22, 28, 160});
  DrawRectangleLinesEx(list, 1.0f, (Color){60, 60, 70, 255});
  DrawTextEx(Ui_Font(), title, (Vector2){list.x + 8.0f, list.y + 3.0f}, 20, 0,
             consumed ? ColConsumed : ColProduced);
  char countText[32];
  snprintf(countText, sizeof(countText), "%d", count);
  Vector2 cs = MeasureTextEx(Ui_Font(), countText, 18, 0);
  DrawTextEx(Ui_Font(), countText,
             (Vector2){list.x + list.width - cs.x - 8.0f, list.y + 4.0f}, 18, 0,
             ColDim);

  BeginScissorMode((int)rows.x, (int)rows.y, (int)rows.width,
                   (int)rows.height);
  Vector2 mouse = GetMousePosition();
  for (int i = 0; i < l->visibleRows && scroll + i < count; i++) {
    int idx = scroll + i;
    const PanelEntry *e = &entries[idx];
    Rectangle row = {rows.x, rows.y + (float)i * PANEL_ROW_H, rows.width,
                     PANEL_ROW_H};
    bool hover = CheckCollisionPointRec(mouse, row) &&
                 CheckCollisionPointRec(mouse, rows);
    bool selected = FilterHas(e->id);
    if (selected)
      DrawRectangleRec(row, (Color){255, 210, 80, 26});
    if (hover)
      DrawRectangleRec(row, (Color){255, 255, 255, 18});
    Rectangle icon = {row.x + 2.0f, row.y + 2.0f, PANEL_ROW_H - 4.0f,
                      PANEL_ROW_H - 4.0f};
    Ui_DrawPanelTex(Ui_TexSlot(), icon, WHITE);
    if (gKind == STATS_KIND_ITEM) {
      ItemStack st = {0};
      st.id = e->id;
      st.count = 1;
      DrawStackIcon(&st, icon.x, icon.y, icon.width, false);
    } else {
      DrawFluidIcon(e->id, icon);
    }
    char value[32];
    FormatValue(value, sizeof(value), consumed ? e->consRate : e->prodRate,
                gWindow != STATS_WINDOW_ALL);
    Vector2 ts = MeasureTextEx(Ui_Font(), value, 18, 0);
    DrawTextEx(Ui_Font(), value,
               (Vector2){row.x + row.width - ts.x - 8.0f,
                         row.y + (row.height - ts.y) * 0.5f},
               18, 0, consumed ? ColConsumed : ColProduced);
    if (hover && hoverOut != NULL)
      *hoverOut = idx;
  }
  EndScissorMode();

  if (count > l->visibleRows && count > 0) {
    float trackH = rows.height;
    float barH = trackH * (float)l->visibleRows / (float)count;
    if (barH < 20.0f)
      barH = 20.0f;
    float maxScroll = (float)(count - l->visibleRows);
    float t = maxScroll > 0 ? (float)scroll / maxScroll : 0.0f;
    float barY = rows.y + (trackH - barH) * t;
    DrawRectangle((int)(rows.x + rows.width - 4.0f), (int)barY, 3, (int)barH,
                  (Color){120, 120, 130, 180});
  }
}

static void DrawEntryTooltip(const PanelEntry *e) {
  if (e == NULL)
    return;
  const char *name = EntryName(gKind, e->id);
  char l2[160], l3[160];
  char pbuf[32], cbuf[32];
  FormatValue(pbuf, sizeof(pbuf), e->prodRate, gWindow != STATS_WINDOW_ALL);
  FormatValue(cbuf, sizeof(cbuf), e->consRate, gWindow != STATS_WINDOW_ALL);
  snprintf(l2, sizeof(l2), "Produced: %s", pbuf);
  snprintf(l3, sizeof(l3), "Consumed: %s", cbuf);
  float fontSize = 18.0f;
  float w = MeasureTextEx(Ui_Font(), name, fontSize, 0).x;
  float w2 = MeasureTextEx(Ui_Font(), l2, fontSize, 0).x;
  float w3 = MeasureTextEx(Ui_Font(), l3, fontSize, 0).x;
  if (w2 > w)
    w = w2;
  if (w3 > w)
    w = w3;
  Vector2 mouse = GetMousePosition();
  Rectangle r = {mouse.x + 16.0f, mouse.y + 16.0f, w + 16.0f,
                 fontSize * 3.0f + 18.0f};
  if (r.x + r.width > (float)GetScreenWidth())
    r.x = (float)GetScreenWidth() - r.width - 4.0f;
  if (r.y + r.height > (float)GetScreenHeight())
    r.y = (float)GetScreenHeight() - r.height - 4.0f;
  Ui_DrawTooltipPanel(r);
  DrawTextEx(Ui_Font(), name, (Vector2){r.x + 8.0f, r.y + 6.0f}, fontSize, 0,
             WHITE);
  DrawTextEx(Ui_Font(), l2, (Vector2){r.x + 8.0f, r.y + 6.0f + fontSize}, fontSize,
             0, ColProduced);
  DrawTextEx(Ui_Font(), l3,
             (Vector2){r.x + 8.0f, r.y + 6.0f + fontSize * 2.0f}, fontSize, 0,
             ColConsumed);
}

static void DrawMinimapButton(GameState *game) {
  if (game->invOpen || game->guiOpen || game->paused || Minimap_IsOpen())
    return;
  Rectangle b = MinimapButtonRect(game);
  bool hover = CheckCollisionPointRec(GetMousePosition(), b);
  DrawRectangleRec(b, hover ? (Color){60, 60, 72, 230} : (Color){30, 30, 38, 210});
  DrawRectangleLinesEx(b, 1.0f, hover ? (Color){150, 150, 160, 255} : ColBorder);
  float x0 = b.x + 6.0f;
  float y0 = b.y + b.height - 7.0f;
  Vector2 pts[] = {{x0, y0 - 3.0f},
                   {x0 + 5.0f, y0 - 10.0f},
                   {x0 + 10.0f, y0 - 6.0f},
                   {x0 + 16.0f, y0 - 14.0f}};
  for (int i = 0; i + 1 < 4; i++)
    DrawLineEx(pts[i], pts[i + 1], 2.0f, ColProduced);
}

void StatsPanel_Draw(GameState *game) {
  if (!gOpen) {
    DrawMinimapButton(game);
    return;
  }
  PanelLayout l = MakeLayout(game);
  DrawRectangle(0, 0, game->w, game->h, (Color){0, 0, 0, 140});
  Ui_DrawPanelTex(Ui_TexMainPanel(), l.panel, WHITE);
  DrawTextEx(Ui_Font(), "Production statistics",
             (Vector2){l.panel.x + 14.0f, l.panel.y + 12.0f}, 26, 0, WHITE);

  DrawButton(l.tabs[0], "Items", gKind == STATS_KIND_ITEM);
  DrawButton(l.tabs[1], "Fluids", gKind == STATS_KIND_FLUID);
  for (int i = 0; i < STATS_WINDOW_COUNT; i++)
    DrawButton(l.windows[i], WindowLabel((StatsWindow)i),
               gWindow == (StatsWindow)i);
  DrawSearchBox(&l);
  DrawGraph(&l);

  int hoverProd = -1;
  int hoverCons = -1;
  DrawEntryList(&l, l.prodList, l.prodRows, gProdEntries, gProdCount,
                gProdScroll, "Production", false, &hoverProd);
  DrawEntryList(&l, l.consList, l.consRows, gConsEntries, gConsCount,
                gConsScroll, "Consumption", true, &hoverCons);
  if (hoverProd >= 0)
    DrawEntryTooltip(&gProdEntries[hoverProd]);
  else if (hoverCons >= 0)
    DrawEntryTooltip(&gConsEntries[hoverCons]);

  const char *hint = "P / Esc to close";
  Vector2 hs = MeasureTextEx(Ui_Font(), hint, 16, 0);
  DrawTextEx(Ui_Font(), hint,
             (Vector2){l.panel.x + l.panel.width - hs.x - 14.0f,
                       l.panel.y + l.panel.height - 22.0f},
             16, 0, ColDim);
}
