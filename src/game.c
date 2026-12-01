#include "game.h"
#include "world.h"
#include "items.h"
#include "recipes.h"
#include "deps/raymath.h"
#include "deps/rlgl.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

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
    SetExitKey(KEY_NULL);
    Block_InitRegistry();
    Item_InitRegistry();
    Recipes_Init();
    game->h = HEIGHT;
    game->w = WIDTH;
    game->hotbarSlot = 0;
    game->invOpen = false;
    memset(game->mainInv, 0, sizeof(game->mainInv));
    memset(game->craftInv, 0, sizeof(game->craftInv));
    memset(&game->cursorStack, 0, sizeof(game->cursorStack));
    memset(game->drops, 0, sizeof(game->drops));
    World_Init(&game->world);
    game->mainInv[27] = (ItemStack){ ITEM_BLOCK_STONE, 64 };
    game->mainInv[28] = (ItemStack){ ITEM_BLOCK_DIRT, 64 };
    game->mainInv[29] = (ItemStack){ ITEM_BLOCK_GRASS, 64 };
    game->mainInv[30] = (ItemStack){ ITEM_BLOCK_SAND, 64 };
    game->mainInv[31] = (ItemStack){ ITEM_BLOCK_OAK_LOG, 64 };
    game->mainInv[32] = (ItemStack){ ITEM_BLOCK_OAK_LEAVES, 64 };
    game->mainInv[33] = (ItemStack){ ITEM_BLOCK_PLANKS_OAK, 64 };
    game->mainInv[34] = (ItemStack){ ITEM_STICK, 64 };
    game->mainInv[35] = (ItemStack){ ITEM_BLOCK_WATER, 64 };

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
enum { SLOT_BIND_NONE = 0, SLOT_BIND_INVENTORY, SLOT_BIND_CRAFT_INPUT, SLOT_BIND_CRAFT_OUTPUT };

typedef struct {
    Rectangle rect;
    ItemStack *stack;
    int bind;
    int index;
} UISlot;

static int BuildInventorySlots(GameState *game, UISlot *out, int max) {
    const int slotSize = 64;
    const int pad = 4;
    int mainW = 9 * (slotSize + pad) + pad;
    int panelW = mainW + pad * 2;
    int panelH = 4 * (slotSize + pad) + 3 * (slotSize + pad) + pad * 2 + 60;
    int panelX = (game->w - panelW) / 2;
    int panelY = (game->h - panelH) / 2;
    int craftX = panelX + pad;
    int craftY = panelY + pad + 20;
    int mainX = panelX + pad;
    int mainY = craftY + 3 * (slotSize + pad) + 32;

    int n = 0;
    for (int i = 0; i < 9 && n < max; i++) {
        out[n].rect = (Rectangle){ (float)(craftX + (i % 3) * (slotSize + pad)), (float)(craftY + (i / 3) * (slotSize + pad)), (float)slotSize, (float)slotSize };
        out[n].stack = &game->craftInv[i];
        out[n].bind = SLOT_BIND_CRAFT_INPUT;
        out[n].index = i;
        n++;
    }
    int outX = craftX + 3 * (slotSize + pad) + 30;
    int outY = craftY + (3 * slotSize + 2 * pad) / 2 - slotSize / 2;
    if (n < max) {
        out[n].rect = (Rectangle){ (float)outX, (float)outY, (float)slotSize, (float)slotSize };
        out[n].stack = NULL;
        out[n].bind = SLOT_BIND_CRAFT_OUTPUT;
        out[n].index = 0;
        n++;
    }
    for (int i = 0; i < 36 && n < max; i++) {
        int r = i / 9;
        float y = (float)(mainY + r * (slotSize + pad) + (r >= 3 ? 14 : 0));
        out[n].rect = (Rectangle){ (float)(mainX + (i % 9) * (slotSize + pad)), y, (float)slotSize, (float)slotSize };
        out[n].stack = &game->mainInv[i];
        out[n].bind = SLOT_BIND_INVENTORY;
        out[n].index = i;
        n++;
    }
    return n;
}

void Game_Update(GameState *game) {
    if (IsKeyPressed(KEY_E)) {
        game->invOpen = !game->invOpen;
        if (game->invOpen) EnableCursor(); else DisableCursor();
    }

    if (!game->invOpen && IsKeyPressed(KEY_ESCAPE)) CloseWindow();
    if (!game->invOpen) Player_Update(&game->player, &game->world);
    World_Update(&game->world, game->player.camera.position);

    for (int i = 0; i < 256; i++) {
        if (!game->drops[i].active) continue;
        float dt = GetFrameTime();
        game->drops[i].vel.y -= 22.0f * dt;
        game->drops[i].pos = Vector3Add(game->drops[i].pos, Vector3Scale(game->drops[i].vel, dt));
        game->drops[i].rot += 150.0f * dt;
        int dbx = (int)floorf(game->drops[i].pos.x);
        int dby2 = (int)floorf(game->drops[i].pos.y);
        int dbz = (int)floorf(game->drops[i].pos.z);
        if (World_GetBlock(&game->world, dbx, dby2, dbz) != 0) {
            game->drops[i].pos.y = (float)dby2 + 1.0f + 0.15f;
        }
        int dby = (int)floorf(game->drops[i].pos.y - 0.15f);
        if (World_GetBlock(&game->world, dbx, dby, dbz) != 0) {
            game->drops[i].pos.y = (float)dby + 1.0f + 0.15f;
            game->drops[i].vel.y = 0.0f;
            game->drops[i].vel.x *= 0.85f;
            game->drops[i].vel.z *= 0.85f;
        }
        if (game->drops[i].pos.y < (float)(WORLD_HEIGHT_BASE + 1) + 0.15f) {
            game->drops[i].pos.y = (float)(WORLD_HEIGHT_BASE + 1) + 0.15f;
            game->drops[i].vel.y = 0.0f;
        }
        game->drops[i].pickupDelay -= dt;
        if (game->drops[i].pickupDelay > 0) continue;
        Vector3 d = Vector3Subtract(game->drops[i].pos, game->player.camera.position);
        float dist = Vector3Length(d);
        if (dist < 2.6f && fabsf(d.y) < 2.2f) {

            ItemId id = game->drops[i].id;
            int added = 0;

            for (int s2 = 27; s2 < 36 && !added; s2++) {
                if (game->mainInv[s2].id == id) {
                    int maxs = Item_Get(id)->maxStack;
                    if (game->mainInv[s2].count < maxs) { game->mainInv[s2].count++; added = 1; }
                }
            }
            if (!added) {
                for (int s2 = 27; s2 < 36 && !added; s2++) {
                    if (game->mainInv[s2].count == 0) { game->mainInv[s2].id = id; game->mainInv[s2].count = 1; added = 1; }
                }
            }
            if (!added) {
                for (int s2 = 0; s2 < 27 && !added; s2++) {
                    if (game->mainInv[s2].id == id) {
                        int maxs = Item_Get(id)->maxStack;
                        if (game->mainInv[s2].count < maxs) { game->mainInv[s2].count++; added = 1; }
                    }
                }
            }
            if (!added) {
                for (int s2 = 0; s2 < 27 && !added; s2++) {
                    if (game->mainInv[s2].count == 0) { game->mainInv[s2].id = id; game->mainInv[s2].count = 1; added = 1; }
                }
            }
            if (added) game->drops[i].active = false;
        }
    }

    if (IsKeyPressed(KEY_ONE)) game->hotbarSlot = 0;
    if (IsKeyPressed(KEY_TWO)) game->hotbarSlot = 1;
    if (IsKeyPressed(KEY_THREE)) game->hotbarSlot = 2;
    if (IsKeyPressed(KEY_FOUR)) game->hotbarSlot = 3;
    if (IsKeyPressed(KEY_FIVE)) game->hotbarSlot = 4;
    if (IsKeyPressed(KEY_SIX)) game->hotbarSlot = 5;
    if (IsKeyPressed(KEY_SEVEN)) game->hotbarSlot = 6;
    if (IsKeyPressed(KEY_EIGHT)) game->hotbarSlot = 7;
    if (IsKeyPressed(KEY_NINE)) game->hotbarSlot = 8;
    if (!game->invOpen) {
        int wheel = (int)GetMouseWheelMove();
        if (wheel != 0) {
            game->hotbarSlot -= wheel;
            if (game->hotbarSlot < 0) game->hotbarSlot = 8;
            if (game->hotbarSlot > 8) game->hotbarSlot = 0;
        }
    }

    if (!game->invOpen && IsKeyPressed(KEY_Q)) {
        ItemStack *sel = &game->mainInv[27 + game->hotbarSlot];
        if (sel->count > 0) {

            Vector3 fwd = Vector3Normalize(Vector3Subtract(game->player.camera.target, game->player.camera.position));
            Vector3 flat = (Vector3){ fwd.x, 0.0f, fwd.z };
            float flen = Vector3Length(flat);
            flat = flen > 0.001f ? Vector3Scale(flat, 1.0f / flen) : (Vector3){ 0.0f, 0.0f, 1.0f };
            Vector3 pos = Vector3Add(game->player.camera.position, (Vector3){ flat.x * 0.9f, -0.2f, flat.z * 0.9f });
            Vector3 vel = (Vector3){ flat.x * 2.5f, 3.0f, flat.z * 2.5f };
            for (int i = 0; i < 256; i++) {
                if (!game->drops[i].active) {
                    game->drops[i].pos = pos;
                    game->drops[i].vel = vel;
                    game->drops[i].id = sel->id;
                    game->drops[i].count = 1;
                    game->drops[i].rot = 0;
                    game->drops[i].pickupDelay = 1.5f;
                    game->drops[i].active = true;
                    break;
                }
            }
            sel->count--;
            if (sel->count == 0) sel->id = 0;
        }
    }

    if (game->invOpen) {
        Vector2 m = GetMousePosition();
        UISlot slots[64];
        int nslots = BuildInventorySlots(game, slots, 64);

        int hovered = -1;
        for (int i = 0; i < nslots; i++) {
            if (CheckCollisionPointRec(m, slots[i].rect)) { hovered = i; break; }
        }

        if (hovered >= 0) {
            UISlot *sl = &slots[hovered];
            if (sl->bind == SLOT_BIND_CRAFT_OUTPUT) {
                const Recipe *r = Recipes_Match(RECIPE_MACHINE_CRAFTING_TABLE, game->craftInv);
                if (r != NULL && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                    ItemStack res = r->result;
                    bool canTake = (game->cursorStack.count == 0) ||
                        (game->cursorStack.id == res.id && game->cursorStack.count + res.count <= Item_Get(res.id)->maxStack);
                    if (canTake) {
                        for (int c = 0; c < 9; c++) {
                            if (game->craftInv[c].count > 0) {
                                game->craftInv[c].count--;
                                if (game->craftInv[c].count == 0) game->craftInv[c].id = 0;
                            }
                        }
                        if (game->cursorStack.id == 0) game->cursorStack.id = res.id;
                        game->cursorStack.count += res.count;
                    }
                }
            } else if (sl->stack != NULL) {
                ItemStack *slot = sl->stack;
                if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                    if (game->cursorStack.count == 0) {
                        game->cursorStack = *slot;
                        slot->id = 0; slot->count = 0;
                    } else if (slot->count == 0) {
                        *slot = game->cursorStack;
                        game->cursorStack.id = 0; game->cursorStack.count = 0;
                    } else if (slot->id == game->cursorStack.id) {
                        int maxs = Item_Get(slot->id)->maxStack;
                        int space = maxs - slot->count;
                        int move = game->cursorStack.count < space ? game->cursorStack.count : space;
                        slot->count += move;
                        game->cursorStack.count -= move;
                        if (game->cursorStack.count == 0) { game->cursorStack.id = 0; }
                    } else {
                        ItemStack tmp = *slot;
                        *slot = game->cursorStack;
                        game->cursorStack = tmp;
                    }
                } else if (IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) {
                    if (game->cursorStack.count == 0 && slot->count > 0) {
                        uint8_t half = (slot->count + 1) / 2;
                        game->cursorStack.id = slot->id;
                        game->cursorStack.count = half;
                        slot->count -= half;
                        if (slot->count == 0) slot->id = 0;
                    } else if (game->cursorStack.count > 0 && (slot->count == 0 || slot->id == game->cursorStack.id)) {
                        if (slot->count == 0) { slot->id = game->cursorStack.id; slot->count = 0; }
                        int maxs = Item_Get(game->cursorStack.id)->maxStack;
                        if (slot->count < maxs) {
                            slot->count++;
                            game->cursorStack.count--;
                            if (game->cursorStack.count == 0) game->cursorStack.id = 0;
                        }
                    }
                }
            }
        }

        if (IsKeyPressed(KEY_ESCAPE)) { game->invOpen = false; DisableCursor(); }
    }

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

    if (!game->invOpen && IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) {
        int px = bx + (int)game->targetNormal.x;
        int py = by + (int)game->targetNormal.y;
        int pz = bz + (int)game->targetNormal.z;

        ItemStack *sel = &game->mainInv[27 + game->hotbarSlot];
        Item *it = Item_Get(sel->id);
        if (sel->count > 0 && it->type == ITEM_TYPE_BLOCK && it->blockId != 0
            && World_GetBlock(&game->world, px, py, pz) == 0
            && !Player_BlockCollidesWithPlayer(&game->player, px, py, pz)) {
            World_SetBlock(&game->world, px, py, pz, it->blockId);
            sel->count--;
            if (sel->count == 0) sel->id = 0;
        }
    }

    if (!game->invOpen && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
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

static Model Drop_GetCubeModel(BlockId bid) {
    static Model models[1024];
    static bool loaded[1024] = { 0 };
    if (loaded[bid]) return models[bid];

    const float h = 0.15f;
    FaceUV fuv = Block_GetFaceUV(bid, 0);
    float u0 = fuv.u0, v0 = fuv.v0, u1 = fuv.u1, v1 = fuv.v1;

    static const Vector3 corners[8] = {
        {-h,-h,-h}, { h,-h,-h}, { h, h,-h}, {-h, h,-h},
        {-h,-h, h}, { h,-h, h}, { h, h, h}, {-h, h, h},
    };
    static const int faces[6][4] = {
        {4,5,6,7},
        {1,0,3,2},
        {0,1,5,4},
        {3,7,6,2},
        {4,7,3,0},
        {5,1,2,6},
    };
    static const Vector3 normals[6] = {
        {0,0, 1}, {0,0,-1}, {0,-1,0}, {0, 1,0}, {-1,0,0}, { 1,0,0},
    };

    Mesh mesh = { 0 };
    mesh.vertexCount = 24;
    mesh.triangleCount = 12;
    mesh.vertices = malloc(24 * 3 * sizeof(float));
    mesh.normals = malloc(24 * 3 * sizeof(float));
    mesh.texcoords = malloc(24 * 2 * sizeof(float));
    mesh.indices = malloc(12 * 3 * sizeof(unsigned short));

    float uvs[4][2] = { {u0,v1}, {u1,v1}, {u1,v0}, {u0,v0} };
    int vi = 0, ti = 0;
    for (int f = 0; f < 6; f++) {
        for (int c = 0; c < 4; c++) {
            Vector3 p = corners[faces[f][c]];
            mesh.vertices[vi * 3 + 0] = p.x;
            mesh.vertices[vi * 3 + 1] = p.y;
            mesh.vertices[vi * 3 + 2] = p.z;
            mesh.normals[vi * 3 + 0] = normals[f].x;
            mesh.normals[vi * 3 + 1] = normals[f].y;
            mesh.normals[vi * 3 + 2] = normals[f].z;
            mesh.texcoords[vi * 2 + 0] = uvs[c][0];
            mesh.texcoords[vi * 2 + 1] = uvs[c][1];
            vi++;
        }
        mesh.indices[ti++] = (unsigned short)(f * 4 + 0);
        mesh.indices[ti++] = (unsigned short)(f * 4 + 1);
        mesh.indices[ti++] = (unsigned short)(f * 4 + 2);
        mesh.indices[ti++] = (unsigned short)(f * 4 + 0);
        mesh.indices[ti++] = (unsigned short)(f * 4 + 2);
        mesh.indices[ti++] = (unsigned short)(f * 4 + 3);
    }

    UploadMesh(&mesh, false);
    Model model = LoadModelFromMesh(mesh);
    model.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = Block_GetAtlasTexture();
    models[bid] = model;
    loaded[bid] = true;
    return model;
}

void Game_Draw3D(GameState *game) {
    ClearBackground((Color){0, 150, 200, 255});
    Vector3 eye = game->player.camera.position;
    Vector3 feet = (Vector3){ eye.x, eye.y - 1.62f, eye.z };
    bool inWater = (World_GetBlock(&game->world, (int)floorf(eye.x), (int)floorf(eye.y), (int)floorf(eye.z)) == BLOCK_WATER)
                || (World_GetBlock(&game->world, (int)floorf(feet.x), (int)floorf(feet.y), (int)floorf(feet.z)) == BLOCK_WATER);
    if (inWater) rlDisableColorBlend();
    World_Draw(&game->world, game->player.camera);
    if (inWater) rlEnableColorBlend();

    if (game->hasTarget) {
        Vector3 center = Vector3Add(game->targetBlock, (Vector3){0.5f, 0.5f, 0.5f});
        DrawCubeWires(center, 1.01f, 1.01f, 1.01f, WHITE);
    }

    for (int i = 0; i < 256; i++) {
        if (!game->drops[i].active) continue;
        Item *it = Item_Get(game->drops[i].id);
        if (it->blockId != 0) {
            DrawModelEx(Drop_GetCubeModel(it->blockId), game->drops[i].pos, (Vector3){1,0,0}, game->drops[i].rot, (Vector3){1,1,1}, WHITE);
        } else {
            ItemUV iuv = Item_GetIconUV(game->drops[i].id);
            Rectangle src = { iuv.u0 * ITEM_ATLAS_SIZE, iuv.v0 * ITEM_ATLAS_SIZE, (iuv.u1 - iuv.u0) * ITEM_ATLAS_SIZE, (iuv.v1 - iuv.v0) * ITEM_ATLAS_SIZE };
            DrawBillboardPro(game->player.camera, Item_GetAtlasTexture(), src, game->drops[i].pos, (Vector3){0,1,0}, (Vector2){0.5f,0.5f}, (Vector2){0.5f,0.5f}, 0, WHITE);
        }
    }
}

static RenderTexture2D ItemPreview(BlockId bid) {
    static RenderTexture2D cache[1024];
    static bool loaded[1024] = { 0 };
    if (loaded[bid]) return cache[bid];
    RenderTexture2D rt = LoadRenderTexture(64, 64);
    BeginTextureMode(rt);
    ClearBackground((Color){ 0, 0, 0, 0 });
    Camera3D cam = { 0 };
    cam.position = (Vector3){ 0.58f, 0.62f, 0.58f };
    cam.target = (Vector3){ 0, 0, 0 };
    cam.up = (Vector3){ 0, 1, 0 };
    cam.fovy = 35.0f;
    cam.projection = CAMERA_PERSPECTIVE;
    BeginMode3D(cam);
    DrawModelEx(Drop_GetCubeModel(bid), (Vector3){0,0,0}, (Vector3){0,1,0}, 45.0f, (Vector3){1,1,1}, WHITE);
    EndMode3D();
    EndTextureMode();
    cache[bid] = rt;
    loaded[bid] = true;
    return rt;
}

static void DrawStackIcon(const ItemStack *st, float x, float y, float size) {
    Item *it = Item_Get(st->id);
    Rectangle dst = { x, y, size, size };
    if (it->blockId != 0) {
        RenderTexture2D rt = ItemPreview(it->blockId);
        Rectangle src = { 0, 0, (float)rt.texture.width, -(float)rt.texture.height };
        DrawTexturePro(rt.texture, src, dst, (Vector2){0,0}, 0, WHITE);
    } else {
        ItemUV iuv = Item_GetIconUV(st->id);
        Rectangle src = { iuv.u0 * ITEM_ATLAS_SIZE, iuv.v0 * ITEM_ATLAS_SIZE, (iuv.u1 - iuv.u0) * ITEM_ATLAS_SIZE, (iuv.v1 - iuv.v0) * ITEM_ATLAS_SIZE };
        DrawTexturePro(Item_GetAtlasTexture(), src, dst, (Vector2){0,0}, 0, WHITE);
    }
}

void Game_DrawHotbar(GameState *game) {
    const int slotSize = 64;
    const int padding = 8;
    const int count = 9;

    int total = count * slotSize + (count - 1) * padding;
    int startX = (game->w - total) / 2;
    int y = game->h - slotSize - 24;

    for (int i = 0; i < count; i++) {
        int x = startX + i * (slotSize + padding);

        DrawRectangle(x, y, slotSize, slotSize, (Color){ 0, 0, 0, 120 });

        ItemStack *st = &game->mainInv[27 + i];
        if (st->count > 0) {
            DrawStackIcon(st, (float)x + 4, (float)y + 4, (float)(slotSize - 8));
            DrawText(TextFormat("%d", st->count), x + slotSize - 18, y + slotSize - 16, 14, WHITE);
        }

        if (i == game->hotbarSlot) {
            DrawRectangleLines(x, y, slotSize, slotSize, WHITE);
        }
    }

    ItemStack *sel = &game->mainInv[27 + game->hotbarSlot];
    if (sel->count > 0) DrawText(Item_Get(sel->id)->name, startX, y - 18, 16, WHITE);
}

void Game_DrawInventory(GameState *game) {
    DrawRectangle(0, 0, game->w, game->h, (Color){0, 0, 0, 150});
    const int slotSize = 64;
    const int pad = 4;
    int mainW = 9 * (slotSize + pad) + pad;
    int panelW = mainW + pad * 2;
    int panelH = 4 * (slotSize + pad) + 3 * (slotSize + pad) + pad * 2 + 60;
    int panelX = (game->w - panelW) / 2;
    int panelY = (game->h - panelH) / 2;
    int craftX = panelX + pad;
    int craftY = panelY + pad + 20;
    int outX = craftX + 3 * (slotSize + pad) + 30;
    int outY = craftY + (3 * slotSize + 2 * pad) / 2 - slotSize / 2;

    UISlot slots[64];
    int nslots = BuildInventorySlots(game, slots, 64);

    DrawText("Crafting", craftX, craftY - 18, 16, WHITE);
    DrawText(">", outX - 24, outY + slotSize / 2 - 10, 22, WHITE);

    for (int i = 0; i < nslots; i++) {
        UISlot *sl = &slots[i];
        int x = (int)sl->rect.x;
        int y = (int)sl->rect.y;
        Color bg = sl->bind == SLOT_BIND_CRAFT_OUTPUT ? (Color){60, 70, 60, 220} : (Color){40, 40, 40, 200};
        DrawRectangle(x, y, slotSize, slotSize, bg);
        DrawRectangleLines(x, y, slotSize, slotSize, LIGHTGRAY);

        if (sl->bind == SLOT_BIND_CRAFT_OUTPUT) {
            const Recipe *r = Recipes_Match(RECIPE_MACHINE_CRAFTING_TABLE, game->craftInv);
            if (r != NULL) {
                DrawStackIcon(&r->result, (float)x + 4, (float)y + 4, (float)(slotSize - 8));
                if (r->result.count > 1) DrawText(TextFormat("%d", r->result.count), x + slotSize - 18, y + slotSize - 16, 14, WHITE);
            }
        } else if (sl->stack != NULL && sl->stack->count > 0) {
            DrawStackIcon(sl->stack, (float)x + 4, (float)y + 4, (float)(slotSize - 8));
            if (sl->stack->count > 1) DrawText(TextFormat("%d", sl->stack->count), x + slotSize - 18, y + slotSize - 16, 14, WHITE);
        }
    }

    if (game->cursorStack.count > 0) {
        Vector2 m = GetMousePosition();
        DrawStackIcon(&game->cursorStack, m.x + 8, m.y + 8, (float)(slotSize - 8));
        if (game->cursorStack.count > 1) DrawText(TextFormat("%d", game->cursorStack.count), (int)m.x + slotSize - 10, (int)m.y + slotSize, 14, WHITE);
    }

    DrawText("E or ESC to close", 24, game->h - 30, 16, WHITE);
}

void Game_Draw2D(GameState *game) {
    int currentFPS = GetFPS();
    DrawText(TextFormat("FPS: %i", currentFPS), 10, 10, 20, GREEN);
    Game_DrawCursor(game);
    Game_DrawHotbar(game);
    if (game->invOpen) Game_DrawInventory(game);
}

void Game_Shutdown(GameState *game) {
    Game_Autosave(game);
    World_Unload(&game->world);
    CloseWindow();
}
