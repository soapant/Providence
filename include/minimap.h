#pragma once

#include <stdbool.h>

struct GameState;

bool Minimap_Update(struct GameState *game);
bool Minimap_IsOpen(void);
void Minimap_Draw(struct GameState *game);
void Minimap_Shutdown(void);
