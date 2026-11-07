#pragma once
#include "deps/raylib.h"
#include "world.h"
#include "player.h"
#include "items.h"

#define WIDTH 1920
#define HEIGHT 1080

typedef struct {
    World world;
    Player player;
    int w;
    int h;
    bool hasTarget;
    Vector3 targetBlock;
    Vector3 targetNormal;
    int hotbarSlot;
    bool invOpen;
    ItemStack mainInv[36];
    ItemStack craftInv[9];
    ItemStack cursorStack;
} GameState;

void Game_Init(GameState *game);
void Game_Update(GameState *game);
void Game_Draw2D(GameState *game);
void Game_Draw3D(GameState *game);
void Game_Shutdown(GameState *game);
