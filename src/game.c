#include "game.h"
#include "world.h"

void Game_Init(GameState *game) {
    World_Init(&game->world);
    Player_Init(&game->player);
}
void Game_Update(GameState *game) {
    Player_Update(&game->player);
}

void Game_Draw(GameState *game) {
    ClearBackground((Color){100, 100, 100, 255});

    World_Draw(&game->world);
}
void Game_Shutdown(GameState *game) {

}
