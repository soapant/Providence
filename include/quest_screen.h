#pragma once
#include "game.h"
#include <stdbool.h>

#define GUI_SCREEN_KIND_QUESTS 200

bool QuestScreen_Open(GameState *game);
void QuestScreen_Close(GameState *game);
