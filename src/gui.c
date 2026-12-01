#include "gui.h"
#include "block.h"
#include "deps/raymath.h"
#include <string.h>
#include <stdlib.h>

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
    if (screen->slotCount == screen->slotCap) {
        int nc = screen->slotCap == 0 ? 32 : screen->slotCap * 2;
        GuiSlot *ns = realloc(screen->slots, (size_t)nc * sizeof(GuiSlot));
        if (ns == NULL) return -1;
        screen->slots = ns; screen->slotCap = nc;
    }
    GuiSlot *s = &screen->slots[screen->slotCount];
    s->rect = rect; s->stack = stack; s->bind = bind; s->index = index; s->takeOnly = takeOnly;
    return screen->slotCount++;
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

GuiSlot *Gui_HitTest(GuiScreen *screen, Vector2 mouse, int *outIndex) {
    for (int i = 0; i < screen->slotCount; i++) {
        if (CheckCollisionPointRec(mouse, screen->slots[i].rect)) { if (outIndex) *outIndex = i; return &screen->slots[i]; }
    }
    return NULL;
}

static int MaxStack(ItemId id) { return Item_Get(id)->maxStack; }

void GuiSlot_Click(GuiSlot *slot, ItemStack *cursor) {
    if (slot == NULL || slot->stack == NULL) return;
    ItemStack *slotStack = slot->stack;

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
        slotStack->count += move;
        cursor->count -= move;
        if (cursor->count == 0) cursor->id = 0;
    } else {
        ItemStack tmp = *slotStack;
        *slotStack = *cursor;
        *cursor = tmp;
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
    if (screen->title[0]) DrawText(screen->title, screen->panelX + 8, screen->panelY + 6, 16, WHITE);

    for (int i = 0; i < screen->slotCount; i++) {
        GuiSlot *s = &screen->slots[i];
        int x = (int)s->rect.x, y = (int)s->rect.y, w = (int)s->rect.width, h = (int)s->rect.height;
        Color bg = (s->bind == GUI_SLOT_OUTPUT || s->bind == GUI_SLOT_CRAFT_OUTPUT || s->bind == GUI_SLOT_CRAFT_OUTPUT_TABLE) ? (Color){60,70,60,220} : (Color){40,40,40,200};
        DrawRectangle(x, y, w, h, bg);
        DrawRectangleLines(x, y, w, h, LIGHTGRAY);
        if (s->stack != NULL && s->stack->count > 0) {
            DrawStackIcon(s->stack, (float)x + 4, (float)y + 4, (float)(w - 8));
            if (s->stack->count > 1) DrawText(TextFormat("%d", s->stack->count), x + w - 18, y + h - 16, 14, WHITE);
        }
    }

    if (cursor != NULL && cursor->count > 0) {
        Vector2 m = GetMousePosition();
        DrawStackIcon(cursor, m.x + 8, m.y + 8, (float)(SLOT_SIZE - 8));
        if (cursor->count > 1) DrawText(TextFormat("%d", cursor->count), (int)m.x + SLOT_SIZE - 10, (int)m.y + SLOT_SIZE, 14, WHITE);
    }
}
