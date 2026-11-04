#include "deps/raylib.h"
#include "deps/raymath.h"
#include "player.h"

void Player_Init(Player *player) {
    player->camera.position = (Vector3){ 8.0f, 10.0f, 16.0f };
    player->camera.up = (Vector3){ 0.0f, 1.0f, 0.0f };
    player->camera.fovy = 60.0f;
    player->camera.projection = CAMERA_PERSPECTIVE;
    player->velocity = (Vector3){0};
    player->yaw = -90.0f;
    player->pitch = 0.0f;
    
    Vector3 direction = {
        cosf(DEG2RAD * player->pitch) * cosf(DEG2RAD * player->yaw),
        sinf(DEG2RAD * player->pitch),
        cosf(DEG2RAD * player->pitch) * sinf(DEG2RAD * player->yaw)
    };
    player->camera.target = Vector3Add(player->camera.position, direction);
}

void Player_Update(Player *player) {
    float dt = GetFrameTime();
    float speed = 5.0f;
    if (IsKeyDown(KEY_LEFT_SHIFT)) speed *= 2.0f;

    Vector3 forward = {
        cosf(DEG2RAD * player->pitch) * cosf(DEG2RAD * player->yaw),
        0.0f,
        cosf(DEG2RAD * player->pitch) * sinf(DEG2RAD * player->yaw)
    };
    forward = Vector3Normalize(forward);
    Vector3 right = Vector3CrossProduct(forward, player->camera.up);

    Vector3 movement = {0};
    if (IsKeyDown(KEY_W)) movement = Vector3Add(movement, forward);
    if (IsKeyDown(KEY_S)) movement = Vector3Subtract(movement, forward);
    if (IsKeyDown(KEY_D)) movement = Vector3Add(movement, right);
    if (IsKeyDown(KEY_A)) movement = Vector3Subtract(movement, right);
    
    if (Vector3Length(movement) > 0) {
        movement = Vector3Scale(Vector3Normalize(movement), speed * dt);
        player->camera.position = Vector3Add(player->camera.position, movement);
        player->camera.target = Vector3Add(player->camera.target, movement);
    }

    if (IsKeyDown(KEY_SPACE)) {
        player->camera.position.y += speed * dt;
        player->camera.target.y += speed * dt;
    }
    if (IsKeyDown(KEY_LEFT_CONTROL)) {
        player->camera.position.y -= speed * dt;
        player->camera.target.y -= speed * dt;
    }

    Vector2 mouseDelta = GetMouseDelta();
    player->yaw += mouseDelta.x * 0.15f;
    player->pitch -= mouseDelta.y * 0.15f;

    if (player->pitch > 89.0f) player->pitch = 89.0f;
    if (player->pitch < -89.0f) player->pitch = -89.0f;

    Vector3 direction = {
        cosf(DEG2RAD * player->pitch) * cosf(DEG2RAD * player->yaw),
        sinf(DEG2RAD * player->pitch),
        cosf(DEG2RAD * player->pitch) * sinf(DEG2RAD * player->yaw)
    };
    player->camera.target = Vector3Add(player->camera.position, direction);
}
