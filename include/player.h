#pragma once
#include "deps/raylib.h"

typedef struct {
  Camera3D camera;
  Vector3 velocity;
  float yaw;
  float pitch;
} Player;

void Player_Init(Player *game);
void Player_Update(Player *game);
void Player_Draw(Player *game);
void Player_Shutdown(Player *game);

