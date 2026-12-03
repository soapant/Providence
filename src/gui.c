#include "gui.h"
#include "block.h"
#include "game.h"
#include "recipes.h"
#include "world.h"
#include "deps/raymath.h"
#include <string.h>
#include <strings.h>
#include <ctype.h>
#include <stdlib.h>

static Font uiFont;
Font Ui_Font(void){ return uiFont; }
float Ui_Scale(int size){ return (float)size; }
void Ui_InitFont(void){ uiFont = LoadFontEx("assets/fonts/0xProtoNerdFont-Regular.ttf", 32, NULL, 0); SetTextureFilter(uiFont.texture, TEXTURE_FILTER_BILINEAR); }
void Ui_UnloadFont(void){ UnloadFont(uiFont); }

#define SLOT_SIZE 64
#define SLOT_PAD 4

void GuiScreen_Init(GuiScreen *screen, int panelX, int panelY, int panelW, int panelH, const char *title) {
    memset(screen, 0, sizeof(*screen));
    screen->panelX = panelX; screen->panelY = panelY;
    screen->panelW = panelW; screen->panelH = panelH;
    if (title != NULL) { strncpy(screen->title, title, GUI_TITLE_MAX - 1); screen->title[GUI_TITLE_MAX - 1] = 0; }
}

void GuiScreen_Clear(GuiScreen *screen) { screen->slotCount = 0; }

void GuiScreen_Free(GuiScreen *screen) {
    free(screen->slots);
    screen->slots = NULL; screen->slotCount = 0; screen->slotCap = 0;
}

int Gui_AddSlot(GuiScreen *screen, Rectangle rect, ItemStack *stack, int bind, int index, bool takeOnly) {
    return Gui_AddSlotEx(screen, rect, stack, bind, index, takeOnly, NULL);
}

int Gui_AddSlotEx(GuiScreen *screen, Rectangle rect, ItemStack *stack, int bind, int index, bool takeOnly, const char *acceptTag) {
    if (screen->slotCount == screen->slotCap) {
        int nc = screen->slotCap == 0 ? 32 : screen->slotCap * 2;
        GuiSlot *ns = realloc(screen->slots, (size_t)nc * sizeof(GuiSlot));
        if (ns == NULL) return -1;
        screen->slots = ns; screen->slotCap = nc;
    }
    GuiSlot *s = &screen->slots[screen->slotCount];
    s->rect = rect; s->stack = stack; s->bind = bind; s->index = index; s->takeOnly = takeOnly;
    s->user = NULL; s->onHover = NULL; s->onClick = NULL; s->acceptTag = acceptTag;
    return screen->slotCount++;
}

int Gui_AddMachineSlot(GuiScreen *screen, Rectangle rect, struct BlockState *st, const struct MachineDef *m, int slotIdx) {
    if (m == NULL || slotIdx < 0 || slotIdx >= m->slotCount) return -1;
    const MachineSlot *ms = &m->slots[slotIdx];
    ItemStack *stack = (st != NULL && slotIdx < st->slotCount) ? &st->slots[slotIdx] : NULL;
    int bind = ms->role == MACHINE_SLOT_OUTPUT ? GUI_SLOT_OUTPUT : GUI_SLOT_BLOCK;
    bool takeOnly = ms->takeOnly || ms->role == MACHINE_SLOT_OUTPUT;
    return Gui_AddSlotEx(screen, rect, stack, bind, slotIdx, takeOnly, ms->acceptTag);
}

void Gui_OpenBlock(struct GameState *game, int x, int y, int z, const char *title, int panelW, int panelH) {
    int panelX = (game->w - panelW) / 2;
    int panelY = (game->h - panelH) / 2;
    GuiScreen_Clear(&game->gui);
    GuiScreen_Init(&game->gui, panelX, panelY, panelW, panelH, title);
    game->guiOpen = true;
    game->invOpen = true;
    game->guiBlockX = x; game->guiBlockY = y; game->guiBlockZ = z;
}

int Gui_AddSlotGrid(GuiScreen *screen, int x, int y, int cols, int rows, int slotSize, int pad, ItemStack *base, int bind, int startIndex) {
    int first = -1;
    for (int r = 0; r < rows; r++) {
        for (int c = 0; c < cols; c++) {
            int i = r * cols + c;
            ItemStack *st = base != NULL ? &base[i] : NULL;
            int idx = Gui_AddSlot(screen, (Rectangle){ (float)(x + c * (slotSize + pad)), (float)(y + r * (slotSize + pad)), (float)slotSize, (float)slotSize }, st, bind, startIndex + i, false);
            if (first < 0) first = idx;
        }
    }
    return first;
}

int Gui_AppendInventory(GuiScreen *screen, ItemStack *mainInv, int count, int x, int y, int slotSize, int pad) {
    int first = -1;
    int cols = 9;
    int rows = count / cols;
    int baseRows = rows > 3 ? rows - 1 : rows;
    for (int i = 0; i < count; i++) {
        int r = i / cols;
        int c = i % cols;
        float sy = (float)(y + r * (slotSize + pad) + (r >= baseRows ? slotSize / 2 : 0));
        int idx = Gui_AddSlot(screen, (Rectangle){ (float)(x + c * (slotSize + pad)), sy, (float)slotSize, (float)slotSize }, &mainInv[i], GUI_SLOT_SHARED, i, false);
        if (first < 0) first = idx;
    }
    return first;
}


int Gui_AddItemListPanel(GuiScreen *screen, int x, int y, int slotSize, int pad) {
    screen->itemListCount = 0;

    char needle[64];
    int sl = 0;
    for (const char *p = screen->search; *p && sl < (int)sizeof(needle) - 1; p++) needle[sl++] = (char)tolower((unsigned char)*p);
    needle[sl] = 0;

    int n = Item_Count();
    for (int i = 1; i < n; i++) {
        Item *it = Item_Get((ItemId)i);
        if (it->type == ITEM_TYPE_NONE) continue;
        if (it->name == NULL || it->name[0] == 0) continue;
        if (needle[0]) {
            char hay[64]; int hl = 0;
            for (const char *p = it->name; *p && hl < (int)sizeof(hay) - 1; p++) hay[hl++] = (char)tolower((unsigned char)*p);
            hay[hl] = 0;
            if (strstr(hay, needle) == NULL) continue;
        }
        if (screen->itemListCount >= ITEM_LIST_MAX) break;
        screen->itemList[screen->itemListCount++] = (ItemStack){ (ItemId)i, 1 };
    }

    int maxScroll = screen->itemListCount > ITEM_LIST_COLS * ITEM_LIST_ROWS
        ? (screen->itemListCount - ITEM_LIST_COLS * ITEM_LIST_ROWS + ITEM_LIST_COLS - 1) / ITEM_LIST_COLS : 0;
    if (screen->itemListScroll < 0) screen->itemListScroll = 0;
    if (screen->itemListScroll > maxScroll) screen->itemListScroll = maxScroll;

    int first = -1;
    int start = screen->itemListScroll * ITEM_LIST_COLS;
    int visible = ITEM_LIST_COLS * ITEM_LIST_ROWS;
    for (int v = 0; v < visible; v++) {
        int idx = start + v;
        int r = v / ITEM_LIST_COLS;
        int c = v % ITEM_LIST_COLS;
        ItemStack *st = (idx < screen->itemListCount) ? &screen->itemList[idx] : NULL;
        int sx = x + c * (slotSize + pad);
        int sy = y + r * (slotSize + pad);
        int idx2 = Gui_AddSlot(screen, (Rectangle){ (float)sx, (float)sy, (float)slotSize, (float)slotSize }, st, GUI_SLOT_ITEM_LIST, idx, false);
        if (first < 0) first = idx2;
    }

    int gridY = y;
    int boxX = screen->panelX + pad;
    int boxY = gridY + ITEM_LIST_ROWS * (slotSize + pad) + pad;
    int boxW = screen->panelW - 2 * pad;
    int boxH = 42;
    screen->searchRect = (Rectangle){ (float)boxX, (float)boxY, (float)boxW, (float)boxH };
    screen->showSearch = true;
    return first;
}

GuiSlot *Gui_HitTest(GuiScreen *screen, Vector2 mouse, int *outIndex) {
    for (int i = 0; i < screen->slotCount; i++) {
        if (CheckCollisionPointRec(mouse, screen->slots[i].rect)) { if (outIndex) *outIndex = i; return &screen->slots[i]; }
    }
    return NULL;
}

static int MaxStack(ItemId id) { return Item_Get(id)->maxStack; }

void GuiSlot_Click(GuiSlot *slot, ItemStack *cursor, int button, GuiScreen *screen) {
    if (slot == NULL) return;
    if (slot->onClick != NULL) slot->onClick(slot, button, screen, slot->user);
    if (slot->stack == NULL) return;
    ItemStack *slotStack = slot->stack;

    if (slot->acceptTag != NULL && cursor->count > 0 && !Item_HasTag(cursor->id, slot->acceptTag)) return;

    if (slot->bind == GUI_SLOT_ITEM_LIST) {
        if (slotStack->count <= 0) return;
        int maxs = MaxStack(slotStack->id);
        if (button == GUI_MOUSE_RIGHT) {
            if (cursor->count == 0 || cursor->id == slotStack->id) {
                if (cursor->id == 0) cursor->id = slotStack->id;
                if (cursor->count < maxs) cursor->count++;
            }
        } else {
            if (cursor->id == slotStack->id && cursor->count < maxs) {
                int room = maxs - cursor->count;
                int add = room < 1 ? room : 1;
                cursor->count += add;
            } else if (cursor->count == 0) {
                cursor->id = slotStack->id; cursor->count = 1;
            } else {
                cursor->id = slotStack->id; cursor->count = 1;
            }
        }
        return;
    }

    if (slot->takeOnly) {
        if (slot->bind == GUI_SLOT_OUTPUT) {
            if (cursor->count == 0 && slotStack->count > 0) {
                *cursor = *slotStack;
                slotStack->id = 0; slotStack->count = 0;
            } else if (cursor->id == slotStack->id && cursor->count + slotStack->count <= MaxStack(slotStack->id)) {
                cursor->count += slotStack->count;
                slotStack->id = 0; slotStack->count = 0;
            }
        }
        return;
    }

    if (button == GUI_MOUSE_RIGHT) {
        if (cursor->count == 0 && slotStack->count > 0) {
            uint8_t half = (uint8_t)((slotStack->count + 1) / 2);
            cursor->id = slotStack->id; cursor->count = half;
            slotStack->count = (uint8_t)(slotStack->count - half);
            if (slotStack->count == 0) slotStack->id = 0;
        } else if (cursor->count > 0 && (slotStack->count == 0 || slotStack->id == cursor->id)) {
            int maxs = MaxStack(cursor->id);
            if (slotStack->count == 0) { slotStack->id = cursor->id; slotStack->count = 0; }
            if (slotStack->count < maxs) {
                slotStack->count++;
                cursor->count = (uint8_t)(cursor->count - 1);
                if (cursor->count == 0) cursor->id = 0;
            }
        }
        return;
    }

    if (cursor->count == 0) {
        *cursor = *slotStack;
        slotStack->id = 0; slotStack->count = 0;
    } else if (slotStack->count == 0) {
        *slotStack = *cursor;
        cursor->id = 0; cursor->count = 0;
    } else if (slotStack->id == cursor->id) {
        int maxs = MaxStack(slotStack->id);
        int space = maxs - slotStack->count;
        int move = cursor->count < space ? cursor->count : space;
        slotStack->count = (uint8_t)(slotStack->count + move);
        cursor->count = (uint8_t)(cursor->count - move);
        if (cursor->count == 0) cursor->id = 0;
    } else {
        ItemStack tmp = *slotStack;
        *slotStack = *cursor;
        *cursor = tmp;
    }
}

void Gui_MoveStackInto(ItemStack *src, GuiSlot *slots, int n, GuiSlot *skip, int bindFilter) {
    if (src == NULL || src->count == 0 || slots == NULL) return;
    int maxs = MaxStack(src->id);
    for (int i = 0; i < n; i++) {
        GuiSlot *d = &slots[i];
        if (d == skip || d->stack == NULL || d->takeOnly) continue;
        if (d->acceptTag != NULL && !Item_HasTag(src->id, d->acceptTag)) continue;
        if (bindFilter >= 0 && d->bind != bindFilter) continue;
        if (d->bind == GUI_SLOT_ITEM_LIST || d->bind == GUI_SLOT_CRAFT_OUTPUT || d->bind == GUI_SLOT_CRAFT_OUTPUT_TABLE || d->bind == GUI_SLOT_OUTPUT) continue;
        if (d->stack->count > 0 && d->stack->id == src->id && d->stack->count < maxs) {
            int move = maxs - d->stack->count < src->count ? maxs - d->stack->count : src->count;
            d->stack->count = (uint8_t)(d->stack->count + move);
            src->count = (uint8_t)(src->count - move);
            if (src->count == 0) { src->id = 0; return; }
        }
    }
    for (int i = 0; i < n; i++) {
        GuiSlot *d = &slots[i];
        if (d == skip || d->stack == NULL || d->takeOnly) continue;
        if (d->acceptTag != NULL && !Item_HasTag(src->id, d->acceptTag)) continue;
        if (bindFilter >= 0 && d->bind != bindFilter) continue;
        if (d->bind == GUI_SLOT_ITEM_LIST || d->bind == GUI_SLOT_CRAFT_OUTPUT || d->bind == GUI_SLOT_CRAFT_OUTPUT_TABLE || d->bind == GUI_SLOT_OUTPUT) continue;
        if (d->stack->count == 0) {
            d->stack->id = src->id;
            d->stack->count = src->count;
            src->id = 0; src->count = 0;
            return;
        }
    }
}

Model Drop_GetCubeModel(BlockId bid) {
    static Model models[MAX_BLOCK_TYPES];
    static bool loaded[MAX_BLOCK_TYPES];
    if (loaded[bid]) return models[bid];

    const float h = 0.15f;
    FaceUV fuv = Block_GetFaceUV(bid, 0);
    float u0 = fuv.u0, v0 = fuv.v0, u1 = fuv.u1, v1 = fuv.v1;

    static const Vector3 corners[8] = {
        {-h,-h,-h}, { h,-h,-h}, { h, h,-h}, {-h, h,-h},
        {-h,-h, h}, { h,-h, h}, { h, h, h}, {-h, h, h},
    };
    static const int faces[6][4] = {
        {4,5,6,7}, {1,0,3,2}, {0,1,5,4}, {3,7,6,2}, {4,7,3,0}, {5,1,2,6},
    };
    static const Vector3 normals[6] = {
        {0,0,1},{0,0,-1},{0,-1,0},{0,1,0},{-1,0,0},{1,0,0},
    };

    Mesh mesh = {0};
    mesh.vertexCount = 24; mesh.triangleCount = 12;
    mesh.vertices = malloc(24 * 3 * sizeof(float));
    mesh.normals = malloc(24 * 3 * sizeof(float));
    mesh.texcoords = malloc(24 * 2 * sizeof(float));
    mesh.indices = malloc(12 * 3 * sizeof(unsigned short));

    float uvs[4][2] = { {u0,v1}, {u1,v1}, {u1,v0}, {u0,v0} };
    int vi = 0, ti = 0;
    for (int f = 0; f < 6; f++) {
        for (int c = 0; c < 4; c++) {
            Vector3 p = corners[faces[f][c]];
            mesh.vertices[vi*3+0]=p.x; mesh.vertices[vi*3+1]=p.y; mesh.vertices[vi*3+2]=p.z;
            mesh.normals[vi*3+0]=normals[f].x; mesh.normals[vi*3+1]=normals[f].y; mesh.normals[vi*3+2]=normals[f].z;
            mesh.texcoords[vi*2+0]=uvs[c][0]; mesh.texcoords[vi*2+1]=uvs[c][1];
            vi++;
        }
        mesh.indices[ti++]=(unsigned short)(f*4+0); mesh.indices[ti++]=(unsigned short)(f*4+1); mesh.indices[ti++]=(unsigned short)(f*4+2);
        mesh.indices[ti++]=(unsigned short)(f*4+0); mesh.indices[ti++]=(unsigned short)(f*4+2); mesh.indices[ti++]=(unsigned short)(f*4+3);
    }

    UploadMesh(&mesh, false);
    Model model = LoadModelFromMesh(mesh);
    model.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = Block_GetAtlasTexture();
    models[bid] = model; loaded[bid] = true;
    return model;
}

static RenderTexture2D ItemPreview(BlockId bid) {
    static RenderTexture2D cache[MAX_BLOCK_TYPES];
    static bool loaded[MAX_BLOCK_TYPES];
    if (loaded[bid]) return cache[bid];
    RenderTexture2D rt = LoadRenderTexture(64, 64);
    BeginTextureMode(rt);
    ClearBackground((Color){0,0,0,0});
    Camera3D cam = {0};
    cam.position = (Vector3){0.58f,0.62f,0.58f};
    cam.target = (Vector3){0,0,0}; cam.up = (Vector3){0,1,0};
    cam.fovy = 35.0f; cam.projection = CAMERA_PERSPECTIVE;
    BeginMode3D(cam);
    DrawModelEx(Drop_GetCubeModel(bid), (Vector3){0,0,0}, (Vector3){0,1,0}, 45.0f, (Vector3){1,1,1}, WHITE);
    EndMode3D();
    EndTextureMode();
    cache[bid] = rt; loaded[bid] = true;
    return rt;
}

void DrawStackIcon(const ItemStack *st, float x, float y, float size) {
    Item *it = Item_Get(st->id);
    Rectangle dst = { x, y, size, size };
    if (it->blockId != 0) {
        RenderTexture2D rt = ItemPreview(it->blockId);
        Rectangle src = { 0, 0, (float)rt.texture.width, -(float)rt.texture.height };
        DrawTexturePro(rt.texture, src, dst, (Vector2){0,0}, 0, WHITE);
    } else {
        ItemUV iuv = Item_GetIconUV(st->id);
        Rectangle src = { iuv.u0*ITEM_ATLAS_SIZE, iuv.v0*ITEM_ATLAS_SIZE, (iuv.u1-iuv.u0)*ITEM_ATLAS_SIZE, (iuv.v1-iuv.v0)*ITEM_ATLAS_SIZE };
        DrawTexturePro(Item_GetAtlasTexture(), src, dst, (Vector2){0,0}, 0, WHITE);
    }
}

void GuiScreen_Draw(GuiScreen *screen, ItemStack *cursor) {
    DrawRectangle(screen->panelX, screen->panelY, screen->panelW, screen->panelH, (Color){0,0,0,150});
    Vector2 mouse = GetMousePosition();

    for (int i = 0; i < screen->slotCount; i++) {
        GuiSlot *s = &screen->slots[i];
        int x = (int)s->rect.x, y = (int)s->rect.y, w = (int)s->rect.width, h = (int)s->rect.height;
        bool hot = CheckCollisionPointRec(mouse, s->rect);
        Color bg;
        if (s->bind == GUI_SLOT_OUTPUT || s->bind == GUI_SLOT_CRAFT_OUTPUT || s->bind == GUI_SLOT_CRAFT_OUTPUT_TABLE) bg = (Color){60,70,60,220};
        else bg = (Color){40,40,40,200};
        DrawRectangle(x, y, w, h, bg);
        DrawRectangleLines(x, y, w, h, hot ? YELLOW : LIGHTGRAY);
        if (s->stack != NULL && s->stack->count > 0) {
            DrawStackIcon(s->stack, (float)x + 4, (float)y + 4, (float)(w - 8));
            if (s->stack->count > 1) DrawTextEx(Ui_Font(), TextFormat("%d", s->stack->count), (Vector2){ (float)(x + w - 14), (float)(y + h - 16) }, Ui_Scale(20), 0, WHITE);
        }
        if (hot && s->onHover != NULL) s->onHover(s, screen, s->user);
    }

    GuiSlot *hotSlot = NULL;
    for (int i = 0; i < screen->slotCount; i++) {
        if (CheckCollisionPointRec(mouse, screen->slots[i].rect)) { hotSlot = &screen->slots[i]; break; }
    }
    if (hotSlot != NULL && hotSlot->stack != NULL && hotSlot->stack->count > 0 && hotSlot->stack->id != 0) {
        Item *it = Item_Get(hotSlot->stack->id);
        const char *name = (it != NULL && it->name != NULL) ? it->name : "?";
        const char *tags = (it != NULL && it->tags != NULL) ? it->tags : "";
        int nameW = MeasureTextEx(Ui_Font(), name, 16, 0).x;
        int tagsW = tags[0] ? MeasureTextEx(Ui_Font(), tags, 12, 0).x : 0;
        int boxW = (nameW > tagsW ? nameW : tagsW) + 8;
        int boxH = 18 + (tags[0] ? 14 : 0) + 8;
        int bx = (int)mouse.x + 12;
        int by = (int)mouse.y + 12;
        DrawRectangle(bx, by, boxW, boxH, (Color){0,0,0,150});
        DrawTextEx(Ui_Font(), name, (Vector2){ (float)(bx + 4), (float)(by + 4) }, Ui_Scale(16), 0, WHITE);
        if (tags[0]) DrawTextEx(Ui_Font(), tags, (Vector2){ (float)(bx + 4), (float)(by + 22) }, Ui_Scale(12), 0, LIGHTGRAY);
    }

    if (screen->showSearch) {
        Rectangle sr = screen->searchRect;
        int boxX = (int)sr.x, boxY = (int)sr.y, boxW = (int)sr.width, boxH = (int)sr.height;
        DrawRectangle(boxX, boxY, boxW, boxH, (Color){20,20,20,220});
        DrawRectangleLines(boxX, boxY, boxW, boxH, screen->searchActive ? YELLOW : LIGHTGRAY);
        const char *txt = screen->search[0] ? screen->search : "search...";
        Vector2 tpos = { (float)(boxX + 4), (float)(boxY) + 3 };
        float tsize = Ui_Scale(32);
        DrawTextEx(Ui_Font(), txt, tpos, tsize, 0, screen->search[0] ? WHITE : GRAY);
        if (screen->searchActive) {
            float tw = screen->search[0] ? MeasureTextEx(Ui_Font(), screen->search, tsize, 0).x : 0.0f;
            DrawRectangle((int)(tpos.x + tw + 2), (int)tpos.y + 6, 2, (int)tsize / 1.5, WHITE);
        }
    }

    if (screen->onDraw != NULL) screen->onDraw(screen, screen->ctx);

    if (cursor != NULL && cursor->count > 0) {
        Vector2 m = mouse;
        DrawStackIcon(cursor, m.x - 16, m.y - 16, (float)(SLOT_SIZE - 8));
        if (cursor->count > 1) DrawTextEx(Ui_Font(), TextFormat("%d", cursor->count), (Vector2){ (float)((int)m.x + SLOT_SIZE - 10), (float)((int)m.y + SLOT_SIZE) }, Ui_Scale(14), 0, WHITE);
    }
}
