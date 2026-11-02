#include "deps/raylib.h"
#include "game.h"

#define WIDTH 1920
#define HEIGHT 1080

int main(void) {
    InitWindow(WIDTH, HEIGHT, "VoxelGame");
    SetTargetFPS(60);

    GameState game;
    Game_Init(&game);
    DisableCursor();

    while (!WindowShouldClose()) {
        Game_Update(&game);
        BeginDrawing();
        BeginMode3D(game.player.camera);
        Game_Draw(&game);
        EndMode3D();
        EndDrawing();
    }
    EnableCursor();
    Game_Shutdown(&game);
    CloseWindow();
    return 0;
}
