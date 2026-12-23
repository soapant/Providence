#include "minimap.h"
#include "block.h"
#include "commands.h"
#include "game.h"
#include "input.h"
#include "gui.h"
#include "world.h"
#include "world_internal.h"
#include "platform.h"
#include <limits.h>
#include <math.h>
#include <string.h>

#define MINIMAP_BLOCKS 128
#define MINIMAP_MIN_INTERVAL 0.25
#define FULLMAP_BLOCKS 256
#define FULLMAP_REFRESH_SECS 2.0

static Image mapImage;
static Texture2D mapTex;
static bool mapReady;
static int mapCenterX;
static int mapCenterZ;
static double mapLastUpdate;
static uint64_t mapLastEdits;
static int mapLastChunks = -1;

static Image fullImage;
static Texture2D fullTex;
static bool fullReady;
static bool fullDirty = true;
static double fullLastUpdate;
static float fullZoom = 1.0f;
static float fullPanX;
static float fullPanY;
static bool fullPanning;
static Vector2 fullLastMouse;
static int fullPrevRenderDistance = -1;
static bool mapOpen;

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
          top != BLOCK_AIR ? Block_GetMapColor(top) : unknown;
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
    if (Input_ActionPressed(INPUT_MAP) || Input_ActionPressed(INPUT_CANCEL)) {
      mapOpen = false;
      fullDirty = true;
      if (fullPrevRenderDistance >= 0) {
        game->world.render_distance = fullPrevRenderDistance;
        game->world.hasPlayerChunk = false;
        fullPrevRenderDistance = -1;
      }
      DisableCursor();
      GetMouseDelta();
      game->skipMouseDelta = true;
      return true;
    }
    return false;
  }
  if (game->invOpen || game->guiOpen || game->paused || game->guiSearchActive ||
      Commands_IsOpen())
    return false;
  if (Input_ActionPressed(INPUT_MAP)) {
    mapOpen = true;
    fullDirty = true;
    fullZoom = 1.0f;
    fullPanX = 0.0f;
    fullPanY = 0.0f;
    fullPanning = false;
    fullLastMouse = GetMousePosition();
    if (fullPrevRenderDistance < 0) {
      fullPrevRenderDistance = game->world.render_distance;
      int need = FULLMAP_BLOCKS / (2 * CHUNK_SIZE) + 1;
      if (game->world.render_distance < need) {
        game->world.render_distance = need;
        game->world.hasPlayerChunk = false;
      }
    }
    EnableCursor();
    GetMouseDelta();
    game->skipMouseDelta = true;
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
  Vector2 mouse = GetMousePosition();
  float wheel = Ui_WheelMove();
  if (wheel != 0.0f) {
    float oldZoom = fullZoom;
    fullZoom *= 1.0f + wheel * 0.1f;
    if (fullZoom < 0.4f)
      fullZoom = 0.4f;
    if (fullZoom > 8.0f)
      fullZoom = 8.0f;
    float mx = mouse.x - (float)game->w * 0.5f - fullPanX;
    float my = mouse.y - (float)game->h * 0.5f - fullPanY;
    fullPanX -= mx * (fullZoom / oldZoom - 1.0f);
    fullPanY -= my * (fullZoom / oldZoom - 1.0f);
  }
  if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
    fullPanning = true;
  if (!IsMouseButtonDown(MOUSE_BUTTON_LEFT))
    fullPanning = false;
  if (fullPanning) {
    fullPanX += mouse.x - fullLastMouse.x;
    fullPanY += mouse.y - fullLastMouse.y;
  }
  fullLastMouse = mouse;

  float base = (float)(game->w > game->h ? game->w : game->h);
  float size = base * fullZoom;
  Rectangle dst = {(float)game->w * 0.5f + fullPanX - size * 0.5f,
                   (float)game->h * 0.5f + fullPanY - size * 0.5f, size, size};
  DrawTexturePro(
      fullTex, (Rectangle){0, 0, (float)FULLMAP_BLOCKS, (float)FULLMAP_BLOCKS},
      dst, (Vector2){0, 0}, 0.0f, WHITE);
  float cx = dst.x + dst.width * 0.5f;
  float cy = dst.y + dst.height * 0.5f;
  float r = Ui_Scale(5);
  DrawCircle((int)cx, (int)cy, r + 1.5f, (Color){0, 0, 0, 255});
  DrawCircle((int)cx, (int)cy, r, WHITE);
  const char *hint = "M / Esc to close";
  float fontSize = Ui_Scale(20);
  float hw = MeasureTextEx(Ui_Font(), hint, fontSize, 0).x;
  DrawTextEx(Ui_Font(), hint,
             (Vector2){(float)game->w * 0.5f - hw * 0.5f,
                       (float)game->h - fontSize - 8.0f},
             fontSize, 0, (Color){200, 200, 200, 255});
}

void Minimap_FormatTime(char *out, size_t cap, double seconds) {
  if (out == NULL || cap == 0)
    return;
  if (seconds < 0 || !isfinite(seconds))
    seconds = 0;
  uint64_t total = (uint64_t)seconds;
  uint64_t hours = total / 3600;
  uint64_t minutes = (total / 60) % 60;
  uint64_t secs = total % 60;
  snprintf(out, cap, "%02llu:%02llu:%02llu", (unsigned long long)hours,
           (unsigned long long)minutes, (unsigned long long)secs);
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
  bool editsChanged = game->world.editCounter != mapLastEdits;
  bool chunksChanged = game->world.count != mapLastChunks;
  if ((centerChanged || editsChanged || chunksChanged) &&
      now - mapLastUpdate >= MINIMAP_MIN_INTERVAL) {
    uint64_t start = Platform_NowMicros();
    Minimap_RebuildInto(&game->world, &mapImage, MINIMAP_BLOCKS, pcx, pcz);
    UpdateTexture(mapTex, mapImage.data);
    game->debugMapMs = (float)(Platform_NowMicros() - start) / 1000.0f;
    mapCenterX = pcx;
    mapCenterZ = pcz;
    mapLastEdits = game->world.editCounter;
    mapLastChunks = game->world.count;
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

  char tickText[32];
  char realText[32];
  char line[64];
  Minimap_FormatTime(tickText, sizeof(tickText),
                     (double)game->world.playTicks / (double)TICK_HZ);
  Minimap_FormatTime(realText, sizeof(realText),
                     World_RealPlaySeconds(&game->world));
  float fontSize = Ui_Scale(20);
  float lineH = fontSize + Ui_Scale(6);
  for (int i = 0; i < 2; i++) {
    snprintf(line, sizeof(line), "%s %s", i == 0 ? "PlayTime" : "Real Playtime",
             i == 0 ? tickText : realText);
    Vector2 ts = MeasureTextEx(Ui_Font(), line, fontSize, 0);
    DrawTextEx(Ui_Font(), line,
               (Vector2){x - Ui_Scale(10) - ts.x, y + (float)i * lineH},
               fontSize, 0, WHITE);
  }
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
