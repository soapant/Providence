#include "items.h"
#include "game.h"
#include "world.h"
#include "block.h"
#include "region_select.h"
#include "module_init.h"
#include "deps/raylib.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MB_HELPER_NAME "Multiblock Helper"
#define MB_HELPER_ICON "assets/item/construction_wand.png"
#define MB_HELPER_MAX_DIM 1024

static bool hasRegion;
static BlockRegion region;

static void ClearRegion(void) {
  hasRegion = false;
  Region_PreviewClear();
}

static bool RegionDone(const BlockRegion *r, void *user) {
  (void)user;
  if (r == NULL)
    return false;
  region = *r;
  int sx = region.maxX - region.minX + 1;
  int sy = region.maxY - region.minY + 1;
  int sz = region.maxZ - region.minZ + 1;
  if (sx > MB_HELPER_MAX_DIM)
    region.maxX = region.minX + MB_HELPER_MAX_DIM - 1;
  if (sy > MB_HELPER_MAX_DIM)
    region.maxY = region.minY + MB_HELPER_MAX_DIM - 1;
  if (sz > MB_HELPER_MAX_DIM)
    region.maxZ = region.minZ + MB_HELPER_MAX_DIM - 1;
  hasRegion = true;
  Region_PreviewSet(region);
  return true;
}

static char PickChar(int index) {
  static const char chars[] =
      "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789";
  int n = (int)(sizeof(chars) - 1);
  if (index >= 0 && index < n)
    return chars[index];
  return '?';
}

static void AppendStr(char **buf, size_t *len, size_t *cap, const char *s) {
  size_t n = strlen(s);
  if (*len + n + 1 > *cap) {
    size_t newCap = (*cap == 0 ? 256 : *cap * 2);
    while (newCap < *len + n + 1)
      newCap *= 2;
    char *nb = realloc(*buf, newCap);
    if (nb == NULL)
      return;
    *buf = nb;
    *cap = newCap;
  }
  memcpy(*buf + *len, s, n);
  *len += n;
  (*buf)[*len] = '\0';
}

static void AppendChar(char **buf, size_t *len, size_t *cap, char c) {
  char s[2] = {c, '\0'};
  AppendStr(buf, len, cap, s);
}

static void CopyMultiblock(GameState *game) {
  if (game == NULL)
    return;
  BlockRegion r = {0};
  if (hasRegion) {
    r = region;
  } else {
    if (!Region_SelectCurrent(&r))
      return;
  }
  World *world = &game->world;
  int sx = r.maxX - r.minX + 1;
  int sy = r.maxY - r.minY + 1;
  int sz = r.maxZ - r.minZ + 1;
  if (sx <= 0 || sy <= 0 || sz <= 0)
    return;

  typedef struct {
    char name[128];
    int count;
    char ch;
  } Entry;

  Entry entries[256];
  int entryCount = 0;

  for (int y = r.minY; y <= r.maxY; y++) {
    for (int z = r.minZ; z <= r.maxZ; z++) {
      for (int x = r.minX; x <= r.maxX; x++) {
        BlockId id = (BlockId)World_GetBlock(world, x, y, z);
        if (id == BLOCK_AIR)
          continue;
        const BlockDef *def = Block_GetDef(id);
        const char *name =
            (def != NULL && def->name[0] != '\0') ? def->name : NULL;
        if (name == NULL)
          continue;
        int found = -1;
        for (int i = 0; i < entryCount; i++) {
          if (strcmp(entries[i].name, name) == 0) {
            found = i;
            break;
          }
        }
        if (found >= 0) {
          entries[found].count++;
        } else if (entryCount < (int)(sizeof(entries) / sizeof(entries[0]))) {
          snprintf(entries[entryCount].name, sizeof(entries[entryCount].name),
                   "%s", name);
          entries[entryCount].count = 1;
          entries[entryCount].ch = PickChar(entryCount);
          entryCount++;
        }
      }
    }
  }

  if (entryCount == 0)
    return;

  int controllerIdx = -1;
  int oneCount = 0;
  for (int i = 0; i < entryCount; i++) {
    if (entries[i].count == 1) {
      controllerIdx = i;
      oneCount++;
    }
  }
  if (oneCount != 1)
    controllerIdx = -1;

  char *buf = NULL;
  size_t len = 0;
  size_t cap = 0;
  char line[512];

  snprintf(line, sizeof(line),
           "static const char *const multiblockLayers[][%d] = {\n", sz);
  AppendStr(&buf, &len, &cap, line);

  for (int y = r.minY; y <= r.maxY; y++) {
    AppendStr(&buf, &len, &cap, "    {");
    for (int z = r.minZ; z <= r.maxZ; z++) {
      AppendStr(&buf, &len, &cap, "\"");
      for (int x = r.minX; x <= r.maxX; x++) {
        BlockId id = (BlockId)World_GetBlock(world, x, y, z);
        char ch = ' ';
        if (id != BLOCK_AIR) {
          const BlockDef *def = Block_GetDef(id);
          const char *name = (def != NULL) ? def->name : NULL;
          if (name != NULL) {
            for (int i = 0; i < entryCount; i++) {
              if (strcmp(entries[i].name, name) == 0) {
                ch = entries[i].ch;
                break;
              }
            }
          }
        }
        AppendChar(&buf, &len, &cap, ch);
      }
      AppendStr(&buf, &len, &cap, "\"");
      if (z < r.maxZ)
        AppendStr(&buf, &len, &cap, ", ");
    }
    AppendStr(&buf, &len, &cap, "}");
    if (y < r.maxY)
      AppendStr(&buf, &len, &cap, ",");
    AppendStr(&buf, &len, &cap, "\n");
  }
  AppendStr(&buf, &len, &cap, "};\n\n");
  AppendStr(&buf, &len, &cap,
            "static const MbLegendEntry multiblockLegend[] = {\n");
  for (int i = 0; i < entryCount; i++) {
    snprintf(line, sizeof(line), "    MB_MAP('%c', .name = \"%s\"",
             entries[i].ch, entries[i].name);
    AppendStr(&buf, &len, &cap, line);
    if (i == controllerIdx)
      AppendStr(&buf, &len, &cap, ", .controller = true");
    AppendStr(&buf, &len, &cap, "),\n");
  }
  AppendStr(&buf, &len, &cap, "};\n");

  if (buf != NULL) {
    SetClipboardText(buf);
    free(buf);
  }
  (void)sx;
  (void)sy;
}

static bool MbHelperUse(Item *item, ItemStack *stack, GameState *game,
                        int button, bool holding) {
  (void)item;
  (void)stack;
  if (game == NULL)
    return false;
    if (button == ITEM_USE_RIGHT) {
      if (holding)
        return true;
      if (Region_SelectActive()) {
        Region_SelectCancel();
        ClearRegion();
        return true;
      }
      if (hasRegion) {
        ClearRegion();
        return true;
      }
      if (!game->hasTarget)
        return true;
      Region_SelectStartAtTarget(game, RegionDone, game);
      return true;
    }
  if (button == ITEM_USE_LEFT) {
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
      CopyMultiblock(game);
      ClearRegion();
    }
    return true;
  }
  return false;
}

static void MultiblockHelperInit(void) {
  Item_Register((ItemDef){
      .name = MB_HELPER_NAME,
      .icon = MB_HELPER_ICON,
      .maxStack = 1,
      .type = ITEM_TYPE_TOOL,
      .scienceTier = (uint8_t)VOLT_ULV,
  });
  Item_RegisterUseRuleNamed(MB_HELPER_NAME, MbHelperUse);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, MultiblockHelperInit);
