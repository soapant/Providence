#pragma once
#include <stdbool.h>

struct GameState;

bool StatsPanel_Update(struct GameState *game);
bool StatsPanel_IsOpen(void);
void StatsPanel_Draw(struct GameState *game);
