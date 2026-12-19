#pragma once

#include <stdbool.h>
#include "deps/raylib.h"

struct GameState;

bool Minimap_Update(struct GameState *game);
bool Minimap_IsOpen(void);
Rectangle Minimap_Rect(struct GameState *game);
void Minimap_Draw(struct GameState *game);
void Minimap_Shutdown(void);
