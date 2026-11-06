#include "game.h"
#include "world.h"
#include "deps/raymath.h"

#define SAVE_PATH "world.save"

static float lastSaveTime = 0.0f;
static uint64_t lastSavedEdits = 0;

static void Game_Autosave(GameState *game) {
    World_Save(&game->world, game->player.camera.position,
               game->player.yaw, game->player.pitch, SAVE_PATH);
    lastSavedEdits = game->world.editCounter;
    lastSaveTime = GetTime();
}

void Game_Init(GameState *game) {
    InitWindow(WIDTH, HEIGHT, "VoxelGame");
    Block_InitRegistry();
    game->h = HEIGHT;
    game->w = WIDTH;
    World_Init(&game->world);

    Vector3 savedPos = { 0 };
    float yaw = 0.0f, pitch = 0.0f;
    bool hasSave = World_Load(&game->world, &savedPos, &yaw, &pitch, SAVE_PATH);

    Player_Init(&game->player, &game->world);
    if (hasSave) {
        Player_SetPose(&game->player, savedPos, yaw, pitch);
    }
    lastSavedEdits = game->world.editCounter;
    lastSaveTime = GetTime();
}
void Game_Update(GameState *game) {
    Player_Update(&game->player, &game->world);
    World_Update(&game->world, game->player.camera.position);

    if (game->world.editCounter != lastSavedEdits) {
        float now = GetTime();
        if (now - lastSaveTime > 2.0f) {
            Game_Autosave(game);
        }
    }

    Vector3 origin = game->player.camera.position;
    Vector3 target = game->player.camera.target;
    Vector3 dir = Vector3Normalize(Vector3Subtract(target, origin));

    game->hasTarget = World_Raycast(&game->world, origin, dir, &game->targetBlock, &game->targetNormal) != 0;
    if (!game->hasTarget) return;

    int bx = (int)game->targetBlock.x;
    int by = (int)game->targetBlock.y;
    int bz = (int)game->targetBlock.z;

    if (IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) {
        int px = bx + (int)game->targetNormal.x;
        int py = by + (int)game->targetNormal.y;
        int pz = bz + (int)game->targetNormal.z;

        if (World_GetBlock(&game->world, px, py, pz) == 0
            && !Player_BlockCollidesWithPlayer(&game->player, px, py, pz)) {
            World_SetBlock(&game->world, px, py, pz, BLOCK_STONE);
        }
    }

    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        World_SetBlock(&game->world, bx, by, bz, 0);
    }
}

void Game_DrawCursor(GameState *game) {
    float cx = game->w / 2.0f;
    float cy = game->h / 2.0f;

    float size = 10.0f;
    float thickness = 2.0f;

    DrawRectangle((int)(cx - size), (int)(cy - thickness / 2), (int)(size * 2), (int)thickness, WHITE);
    DrawRectangle((int)(cx - thickness / 2), (int)(cy - size), (int)thickness, (int)(size * 2), WHITE);
}

void Game_Draw3D(GameState *game) {
    ClearBackground((Color){0, 150, 200, 255});
    World_Draw(&game->world, game->player.camera);

    if (game->hasTarget) {
        Vector3 center = Vector3Add(game->targetBlock, (Vector3){0.5f, 0.5f, 0.5f});
        DrawCubeWires(center, 1.01f, 1.01f, 1.01f, WHITE);
    }
}

void Game_Draw2D(GameState *game) {
    int currentFPS = GetFPS();
    DrawText(TextFormat("FPS: %i", currentFPS), 10, 10, 20, GREEN);
    Game_DrawCursor(game);
}

void Game_Shutdown(GameState *game) {
    Game_Autosave(game);
    World_Unload(&game->world);
    CloseWindow();
}
