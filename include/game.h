#pragma once
#include "deps/raylib.h"
#include "world.h"
#include "player.h"

typedef struct {
    World world;
    Player player;
    // Add player, UI, or game state here directly
} GameState;

void Game_Init(GameState *game);
void Game_Update(GameState *game);
void Game_Draw(GameState *game);
void Game_Shutdown(GameState *game);
