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
#include <ctype.h>
#include <limits.h>

#define SAVE_PATH "world.save"

static float lastSaveTime = 0.0f;
static uint64_t lastSavedEdits = 0;

static Shader fogShader;
static int fogLocViewPos;
static int fogLocFogStart;
static int fogLocFogEnd;

static void Game_Autosave(GameState *game) {
    World_Save(&game->world, game->player.camera.position,
               game->player.yaw, game->player.pitch, SAVE_PATH,
               game->mainInv, 36, game->craftInv, 9, &game->cursorStack, game->hotbarSlot);
    lastSavedEdits = game->world.editCounter;
    lastSaveTime = GetTime();
}

static void GameSpawnDrop(World *world, Vector3 pos, ItemId id, int count, void *ctx) {
    (void)world;
    GameState *game = (GameState *)ctx;
    if (id == ITEM_NONE || count <= 0) return;
    Vector3 vel = (Vector3){ 0.0f, 3.0f, 0.0f };
    for (int i = 0; i < 256; i++) {
        if (!game->drops[i].active) {
            game->drops[i].pos = pos; game->drops[i].vel = vel;
            game->drops[i].id = id; game->drops[i].count = (uint8_t)(count > 255 ? 255 : count);
            game->drops[i].rot = 0.0f; game->drops[i].pickupDelay = 0.5f; game->drops[i].active = true;
            return;
        }
    }
}

void Game_Init(GameState *game) {
    InitWindow(WIDTH, HEIGHT, "VoxelGame");
    SetExitKey(KEY_NULL);
    fogShader = LoadShader("assets/shaders/fog.vs", "assets/shaders/fog.fs");
    fogLocViewPos = GetShaderLocation(fogShader, "viewPos");
    fogLocFogStart = GetShaderLocation(fogShader, "fogStart");
    fogLocFogEnd = GetShaderLocation(fogShader, "fogEnd");
    Vector4 fogColor = { 0.78f, 0.78f, 0.78f, 1.0f };
    SetShaderValue(fogShader, GetShaderLocation(fogShader, "fogColor"), &fogColor, SHADER_UNIFORM_VEC4);
    Block_InitRegistry();
    Item_InitRegistry();
    Recipes_Init();
    game->h = HEIGHT;
    game->w = WIDTH;
    game->hotbarSlot = 0;
    game->invOpen = false;
    game->guiOpen = false;
    game->quit = false;
    GuiScreen_Init(&game->gui, 0, 0, 0, 0, NULL);
    memset(game->mainInv, 0, sizeof(game->mainInv));
    memset(game->craftInv, 0, sizeof(game->craftInv));
    memset(&game->cursorStack, 0, sizeof(game->cursorStack));
    memset(game->drops, 0, sizeof(game->drops));
    game->dragBtn = 0; game->dragCount = 0; memset(game->dragStacks, 0, sizeof(game->dragStacks)); game->dragOrigin = NULL;
    game->placeCooldown = 0.0f;
    Ui_InitFont();
    World_Init(&game->world);
    game->world.dropFn = GameSpawnDrop;
    game->world.dropCtx = game;

    Vector3 savedPos = { 0 };
    float yaw = 0.0f, pitch = 0.0f;
    bool hasSave = World_Load(&game->world, &savedPos, &yaw, &pitch, SAVE_PATH,
                              game->mainInv, 36, game->craftInv, 9, &game->cursorStack, &game->hotbarSlot);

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
    int panelX = (game->w - panelW) / 2;
    int panelY = (game->h - panelW) / 2;
    int panelH = 4 * (slotSize + pad) + 3 * (slotSize + pad) + pad * 2 + 60;
    int craftGroupW = 3 * (slotSize + pad) + slotSize;
    int craftX = panelX + (panelW - craftGroupW) / 2 + 30;
    int craftY = panelY + pad + 20;
    int mainX = panelX + pad;
    int mainY = craftY + 3 * (slotSize + pad) + 32;

    GuiScreen_Init(screen, panelX, panelY, panelW, panelH, "Crafting");
    screen->showItemList = true;
    Gui_AddSlotGrid(screen, craftX, craftY, 3, 3, slotSize, pad, game->craftInv, GUI_SLOT_FLAG_NONE, 0);
    int outX = craftX + 3 * (slotSize + pad) + 30;
    int outY = craftY + (3 * slotSize + 2 * pad) / 2 - slotSize / 2;
    Gui_AddSlotEx(screen, (Rectangle){ (float)outX, (float)outY, (float)slotSize, (float)slotSize }, NULL, GUI_SLOT_FLAG_TAKE_ONLY | GUI_SLOT_FLAG_OUTPUT | GUI_SLOT_FLAG_GHOST | GUI_SLOT_FLAG_NO_QUICK, 0, NULL);
    Gui_AppendInventory(screen, game->mainInv, 36, mainX, mainY, slotSize, pad);
}

static void BuildItemListScreen(GameState *game, GuiScreen *screen) {
    const int slotSize = 64;
    const int pad = 4;
    int width = ITEM_LIST_COLS * (slotSize + pad) + pad;
    int x = game->w - width;
    int y = 0;
    int gridY = pad;
    int height = gridY + ITEM_LIST_ROWS * (slotSize + pad) + pad + 42 + pad + 16;

    GuiScreen_Init(screen, x, y, width, height, "Items");
    strncpy(screen->search, game->guiSearch, sizeof(screen->search) - 1);
    screen->search[sizeof(screen->search) - 1] = 0;
    screen->searchActive = game->guiSearchActive;
    screen->showSearch = true;
    screen->searchRect = (Rectangle){ (float)(x + pad), (float)(y + gridY + ITEM_LIST_ROWS * (slotSize + pad) + pad), (float)(width - 2 * pad), 42.0f };

    char needle[64]; int slen = 0;
    for (const char *p = screen->search; *p && slen < (int)sizeof(needle)-1; p++) needle[slen++] = (char)tolower((unsigned char)*p);
    needle[slen] = 0;
    screen->itemListCount = 0;
    int n = Item_Count();
    for (int i = 1; i < n; i++) {
        Item *it = Item_Get((ItemId)i);
        if (it->type == ITEM_TYPE_NONE || it->name == NULL || it->name[0] == 0) continue;
        if (needle[0]) {
            char hay[64]; int hl=0; for (const char *p=it->name; *p && hl < (int)sizeof(hay)-1; p++) hay[hl++] = (char)tolower((unsigned char)*p); hay[hl]=0;
            if (strstr(hay, needle) == NULL) continue;
        }
        if (screen->itemListCount >= ITEM_LIST_MAX) break;
        screen->itemList[screen->itemListCount++] = (ItemStack){ (ItemId)i, 1 };
    }
    int maxScroll = screen->itemListCount > ITEM_LIST_COLS * ITEM_LIST_ROWS ? (screen->itemListCount - ITEM_LIST_COLS*ITEM_LIST_ROWS + ITEM_LIST_COLS - 1) / ITEM_LIST_COLS : 0;
    if (screen->itemListScroll < 0) screen->itemListScroll = 0;
    if (screen->itemListScroll > maxScroll) screen->itemListScroll = maxScroll;
    int start = screen->itemListScroll * ITEM_LIST_COLS;
    int visible = ITEM_LIST_COLS * ITEM_LIST_ROWS;
    for (int v = 0; v < visible; v++) {
        int idx = start + v;
        int r = v / ITEM_LIST_COLS, c = v % ITEM_LIST_COLS;
        ItemStack *st = (idx < screen->itemListCount) ? &screen->itemList[idx] : NULL;
        Gui_AddSlot(screen, (Rectangle){ (float)(x + pad + c*(slotSize+pad)), (float)(y + gridY + r*(slotSize+pad)), (float)slotSize, (float)slotSize }, st, GUI_SLOT_FLAG_ITEM_LIST | GUI_SLOT_FLAG_NO_QUICK, idx);
    }
}

static int ItemMaxStack(ItemId id) { return Item_Get(id)->maxStack; }

static bool CanAddToInventory(const ItemStack *inv, int n, ItemId id, int count) {
    int room = 0, maxs = ItemMaxStack(id);
    for (int i = 0; i < n; i++) {
        if (inv[i].count == 0) room += maxs;
        else if (inv[i].id == id && inv[i].count < maxs) room += maxs - inv[i].count;
        if (room >= count) return true;
    }
    return room >= count;
}

static bool AddToInventory(ItemStack *inv, int n, ItemId id, int count) {
    int maxs = ItemMaxStack(id);
    for (int i = 0; i < n; i++) {
        if (inv[i].id == id && inv[i].count < maxs) {
            int move = maxs - inv[i].count < count ? maxs - inv[i].count : count;
            inv[i].count = (uint8_t)(inv[i].count + move); count -= move;
            if (count == 0) return true;
        }
    }
    for (int i = 0; i < n && count > 0; i++) {
        if (inv[i].count == 0) {
            int place = maxs < count ? maxs : count;
            inv[i].id = id; inv[i].count = (uint8_t)place; count -= place;
        }
    }
    return count == 0;
}

static void MoveRaw(ItemStack *src, ItemStack *dst, int n) {
    if (src == NULL || src->count == 0) return;
    int maxs = ItemMaxStack(src->id);
    for (int i = 0; i < n; i++) {
        if (&dst[i] == src || dst[i].count == 0 || dst[i].id != src->id || dst[i].count >= maxs) continue;
        int move = maxs - dst[i].count < src->count ? maxs - dst[i].count : src->count;
        dst[i].count = (uint8_t)(dst[i].count + move); src->count = (uint8_t)(src->count - move);
        if (src->count == 0) { src->id = 0; return; }
    }
    for (int i = 0; i < n; i++) {
        if (&dst[i] == src || dst[i].count != 0) continue;
        dst[i].id = src->id; dst[i].count = src->count; src->id = 0; src->count = 0; return;
    }
}

static void QuickMove(GameState *game, GuiSlot *sl, GuiScreen *screen) {
    ItemStack *ss = sl->stack;
    if (ss == NULL || ss->count == 0) return;

    if (sl->index >= 0 && sl->index < 36 && sl->stack == &game->mainInv[sl->index]) {
        if (game->guiOpen) {
            Gui_MoveStackInto(ss, screen->slots, screen->slotCount, sl);
            if (ss->count == 0) return;
        }
        if (sl->index >= 27) MoveRaw(ss, game->mainInv, 27);
        else MoveRaw(ss, game->mainInv + 27, 9);
        return;
    }

    Gui_MoveStackInto(ss, screen->slots, screen->slotCount, sl);
}

void Game_Update(GameState *game) {
    if (IsKeyPressed(KEY_E) && !(game->invOpen && game->guiSearchActive)) {
        game->invOpen = !game->invOpen;
        if (game->invOpen) { EnableCursor(); } else { DisableCursor(); game->guiOpen = false; game->guiSearchActive = false; }
    }

    if (!game->invOpen && IsKeyPressed(KEY_ESCAPE)) game->quit = true;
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

        GuiScreen right;
        bool hasRight = screen->showItemList;
        if (hasRight) BuildItemListScreen(game, &right);

        int hovered = -1;
        GuiScreen *slScreen = screen;
        GuiSlot *sl = Gui_HitTest(screen, m, &hovered);
        if (sl == NULL && hasRight) { sl = Gui_HitTest(&right, m, &hovered); slScreen = &right; }

        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            game->guiSearchActive = hasRight && CheckCollisionPointRec(m, right.searchRect);
        }

        bool shift = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
        bool leftHeld = IsMouseButtonDown(MOUSE_BUTTON_LEFT);
        bool rightHeld = IsMouseButtonDown(MOUSE_BUTTON_RIGHT);
        bool leftPressed = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
        bool rightPressed = IsMouseButtonPressed(MOUSE_BUTTON_RIGHT);

        if (game->dragBtn == 2 && !rightHeld) { game->dragBtn = 0; game->dragCount = 0; game->dragOrigin = NULL; }
        if (game->dragBtn == 3 && !leftHeld) { game->dragBtn = 0; game->dragCount = 0; game->dragOrigin = NULL; }

        // update crafting preview
        if (!game->guiOpen) {
            for (int i = 0; i < screen->slotCount; i++) {
                GuiSlot *cs = &screen->slots[i];
                if ((cs->flags & GUI_SLOT_FLAG_GHOST) && (cs->flags & GUI_SLOT_FLAG_OUTPUT)) {
                    const Recipe *r = Recipes_Match(RECIPE_MACHINE_CRAFTING_TABLE, game->craftInv, 9);
                    const ItemStack *res = Recipe_Output(r);
                    cs->ghost = (r != NULL && res != NULL) ? *res : (ItemStack){0,0};
                    cs->stack = (cs->ghost.count > 0) ? &cs->ghost : NULL;
                }
            }
        }

        if (sl != NULL) {
            bool isCraftOut = (!game->guiOpen) && (sl->flags & GUI_SLOT_FLAG_GHOST) && (sl->flags & GUI_SLOT_FLAG_OUTPUT);
            if (isCraftOut) {
                const Recipe *r = Recipes_Match(RECIPE_MACHINE_CRAFTING_TABLE, game->craftInv, 9);
                if (r != NULL && leftPressed) {
                    const ItemStack *res = Recipe_Output(r);
                    if (shift) {
                        while ((r = Recipes_Match(RECIPE_MACHINE_CRAFTING_TABLE, game->craftInv, 9)) != NULL) {
                            res = Recipe_Output(r);
                            if (!CanAddToInventory(game->mainInv, 36, res->id, res->count)) break;
                            Recipes_Consume(r, game->craftInv, 9);
                            AddToInventory(game->mainInv, 36, res->id, res->count);
                        }
                    } else {
                        bool canTake = (game->cursorStack.count == 0) ||
                            (game->cursorStack.id == res->id && game->cursorStack.count + res->count <= Item_Get(res->id)->maxStack);
                        if (canTake) {
                            Recipes_Consume(r, game->craftInv, 9);
                            if (game->cursorStack.id == 0) game->cursorStack.id = res->id;
                            game->cursorStack.count += res->count;
                        }
                    }
                }
            } else if (shift && leftHeld && !(sl->flags & GUI_SLOT_FLAG_ITEM_LIST) && sl->stack != NULL && sl->stack->count > 0) {
                bool seen = false;
                for (int di = 0; di < game->dragCount; di++) if (game->dragStacks[di] == sl->stack) { seen = true; break; }
                if (!seen && game->dragCount < 128) {
                    game->dragStacks[game->dragCount++] = sl->stack;
                    game->dragBtn = 3;
                    QuickMove(game, sl, screen);
                }
            } else if (game->dragBtn == 2 && rightHeld && !rightPressed) {
                if (sl->stack != NULL && !(sl->flags & GUI_SLOT_FLAG_TAKE_ONLY) && !(sl->flags & GUI_SLOT_FLAG_ITEM_LIST) && game->cursorStack.count > 0) {
                    int _maxs = Item_Get(game->cursorStack.id)->maxStack;
                    if ((sl->stack->count == 0 || sl->stack->id == game->cursorStack.id) && sl->stack->count < _maxs) {
                        bool _seen = false;
                        for (int _di = 0; _di < game->dragCount; _di++) if (game->dragStacks[_di] == sl->stack) { _seen = true; break; }
                        if (!_seen && game->dragCount < 128) {
                            if (sl->stack->count == 0) sl->stack->id = game->cursorStack.id;
                            sl->stack->count++; game->cursorStack.count--;
                            if (game->cursorStack.count == 0) game->cursorStack.id = ITEM_NONE;
                            game->dragStacks[game->dragCount++] = sl->stack;
                        }
                    }
                }
            } else if (sl->stack != NULL || (sl->flags & GUI_SLOT_FLAG_ITEM_LIST)) {
                if (leftPressed) {
                    GuiSlot_Click(sl, &game->cursorStack, GUI_MOUSE_LEFT, slScreen);
                    game->dragBtn = 0; game->dragCount = 0; game->dragOrigin = NULL;
                } else if (rightPressed && !(sl->flags & GUI_SLOT_FLAG_TAKE_ONLY)) {
                    GuiSlot_Click(sl, &game->cursorStack, GUI_MOUSE_RIGHT, slScreen);
                    if (game->cursorStack.count > 0) { game->dragBtn = 2; game->dragCount = 0; game->dragOrigin = NULL; }
                    else { game->dragBtn = 0; game->dragCount = 0; game->dragOrigin = NULL; }
                }
            }
        }

        if (!game->guiOpen) GuiScreen_Free(&tmp);
        if (hasRight) GuiScreen_Free(&right);

        if (game->guiSearchActive) {
            int ch;
            while ((ch = GetCharPressed()) != 0) {
                if (ch >= 32 && ch < 127) {
                    int len = (int)strlen(game->guiSearch);
                    if (len < (int)sizeof(game->guiSearch) - 1) { game->guiSearch[len] = (char)ch; game->guiSearch[len+1] = 0; }
                }
            }
            if (IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE)) {
                int len = (int)strlen(game->guiSearch);
                if (len > 0) game->guiSearch[len-1] = 0;
            }
        }
        if (IsKeyPressed(KEY_TAB)) game->guiSearchActive = !game->guiSearchActive;
        if (IsKeyPressed(KEY_ESCAPE)) { game->invOpen = false; DisableCursor(); }
    }

    {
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

    if (game->placeCooldown > 0.0f) game->placeCooldown -= GetFrameTime();
    bool placeWant = !game->invOpen && (IsMouseButtonPressed(MOUSE_BUTTON_RIGHT) || (IsMouseButtonDown(MOUSE_BUTTON_RIGHT) && game->placeCooldown <= 0.0f));
    if (placeWant) {
        ItemStack *useSel = &game->mainInv[27 + game->hotbarSlot];
        Item_Use(Item_Get(useSel->id), useSel, game, ITEM_USE_RIGHT, IsMouseButtonDown(MOUSE_BUTTON_RIGHT) && !IsMouseButtonPressed(MOUSE_BUTTON_RIGHT));
        int px = bx + (int)game->targetNormal.x;
        int py = by + (int)game->targetNormal.y;
        int pz = bz + (int)game->targetNormal.z;

        if (Block_Interact(&game->world, bx, by, bz, game)) {
            game->placeCooldown = 0.45f;
            return;
        }

        ItemStack *sel = &game->mainInv[27 + game->hotbarSlot];
        Item *it = Item_Get(sel->id);
        if (sel->count > 0 && it->type == ITEM_TYPE_BLOCK && it->blockId != 0
            && World_GetBlock(&game->world, px, py, pz) == 0
            && !Player_BlockCollidesWithPlayer(&game->player, px, py, pz)) {
            World_SetBlock(&game->world, px, py, pz, it->blockId);
            // facing: front faces the player (opposite of camera horizontal dir)
            Vector3 fwd = Vector3Subtract(game->player.camera.target, game->player.camera.position);
            fwd.y = 0;
            int facing = 0;
            // 0:+X, 1:+Z, 2:-X, 3:-Z; front faces player (opposite camera forward)
            if (fabsf(fwd.x) > fabsf(fwd.z)) facing = (fwd.x > 0) ? 2 : 0;
            else facing = (fwd.z > 0) ? 3 : 1;
            BlockState *bst = World_EnsureBlockState(&game->world, px, py, pz);
            if (bst != NULL) BlockState_SetInt(bst, "facing", facing);
            World_MarkDirty(&game->world, px, py, pz);
            sel->count--;
            if (sel->count == 0) sel->id = 0;
            game->placeCooldown = 0.25f;
        } else if (IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) {
            game->placeCooldown = 0.0f;
        }
    }

    if (!game->invOpen && IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
        ItemStack *useSel = &game->mainInv[27 + game->hotbarSlot];
        Item_Use(Item_Get(useSel->id), useSel, game, ITEM_USE_LEFT, true);
        BlockId target = (BlockId)World_GetBlock(&game->world, bx, by, bz);
        BlockType *bt = Block_GetType(target);
        bool sameCoords = game->breakX == bx && game->breakY == by && game->breakZ == bz;

        if (target == BLOCK_AIR) {
            game->breakProgress = 0.0f;
        } else if (!sameCoords) {
            game->breakX = bx; game->breakY = by; game->breakZ = bz; game->breakProgress = 0.0f;
        } else {
            ItemStack *held = &game->mainInv[27 + game->hotbarSlot];
            Item *heldItem = Item_Get(held->id);
            float multi = heldItem->hardnessMulti;
            if (multi <= 0.0f) multi = 1.0f;
            game->breakProgress += GetFrameTime() * multi;

            float need = bt->hardness;
            if (game->breakProgress >= need) {
                BlockId dropBlock = bt->drop;
                ItemId dropItem = dropBlock != BLOCK_AIR ? Item_ForBlock(dropBlock) : ITEM_NONE;
                World_SetBlock(&game->world, bx, by, bz, BLOCK_AIR);
                if (dropItem != ITEM_NONE) {
                    Vector3 pos = (Vector3){ (float)bx + 0.5f, (float)by + 0.5f, (float)bz + 0.5f };
                    Vector3 vel = (Vector3){ 0.0f, 3.0f, 0.0f };
                    for (int i = 0; i < 256; i++) {
                        if (!game->drops[i].active) {
                            game->drops[i].pos = pos; game->drops[i].vel = vel;
                            game->drops[i].id = dropItem; game->drops[i].count = 1;
                            game->drops[i].rot = 0.0f; game->drops[i].pickupDelay = 0.5f; game->drops[i].active = true;
                            break;
                        }
                    }
                }
                game->breakProgress = 0.0f;
                game->breakX = game->breakY = game->breakZ = INT_MIN;
            }
        }
    } else {
        game->breakProgress = 0.0f;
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

    float fogEnd = (float)(game->world.render_distance * CHUNK_SIZE);
    float fogStart = fogEnd - (float)CHUNK_SIZE;
    Vector3 camPos = game->player.camera.position;
    SetShaderValue(fogShader, fogLocViewPos, &camPos, SHADER_UNIFORM_VEC3);
    SetShaderValue(fogShader, fogLocFogStart, &fogStart, SHADER_UNIFORM_FLOAT);
    SetShaderValue(fogShader, fogLocFogEnd, &fogEnd, SHADER_UNIFORM_FLOAT);

    World_Draw(&game->world, game->player.camera, fogShader);

    if (game->hasTarget) {
        Vector3 center = Vector3Add(game->targetBlock, (Vector3){0.5f, 0.5f, 0.5f});
        DrawCubeWires(center, 1.01f, 1.01f, 1.01f, WHITE);
        if (game->breakProgress > 0.0f) {
            int bx = (int)game->targetBlock.x, by = (int)game->targetBlock.y, bz = (int)game->targetBlock.z;
            if (bx == game->breakX && by == game->breakY && bz == game->breakZ) {
                BlockType *bt = Block_GetType((BlockId)World_GetBlock(&game->world, bx, by, bz));
                float need = bt->hardness > 0.0f ? bt->hardness : 1.0f;
                float t = game->breakProgress / need;
                if (t > 1.0f) t = 1.0f;
                unsigned char a = (unsigned char)(t * 140.0f);
                DrawCube(center, 1.02f, 1.02f, 1.02f, (Color){0, 0, 0, a});
                float s = 1.02f + t * 0.04f;
                DrawCubeWires(center, s, s, s, (Color){255, 255, 255, (unsigned char)(80 + t * 120)});
            }
        }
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
            DrawTextEx(Ui_Font(), TextFormat("%d", st->count), (Vector2){ (float)(x + slotSize - 18), (float)(y + slotSize - 16) }, Ui_Scale(20), 0, WHITE);
        }

        if (i == game->hotbarSlot) {
            DrawRectangleLines(x, y, slotSize, slotSize, WHITE);
        }
    }

    ItemStack *sel = &game->mainInv[27 + game->hotbarSlot];
    if (sel->count > 0) DrawTextEx(Ui_Font(), Item_Get(sel->id)->name, (Vector2){ (float)(startX), (float)(y - 18) }, Ui_Scale(16), 0, WHITE);
}

void Game_DrawInventory(GameState *game) {
    DrawRectangle(0, 0, game->w, game->h, (Color){0, 0, 0, 150});
    GuiScreen tmp;
    GuiScreen *screen;
    if (game->guiOpen) {
        screen = &game->gui;
    } else {
        BuildInventoryScreen(game, &tmp);
        screen = &tmp;
    }

    GuiScreen right;
    bool hasRight = screen->showItemList;
    if (hasRight) BuildItemListScreen(game, &right);

    GuiScreen_Draw(screen, &game->cursorStack);
    if (hasRight) GuiScreen_Draw(&right, NULL);

    if (screen->slotCount > 0 && !game->guiOpen) {
        for (int i = 0; i < screen->slotCount; i++) {
            GuiSlot *cs = &screen->slots[i];
            if ((cs->flags & GUI_SLOT_FLAG_GHOST) && (cs->flags & GUI_SLOT_FLAG_OUTPUT)) {
                DrawTextEx(Ui_Font(), ">", (Vector2){ cs->rect.x - 24, cs->rect.y + cs->rect.height / 2 - 10 }, Ui_Scale(22), 0, WHITE);
            }
        }
    }

    if (!game->guiOpen) GuiScreen_Free(&tmp);
    if (hasRight) GuiScreen_Free(&right);
    DrawTextEx(Ui_Font(), "E or ESC to close", (Vector2){ (float)(24), (float)(game->h - 30) }, Ui_Scale(16), 0, WHITE);
}

void Game_Draw2D(GameState *game) {
    int currentFPS = GetFPS();
    DrawTextEx(Ui_Font(), TextFormat("FPS: %i", currentFPS), (Vector2){ (float)(10), (float)(10) }, Ui_Scale(20), 0, GREEN);
    Game_DrawCursor(game);
    Game_DrawHotbar(game);
    if (game->invOpen) Game_DrawInventory(game);
}

void Game_Shutdown(GameState *game) {
    Ui_UnloadFont();
    Game_Autosave(game);
    UnloadShader(fogShader);
    GuiScreen_Free(&game->gui);
    World_Unload(&game->world);
    CloseWindow();
}
