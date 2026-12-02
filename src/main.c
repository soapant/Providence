#include "deps/raylib.h"
#include "game.h"


int main(void) {
    GameState game;
    Game_Init(&game);
    DisableCursor();
    while (!WindowShouldClose() && !game.quit) {
        Game_Update(&game);
        if (WindowShouldClose() || game.quit) break;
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
