#include "gui_internal.h"
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <math.h>
#include <ctype.h>

Font uiFont;
Texture2D uiSlotTex;
Texture2D uiMainPanelTex;
Texture2D uiTargetInfoPanelTex;
Texture2D uiSearchBoxTex;
Texture2D uiTooltipTex;
bool uiTexLoaded = false;

Font Ui_Font(void) { return uiFont; }

Texture2D Ui_TexTooltip(void) { return uiTooltipTex; }

void Ui_DrawTooltipPanel(Rectangle r) {
  DrawRectangleRec(r, (Color){81, 82, 104, 255});
  DrawRectangleLinesEx(r, 2.0f, (Color){39, 40, 59, 255});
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

static Texture2D UiLoadTex(const char *path) {
  Texture2D t = LoadTexture(path);
  if (t.id != 0)
    SetTextureFilter(t, TEXTURE_FILTER_POINT);
  return t;
}

void Ui_InitFont(void) {
  static int uiCodepoints[96];
  for (int i = 0; i < 95; i++)
    uiCodepoints[i] = 32 + i;
  uiCodepoints[95] = 0xF063;
  uiFont = LoadFontEx("assets/fonts/0xProtoNerdFont-Regular.ttf", 96,
                      uiCodepoints, 96);
  GenTextureMipmaps(&uiFont.texture);
  SetTextureFilter(uiFont.texture, TEXTURE_FILTER_TRILINEAR);
  if (!uiTexLoaded) {
    uiSlotTex = UiLoadTex("assets/ui/slot.png");
    uiMainPanelTex = UiLoadTex("assets/ui/main_panel.png");
    uiTargetInfoPanelTex = UiLoadTex("assets/ui/target_info_panel.png");
    uiSearchBoxTex = UiLoadTex("assets/ui/item_panel_search_box.png");
    uiTooltipTex = UiLoadTex("assets/ui/tooltip.png");
    uiTexLoaded = true;
  }
}

void Ui_UnloadFont(void) {
  UnloadFont(uiFont);
  if (uiTexLoaded) {
    if (uiSlotTex.id)
      UnloadTexture(uiSlotTex);
    if (uiMainPanelTex.id)
      UnloadTexture(uiMainPanelTex);
    if (uiTargetInfoPanelTex.id)
      UnloadTexture(uiTargetInfoPanelTex);
    if (uiSearchBoxTex.id)
      UnloadTexture(uiSearchBoxTex);
    if (uiTooltipTex.id)
      UnloadTexture(uiTooltipTex);
    uiSlotTex = (Texture2D){0};
    uiMainPanelTex = (Texture2D){0};
    uiTargetInfoPanelTex = (Texture2D){0};
    uiSearchBoxTex = (Texture2D){0};
    uiTooltipTex = (Texture2D){0};
    uiTexLoaded = false;
  }
}

Texture2D Ui_TexSlot(void) { return uiSlotTex; }

Texture2D Ui_TexMainPanel(void) { return uiMainPanelTex; }

Texture2D Ui_TexTargetInfoPanel(void) { return uiTargetInfoPanelTex; }

void Ui_DrawPanelTex(Texture2D tex, Rectangle dst, Color tint) {
  if (tex.id == 0) {
    DrawRectangleRec(dst, (Color){0, 0, 0, 150});
    return;
  }
  Rectangle src = {0, 0, (float)tex.width, (float)tex.height};
  DrawTexturePro(tex, src, dst, (Vector2){0, 0}, 0, tint);
}

Color Ui_Tint(bool highlighted) {
  return highlighted ? (Color){105, 105, 105, 255} : WHITE;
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

float Ui_MeasureTextMarkup(const char *text, float fontSize) {
  if (!text)
    return 0.0f;
  float w = 0.0f;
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
          w += MeasureTextEx(Ui_Font(), buf, fontSize, 0).x;
          bi = 0;
        }
        p += 2;
        continue;
      }
    }
    if (*p == '^') {
      size_t adv = 0;
      Color dummy;
      if (Ui_ParseColorMarkup(p, &dummy, &adv)) {
        if (bi > 0) {
          buf[bi] = 0;
          w += MeasureTextEx(Ui_Font(), buf, fontSize, 0).x;
          bi = 0;
        }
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
    w += MeasureTextEx(Ui_Font(), buf, fontSize, 0).x;
  }
  return w;
}

void Ui_DrawTextMarkup(const char *text, Vector2 pos, float fontSize,
                       Color base) {
  if (!text)
    return;
  Color cur = base;
  char buf[512];
  int bi = 0;
  float x = pos.x;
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
          DrawTextEx(Ui_Font(), buf, (Vector2){x, pos.y}, fontSize, 0, cur);
          x += MeasureTextEx(Ui_Font(), buf, fontSize, 0).x;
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
          DrawTextEx(Ui_Font(), buf, (Vector2){x, pos.y}, fontSize, 0, cur);
          x += MeasureTextEx(Ui_Font(), buf, fontSize, 0).x;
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
    DrawTextEx(Ui_Font(), buf, (Vector2){x, pos.y}, fontSize, 0, cur);
  }
}
