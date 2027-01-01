#include "gui_internal.h"
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <math.h>
#include <ctype.h>

Font uiFont;

Font Ui_Font(void) { return uiFont; }

static void DrawPanelRect(Rectangle r, Color fill, Color border,
                          float borderW) {
  DrawRectangleRec(r, fill);
  DrawRectangleLinesEx(r, borderW, border);
}

void Ui_DrawTooltipPanel(Rectangle r) {
  DrawPanelRect(r, (Color){70, 71, 92, 255}, (Color){39, 40, 59, 255}, 2.0f);
}

void Ui_DrawPanel(UiPanelKind kind, Rectangle dst, Color tint) {
  Color fill = (Color){70, 71, 92, 255};
  Color border = (Color){39, 40, 59, 255};
  float borderW = 2.0f;
  bool highlighted =
      (tint.r != 255 || tint.g != 255 || tint.b != 255 || tint.a != 255);
  switch (kind) {
  case UI_PANEL_SLOT:
    if (highlighted) {
      fill = (Color){22, 22, 38, 255};
      border = (Color){96, 76, 136, 255};
    } else {
      fill = (Color){39, 40, 59, 255};
      border = (Color){84, 85, 107, 255};
    }
    borderW = 1.0f;
    break;
  case UI_PANEL_FLUID_SLOT:
    if (highlighted) {
      fill = (Color){30, 54, 78, 255};
      border = (Color){140, 190, 230, 255};
    } else {
      fill = (Color){22, 38, 52, 255};
      border = (Color){96, 150, 190, 255};
    }
    borderW = 1.0f;
    break;
  case UI_PANEL_SEARCH:
    fill = (Color){70, 71, 92, 255};
    border = (Color){39, 40, 59, 255};
    borderW = 2.0f;
    if (highlighted) {
      fill = (Color){66, 54, 98, 255};
      border = (Color){96, 76, 136, 255};
    }
    break;
  case UI_PANEL_MAIN:
  case UI_PANEL_TARGET_INFO:
  default:
    fill = (Color){70, 71, 92, 255};
    border = (Color){39, 40, 59, 255};
    borderW = 2.0f;
    break;
  }
  DrawPanelRect(dst, fill, border, borderW);
}

float Ui_Scale(int size) { return (float)size; }

static float uiWheelMove;
static bool uiWheelRead;

float Ui_WheelMove(void) {
  if (!uiWheelRead) {
    uiWheelMove = GetMouseWheelMove();
    uiWheelRead = true;
  }
  return uiWheelMove;
}

void Ui_WheelFrameReset(void) { uiWheelRead = false; }

void Ui_InitFont(void) {
  static int uiCodepoints[96];
  for (int i = 0; i < 95; i++)
    uiCodepoints[i] = 32 + i;
  uiCodepoints[95] = 0xF063;
  uiFont = LoadFontEx("assets/fonts/0xProtoNerdFont-Regular.ttf", 96,
                      uiCodepoints, 96);
  GenTextureMipmaps(&uiFont.texture);
  SetTextureFilter(uiFont.texture, TEXTURE_FILTER_TRILINEAR);
}

void Ui_UnloadFont(void) { UnloadFont(uiFont); }

Color Ui_Tint(bool highlighted) {
  return highlighted ? (Color){70, 60, 110, 255} : WHITE;
}

static int Ui_HexNibble(char c) {
  if (c >= '0' && c <= '9')
    return c - '0';
  if (c >= 'a' && c <= 'f')
    return 10 + c - 'a';
  if (c >= 'A' && c <= 'F')
    return 10 + c - 'A';
  return -1;
}

static bool Ui_ParseColorMarkup(const char *p, Color *out, size_t *adv) {
  if (p[0] != '^' || p[1] == '\0')
    return false;
  if ((p[1] == 'r' || p[1] == 'R') &&
      (p[2] == '\0' || p[2] == ' ' || !isxdigit((unsigned char)p[2]) ||
       !isxdigit((unsigned char)p[3]) || !isxdigit((unsigned char)p[4]) ||
       !isxdigit((unsigned char)p[5]) || !isxdigit((unsigned char)p[6]) ||
       !isxdigit((unsigned char)p[7]))) {
  }
  if (p[1] == 'r' || p[1] == 'R') {

    int n1 = Ui_HexNibble(p[2]), n2 = Ui_HexNibble(p[3]),
        n3 = Ui_HexNibble(p[4]), n4 = Ui_HexNibble(p[5]),
        n5 = Ui_HexNibble(p[6]), n6 = Ui_HexNibble(p[7]);
    if (!(n1 >= 0 && n2 >= 0 && n3 >= 0 && n4 >= 0 && n5 >= 0 && n6 >= 0)) {
      *adv = 2;
      return true;
    }
  }
  int r1 = Ui_HexNibble(p[1]), r2 = Ui_HexNibble(p[2]), g1 = Ui_HexNibble(p[3]),
      g2 = Ui_HexNibble(p[4]), b1 = Ui_HexNibble(p[5]), b2 = Ui_HexNibble(p[6]);
  if (r1 < 0 || r2 < 0 || g1 < 0 || g2 < 0 || b1 < 0 || b2 < 0)
    return false;
  out->r = (unsigned char)(r1 * 16 + r2);
  out->g = (unsigned char)(g1 * 16 + g2);
  out->b = (unsigned char)(b1 * 16 + b2);
  out->a = 255;
  *adv = 7;
  return true;
}

typedef void (*UiMarkupRunFn)(const char *run, Color color, void *user);

static void UiForEachMarkupRun(const char *text, Color base, UiMarkupRunFn fn,
                               void *user) {
  if (text == NULL)
    return;
  Color cur = base;
  char buf[512];
  int bi = 0;
  for (const char *p = text; *p;) {
    if (*p == '^' && (p[1] == 'r' || p[1] == 'R')) {
      int n1 = Ui_HexNibble(p[2]), n2 = Ui_HexNibble(p[3]),
          n3 = Ui_HexNibble(p[4]), n4 = Ui_HexNibble(p[5]),
          n5 = Ui_HexNibble(p[6]), n6 = Ui_HexNibble(p[7]);
      bool isColor =
          (n1 >= 0 && n2 >= 0 && n3 >= 0 && n4 >= 0 && n5 >= 0 && n6 >= 0);
      if (!isColor) {
        if (bi > 0) {
          buf[bi] = 0;
          fn(buf, cur, user);
          bi = 0;
        }
        cur = base;
        p += 2;
        continue;
      }
    }
    if (*p == '^') {
      size_t adv = 0;
      Color next = cur;
      if (Ui_ParseColorMarkup(p, &next, &adv)) {
        if (bi > 0) {
          buf[bi] = 0;
          fn(buf, cur, user);
          bi = 0;
        }
        cur = next;
        p += adv;
        continue;
      }
    }
    if (bi < (int)sizeof(buf) - 1)
      buf[bi++] = *p;
    p++;
  }
  if (bi > 0) {
    buf[bi] = 0;
    fn(buf, cur, user);
  }
}

typedef struct {
  float fontSize;
  float width;
} UiMarkupMeasureCtx;

static void UiMeasureMarkupRun(const char *run, Color color, void *user) {
  (void)color;
  UiMarkupMeasureCtx *ctx = user;
  ctx->width += MeasureTextEx(Ui_Font(), run, ctx->fontSize, 0).x;
}

float Ui_MeasureTextMarkup(const char *text, float fontSize) {
  UiMarkupMeasureCtx ctx = {fontSize, 0.0f};
  UiForEachMarkupRun(text, WHITE, UiMeasureMarkupRun, &ctx);
  return ctx.width;
}

typedef struct {
  Vector2 pos;
  float fontSize;
} UiMarkupDrawCtx;

static void UiDrawMarkupRun(const char *run, Color color, void *user) {
  UiMarkupDrawCtx *ctx = user;
  DrawTextEx(Ui_Font(), run, ctx->pos, ctx->fontSize, 0, color);
  ctx->pos.x += MeasureTextEx(Ui_Font(), run, ctx->fontSize, 0).x;
}

void Ui_DrawTextMarkup(const char *text, Vector2 pos, float fontSize,
                       Color base) {
  UiMarkupDrawCtx ctx = {pos, fontSize};
  UiForEachMarkupRun(text, base, UiDrawMarkupRun, &ctx);
}
