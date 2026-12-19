#pragma once
#include "gui.h"
#include "deps/raylib.h"

#define GUI_SCREEN_KIND_ITEMS 1
#define GUI_SCREEN_KIND_BOOKMARKS 2

extern Font uiFont;
extern Texture2D uiSlotTex;
extern Texture2D uiMainPanelTex;
extern Texture2D uiTargetInfoPanelTex;
extern Texture2D uiSearchBoxTex;
extern Texture2D uiTooltipTex;

Rectangle GuiSlotViewRect(const GuiScreen *screen, const GuiSlot *slot);
bool GuiSlotHoverable(const GuiScreen *screen, const GuiSlot *slot,
                      Vector2 mouse);
