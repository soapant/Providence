#include "deps/raylib.h"
#include "deps/raymath.h"
#include "player.h"
#include "block.h"
#include "input.h"
#include "energy_tier.h"
#include <math.h>

#define EYE_HEIGHT 1.62f
#define CROUCH_EYE_HEIGHT 1.22f
#define PLAYER_HEIGHT 1.8f
#define CROUCH_HEIGHT 1.4f
#define PLAYER_HALF_WIDTH 0.3f
#define PLAYER_FOV 90.0f
#define GRAVITY 25.0f
#define JUMP_VELOCITY 8.0f
#define MAX_FALL_SPEED 50.0f
#define COLLISION_EPS 1e-4f

typedef struct {
  bool hit;
  float minX, minY, minZ, maxX, maxY, maxZ;
} CollisionBox;

static CollisionBox Player_CollideBox(World *world, float minX, float minY,
                                      float minZ, float maxX, float maxY,
                                      float maxZ) {
  CollisionBox out = {false, 1e30f, 1e30f, 1e30f, -1e30f, -1e30f, -1e30f};
  int x0 = (int)floorf(minX);
  int x1 = (int)floorf(maxX - COLLISION_EPS);
  int y0 = (int)floorf(minY);
  int y1 = (int)floorf(maxY - COLLISION_EPS);
  int z0 = (int)floorf(minZ);
  int z1 = (int)floorf(maxZ - COLLISION_EPS);

  for (int x = x0; x <= x1; x++) {
    for (int y = y0; y <= y1; y++) {
      for (int z = z0; z <= z1; z++) {
        BlockBox boxes[7];
        int boxCount = 0;
        if (y < WORLD_HEIGHT_BASE) {
          boxes[0].min = (Vector3){(float)x, (float)y, (float)z};
          boxes[0].max =
              (Vector3){(float)x + 1.0f, (float)y + 1.0f, (float)z + 1.0f};
          boxCount = 1;
        } else {
          boxCount = World_BlockCollisionBoxes(world, x, y, z, boxes, 7);
        }
        for (int bi = 0; bi < boxCount; bi++) {
          float bminX = boxes[bi].min.x, bminY = boxes[bi].min.y,
                bminZ = boxes[bi].min.z;
          float bmaxX = boxes[bi].max.x, bmaxY = boxes[bi].max.y,
                bmaxZ = boxes[bi].max.z;
          if (maxX <= bminX || minX >= bmaxX || maxY <= bminY ||
              minY >= bmaxY || maxZ <= bminZ || minZ >= bmaxZ)
            continue;
          out.hit = true;
          if (bminX < out.minX)
            out.minX = bminX;
          if (bminY < out.minY)
            out.minY = bminY;
          if (bminZ < out.minZ)
            out.minZ = bminZ;
          if (bmaxX > out.maxX)
            out.maxX = bmaxX;
          if (bmaxY > out.maxY)
            out.maxY = bmaxY;
          if (bmaxZ > out.maxZ)
            out.maxZ = bmaxZ;
        }
      }
    }
  }
  return out;
}

static bool Player_Collides(World *world, float minX, float minY, float minZ,
                            float maxX, float maxY, float maxZ) {
  return Player_CollideBox(world, minX, minY, minZ, maxX, maxY, maxZ).hit;
}

static float Player_TargetEyeHeight(const Player *player) {
  return player->crouching ? CROUCH_EYE_HEIGHT : EYE_HEIGHT;
}

static float Player_EyeHeight(const Player *player) {
  return player->eyeHeight > 0.0f ? player->eyeHeight
                                  : Player_TargetEyeHeight(player);
}

static float Player_HeightForEye(float eyeH) {
  float t = (eyeH - CROUCH_EYE_HEIGHT) / (EYE_HEIGHT - CROUCH_EYE_HEIGHT);
  if (t < 0.0f)
    t = 0.0f;
  if (t > 1.0f)
    t = 1.0f;
  return CROUCH_HEIGHT + (PLAYER_HEIGHT - CROUCH_HEIGHT) * t;
}

static float Player_Height(const Player *player) {
  return Player_HeightForEye(Player_EyeHeight(player));
}

bool Player_BlockCollidesWithPlayer(Player *player, int bx, int by, int bz) {
  float eyeH = Player_EyeHeight(player);
  float height = Player_Height(player);
  Vector3 eye = player->camera.position;
  Vector3 feet = (Vector3){eye.x, eye.y - eyeH, eye.z};
  float minX = feet.x - PLAYER_HALF_WIDTH;
  float maxX = feet.x + PLAYER_HALF_WIDTH;
  float minY = feet.y;
  float maxY = feet.y + height;
  float minZ = feet.z - PLAYER_HALF_WIDTH;
  float maxZ = feet.z + PLAYER_HALF_WIDTH;
  float cellMinX = (float)bx;
  float cellMaxX = cellMinX + 1.0f;
  float cellMinY = (float)by;
  float cellMaxY = cellMinY + 1.0f;
  float cellMinZ = (float)bz;
  float cellMaxZ = cellMinZ + 1.0f;
  return minX < cellMaxX && maxX > cellMinX && minY < cellMaxY &&
         maxY > cellMinY && minZ < cellMaxZ && maxZ > cellMinZ;
}

void Player_Init(Player *player, World *world) {
  const int SCAN_RADIUS = 24;
  int spawnX = 0, spawnZ = 0, spawnTop = 4;
  float bestDist2 = INFINITY;
  bool found = false;

  for (int x = -SCAN_RADIUS; x <= SCAN_RADIUS; x++) {
    for (int z = -SCAN_RADIUS; z <= SCAN_RADIUS; z++) {
      int top = -1000000;
      for (int y = WORLD_HEIGHT_BASE + WORLD_HEIGHT - 1; y >= WORLD_HEIGHT_BASE;
           y--) {
        if (World_GetBlock(world, x, y, z) != 0) {
          top = y;
          break;
        }
      }
      if (top == -1000000)
        continue;

      bool solid = true;
      for (int k = 1; k <= 8; k++) {
        if (World_GetBlock(world, x, top - k, z) == 0) {
          solid = false;
          break;
        }
      }
      if (!solid)
        continue;

      float dx = (float)x + 0.5f;
      float dz = (float)z + 0.5f;
      float dist2 = dx * dx + dz * dz;
      if (dist2 < bestDist2) {
        bestDist2 = dist2;
        spawnX = x;
        spawnZ = z;
        spawnTop = top;
        found = true;
      }
    }
  }

  if (!found) {
    spawnX = 0;
    spawnZ = 0;
    spawnTop = 4;
    for (int y = WORLD_HEIGHT_BASE + WORLD_HEIGHT - 1; y >= WORLD_HEIGHT_BASE;
         y--) {
      if (World_GetBlock(world, 0, y, 0) != 0) {
        spawnTop = y;
        break;
      }
    }
  }

  player->camera.position =
      (Vector3){(float)spawnX + 0.5f, (float)spawnTop + 1.0f + EYE_HEIGHT,
                (float)spawnZ + 0.5f};
  player->camera.up = (Vector3){0.0f, 1.0f, 0.0f};
  player->camera.fovy = PLAYER_FOV;
  player->camera.projection = CAMERA_PERSPECTIVE;
  player->velocity = (Vector3){0};
  player->yaw = -90.0f;
  player->pitch = 0.0f;
  player->onGround = true;
  player->crouching = false;
  player->flying = false;
  player->lastJumpPress = 0.0f;
  player->eyeHeight = EYE_HEIGHT;

  Vector3 direction = {
      cosf(DEG2RAD * player->pitch) * cosf(DEG2RAD * player->yaw),
      sinf(DEG2RAD * player->pitch),
      cosf(DEG2RAD * player->pitch) * sinf(DEG2RAD * player->yaw)};
  player->camera.target = Vector3Add(player->camera.position, direction);
}

void Player_SetPose(Player *player, Vector3 position, float yaw, float pitch) {
  player->camera.position = position;
  player->yaw = yaw;
  player->pitch = pitch;
  player->velocity = (Vector3){0};
  player->onGround = false;
  player->crouching = false;
  player->flying = false;
  player->lastJumpPress = 0.0f;
  player->eyeHeight = EYE_HEIGHT;

  Vector3 direction = {
      cosf(DEG2RAD * player->pitch) * cosf(DEG2RAD * player->yaw),
      sinf(DEG2RAD * player->pitch),
      cosf(DEG2RAD * player->pitch) * sinf(DEG2RAD * player->yaw)};
  player->camera.target = Vector3Add(player->camera.position, direction);
}

static void Player_StepOnce(Player *player, World *world, Vector3 move,
                            float speed, bool wantJump, float wantDescend,
                            float dt);

void Player_Step(Player *player, World *world, Vector3 move, float speed,
                 bool wantJump, float dt) {
  if (dt > 0.25f)
    dt = 0.25f;
  while (dt > 0.0f) {
    float step = dt < (1.0f / 60.0f) ? dt : (1.0f / 60.0f);
    Player_StepOnce(player, world, move, speed, wantJump, false, step);
    dt -= step;
  }
}

static void Player_StepOnce(Player *player, World *world, Vector3 move,
                            float speed, bool wantJump, float wantDescend,
                            float dt) {
  float eyeH = Player_EyeHeight(player);
  float height = Player_Height(player);
  Vector3 eye = player->camera.position;
  Vector3 feet = (Vector3){eye.x, eye.y - eyeH, eye.z};

  Vector3 vel = player->velocity;
  vel.x = move.x * speed;
  vel.z = move.z * speed;

  if (player->flying) {
    float vertical = 0.0f;
    if (wantJump)
      vertical += speed;
    if (wantDescend)
      vertical -= speed;
    vel.y = vertical;
  } else {
    vel.y -= GRAVITY * dt;
    if (vel.y < -MAX_FALL_SPEED)
      vel.y = -MAX_FALL_SPEED;

    if (wantJump && player->onGround) {
      vel.y = JUMP_VELOCITY;
    }
  }

  feet.y += vel.y * dt;
  bool onGround = false;
  {
    CollisionBox cb = Player_CollideBox(
        world, feet.x - PLAYER_HALF_WIDTH, feet.y, feet.z - PLAYER_HALF_WIDTH,
        feet.x + PLAYER_HALF_WIDTH, feet.y + height,
        feet.z + PLAYER_HALF_WIDTH);
    if (cb.hit) {
      if (vel.y <= 0.0f) {
        feet.y = cb.maxY + COLLISION_EPS;
        onGround = true;
      } else {
        feet.y = cb.minY - height - COLLISION_EPS;
      }
      vel.y = 0.0f;
    }
  }

  float oldFeetY = feet.y;
  feet.x += vel.x * dt;
  {
    CollisionBox cb = Player_CollideBox(
        world, feet.x - PLAYER_HALF_WIDTH, feet.y, feet.z - PLAYER_HALF_WIDTH,
        feet.x + PLAYER_HALF_WIDTH, feet.y + height,
        feet.z + PLAYER_HALF_WIDTH);
    if (cb.hit) {
      bool stepped = false;
      if (!player->flying && onGround && vel.x != 0.0f) {
        float stepY = cb.maxY + COLLISION_EPS;
        float stepH = stepY - oldFeetY;
        float boxH = cb.maxY - cb.minY;
        bool canStep = stepH > 0.0f && stepH <= 0.6f;
        if (!canStep && stepH > 0.0f && boxH < 0.999f && stepH <= boxH + 0.01f)
          canStep = true;
        if (canStep && !Player_Collides(world, feet.x - PLAYER_HALF_WIDTH, stepY,
                                        feet.z - PLAYER_HALF_WIDTH,
                                        feet.x + PLAYER_HALF_WIDTH,
                                        stepY + height,
                                        feet.z + PLAYER_HALF_WIDTH)) {
          feet.y = stepY;
          onGround = true;
          stepped = true;
        }
      }
      if (!stepped) {
        if (vel.x >= 0.0f) {
          feet.x = cb.minX - PLAYER_HALF_WIDTH - COLLISION_EPS;
        } else {
          feet.x = cb.maxX + PLAYER_HALF_WIDTH + COLLISION_EPS;
        }
        vel.x = 0.0f;
      }
    }
  }

  feet.z += vel.z * dt;
  {
    CollisionBox cb = Player_CollideBox(
        world, feet.x - PLAYER_HALF_WIDTH, feet.y, feet.z - PLAYER_HALF_WIDTH,
        feet.x + PLAYER_HALF_WIDTH, feet.y + height,
        feet.z + PLAYER_HALF_WIDTH);
    if (cb.hit) {
      bool stepped = false;
      if (!player->flying && onGround && vel.z != 0.0f) {
        float stepY = cb.maxY + COLLISION_EPS;
        float stepH = stepY - feet.y;
        float boxH = cb.maxY - cb.minY;
        bool canStep = stepH > 0.0f && stepH <= 0.6f;
        if (!canStep && stepH > 0.0f && boxH < 0.999f && stepH <= boxH + 0.01f)
          canStep = true;
        if (canStep && !Player_Collides(world, feet.x - PLAYER_HALF_WIDTH, stepY,
                                        feet.z - PLAYER_HALF_WIDTH,
                                        feet.x + PLAYER_HALF_WIDTH,
                                        stepY + height,
                                        feet.z + PLAYER_HALF_WIDTH)) {
          feet.y = stepY;
          onGround = true;
          stepped = true;
        }
      }
      if (!stepped) {
        if (vel.z >= 0.0f) {
          feet.z = cb.minZ - PLAYER_HALF_WIDTH - COLLISION_EPS;
        } else {
          feet.z = cb.maxZ + PLAYER_HALF_WIDTH + COLLISION_EPS;
        }
        vel.z = 0.0f;
      }
    }
  }

  player->onGround = player->flying ? false : onGround;
  player->velocity = vel;
  player->camera.position = (Vector3){feet.x, feet.y + eyeH, feet.z};
}

void Player_Update(Player *player, World *world) {
  Player_UpdateEx(player, world, false);
}

void Player_UpdateEx(Player *player, World *world, bool ignoreMouseDelta) {
  float dt = GetFrameTime();

  Vector3 forward = {cosf(DEG2RAD * player->yaw), 0.0f,
                     sinf(DEG2RAD * player->yaw)};
  forward = Vector3Normalize(forward);
  Vector3 right = Vector3CrossProduct(forward, player->camera.up);

  Vector3 move = {0};
  if (Input_ActionDown(INPUT_MOVE_FORWARD))
    move = Vector3Add(move, forward);
  if (Input_ActionDown(INPUT_MOVE_BACK))
    move = Vector3Subtract(move, forward);
  if (Input_ActionDown(INPUT_MOVE_RIGHT))
    move = Vector3Add(move, right);
  if (Input_ActionDown(INPUT_MOVE_LEFT))
    move = Vector3Subtract(move, right);

  if (Vector3Length(move) > 0.0f) {
    move = Vector3Normalize(move);
  } else {
    move = (Vector3){0};
  }

  bool wantCrouch = Input_ActionDown(INPUT_SNEAK);
  if (wantCrouch) {
    player->crouching = true;
  } else if (player->crouching) {
    Vector3 eye = player->camera.position;
    Vector3 feet = (Vector3){eye.x, eye.y - Player_EyeHeight(player), eye.z};
    bool blocked =
        Player_Collides(world, feet.x - PLAYER_HALF_WIDTH, feet.y,
                        feet.z - PLAYER_HALF_WIDTH, feet.x + PLAYER_HALF_WIDTH,
                        feet.y + PLAYER_HEIGHT, feet.z + PLAYER_HALF_WIDTH);
    if (!blocked)
      player->crouching = false;
  }

  float targetEye = Player_TargetEyeHeight(player);
  float eyeSpeed = 8.0f * dt;
  if (player->eyeHeight < targetEye) {
    player->eyeHeight += eyeSpeed;
    if (player->eyeHeight > targetEye)
      player->eyeHeight = targetEye;
  } else if (player->eyeHeight > targetEye) {
    player->eyeHeight -= eyeSpeed;
    if (player->eyeHeight < targetEye)
      player->eyeHeight = targetEye;
  }

  float speed = 4.5f;
  if (player->crouching)
    speed = 2.2f;
  else if (Input_ActionDown(INPUT_SPRINT))
    speed = 8.0f;
  if (player->flying)
    speed = Input_ActionDown(INPUT_SPRINT) ? 23.0f : 15.0f;
  bool jumpPressed = Input_ActionPressed(INPUT_JUMP);
  bool wantJump = Input_ActionDown(INPUT_JUMP);
  bool wantDescend = Input_ActionDown(INPUT_SNEAK);
  if (jumpPressed) {
    double now = GetTime();
    bool canFly = World_GetTechTier(world) >= VOLT_LV;
    if (canFly && player->lastJumpPress > 0.0f &&
        (now - (double)player->lastJumpPress) <= 0.35) {
      player->flying = !player->flying;
      player->velocity.y = 0.0f;
      player->lastJumpPress = 0.0f;
    } else {
      player->lastJumpPress = (float)now;
    }
  }
  if (!World_TechUnlocked(world, VOLT_LV))
    player->flying = false;

  if (dt > 0.25f)
    dt = 0.25f;
  while (dt > 0.0f) {
    float step = dt < (1.0f / 60.0f) ? dt : (1.0f / 60.0f);
    Player_StepOnce(player, world, move, speed, wantJump, wantDescend, step);
    dt -= step;
  }

  Vector2 mouseDelta = GetMouseDelta();
  if (!ignoreMouseDelta) {
    player->yaw += mouseDelta.x * 0.15f;
    player->pitch -= mouseDelta.y * 0.15f;
  }

  if (player->pitch > 89.0f)
    player->pitch = 89.0f;
  if (player->pitch < -89.0f)
    player->pitch = -89.0f;

  Vector3 direction = {
      cosf(DEG2RAD * player->pitch) * cosf(DEG2RAD * player->yaw),
      sinf(DEG2RAD * player->pitch),
      cosf(DEG2RAD * player->pitch) * sinf(DEG2RAD * player->yaw)};
  player->camera.target = Vector3Add(player->camera.position, direction);
}
