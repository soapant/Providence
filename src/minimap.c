#include "minimap.h"
#include "block.h"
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

static Image mapImage;
static Texture2D mapTex;
static bool mapReady;
static int mapCenterX;
static int mapCenterZ;
static double mapLastUpdate;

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

static void Minimap_Rebuild(World *world, int pcx, int pcz) {
  const Color unknown = {32, 32, 38, 255};
  Color *pixels = (Color *)(mapImage.data);
  int half = MINIMAP_BLOCKS / 2;
  for (int mz = 0; mz < MINIMAP_BLOCKS; mz++) {
    int z = pcz - half + mz;
    int cz = ChunkCoord(z);
    int lz = LocalCoord(z);
    Chunk *chunk = NULL;
    int chunkX = INT_MIN;
    for (int mx = 0; mx < MINIMAP_BLOCKS; mx++) {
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
      pixels[mz * MINIMAP_BLOCKS + mx] =
          top != BLOCK_AIR ? Minimap_BlockColor(top) : unknown;
    }
  }
}

void Minimap_Draw(GameState *game) {
  if (game->invOpen || game->guiOpen || game->paused)
    return;
  int pcx = (int)floorf(game->player.camera.position.x);
  int pcz = (int)floorf(game->player.camera.position.z);
  double now = GetTime();
  if (!mapReady) {
    mapImage = GenImageColor(MINIMAP_BLOCKS, MINIMAP_BLOCKS,
                             (Color){32, 32, 38, 255});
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
    Minimap_Rebuild(&game->world, pcx, pcz);
    UpdateTexture(mapTex, mapImage.data);
    mapCenterX = pcx;
    mapCenterZ = pcz;
    mapLastUpdate = now;
  }
  float size = Ui_Scale(192);
  float x = (float)game->w - size - 12.0f;
  float y = 12.0f;
  DrawRectangle((int)x, (int)y, (int)size, (int)size, (Color){0, 0, 0, 190});
  DrawTexturePro(mapTex,
                 (Rectangle){0, 0, (float)MINIMAP_BLOCKS,
                             (float)MINIMAP_BLOCKS},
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
  if (!mapReady)
    return;
  UnloadTexture(mapTex);
  UnloadImage(mapImage);
  mapReady = false;
}
