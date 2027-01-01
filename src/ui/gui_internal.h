#pragma once
#include "gui.h"
#include "deps/raylib.h"

#define GUI_SCREEN_KIND_ITEMS 1
#define GUI_SCREEN_KIND_BOOKMARKS 2

extern Font uiFont;

Rectangle GuiSlotViewRect(const GuiScreen *screen, const GuiSlot *slot);
bool GuiSlotHoverable(const GuiScreen *screen, const GuiSlot *slot,
                      Vector2 mouse);
