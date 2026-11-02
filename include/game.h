#pragma once
#include "deps/raylib.h"
#include "world.h"
#include "player.h"

#define WIDTH 1920
#define HEIGHT 1080

typedef struct {
    World world;
    Player player;
    int w;
    int h;
    // Add player, UI, or game state here directly
} GameState;

void Game_Init(GameState *game);
void Game_Update(GameState *game);
void Game_Draw(GameState *game);
void Game_Shutdown(GameState *game);
void Game_DrawCursor(GameState *game);
