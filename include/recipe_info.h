#pragma once
#include "game.h"
#include <stdbool.h>

#define RECIPE_INFO_MAX_LINES 64
#define RECIPE_INFO_MAX_PAGES 128

typedef struct {
  ItemId iconItem;
  char header[64];
  char title[64];
  int lineCount;
  char lines[RECIPE_INFO_MAX_LINES][128];
} RecipeInfoPage;

typedef bool (*RecipeInfoProvider)(GameState *game, ItemId item, FluidId fluid,
                                   int mode, RecipeInfoPage *out);

void RecipeInfo_Register(RecipeInfoProvider fn);
void RecipeInfo_Line(RecipeInfoPage *out, const char *fmt, ...);
int RecipeInfo_BuildAll(GameState *game, ItemId item, FluidId fluid, int mode,
                        RecipeInfoPage *out, int max);
bool RecipeInfo_Build(GameState *game, RecipeInfoPage *out);
