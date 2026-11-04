#include "game.h"
#include "world.h"
#include "deps/raymath.h"

void Game_Init(GameState *game) {
    InitWindow(WIDTH, HEIGHT, "VoxelGame");
    Block_InitRegistry();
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
    World_Draw(&game->world, game->player.camera);

    Vector3 origin = game->player.camera.position;
    Vector3 target = game->player.camera.target;
    Vector3 dir = Vector3Normalize(Vector3Subtract(target, origin));
    
    Vector3 hitPos;
    if (World_Raycast(&game->world, origin, dir, &hitPos)) {
        DrawCubeWires(hitPos, 1.01f, 1.01f, 1.01f, WHITE);
    }
}

void Game_Draw2D(GameState *game) {
    int currentFPS = GetFPS();
    DrawText(TextFormat("FPS: %i", currentFPS), 10, 10, 20, GREEN);
    Game_DrawCursor(game);
}

void Game_Shutdown(GameState *game) {
    World_Unload(&game->world);
    CloseWindow();
}
