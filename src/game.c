#include "game.h"
#include "gui.h"
#include "block.h"
#include "world.h"
#include "items.h"
#include "recipes.h"
#include "deps/raymath.h"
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
    game->guiOpen = false;
    GuiScreen_Init(&game->gui, 0, 0, 0, 0, NULL);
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
    game->mainInv[35] = (ItemStack){ ITEM_BLOCK_FURNACE, 64 };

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
static void BuildInventoryScreen(GameState *game, GuiScreen *screen) {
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

    GuiScreen_Init(screen, panelX, panelY, panelW, panelH, "Crafting");
    Gui_AddSlotGrid(screen, craftX, craftY, 3, 3, slotSize, pad, game->craftInv, GUI_SLOT_CRAFT_INPUT, 0);
    int outX = craftX + 3 * (slotSize + pad) + 30;
    int outY = craftY + (3 * slotSize + 2 * pad) / 2 - slotSize / 2;
    Gui_AddSlot(screen, (Rectangle){ (float)outX, (float)outY, (float)slotSize, (float)slotSize }, NULL, GUI_SLOT_CRAFT_OUTPUT, 0, true);
    Gui_AppendInventory(screen, game->mainInv, 36, mainX, mainY, slotSize, pad);
}

void Game_Update(GameState *game) {
    if (IsKeyPressed(KEY_E)) {
        game->invOpen = !game->invOpen;
        if (game->invOpen) { EnableCursor(); } else { DisableCursor(); game->guiOpen = false; }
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
        GuiScreen tmp;
        GuiScreen *screen;
        if (game->guiOpen) {
            screen = &game->gui;
        } else {
            BuildInventoryScreen(game, &tmp);
            screen = &tmp;
        }

        int hovered = -1;
        GuiSlot *sl = Gui_HitTest(screen, m, &hovered);

        if (sl != NULL) {
            if (sl->bind == GUI_SLOT_CRAFT_OUTPUT) {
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
                if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && !sl->takeOnly) {
                    GuiSlot_Click(sl, &game->cursorStack);
                } else if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && sl->takeOnly) {
                    GuiSlot_Click(sl, &game->cursorStack);
                } else if (IsMouseButtonPressed(MOUSE_BUTTON_RIGHT) && !sl->takeOnly) {
                    ItemStack *slot = sl->stack;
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

        if (!game->guiOpen) GuiScreen_Free(&tmp);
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

        if (Block_Interact(&game->world, bx, by, bz, game)) {
            return;
        }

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

void Game_Draw3D(GameState *game) {
    ClearBackground((Color){0, 150, 200, 255});
    World_Draw(&game->world, game->player.camera);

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

    GuiScreen tmp;
    GuiScreen *screen;
    if (game->guiOpen) {
        screen = &game->gui;
    } else {
        BuildInventoryScreen(game, &tmp);
        screen = &tmp;
    }

    GuiScreen_Draw(screen, &game->cursorStack);

    if (screen->slotCount > 0 && !game->guiOpen) {
        for (int i = 0; i < screen->slotCount; i++) {
            if (screen->slots[i].bind == GUI_SLOT_CRAFT_OUTPUT) {
                int x = (int)screen->slots[i].rect.x, y = (int)screen->slots[i].rect.y;
                const Recipe *r = Recipes_Match(RECIPE_MACHINE_CRAFTING_TABLE, game->craftInv);
                if (r != NULL) {
                    DrawStackIcon(&r->result, (float)x + 4, (float)y + 4, (float)(slotSize - 8));
                    if (r->result.count > 1) DrawText(TextFormat("%d", r->result.count), x + slotSize - 18, y + slotSize - 16, 14, WHITE);
                }
                int outX = x, outY = y;
                DrawText(">", outX - 24, outY + slotSize / 2 - 10, 22, WHITE);
            }
        }
    }

    if (!game->guiOpen) GuiScreen_Free(&tmp);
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
    GuiScreen_Free(&game->gui);
    Game_Autosave(game);
    World_Unload(&game->world);
    CloseWindow();
}
