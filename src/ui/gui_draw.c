#include "gui_internal.h"
#include "block.h"
#include "connectable_mesh.h"
#include "world.h"
#include "recipes.h"
#include "machines.h"
#include "fluids.h"
#include "game.h"
#include "capability.h"
#include "providence.h"
#include "deps/raymath.h"
#include "deps/stb_ds.h"
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <math.h>
#include <ctype.h>

bool IS_PatternFirstOutput(const ItemStack *st, ItemStack *outItem,
                           FluidId *outFluid);
bool IS_PatternTooltipText(const ItemStack *st, char *buf, size_t cap);
static void DrawFluidTexture(FluidId id, Rectangle dst);

#define GUI_QUEUED_TOOLTIP_LINES (GUI_TOOLTIP_EXTRA_LINES + 8)
#define GUI_QUEUED_TOOLTIP_TEXT 512

typedef struct {
  bool active;
  Rectangle rect;
  int lineCount;
  char lines[GUI_QUEUED_TOOLTIP_LINES][GUI_QUEUED_TOOLTIP_TEXT];
  Color colors[GUI_QUEUED_TOOLTIP_LINES];
} QueuedTooltip;

static QueuedTooltip queuedTooltip;

void Gui_QueueTooltip(Rectangle rect, const char *const *lines,
                      const Color *colors, int count) {
  if (lines == NULL || count <= 0)
    return;
  queuedTooltip.active = true;
  queuedTooltip.rect = rect;
  if (count > GUI_QUEUED_TOOLTIP_LINES)
    count = GUI_QUEUED_TOOLTIP_LINES;
  queuedTooltip.lineCount = count;
  for (int i = 0; i < count; i++) {
    snprintf(queuedTooltip.lines[i], sizeof(queuedTooltip.lines[i]), "%s",
             lines[i] != NULL ? lines[i] : "");
    queuedTooltip.colors[i] = colors != NULL ? colors[i] : WHITE;
  }
}

void Gui_FlushTooltips(void) {
  if (!queuedTooltip.active)
    return;
  Ui_DrawTooltipPanel(queuedTooltip.rect);
  for (int i = 0; i < queuedTooltip.lineCount; i++) {
    float y = queuedTooltip.rect.y + 4.0f +
              (i == 0 ? 0.0f : 18.0f + (float)(i - 1) * 18.0f);
    Ui_DrawTextMarkup(queuedTooltip.lines[i],
                      (Vector2){queuedTooltip.rect.x + 4.0f, y}, Ui_Scale(20),
                      queuedTooltip.colors[i]);
  }
  queuedTooltip.active = false;
}

static Model BuildConnectableModel(uint16_t bid) {
  enum { MAX_VERTS = 512 };

  Mesh mesh = {0};
  mesh.vertices = malloc(MAX_VERTS * 3 * sizeof(float));
  mesh.normals = malloc(MAX_VERTS * 3 * sizeof(float));
  mesh.texcoords = malloc(MAX_VERTS * 2 * sizeof(float));
  unsigned char *colors = malloc(MAX_VERTS * 4);
  if (mesh.vertices == NULL || mesh.normals == NULL || mesh.texcoords == NULL ||
      colors == NULL) {
    free(mesh.vertices);
    free(mesh.normals);
    free(mesh.texcoords);
    free(colors);
    return (Model){0};
  }
  int vertCount = 0;
  const Chunk *nb[3][3] = {0};
  Connectable_PushMesh((Vector3 *)mesh.vertices, (Vector3 *)mesh.normals,
                       mesh.texcoords, colors, &vertCount, nb, 0, 0, 0, bid,
                       -0.5f, -0.5f, -0.5f, 255, NULL);
  free(colors);
  if (vertCount <= 0 || vertCount % 3 != 0) {
    free(mesh.vertices);
    free(mesh.normals);
    free(mesh.texcoords);
    return (Model){0};
  }
  mesh.vertexCount = vertCount;
  mesh.triangleCount = vertCount / 3;
  mesh.indices =
      malloc((size_t)mesh.triangleCount * 3 * sizeof(unsigned short));
  if (mesh.indices == NULL) {
    free(mesh.vertices);
    free(mesh.normals);
    free(mesh.texcoords);
    return (Model){0};
  }
  for (int i = 0; i < vertCount; i++)
    mesh.indices[i] = (unsigned short)i;
  UploadMesh(&mesh, false);
  Model model = LoadModelFromMesh(mesh);
  model.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture =
      Block_GetAtlasTexture();
  return model;
}

Model Drop_GetBlockModel(uint16_t bid) {
  static Model *models;
  static bool *loaded;
  if (bid >= Block_Count())
    bid = 0;
  if ((size_t)arrlen(models) <= (size_t)bid) {
    size_t old = arrlenu(models);
    arrsetlen(models, (size_t)bid + 1);
    arrsetlen(loaded, (size_t)bid + 1);
    memset(&models[old], 0, sizeof(Model) * ((size_t)bid + 1 - old));
    memset(&loaded[old], 0, sizeof(bool) * ((size_t)bid + 1 - old));
  }
  if (loaded[bid])
    return models[bid];
  if (Block_IsConnectable(bid)) {
    models[bid] = BuildConnectableModel(bid);
    loaded[bid] = true;
    return models[bid];
  }

  const float h = 0.15f;

  static const Vector3 corners[8] = {
      {-h, -h, -h}, {h, -h, -h}, {h, h, -h}, {-h, h, -h},
      {-h, -h, h},  {h, -h, h},  {h, h, h},  {-h, h, h},
  };
  static const int faces[6][4] = {
      {4, 5, 6, 7}, {1, 0, 3, 2}, {0, 1, 5, 4},
      {3, 7, 6, 2}, {4, 7, 3, 0}, {5, 1, 2, 6},
  };
  static const Vector3 normals[6] = {
      {0, 0, 1}, {0, 0, -1}, {0, -1, 0}, {0, 1, 0}, {-1, 0, 0}, {1, 0, 0},
  };

  bool hasOverlay = Block_HasOverlayTex(bid);
  int vertCount = hasOverlay ? 28 : 24;
  int triCount = hasOverlay ? 14 : 12;

  Mesh mesh = {0};
  mesh.vertexCount = vertCount;
  mesh.triangleCount = triCount;
  mesh.vertices = malloc((size_t)vertCount * 3 * sizeof(float));
  mesh.normals = malloc((size_t)vertCount * 3 * sizeof(float));
  mesh.texcoords = malloc((size_t)vertCount * 2 * sizeof(float));
  mesh.indices = malloc((size_t)triCount * 3 * sizeof(unsigned short));

  int vi = 0, ti = 0;
  for (int f = 0; f < 6; f++) {
    int uvFace = f;
    if (f == 0)
      uvFace = 3;
    else if (f == 3)
      uvFace = 2;
    FaceUV fuv2 = Block_GetFaceUV(bid, uvFace);
    float uvs[4][2] = {{fuv2.u0, fuv2.v1},
                       {fuv2.u1, fuv2.v1},
                       {fuv2.u1, fuv2.v0},
                       {fuv2.u0, fuv2.v0}};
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
  if (hasOverlay) {
    FaceUV ouv = Block_GetOverlayUV(bid);
    float uvs[4][2] = {
        {ouv.u0, ouv.v1}, {ouv.u1, ouv.v1}, {ouv.u1, ouv.v0}, {ouv.u0, ouv.v0}};
    int base = vi;
    for (int c = 0; c < 4; c++) {
      Vector3 p = corners[faces[0][c]];
      mesh.vertices[vi * 3 + 0] = p.x;
      mesh.vertices[vi * 3 + 1] = p.y;
      mesh.vertices[vi * 3 + 2] = p.z + 0.001f;
      mesh.normals[vi * 3 + 0] = 0.0f;
      mesh.normals[vi * 3 + 1] = 0.0f;
      mesh.normals[vi * 3 + 2] = 1.0f;
      mesh.texcoords[vi * 2 + 0] = uvs[c][0];
      mesh.texcoords[vi * 2 + 1] = uvs[c][1];
      vi++;
    }
    mesh.indices[ti++] = (unsigned short)(base + 0);
    mesh.indices[ti++] = (unsigned short)(base + 1);
    mesh.indices[ti++] = (unsigned short)(base + 2);
    mesh.indices[ti++] = (unsigned short)(base + 0);
    mesh.indices[ti++] = (unsigned short)(base + 2);
    mesh.indices[ti++] = (unsigned short)(base + 3);
  }

  UploadMesh(&mesh, false);
  Model model = LoadModelFromMesh(mesh);
  model.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture =
      Block_GetAtlasTexture();
  models[bid] = model;
  loaded[bid] = true;
  return model;
}

static Rectangle guiClipRect;
static bool guiClipActive;

static RenderTexture2D ItemPreview(BlockId bid) {
  static RenderTexture2D *cache;
  static bool *loaded;
  if (bid >= Block_Count())
    bid = 0;
  if ((size_t)arrlen(cache) <= (size_t)bid) {
    size_t old = arrlenu(cache);
    arrsetlen(cache, (size_t)bid + 1);
    arrsetlen(loaded, (size_t)bid + 1);
    memset(&cache[old], 0, sizeof(RenderTexture2D) * ((size_t)bid + 1 - old));
    memset(&loaded[old], 0, sizeof(bool) * ((size_t)bid + 1 - old));
  }
  if (loaded[bid])
    return cache[bid];
  if (guiClipActive)
    EndScissorMode();
  RenderTexture2D rt = LoadRenderTexture(64, 64);
  BeginTextureMode(rt);
  ClearBackground((Color){0, 0, 0, 0});
  Camera3D cam = {0};
  cam.position = (Vector3){0.58f, 0.62f, 0.58f};
  cam.target = (Vector3){0, 0, 0};
  cam.up = (Vector3){0, 1, 0};
  cam.fovy = 35.0f;
  cam.projection = CAMERA_PERSPECTIVE;
  BeginMode3D(cam);

  float scale = 1.3f;
  if (Block_IsConnectable(bid)) {
    float thickness = Block_GetConnectThickness(bid);
    if (thickness <= 0.0f)
      thickness = 6.0f / 16.0f;
    scale = 0.42f / sqrtf(thickness);
  }
  DrawModelEx(Drop_GetBlockModel(bid), (Vector3){0, 0, 0}, (Vector3){0, 1, 0},
              45.0f, (Vector3){scale, scale, scale}, WHITE);
  EndMode3D();
  EndTextureMode();
  if (guiClipActive)
    BeginScissorMode((int)guiClipRect.x, (int)guiClipRect.y,
                     (int)guiClipRect.width, (int)guiClipRect.height);
  cache[bid] = rt;
  loaded[bid] = true;
  return rt;
}

static int ItemAtlasSize(void) {
  Texture2D atlas = Item_GetAtlasTexture();
  return atlas.width > 0 ? atlas.width : ITEM_ATLAS_SIZE;
}

static ItemUV ItemUV_FromTile(int tile) {
  int size = ItemAtlasSize();
  int perRow = size / ITEM_ICON_SIZE;
  int col = tile % perRow;
  int row = tile / perRow;
  float s = (float)ITEM_ICON_SIZE / (float)size;
  return (ItemUV){col * s, row * s, (col + 1) * s, (row + 1) * s};
}

static Rectangle ItemUV_ToSrcRect(ItemUV uv) {
  int size = ItemAtlasSize();
  return (Rectangle){uv.u0 * size, uv.v0 * size, (uv.u1 - uv.u0) * size,
                     (uv.v1 - uv.v0) * size};
}

static void DrawStackIconEx(const ItemStack *st, float x, float y, float size,
                            bool allowFullDurabilityBar, bool snap) {
  if (st == NULL || st->id == ITEM_NONE)
    return;
  if (Input_ModDown(INPUT_MOD_SHIFT)) {
    ItemStack outItem = {0};
    FluidId outFluid = FLUID_NONE;
    if (IS_PatternFirstOutput(st, &outItem, &outFluid)) {
      bool handled = false;
      if (outFluid != FLUID_NONE) {
        DrawFluidTexture(outFluid, (Rectangle){x, y, size, size});
        handled = true;
      } else if (outItem.id != ITEM_NONE && outItem.id != st->id) {
        DrawStackIconEx(&outItem, x, y, size, allowFullDurabilityBar, snap);
        handled = true;
      }
      if (handled) {
        DrawRectangle((int)x, (int)y, (int)size, (int)size,
                      (Color){25, 25, 25, 160});
        return;
      }
    }
  }
  Item *it = Item_Get(st->id);
  float drawn = size;
  float inset = 0.0f;
  if (snap) {
    drawn = size >= (float)ITEM_ICON_SIZE
                ? floorf(size / (float)ITEM_ICON_SIZE) * (float)ITEM_ICON_SIZE
                : size;
    inset = (size - drawn) / 2.0f;
  }
  Rectangle dst = {x + inset, y + inset, drawn, drawn};
  if (it->hasSlotIcon) {
    Rectangle src = ItemUV_ToSrcRect(ItemUV_FromTile(it->slotIconTile));
    DrawTexturePro(Item_GetAtlasTexture(), src, dst, (Vector2){0, 0}, 0, WHITE);
  } else if (it->blockId != 0 && Block_IsConnectable(it->blockId)) {
    RenderTexture2D rt = ItemPreview(it->blockId);
    Rectangle src = {0, 0, (float)rt.texture.width, -(float)rt.texture.height};
    DrawTexturePro(rt.texture, src, dst, (Vector2){0, 0}, 0, WHITE);
  } else if (it->blockId != 0 && Block_HasSlotTex(it->blockId)) {
    Texture2D atlas = Block_GetAtlasTexture();
    FaceUV uv = Block_GetSlotUV(it->blockId);
    Rectangle src = {uv.u0 * (float)atlas.width, uv.v0 * (float)atlas.height,
                     (uv.u1 - uv.u0) * (float)atlas.width,
                     (uv.v1 - uv.v0) * (float)atlas.height};
    DrawTexturePro(atlas, src, dst, (Vector2){0, 0}, 0, WHITE);
  } else if (it->blockId != 0) {
    RenderTexture2D rt = ItemPreview(it->blockId);
    Rectangle src = {0, 0, (float)rt.texture.width, -(float)rt.texture.height};
    DrawTexturePro(rt.texture, src, dst, (Vector2){0, 0}, 0, WHITE);
  } else {
    Rectangle src = ItemUV_ToSrcRect(Item_GetIconUV(st->id));
    DrawTexturePro(Item_GetAtlasTexture(), src, dst, (Vector2){0, 0}, 0, WHITE);
  }
  if (it->hasOverlay && st->fluid.id != 0 && st->fluid.amount > 0) {
    Fluid *fl = Fluid_Get(st->fluid.id);
    Rectangle src = ItemUV_ToSrcRect(ItemUV_FromTile(it->overlayTile));
    Color c = fl ? Fluid_Color(st->fluid.id) : WHITE;
    DrawTexturePro(Item_GetAtlasTexture(), src, dst, (Vector2){0, 0}, 0, c);
  }
  if (it->durability > 0 && st->durability > 0 &&
      st->durability <= it->durability &&
      (allowFullDurabilityBar || st->durability < it->durability)) {
    float frac = (float)st->durability / (float)it->durability;
    float by = dst.y + dst.height + 5.0f;
    DrawRectangle((int)dst.x, (int)by, (int)dst.width, 3,
                  (Color){30, 30, 30, 200});
    DrawRectangle((int)dst.x, (int)by, (int)(dst.width * frac), 3,
                  (Color){(unsigned char)(255 * (1.0f - frac)),
                          (unsigned char)(220 * frac), 40, 255});
  }
}

void DrawStackIcon(const ItemStack *st, float x, float y, float size,
                   bool allowFullDurabilityBar) {
  DrawStackIconEx(st, x, y, size, allowFullDurabilityBar, true);
}

void DrawStackIconSmooth(const ItemStack *st, float x, float y, float size,
                         bool allowFullDurabilityBar) {
  DrawStackIconEx(st, x, y, size, allowFullDurabilityBar, false);
}

void DrawStackIconPrepare(const ItemStack *st) {
  if (st == NULL || st->id == ITEM_NONE)
    return;
  Item *it = Item_Get(st->id);
  if (it == NULL || it->hasSlotIcon || it->blockId == 0)
    return;
  if (Block_IsConnectable(it->blockId) || !Block_HasSlotTex(it->blockId))
    (void)ItemPreview(it->blockId);
}

static Model Drop_GetItemModel(ItemId id) {
  static Model *models;
  static bool *loaded;
  if (id >= Item_Count())
    id = ITEM_NONE;
  if ((size_t)arrlen(models) <= (size_t)id) {
    size_t old = arrlenu(models);
    arrsetlen(models, (size_t)id + 1);
    arrsetlen(loaded, (size_t)id + 1);
    memset(&models[old], 0, sizeof(Model) * ((size_t)id + 1 - old));
    memset(&loaded[old], 0, sizeof(bool) * ((size_t)id + 1 - old));
  }
  if (loaded[id])
    return models[id];

  const float h = 0.15f;
  ItemUV uv = Item_GetIconUV(id);
  static const Vector3 corners[8] = {
      {-h, -h, 0}, {h, -h, 0},  {h, h, 0},  {-h, h, 0},
      {h, -h, 0},  {-h, -h, 0}, {-h, h, 0}, {h, h, 0},
  };
  const float uvs[8][2] = {{uv.u0, uv.v1}, {uv.u1, uv.v1}, {uv.u1, uv.v0},
                           {uv.u0, uv.v0}, {uv.u0, uv.v1}, {uv.u1, uv.v1},
                           {uv.u1, uv.v0}, {uv.u0, uv.v0}};
  static const Vector3 normals[8] = {
      {0, 0, 1},  {0, 0, 1},  {0, 0, 1},  {0, 0, 1},
      {0, 0, -1}, {0, 0, -1}, {0, 0, -1}, {0, 0, -1},
  };

  Mesh mesh = {0};
  mesh.vertexCount = 8;
  mesh.triangleCount = 4;
  mesh.vertices = malloc(8 * 3 * sizeof(float));
  mesh.normals = malloc(8 * 3 * sizeof(float));
  mesh.texcoords = malloc(8 * 2 * sizeof(float));
  mesh.indices = malloc(4 * 3 * sizeof(unsigned short));
  for (int i = 0; i < 8; i++) {
    mesh.vertices[i * 3 + 0] = corners[i].x;
    mesh.vertices[i * 3 + 1] = corners[i].y;
    mesh.vertices[i * 3 + 2] = corners[i].z;
    mesh.normals[i * 3 + 0] = normals[i].x;
    mesh.normals[i * 3 + 1] = normals[i].y;
    mesh.normals[i * 3 + 2] = normals[i].z;
    mesh.texcoords[i * 2 + 0] = uvs[i][0];
    mesh.texcoords[i * 2 + 1] = uvs[i][1];
  }
  mesh.indices[0] = 0;
  mesh.indices[1] = 1;
  mesh.indices[2] = 2;
  mesh.indices[3] = 0;
  mesh.indices[4] = 2;
  mesh.indices[5] = 3;
  mesh.indices[6] = 4;
  mesh.indices[7] = 5;
  mesh.indices[8] = 6;
  mesh.indices[9] = 4;
  mesh.indices[10] = 6;
  mesh.indices[11] = 7;

  UploadMesh(&mesh, false);
  Model model = LoadModelFromMesh(mesh);
  model.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture =
      Item_GetAtlasTexture();
  models[id] = model;
  loaded[id] = true;
  return model;
}

void DrawItemWorld(const ItemStack *st, Camera3D camera, Vector3 pos,
                   float rot) {
  (void)camera;
  if (st == NULL || st->id == ITEM_NONE)
    return;
  Item *it = Item_Get(st->id);
  if (it->blockId != 0) {
    DrawModelEx(Drop_GetBlockModel(it->blockId), pos, (Vector3){0, 1, 0}, rot,
                (Vector3){1, 1, 1}, WHITE);
  } else {
    DrawModelEx(Drop_GetItemModel(st->id), pos, (Vector3){0, 1, 0}, rot,
                (Vector3){1, 1, 1}, WHITE);
  }
}

bool GuiSlot_Fluid(GuiSlot *slot, FluidStack *out, U128 *capacity) {
  if (slot == NULL)
    return false;
  FluidStack fs = {0, 0};
  U128 cap = slot->fluidCapacity;
  if (slot->flags & GUI_SLOT_FLAG_FLUID_LIST) {
    if (slot->fluidEntry == FLUID_NONE) {
      if (out)
        *out = fs;
      if (capacity)
        *capacity = cap;
      return false;
    }
    fs.id = slot->fluidEntry;
    fs.amount = 1;
  } else if (slot->flags & GUI_SLOT_FLAG_FLUID_TANK) {
    if (slot->world) {
      FluidCapability fc = {slot->world, slot->wx, slot->wy, slot->wz, 0};
      FluidCap_Get(&fc, slot->fluidTank, &fs, &cap);
    } else if (slot->ghostFluid.amount > 0) {
      fs = slot->ghostFluid;
    }
    if (cap == 0)
      cap = slot->fluidCapacity;
  } else {
    return false;
  }
  if (out)
    *out = fs;
  if (capacity)
    *capacity = cap;
  return fs.id != FLUID_NONE && fs.amount > 0;
}

static void DrawFluidTexture(FluidId id, Rectangle dst) {
  Texture2D tex = Fluid_Texture(id);
  if (tex.id == 0)
    return;
  int frameH = 16;
  int frames = tex.height / frameH;
  if (frames <= 0)
    frames = 1;
  int frame = 0;
  if (frames > 1) {
    int cycle = frames * 2 - 2;
    int t = ((int)(GetTime() * 8.0)) % cycle;
    frame = t < frames ? t : cycle - t;
  }
  Rectangle src = {0, (float)(frame * frameH), (float)tex.width, (float)frameH};
  DrawTexturePro(tex, src, dst, (Vector2){0, 0}, 0, WHITE);
}

void DrawFluidIcon(FluidId id, Rectangle dst) { DrawFluidTexture(id, dst); }

static bool SearchContainsCI(const char *hay, const char *needle) {
  if (needle == NULL || needle[0] == '\0')
    return true;
  if (hay == NULL)
    return false;
  size_t nl = strlen(needle);
  for (const char *p = hay; *p; p++) {
    size_t i = 0;
    while (i < nl && p[i] != '\0' &&
           tolower((unsigned char)p[i]) == tolower((unsigned char)needle[i]))
      i++;
    if (i == nl)
      return true;
  }
  return false;
}

static bool SearchTokensMatch(const char *hay, const char *needle) {
  const char *p = needle;
  while (*p != '\0') {
    while (*p == ' ' || *p == '\t')
      p++;
    if (*p == '\0')
      break;
    const char *start = p;
    while (*p != '\0' && *p != ' ' && *p != '\t')
      p++;
    size_t len = (size_t)(p - start);
    bool found = false;
    for (const char *h = hay; *h != '\0' && !found; h++) {
      size_t i = 0;
      while (i < len && h[i] != '\0' &&
             tolower((unsigned char)h[i]) == tolower((unsigned char)start[i]))
        i++;
      found = i == len;
    }
    if (!found)
      return false;
  }
  return true;
}

static bool SearchIsSubsequence(const char *hay, const char *needle) {
  size_t ni = 0;
  for (const char *h = hay; *h != '\0' && needle[ni] != '\0'; h++)
    if (tolower((unsigned char)*h) == tolower((unsigned char)needle[ni]))
      ni++;
  return needle[ni] == '\0';
}

int Search_MatchRank(const char *hay, const char *needle) {
  while (needle != NULL && (*needle == ' ' || *needle == '\t'))
    needle++;
  if (needle == NULL || needle[0] == '\0')
    return 2;
  if (hay == NULL)
    return -1;
  size_t n = strlen(needle);
  size_t h = strlen(hay);
  if (h == n) {
    size_t i = 0;
    while (i < n &&
           tolower((unsigned char)hay[i]) == tolower((unsigned char)needle[i]))
      i++;
    if (i == n)
      return 0;
  }
  if (h > n) {
    size_t i = 0;
    while (i < n &&
           tolower((unsigned char)hay[i]) == tolower((unsigned char)needle[i]))
      i++;
    if (i == n)
      return 1;
  }
  if (SearchContainsCI(hay, needle) || SearchTokensMatch(hay, needle))
    return 2;
  if (SearchIsSubsequence(hay, needle))
    return 3;
  return -1;
}

static bool GuiSlotMatchesSearch(GuiSlot *s, const char *needle) {
  if (s == NULL)
    return false;
  if (s->flags & GUI_SLOT_FLAG_FLUID_TANK) {
    FluidStack fs = {0, 0};
    U128 cap = 0;
    GuiSlot_Fluid(s, &fs, &cap);
    if (fs.id == FLUID_NONE || fs.amount == 0)
      return false;
    Fluid *fl = Fluid_Get(fs.id);
    const char *name =
        fl != NULL ? (fl->displayName != NULL ? fl->displayName : fl->name)
                   : NULL;
    return Search_MatchRank(name, needle) >= 0;
  }
  ItemStack st = Gui_GetSlotStack(s);
  if (st.count == 0 || st.id == ITEM_NONE)
    return false;
  Item *it = Item_Get(st.id);
  return it != NULL && Search_MatchRank(it->name, needle) >= 0;
}

void Gui_AddSearchBox(GuiScreen *screen, const GuiLayout *l) {
  if (screen == NULL || l == NULL)
    return;
  screen->showSearch = true;
  float w = 150.0f, h = 20.0f;
  screen->searchRect =
      (Rectangle){(float)(l->panelX + l->panelW) - w - (float)l->pad,
                  (float)l->panelY + (float)l->pad, w, h};
}

static void FormatScaled(char *buf, int cap, U128 v, const char *suffix) {
  static const char *const tiers[] = {"", "k", "M", "G", "T", "P", "E"};
  if (cap <= 0)
    return;
  int ti = 0;
  int tierCount = (int)(sizeof(tiers) / sizeof(tiers[0]));
  U128 div = 1;
  while (ti < tierCount - 1 && v >= div * 1000) {
    div *= 1000;
    ti++;
  }
  if (v >= div * 1000) {
    int digits = 0;
    U128 t = v;
    while (t >= 10) {
      t /= 10;
      digits++;
    }
    U128 scale = 1;
    for (int i = 0; i < digits - 1; i++)
      scale *= 10;
    U128 sig = v / scale;
    snprintf(buf, (size_t)cap, "%llu.%llue%d%s%s",
             (unsigned long long)(sig / 10), (unsigned long long)(sig % 10),
             digits, tiers[ti], suffix);
    return;
  }
  U128 whole = v / div;
  U128 rem = v % div;
  if (whole >= 100 || rem == 0) {
    snprintf(buf, (size_t)cap, "%llu%s%s", (unsigned long long)whole,
             tiers[ti], suffix);
  } else if (whole >= 10) {
    U128 d1 = (rem * 10) / div;
    snprintf(buf, (size_t)cap, "%llu.%llu%s%s", (unsigned long long)whole,
             (unsigned long long)d1, tiers[ti], suffix);
  } else {
    U128 d2 = (rem * 100) / div;
    snprintf(buf, (size_t)cap, "%llu.%02llu%s%s", (unsigned long long)whole,
             (unsigned long long)d2, tiers[ti], suffix);
  }
}

void FormatCount(char *buf, int cap, U128 v) {
  static const char *const suffixes[] = {"K",  "M",  "B",  "T",  "Qa", "Qi",
                                         "Sx", "Sp", "Oc", "No", "Dc"};
  if (cap <= 0)
    return;
  if (v < 1000) {
    U128_Format(buf, cap, v);
    return;
  }
  int tiers = (int)(sizeof(suffixes) / sizeof(suffixes[0]));
  U128 div = 1000;
  int si = 0;
  while (si < tiers - 1 && v >= div * 1000) {
    div *= 1000;
    si++;
  }
  if (v >= div * 1000) {
    int digits = 0;
    U128 t = v;
    while (t >= 10) {
      t /= 10;
      digits++;
    }
    int exp10 = digits;
    U128 scale = 1;
    for (int i = 0; i < exp10 - 1; i++)
      scale *= 10;
    U128 sig = v / scale;
    snprintf(buf, (size_t)cap, "%llu.%llue+%d", (unsigned long long)(sig / 10),
             (unsigned long long)(sig % 10), exp10);
    return;
  }
  U128 whole = v / div;
  U128 rem = v % div;
  if (whole >= 100) {
    snprintf(buf, (size_t)cap, "%llu%s", (unsigned long long)whole,
             suffixes[si]);
  } else if (whole >= 10) {
    U128 d1 = (rem * 10) / div;
    snprintf(buf, (size_t)cap, "%llu.%llu%s", (unsigned long long)whole,
             (unsigned long long)d1, suffixes[si]);
  } else {
    U128 d2 = (rem * 100) / div;
    snprintf(buf, (size_t)cap, "%llu.%02llu%s", (unsigned long long)whole,
             (unsigned long long)d2, suffixes[si]);
  }
}

void FormatFluidAmount(char *buf, int cap, U128 mb) {
  static const char *const suffixes[] = {"mB", "B", "kB", "MB", "GB", "TB", "PB", "EB"};
  if (cap <= 0)
    return;
  int tiers = (int)(sizeof(suffixes) / sizeof(suffixes[0]));
  U128 div = 1;
  int si = 0;
  while (si < tiers - 1 && mb >= div * 1000) {
    div *= 1000;
    si++;
  }
  if (mb >= div * 1000) {
    int digits = 0;
    U128 t = mb;
    while (t >= 10) {
      t /= 10;
      digits++;
    }
    U128 scale = 1;
    for (int i = 0; i < digits - 1; i++)
      scale *= 10;
    U128 sig = mb / scale;
    snprintf(buf, (size_t)cap, "%llu.%llue%d%s",
             (unsigned long long)(sig / 10), (unsigned long long)(sig % 10),
             digits, suffixes[si]);
    return;
  }
  U128 whole = mb / div;
  U128 rem = mb % div;
  if (whole >= 100 || rem == 0) {
    snprintf(buf, (size_t)cap, "%llu%s", (unsigned long long)whole, suffixes[si]);
  } else if (whole >= 10) {
    U128 d1 = (rem * 10) / div;
    snprintf(buf, (size_t)cap, "%llu.%llu%s", (unsigned long long)whole,
             (unsigned long long)d1, suffixes[si]);
  } else {
    U128 d2 = (rem * 100) / div;
    snprintf(buf, (size_t)cap, "%llu.%02llu%s", (unsigned long long)whole,
             (unsigned long long)d2, suffixes[si]);
  }
}

void GuiScreen_Draw(GuiScreen *screen, ItemStack *cursor) {
  Rectangle panel = {(float)screen->panelX, (float)screen->panelY,
                     (float)screen->panelW, (float)screen->panelH};
  bool rightItemList = (screen->screenKind == GUI_SCREEN_KIND_ITEMS ||
                        screen->screenKind == GUI_SCREEN_KIND_BOOKMARKS);
  if (!rightItemList)
    Ui_DrawPanel(UI_PANEL_MAIN, panel, WHITE);
  Vector2 mouse = GetMousePosition();

  for (int i = 0; i < screen->slotCount; i++) {
    GuiSlot *s = &screen->slots[i];
    Rectangle view = GuiSlotViewRect(screen, s);
    bool clip = s->scrolled && screen->hasScrollArea;
    if (clip && (view.y + view.height <= screen->scrollRect.y ||
                 view.y >= screen->scrollRect.y + screen->scrollRect.height ||
                 view.x + view.width <= screen->scrollRect.x ||
                 view.x >= screen->scrollRect.x + screen->scrollRect.width))
      continue;
    int x = (int)view.x, y = (int)view.y, w = (int)view.width,
        h = (int)view.height;
    bool hot = GuiSlotHoverable(screen, s, mouse);
    if (clip) {
      guiClipRect = screen->scrollRect;
      guiClipActive = true;
      BeginScissorMode((int)screen->scrollRect.x, (int)screen->scrollRect.y,
                       (int)screen->scrollRect.width,
                       (int)screen->scrollRect.height);
    }
    ItemStack drawStack = Gui_GetSlotStack(s);
    bool hasContent = (s->flags & GUI_SLOT_FLAG_FLUID_LIST) != 0
                          ? s->fluidEntry != FLUID_NONE
                          : drawStack.id != ITEM_NONE && drawStack.count > 0;
    if ((s->flags & GUI_SLOT_FLAG_ITEM_LIST) == 0 || (hot && hasContent)) {
      Color tint = (s->flags & GUI_SLOT_FLAG_INFO) ? WHITE : Ui_Tint(hot);
      Ui_DrawPanel((s->flags & GUI_SLOT_FLAG_FLUID_TANK) ? UI_PANEL_FLUID_SLOT
                                                         : UI_PANEL_SLOT,
                   view, tint);
      if ((s->flags & GUI_SLOT_FLAG_OUTPUT) != 0)
        DrawRectangle(x + 2, y + 2, w - 4, h - 4, (Color){60, 70, 60, 90});
      if (hot)
        DrawRectangleLinesEx(view, 1.0f, YELLOW);
    }
    ItemStack *draw = &drawStack;
    bool ghostDraw = false;
    bool hintDraw = false;
    if (draw->count == 0 && s->ghost.count > 0) {
      draw = &s->ghost;
      if (s->flags & GUI_SLOT_FLAG_GHOST)
        ghostDraw = true;
      else
        hintDraw = true;
    }
    if (s->flags & GUI_SLOT_FLAG_FLUID_TANK) {
      FluidStack fs = {0, 0};
      U128 cap = 0;
      GuiSlot_Fluid(s, &fs, &cap);
      if (fs.amount > 0) {
        Fluid *fl = Fluid_Get(fs.id);
        int innerH = h - 8;
        int fillH = innerH;
        if (s->world != NULL && cap > 0 && fs.amount < cap) {
          fillH = (int)((double)innerH * ((double)fs.amount / (double)cap));
          if (fillH < 2)
            fillH = 2;
        }
        Rectangle dst = {(float)x + 4, (float)(y + 4 + (innerH - fillH)),
                         (float)(w - 8), (float)fillH};
        if (fl && Fluid_Texture(fs.id).id != 0)
          DrawFluidTexture(fs.id, dst);
        else
          DrawRectangleRec(dst, (Color){60, 120, 200, 220});
        char amt[64];
        U128 whole = fs.amount / 1000;
        U128 frac = fs.amount % 1000;
        char num[48];
        U128_Format(num, sizeof(num), whole);
        if (frac == 0) {
          snprintf(amt, sizeof(amt), "%sB", num);
        } else {
          char fracBuf[8];
          snprintf(fracBuf, sizeof(fracBuf), "%03llu", (unsigned long long)(uint64_t)frac);
          int flen = 3;
          while (flen > 1 && fracBuf[flen - 1] == '0') flen--;
          fracBuf[flen] = '\0';
          snprintf(amt, sizeof(amt), "%s.%sB", num, fracBuf);
        }
        float fsiz = Ui_Scale(20);
        Vector2 ts = MeasureTextEx(Ui_Font(), amt, fsiz, 0);
        DrawTextEx(Ui_Font(), amt,
                   (Vector2){(float)x + ((float)w - ts.x) * 0.5f,
                             (float)(y + h - 2) - ts.y},
                   fsiz, 0, WHITE);
      }
      DrawRectangleLines(x + 4, y + 4, w - 8, h - 8, (Color){80, 80, 80, 180});
    } else if (draw != NULL && draw->count > 0) {
      if (s->flags & GUI_SLOT_FLAG_FLUID_LIST) {
        DrawFluidTexture(s->fluidEntry,
                         (Rectangle){(float)x + 4, (float)y + 4, (float)(w - 8),
                                     (float)(h - 8)});
        if (draw->count > 0 && screen->screenKind == 110) {
          char amt[64];
          FormatFluidAmount(amt, (int)sizeof(amt), draw->count);
          float tw = MeasureTextEx(Ui_Font(), amt, Ui_Scale(18), 0).x;
          DrawTextEx(Ui_Font(), amt,
                     (Vector2){(float)(x + w - 4) - tw, (float)(y + h - 16)},
                     Ui_Scale(18), 0, WHITE);
        }
      } else {
        if (hintDraw) {
          BeginScissorMode(x + 4, y + 4, w - 8, h - 8);
          DrawStackIcon(draw, (float)x + 4, (float)y + 4, (float)(w - 8),
                        false);
          EndScissorMode();
          if (clip)
            BeginScissorMode(
                (int)screen->scrollRect.x, (int)screen->scrollRect.y,
                (int)screen->scrollRect.width, (int)screen->scrollRect.height);
          DrawRectangle(x + 2, y + 2, w - 4, h - 4, (Color){18, 18, 18, 185});
        } else {
          DrawStackIcon(
              draw, (float)x + 4, (float)y + 4, (float)(w - 8),
              (s->flags & GUI_SLOT_FLAG_ITEM_LIST) == 0 &&
                  (s->worldBound || (s->flags & GUI_SLOT_FLAG_TAKE_ONLY) == 0));
          if (ghostDraw)
            DrawRectangle(x + 2, y + 2, w - 4, h - 4,
                          (Color){255, 255, 255, 40});
        }
        if (draw->count > 1) {
          char countText[48];
          FormatCount(countText, sizeof(countText), draw->count);
          float cfs = Ui_Scale(20);
          float tw = MeasureTextEx(Ui_Font(), countText, cfs, 0).x;
          while (tw > (float)(w - 8) && cfs > Ui_Scale(8)) {
            cfs -= Ui_Scale(1);
            tw = MeasureTextEx(Ui_Font(), countText, cfs, 0).x;
          }
          DrawTextEx(Ui_Font(), countText,
                     (Vector2){(float)(x + w - 4) - tw, (float)(y + h - 16)},
                     cfs, 0, WHITE);
        }
      }
    }
    if (s->cornerText != NULL && s->cornerText[0] != '\0') {
      float cfs = Ui_Scale(14);
      Vector2 cts = MeasureTextEx(Ui_Font(), s->cornerText, cfs, 0);
      DrawTextEx(Ui_Font(), s->cornerText,
                 (Vector2){(float)(x + w - 4) - cts.x, (float)y + 2}, cfs, 0,
                 WHITE);
    }
    if (screen->showSearch && screen->search[0] != '\0' && s->worldBound &&
        (s->flags & GUI_SLOT_FLAG_INFO) == 0) {
      if (GuiSlotMatchesSearch(s, screen->search))
        DrawRectangleLinesEx(
            (Rectangle){(float)x, (float)y, (float)w, (float)h}, 2,
            (Color){255, 200, 60, 255});
      else
        DrawRectangle(x, y, w, h, (Color){0, 0, 0, 150});
    }
    if (clip) {
      guiClipActive = false;
      EndScissorMode();
    }
    if (hot && s->onHover != NULL)
      s->onHover(s, screen, s->user);
  }

  if (screen->hasScrollArea && screen->scrollMax > 0) {
    float trackH = screen->scrollRect.height;
    float thumbH = trackH * trackH / (trackH + (float)screen->scrollMax);
    if (thumbH < 16.0f)
      thumbH = 16.0f;
    float t = (float)screen->scrollY / (float)screen->scrollMax;
    float thumbY = screen->scrollRect.y + t * (trackH - thumbH);
    DrawRectangle((int)(screen->scrollRect.x + screen->scrollRect.width - 6),
                  (int)thumbY, 4, (int)thumbH, (Color){180, 180, 180, 220});
  }

  if (screen->onDraw != NULL)
    screen->onDraw(screen, screen->ctx);

  GuiSlot *hotSlot = NULL;
  for (int i = 0; i < screen->slotCount; i++) {
    if (GuiSlotHoverable(screen, &screen->slots[i], mouse)) {
      hotSlot = &screen->slots[i];
      break;
    }
  }
  ItemStack hotStack =
      hotSlot != NULL ? Gui_GetSlotStack(hotSlot) : (ItemStack){0};

  if (hotSlot != NULL && (hotSlot->flags & GUI_SLOT_FLAG_FLUID_TANK)) {
    FluidStack fs = {0, 0};
    U128 cap = 0;
    GuiSlot_Fluid(hotSlot, &fs, &cap);
    const char *name = "Empty";
    char amtBuf[64];
    if (fs.id != FLUID_NONE && fs.amount > 0) {
      Fluid *fl = Fluid_Get(fs.id);
      name = (fl && fl->displayName) ? fl->displayName
             : (fl && fl->name)      ? fl->name
                                     : "Fluid";
    }
    snprintf(amtBuf, sizeof(amtBuf), "%u mB", (unsigned)fs.amount);
    int nameW = (int)Ui_MeasureTextMarkup(name, Ui_Scale(20));
    int tagsW = (int)Ui_MeasureTextMarkup(amtBuf, Ui_Scale(20));
    int boxW = (nameW > tagsW ? nameW : tagsW) + 8;
    int boxH = 44;
    int tx = (int)mouse.x + 12;
    int ty = (int)mouse.y - 16;
    const char *tooltipLines[2] = {name, amtBuf};
    const Color tooltipColors[2] = {WHITE, LIGHTGRAY};
    Gui_QueueTooltip(
        (Rectangle){(float)tx, (float)ty, (float)boxW, (float)boxH},
        tooltipLines, tooltipColors, 2);
  } else if (hotSlot != NULL && hotStack.count > 0 && hotStack.id != 0) {
    const char *name = "?";
    const char *lines[5];
    int lineCount = 0;
    char extra[96];
    extra[0] = 0;
    char durBuf[48];
    durBuf[0] = 0;
    char tagLine[192];
    tagLine[0] = 0;
    bool showTags = Input_ActionDown(INPUT_SHOW_TAGS);
    if (hotSlot->flags & GUI_SLOT_FLAG_FLUID_LIST) {
      Fluid *fl = Fluid_Get(hotSlot->fluidEntry);
      name = (fl && fl->displayName) ? fl->displayName
             : (fl && fl->name)      ? fl->name
                                     : "?";
      if (fl && fl->tooltip && fl->tooltip[0])
        lines[lineCount++] = fl->tooltip;
    } else {
      Item *it = Item_Get(hotStack.id);
      name = (it != NULL && it->displayName) ? it->displayName
             : (it && it->name)              ? it->name
                                             : "?";
      if (it && it->fluidCapacity > 0) {
        if (hotStack.fluid.id && hotStack.fluid.amount > 0) {
          Fluid *fl = Fluid_Get(hotStack.fluid.id);
          const char *fn = (fl && fl->displayName) ? fl->displayName
                           : (fl && fl->name)      ? fl->name
                                                   : "Fluid";
          snprintf(extra, sizeof(extra), "%s %u/%u mB", fn,
                   (unsigned)hotStack.fluid.amount,
                   (unsigned)it->fluidCapacity);
        } else {
          snprintf(extra, sizeof(extra), "Empty 0/%u mB",
                   (unsigned)it->fluidCapacity);
        }
        lines[lineCount++] = extra;
      }
      if (it && it->durability > 0) {
        snprintf(durBuf, sizeof(durBuf), "Durability: %u/%u",
                 (unsigned)(hotStack.durability != 0 ? hotStack.durability
                                                     : it->durability),
                 it->durability);
        lines[lineCount++] = durBuf;
      }
      if (showTags && it && it->tags && it->tags[0]) {
        snprintf(tagLine, sizeof(tagLine), "tags: %s", it->tags);
        lines[lineCount++] = tagLine;
      }
      if (it && it->tooltip && it->tooltip[0])
        lines[lineCount++] = it->tooltip;
    }
    const char *extraLines[GUI_TOOLTIP_EXTRA_LINES];
    int extraCount = 0;
    char extraBuf[GUI_TOOLTIP_EXTRA_BYTES];
    bool hasExtraText = false;
    if ((hotSlot->flags & GUI_SLOT_FLAG_BOOKMARK) && hotSlot->user != NULL) {
      snprintf(extraBuf, sizeof(extraBuf), "%s", (const char *)hotSlot->user);
      hasExtraText = true;
    } else if (Input_ModDown(INPUT_MOD_SHIFT) &&
               IS_PatternTooltipText(&hotStack, extraBuf, sizeof(extraBuf))) {
      hasExtraText = true;
    }
    if (hasExtraText) {
      char *ep = extraBuf;
      while (ep != NULL && *ep != '\0' &&
             extraCount < GUI_TOOLTIP_EXTRA_LINES) {
        char *nl = strchr(ep, '\n');
        if (nl != NULL)
          *nl = '\0';
        extraLines[extraCount++] = ep;
        ep = nl != NULL ? nl + 1 : NULL;
      }
    }
    int boxW = (int)Ui_MeasureTextMarkup(name, Ui_Scale(20));
    for (int i = 0; i < lineCount; i++) {
      int lw = (int)Ui_MeasureTextMarkup(lines[i], Ui_Scale(20));
      if (lw > boxW)
        boxW = lw;
    }
    for (int i = 0; i < extraCount; i++) {
      int lw = (int)Ui_MeasureTextMarkup(extraLines[i], Ui_Scale(20));
      if (lw > boxW)
        boxW = lw;
    }
    boxW += 8;
    int boxH = 22 + (lineCount + extraCount) * 18 + 4;
    int bx = (int)mouse.x + 30;
    int by = (int)mouse.y - 10;
    const char *tooltipLines[1 + 5 + GUI_TOOLTIP_EXTRA_LINES];
    Color tooltipColors[1 + 5 + GUI_TOOLTIP_EXTRA_LINES];
    int tooltipCount = 0;
    tooltipLines[tooltipCount] = name;
    tooltipColors[tooltipCount++] = WHITE;
    for (int i = 0; i < lineCount; i++) {
      tooltipLines[tooltipCount] = lines[i];
      tooltipColors[tooltipCount++] = LIGHTGRAY;
    }
    for (int i = 0; i < extraCount; i++) {
      tooltipLines[tooltipCount] = extraLines[i];
      tooltipColors[tooltipCount++] = LIGHTGRAY;
    }
    Gui_QueueTooltip(
        (Rectangle){(float)bx, (float)by, (float)boxW, (float)boxH},
        tooltipLines, tooltipColors, tooltipCount);
  }

  if (screen->showSearch) {
    Rectangle sr = screen->searchRect;
    int boxX = (int)sr.x, boxY = (int)sr.y, boxH = (int)sr.height;
    Color tint = Ui_Tint(screen->searchActive);
    Ui_DrawPanel(UI_PANEL_SEARCH, sr, tint);
    if (screen->searchActive)
      DrawRectangleLinesEx(sr, 2.0f, YELLOW);
    const char *placeholder =
        screen->searchPlaceholder != NULL ? screen->searchPlaceholder : "";
    const char *txt = screen->search[0] ? screen->search : placeholder;
    Vector2 tpos = {(float)(boxX + 4), (float)(boxY)-1};
    float tsize = Ui_Scale(boxH);
    if (screen->searchActive && screen->searchSelectAll && screen->search[0]) {
      float selW = MeasureTextEx(Ui_Font(), screen->search, tsize, 0).x;
      DrawRectangle((int)tpos.x, (int)tpos.y + 4, (int)selW,
                    (int)(tsize * 0.8f), (Color){60, 120, 200, 180});
    }
    if (txt[0] != '\0')
      DrawTextEx(Ui_Font(), txt, tpos, tsize, 0,
                 screen->search[0] ? WHITE : GRAY);
    if (screen->searchActive && !screen->searchSelectAll) {
      float tw = screen->search[0]
                     ? MeasureTextEx(Ui_Font(), screen->search, tsize, 0).x
                     : 0.0f;
      DrawRectangle((int)(tpos.x + tw + 2), (int)(tpos.y + tsize * 0.23f), 2,
                    (int)tsize / 1.5, WHITE);
    }
  }

  if (cursor != NULL && cursor->count > 0) {
    Vector2 m = mouse;
    DrawStackIcon(cursor, m.x - 16, m.y - 16, (float)(GUI_SLOT_SIZE - 8),
                  false);
    if (cursor->count > 1) {
      char countText[48];
      FormatCount(countText, sizeof(countText), cursor->count);
      float tw = MeasureTextEx(Ui_Font(), countText, Ui_Scale(20), 0).x;
      DrawTextEx(Ui_Font(), countText,
                 (Vector2){(float)((int)m.x + GUI_SLOT_SIZE - 21) - tw,
                           (float)((int)m.y + GUI_SLOT_SIZE) - 25},
                 Ui_Scale(20), 0, WHITE);
    }
  }
}
