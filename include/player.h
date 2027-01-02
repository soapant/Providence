#pragma once
#include "deps/raylib.h"
#include "world.h"

typedef struct {
  Camera3D camera;
  Vector3 velocity;
  float yaw;
  float pitch;
  bool onGround;
  bool crouching;
  bool flying;
  float lastJumpPress;
  float eyeHeight;
} Player;

void Player_Init(Player *player, World *world);
void Player_SetPose(Player *player, Vector3 position, float yaw, float pitch);
void Player_Step(Player *player, World *world, Vector3 move, float speed,
                 bool wantJump, float dt);
void Player_Update(Player *player, World *world);
void Player_UpdateEx(Player *player, World *world, bool ignoreMouseDelta);
bool Player_BlockCollidesWithPlayer(Player *player, int bx, int by, int bz);
