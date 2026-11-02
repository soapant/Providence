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
        Game_Draw3D(&game);
        EndMode3D();
        Game_Draw2D(&game);
        EndDrawing();
    }
    EnableCursor();
    Game_Shutdown(&game);
    return 0;
}
