#pragma once
#include "game.h"
#include <stdbool.h>

#define RECIPE_INFO_MAX_LINES 64
#define RECIPE_INFO_MAX_PAGES 128

typedef void (*RecipeInfoBuildFn)(GuiScreen *scr, GuiLayout *l,
                                  GameState *game, void *user);
typedef void (*RecipeInfoDrawFn)(GuiScreen *scr, GameState *game, void *user);

typedef struct {
  ItemId iconItem;
  char header[64];
  char title[64];
  int lineCount;
  char lines[RECIPE_INFO_MAX_LINES][128];
  RecipeInfoBuildFn buildContent;
  RecipeInfoDrawFn onDraw;
  RecipeInfoDrawFn drawOverride;
  void *user;
  bool lastTab;
} RecipeInfoPage;

typedef bool (*RecipeInfoProvider)(GameState *game, ItemId item, FluidId fluid,
                                   int mode, RecipeInfoPage *out);

void RecipeInfo_Register(RecipeInfoProvider fn);
void RecipeInfo_Line(RecipeInfoPage *out, const char *fmt, ...);
int RecipeInfo_BuildAll(GameState *game, ItemId item, FluidId fluid, int mode,
                        RecipeInfoPage *out, int max);
bool RecipeInfo_HasLeadingInfo(GameState *game, ItemId item, FluidId fluid,
                               int mode);
bool RecipeInfo_Build(GameState *game, RecipeInfoPage *out);
