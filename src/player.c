#include "deps/raylib.h"
#include "player.h"

void Player_Init(Player *player) {
    player->camera.position = (Vector3){ 8.0f, 10.0f, 16.0f };
    player->camera.target = (Vector3){ 8.0f, 0.0f, 8.0f };
    player->camera.up = (Vector3){ 0.0f, 1.0f, 0.0f };
    player->camera.fovy = 60.0f;
    player->camera.projection = CAMERA_PERSPECTIVE;
}

void Player_Update(Player *player) {
    UpdateCamera(&player->camera, CAMERA_FREE);
}
