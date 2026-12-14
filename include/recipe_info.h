#pragma once
#include "game.h"
#include <stdbool.h>

#define RECIPE_INFO_MAX_LINES 16

typedef struct {
  ItemId iconItem;
  char header[64];
  char title[64];
  int lineCount;
  char lines[RECIPE_INFO_MAX_LINES][128];
} RecipeInfoPage;

typedef bool (*RecipeInfoProvider)(GameState *game, RecipeInfoPage *out);

void RecipeInfo_Register(RecipeInfoProvider fn);
bool RecipeInfo_Build(GameState *game, RecipeInfoPage *out);
