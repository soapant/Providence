#include "region_select.h"
#include "game.h"
#include "input.h"
#include "world.h"
#include "deps/raylib.h"

static bool selectActive;
static bool dragging;
static int cornerX, cornerY, cornerZ;
static BlockRegion current;
static bool hasCurrent;
static RegionSelectFn doneFn;
static void *doneUser;
static BlockRegion preview;
static bool hasPreview;
static bool clickMode;
static bool clickLocked;
static bool clickIgnoreRight;
static bool clickUseNormal;

BlockRegion Region_FromCorners(int ax, int ay, int az, int bx, int by, int bz) {
  BlockRegion r = {ax < bx ? ax : bx, ay < by ? ay : by, az < bz ? az : bz,
                   ax > bx ? ax : bx, ay > by ? ay : by, az > bz ? az : bz};
  return r;
}

bool Region_Contains(BlockRegion r, int x, int y, int z) {
  return x >= r.minX && x <= r.maxX && y >= r.minY && y <= r.maxY &&
         z >= r.minZ && z <= r.maxZ;
}

uint64_t Region_Volume(BlockRegion r) {
  return (uint64_t)(r.maxX - r.minX + 1) * (uint64_t)(r.maxY - r.minY + 1) *
         (uint64_t)(r.maxZ - r.minZ + 1);
}

uint64_t Region_ForEachBlock(World *world, BlockRegion r, RegionBlockFn fn,
                             void *user) {
  if (world == NULL)
    return 0;
  int minY = r.minY < WORLD_HEIGHT_BASE ? WORLD_HEIGHT_BASE : r.minY;
  int maxY = r.maxY >= WORLD_HEIGHT_BASE + WORLD_HEIGHT
                 ? WORLD_HEIGHT_BASE + WORLD_HEIGHT - 1
                 : r.maxY;
  uint64_t n = 0;
  for (int x = r.minX; x <= r.maxX; x++)
    for (int y = minY; y <= maxY; y++)
      for (int z = r.minZ; z <= r.maxZ; z++) {
        n++;
        if (fn != NULL)
          fn(x, y, z, (BlockId)World_GetBlock(world, x, y, z), user);
      }
  return n;
}

int Region_CollectBlocks(World *world, BlockRegion r, BlockId *out, int max,
                         bool skipAir) {
  if (world == NULL || out == NULL || max <= 0)
    return 0;
  int n = 0;
  int minY = r.minY < WORLD_HEIGHT_BASE ? WORLD_HEIGHT_BASE : r.minY;
  int maxY = r.maxY >= WORLD_HEIGHT_BASE + WORLD_HEIGHT
                 ? WORLD_HEIGHT_BASE + WORLD_HEIGHT - 1
                 : r.maxY;
  for (int x = r.minX; x <= r.maxX && n < max; x++)
    for (int y = minY; y <= maxY && n < max; y++)
      for (int z = r.minZ; z <= r.maxZ && n < max; z++) {
        BlockId id = (BlockId)World_GetBlock(world, x, y, z);
        if (skipAir && id == BLOCK_AIR)
          continue;
        out[n++] = id;
      }
  return n;
}

bool Region_SelectStart(RegionSelectFn onDone, void *user) {
  selectActive = true;
  dragging = false;
  clickMode = false;
  clickLocked = false;
  clickIgnoreRight = false;
  clickUseNormal = false;
  hasCurrent = false;
  doneFn = onDone;
  doneUser = user;
  return true;
}

bool Region_SelectStartClick(RegionSelectFn onDone, void *user, int x, int y,
                             int z) {
  selectActive = true;
  dragging = false;
  clickMode = true;
  clickLocked = false;
  clickIgnoreRight = IsMouseButtonDown(MOUSE_BUTTON_RIGHT);
  cornerX = x;
  cornerY = y;
  cornerZ = z;
  current = Region_FromCorners(x, y, z, x, y, z);
  hasCurrent = true;
  doneFn = onDone;
  doneUser = user;
  return true;
}

void Region_SelectCancel(void) {
  selectActive = false;
  dragging = false;
  clickMode = false;
  clickLocked = false;
  clickIgnoreRight = false;
  clickUseNormal = false;
  hasCurrent = false;
  doneFn = NULL;
  doneUser = NULL;
}

bool Region_SelectActive(void) { return selectActive; }

bool Region_SelectCurrent(BlockRegion *out) {
  if (!hasCurrent)
    return false;
  if (out != NULL)
    *out = current;
  return true;
}

/* Compute the target point for a live selection corner. Uses the
   snapshotted `clickUseNormal` decision so the corner does not jump when
   Ctrl is pressed/released during the selection. */
static void RegionTargetPoint(GameState *game, int *x, int *y, int *z) {
  *x = (int)game->targetBlock.x;
  *y = (int)game->targetBlock.y;
  *z = (int)game->targetBlock.z;
  if (clickUseNormal) {
    *x += (int)game->targetNormal.x;
    *y += (int)game->targetNormal.y;
    *z += (int)game->targetNormal.z;
  }
}

bool Region_SelectStartAtTarget(GameState *game, RegionSelectFn onDone,
                                void *user) {
  if (game == NULL || !game->hasTarget)
    return false;
  /* Decide once whether the normal offset applies. If Ctrl is held, we
     select the targeted block itself; otherwise we select the adjacent
     block on the face we are looking at. */
  bool useNormal = !Input_ModDown(INPUT_MOD_CTRL);
  int x = (int)game->targetBlock.x;
  int y = (int)game->targetBlock.y;
  int z = (int)game->targetBlock.z;
  if (useNormal) {
    x += (int)game->targetNormal.x;
    y += (int)game->targetNormal.y;
    z += (int)game->targetNormal.z;
  }
  bool ok = Region_SelectStartClick(onDone, user, x, y, z);
  clickUseNormal = useNormal;
  return ok;
}

void Region_SelectUpdate(GameState *game) {
  if (!selectActive || game == NULL)
    return;
  if (game->invOpen || game->guiOpen)
    return;
  if (clickMode) {
    if (Input_ActionPressed(INPUT_CANCEL)) {
      Region_SelectCancel();
      return;
    }
    bool rightPressed = IsMouseButtonPressed(MOUSE_BUTTON_RIGHT);
    bool rightDown = IsMouseButtonDown(MOUSE_BUTTON_RIGHT);
    if (clickIgnoreRight && !rightDown)
      clickIgnoreRight = false;
    if (!game->hasTarget)
      return;
    int bx, by, bz;
    RegionTargetPoint(game, &bx, &by, &bz);
    current = Region_FromCorners(cornerX, cornerY, cornerZ, bx, by, bz);
    hasCurrent = true;
    if (rightPressed && !clickIgnoreRight) {
      if (doneFn != NULL && doneFn(&current, doneUser))
        Region_SelectCancel();
    }
    return;
  }
  if (IsMouseButtonPressed(MOUSE_BUTTON_RIGHT) ||
      Input_ActionPressed(INPUT_CANCEL)) {
    Region_SelectCancel();
    return;
  }
  int bx = 0, by = 0, bz = 0;
  if (game->hasTarget)
    RegionTargetPoint(game, &bx, &by, &bz);
  if (game->hasTarget && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
    cornerX = bx;
    cornerY = by;
    cornerZ = bz;
    dragging = true;
    current = Region_FromCorners(cornerX, cornerY, cornerZ, bx, by, bz);
    hasCurrent = true;
  }
  if (!dragging)
    return;
  if (game->hasTarget) {
    current = Region_FromCorners(cornerX, cornerY, cornerZ, bx, by, bz);
    hasCurrent = true;
  }
  if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) {
    dragging = false;
    if (doneFn != NULL && hasCurrent && doneFn(&current, doneUser))
      Region_SelectCancel();
  }
}

static void RegionDrawBox(BlockRegion r, Color fill, Color wire) {
  Vector3 mn = {(float)r.minX, (float)r.minY, (float)r.minZ};
  Vector3 mx = {(float)r.maxX + 1.0f, (float)r.maxY + 1.0f,
                (float)r.maxZ + 1.0f};
  Vector3 center = {(mn.x + mx.x) * 0.5f, (mn.y + mx.y) * 0.5f,
                    (mn.z + mx.z) * 0.5f};
  Vector3 size = {mx.x - mn.x + 0.02f, mx.y - mn.y + 0.02f,
                  mx.z - mn.z + 0.02f};
  DrawCubeV(center, size, fill);
  DrawCubeWiresV(center, size, wire);
}

void Region_PreviewSet(BlockRegion region) {
  preview = region;
  hasPreview = true;
}

void Region_PreviewClear(void) { hasPreview = false; }

void Region_SelectDraw(void) {
  if (hasPreview)
    RegionDrawBox(preview, (Color){90, 220, 130, 50},
                  (Color){120, 240, 160, 255});
  if (!selectActive || !hasCurrent)
    return;
  Color fill =
      dragging ? (Color){100, 180, 255, 40} : (Color){100, 180, 255, 80};
  RegionDrawBox(current, fill, (Color){140, 210, 255, 255});
}
