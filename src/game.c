#include "game.h"
#include "world.h"

void Game_Init(GameState *game) {
    InitWindow(WIDTH, HEIGHT, "VoxelGame");
    game->h = HEIGHT;
    game->w = WIDTH;
    World_Init(&game->world);
    Player_Init(&game->player);
}
void Game_Update(GameState *game) {
    Player_Update(&game->player);
}

void Game_DrawCursor(GameState *game) {
    float cx = game->w / 2.0f;
    float cy = game->h / 2.0f;

    float size = 10.0f;
    float thickness = 2.0f;

    DrawRectangle((int)(cx - size), (int)(cy - thickness / 2), (int)(size * 2), (int)thickness, WHITE);
    DrawRectangle((int)(cx - thickness / 2), (int)(cy - size), (int)thickness, (int)(size * 2), WHITE);
}

void Game_Draw3D(GameState *game) {
    ClearBackground((Color){100, 100, 100, 255});
    World_Draw(&game->world);
}

void Game_Draw2D(GameState *game) {
    Game_DrawCursor(game);
}

void Game_Shutdown(GameState *game) {
    CloseWindow();
}
