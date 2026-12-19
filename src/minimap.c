#include "minimap.h"
#include "block.h"
#include "commands.h"
#include "game.h"
#include "gui.h"
#include "world.h"
#include "world_internal.h"
#include <limits.h>
#include <math.h>
#include <string.h>

#define MINIMAP_BLOCKS 128
#define MINIMAP_MIN_INTERVAL 0.15
#define MINIMAP_REFRESH_SECS 1.0
#define FULLMAP_BLOCKS 256
#define FULLMAP_REFRESH_SECS 2.0

static Image mapImage;
static Texture2D mapTex;
static bool mapReady;
static int mapCenterX;
static int mapCenterZ;
static double mapLastUpdate;

static Image fullImage;
static Texture2D fullTex;
static bool fullReady;
static bool fullDirty = true;
static double fullLastUpdate;
static bool mapOpen;

static Color Minimap_BlockColor(BlockId id) {
  const BlockType *bt = Block_GetType(id);
  const char *name = bt != NULL ? bt->name : NULL;
  if (name == NULL)
    return (Color){110, 110, 110, 255};
  if (strcmp(name, "Grass") == 0)
    return (Color){95, 159, 53, 255};
  if (strcmp(name, "Dirt") == 0)
    return (Color){134, 96, 67, 255};
  if (strcmp(name, "Stone") == 0)
    return (Color){128, 128, 128, 255};
  if (strcmp(name, "Cobblestone") == 0)
    return (Color){105, 105, 105, 255};
  if (strcmp(name, "Sand") == 0)
    return (Color){219, 206, 160, 255};
  if (strcmp(name, "Glass") == 0)
    return (Color){185, 225, 238, 255};
  if (strcmp(name, "Oak Leaves") == 0)
    return (Color){52, 105, 34, 255};
  if (strcmp(name, "Oak Log") == 0)
    return (Color){102, 81, 49, 255};
  if (strcmp(name, "Oak Planks") == 0)
    return (Color){177, 143, 89, 255};
  if (strstr(name, " Ore") != NULL) {
    if (strstr(name, "Coal") != NULL)
      return (Color){45, 45, 45, 255};
    if (strstr(name, "Iron") != NULL)
      return (Color){190, 152, 124, 255};
    if (strstr(name, "Copper") != NULL)
      return (Color){190, 105, 70, 255};
    if (strstr(name, "Gold") != NULL)
      return (Color){240, 205, 60, 255};
    if (strstr(name, "Diamond") != NULL)
      return (Color){110, 230, 220, 255};
    if (strstr(name, "Emerald") != NULL)
      return (Color){60, 200, 90, 255};
    if (strstr(name, "Redstone") != NULL)
      return (Color){210, 30, 20, 255};
    if (strstr(name, "Lapis") != NULL)
      return (Color){50, 80, 190, 255};
    return (Color){140, 124, 105, 255};
  }
  if (strstr(name, "Leaves") != NULL)
    return (Color){52, 105, 34, 255};
  if (strstr(name, " Block") != NULL)
    return (Color){165, 165, 170, 255};
  return (Color){110, 110, 110, 255};
}

static void Minimap_RebuildInto(World *world, Image *image, int blocks, int pcx,
                                int pcz) {
  const Color unknown = {32, 32, 38, 255};
  Color *pixels = (Color *)(image->data);
  int half = blocks / 2;
  for (int mz = 0; mz < blocks; mz++) {
    int z = pcz - half + mz;
    int cz = ChunkCoord(z);
    int lz = LocalCoord(z);
    Chunk *chunk = NULL;
    int chunkX = INT_MIN;
    for (int mx = 0; mx < blocks; mx++) {
      int x = pcx - half + mx;
      int cx = ChunkCoord(x);
      if (cx != chunkX) {
        chunkX = cx;
        chunk = ChunkMap_Find(world, cx, cz);
        if (chunk != NULL && chunk->state == CHUNK_QUEUED)
          chunk = NULL;
      }
      BlockId top = BLOCK_AIR;
      if (chunk != NULL) {
        int lx = LocalCoord(x);
        for (int ly = WORLD_HEIGHT - 1; ly >= 0; ly--) {
          BlockId id = (BlockId)chunk->blocks[lx][ly][lz];
          if (id != BLOCK_AIR && Block_GetType(id)->solid) {
            top = id;
            break;
          }
        }
      }
      pixels[mz * blocks + mx] =
          top != BLOCK_AIR ? Minimap_BlockColor(top) : unknown;
    }
  }
}

bool Minimap_IsOpen(void) { return mapOpen; }

Rectangle Minimap_Rect(GameState *game) {
  float size = Ui_Scale(192);
  return (Rectangle){(float)game->w - size - 12.0f, 12.0f, size, size};
}

bool Minimap_Update(GameState *game) {
  if (mapOpen) {
    if (IsKeyPressed(KEY_M) || IsKeyPressed(KEY_ESCAPE)) {
      mapOpen = false;
      fullDirty = true;
      return true;
    }
    return false;
  }
  if (game->invOpen || game->guiOpen || game->paused || game->guiSearchActive ||
      Commands_IsOpen())
    return false;
  if (IsKeyPressed(KEY_M)) {
    mapOpen = true;
    fullDirty = true;
  }
  return false;
}

static void Minimap_DrawFullscreen(GameState *game, int pcx, int pcz,
                                   double now) {
  if (!fullReady) {
    fullImage =
        GenImageColor(FULLMAP_BLOCKS, FULLMAP_BLOCKS, (Color){32, 32, 38, 255});
    fullTex = LoadTextureFromImage(fullImage);
    SetTextureFilter(fullTex, TEXTURE_FILTER_POINT);
    fullReady = true;
    fullLastUpdate = -1.0;
  }
  if (fullDirty || now - fullLastUpdate >= FULLMAP_REFRESH_SECS) {
    Minimap_RebuildInto(&game->world, &fullImage, FULLMAP_BLOCKS, pcx, pcz);
    UpdateTexture(fullTex, fullImage.data);
    fullLastUpdate = now;
    fullDirty = false;
  }
  DrawRectangle(0, 0, game->w, game->h, (Color){8, 8, 10, 255});
  float dim = (float)(game->w < game->h ? game->w : game->h);
  float size = dim - Ui_Scale(48);
  if (size < 64.0f)
    size = dim;
  float x = ((float)game->w - size) * 0.5f;
  float y = ((float)game->h - size) * 0.5f;
  DrawTexturePro(
      fullTex, (Rectangle){0, 0, (float)FULLMAP_BLOCKS, (float)FULLMAP_BLOCKS},
      (Rectangle){x, y, size, size}, (Vector2){0, 0}, 0.0f, WHITE);
  DrawRectangleLinesEx((Rectangle){x, y, size, size}, 1,
                       (Color){170, 170, 170, 255});
  float cx = x + size * 0.5f;
  float cy = y + size * 0.5f;
  float r = Ui_Scale(5);
  DrawCircle((int)cx, (int)cy, r + 1.5f, (Color){0, 0, 0, 255});
  DrawCircle((int)cx, (int)cy, r, WHITE);
  const char *hint = "M / Esc to close";
  float fontSize = Ui_Scale(20);
  float hw = MeasureTextEx(Ui_Font(), hint, fontSize, 0).x;
  float hy = y + size + 6.0f;
  if (hy + fontSize <= (float)game->h)
    DrawTextEx(Ui_Font(), hint, (Vector2){x + (size - hw) * 0.5f, hy}, fontSize,
               0, (Color){200, 200, 200, 255});
}

void Minimap_Draw(GameState *game) {
  int pcx = (int)floorf(game->player.camera.position.x);
  int pcz = (int)floorf(game->player.camera.position.z);
  double now = GetTime();
  if (mapOpen) {
    Minimap_DrawFullscreen(game, pcx, pcz, now);
    return;
  }
  if (game->invOpen || game->guiOpen || game->paused)
    return;
  if (!mapReady) {
    mapImage =
        GenImageColor(MINIMAP_BLOCKS, MINIMAP_BLOCKS, (Color){32, 32, 38, 255});
    mapTex = LoadTextureFromImage(mapImage);
    SetTextureFilter(mapTex, TEXTURE_FILTER_POINT);
    mapReady = true;
    mapCenterX = pcx;
    mapCenterZ = pcz;
    mapLastUpdate = -1.0;
  }
  bool centerChanged = pcx != mapCenterX || pcz != mapCenterZ;
  if ((centerChanged && now - mapLastUpdate >= MINIMAP_MIN_INTERVAL) ||
      now - mapLastUpdate >= MINIMAP_REFRESH_SECS) {
    Minimap_RebuildInto(&game->world, &mapImage, MINIMAP_BLOCKS, pcx, pcz);
    UpdateTexture(mapTex, mapImage.data);
    mapCenterX = pcx;
    mapCenterZ = pcz;
    mapLastUpdate = now;
  }
  float size = Ui_Scale(192);
  Rectangle mapRect = Minimap_Rect(game);
  float x = mapRect.x;
  float y = mapRect.y;
  DrawRectangle((int)x, (int)y, (int)size, (int)size, (Color){0, 0, 0, 190});
  DrawTexturePro(
      mapTex, (Rectangle){0, 0, (float)MINIMAP_BLOCKS, (float)MINIMAP_BLOCKS},
      (Rectangle){x, y, size, size}, (Vector2){0, 0}, 0.0f, WHITE);
  DrawRectangleLinesEx((Rectangle){x, y, size, size}, 1,
                       (Color){170, 170, 170, 255});
  float cx = x + size * 0.5f;
  float cy = y + size * 0.5f;
  float r = Ui_Scale(4);
  DrawCircle((int)cx, (int)cy, r + 1.5f, (Color){0, 0, 0, 255});
  DrawCircle((int)cx, (int)cy, r, WHITE);
}

void Minimap_Shutdown(void) {
  if (mapReady) {
    UnloadTexture(mapTex);
    UnloadImage(mapImage);
    mapReady = false;
  }
  if (fullReady) {
    UnloadTexture(fullTex);
    UnloadImage(fullImage);
    fullReady = false;
  }
  mapOpen = false;
}
