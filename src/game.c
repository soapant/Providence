#include "game.h"
#include "world.h"
#include "deps/raymath.h"

#define SAVE_PATH "world.save"

static float lastSaveTime = 0.0f;
static uint64_t lastSavedEdits = 0;

static const BlockId HOTBAR[7] = {
    BLOCK_STONE, BLOCK_DIRT, BLOCK_GRASS,
    BLOCK_SAND, BLOCK_OAK_LOG, BLOCK_OAK_LEAVES, BLOCK_PLANKS_OAK
};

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
    game->hotbarSlot = 0;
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

    if (IsKeyPressed(KEY_ONE)) game->hotbarSlot = 0;
    if (IsKeyPressed(KEY_TWO)) game->hotbarSlot = 1;
    if (IsKeyPressed(KEY_THREE)) game->hotbarSlot = 2;
    if (IsKeyPressed(KEY_FOUR)) game->hotbarSlot = 3;
    if (IsKeyPressed(KEY_FIVE)) game->hotbarSlot = 4;
    if (IsKeyPressed(KEY_SIX)) game->hotbarSlot = 5;
    if (IsKeyPressed(KEY_SEVEN)) game->hotbarSlot = 6;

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
            World_SetBlock(&game->world, px, py, pz, HOTBAR[game->hotbarSlot]);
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

void Game_DrawHotbar(GameState *game) {
    const int slotSize = 64;
    const int padding = 8;
    const int count = sizeof(HOTBAR) / sizeof(HOTBAR[0]);

    int total = count * slotSize + (count - 1) * padding;
    int startX = (game->w - total) / 2;
    int y = game->h - slotSize - 24;

    Texture2D atlas = Block_GetAtlasTexture();

    for (int i = 0; i < count; i++) {
        int x = startX + i * (slotSize + padding);

        DrawRectangle(x, y, slotSize, slotSize, (Color){ 0, 0, 0, 120 });

        FaceUV fuv = Block_GetFaceUV(HOTBAR[i], 0);
        Rectangle src = {
            fuv.u0 * ATLAS_SIZE, fuv.v0 * ATLAS_SIZE,
            (fuv.u1 - fuv.u0) * ATLAS_SIZE, (fuv.v1 - fuv.v0) * ATLAS_SIZE
        };
        Rectangle dst = { (float)x + 4, (float)y + 4, slotSize - 8, slotSize - 8 };
        DrawTexturePro(atlas, src, dst, (Vector2){ 0, 0 }, 0.0f, WHITE);

        if (i == game->hotbarSlot) {
            DrawRectangleLines(x, y, slotSize, slotSize, WHITE);
        }
    }

    DrawText(Block_GetType(HOTBAR[game->hotbarSlot])->name, startX, y - 18, 16, WHITE);
}

void Game_Draw2D(GameState *game) {
    int currentFPS = GetFPS();
    DrawText(TextFormat("FPS: %i", currentFPS), 10, 10, 20, GREEN);
    Game_DrawCursor(game);
    Game_DrawHotbar(game);
}

void Game_Shutdown(GameState *game) {
    Game_Autosave(game);
    World_Unload(&game->world);
    CloseWindow();
}
