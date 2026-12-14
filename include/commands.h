#pragma once
#include <stdbool.h>

struct GameState;

bool Commands_Update(struct GameState *game);
bool Commands_IsOpen(void);
void Commands_Draw(struct GameState *game);
