#include "deps/raylib.h"
#include "game.h"


int main(void) {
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
        Game_DrawCursor(&game);
        EndDrawing();
    }
    EnableCursor();
    Game_Shutdown(&game);
    return 0;
}
