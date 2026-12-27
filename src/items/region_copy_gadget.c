#include "items.h"
#include "game.h"
#include "world.h"
#include "block.h"
#include "block_keys.h"
#include "machines.h"
#include "multiblock.h"
#include "region_select.h"
#include "input.h"
#include "player.h"
#include "gui.h"
#include "module_init.h"
#include "deps/raylib.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define COPY_GADGET_NAME "Region Copy Gadget"
#define COPY_GADGET_ICON "assets/item/construction_wand.png"
#define COPY_GADGET_MAX_DIM 9
#define COPY_GADGET_MAX_VOLUME                                                 \
  (COPY_GADGET_MAX_DIM * COPY_GADGET_MAX_DIM * COPY_GADGET_MAX_DIM)

typedef struct CopyEntry {
  int rx, ry, rz;
  BlockId block;
  int facing;
  int kvCount;
  BlockKV *kv;
} CopyEntry;

typedef struct CopyClipboard {
  bool valid;
  int sx, sy, sz;
  int count;
  CopyEntry entries[COPY_GADGET_MAX_VOLUME];
} CopyClipboard;

static CopyClipboard clipboard;
static bool haveAnchor;
static int anchorX, anchorY, anchorZ;

static bool CopyKVKey(const char *key) {
  if (key == NULL || key[0] == '\0')
    return false;
  if (strncmp(key, "__", 2) == 0 && strcmp(key, MACHINE_MODE_KEY) != 0 &&
      strcmp(key, MACHINE_SIDE_IO_KEY) != 0)
    return false;
  static const char *const skip[] = {
      BLOCK_CTRL_X_KEY,      BLOCK_CTRL_Y_KEY,        BLOCK_CTRL_Z_KEY,
      BLOCK_CTRL_ID_KEY,     BLOCK_MB_FORMED_KEY,     BLOCK_MB_FACING_KEY,
      BLOCK_MB_ROT_KEY,      BLOCK_MB_TIER_KEY,       BLOCK_MB_PROVIDENCE_KEY,
      BLOCK_MB_PARALLEL_KEY, BLOCK_MB_PERFECT_OC_KEY,
  };
  for (size_t i = 0; i < sizeof(skip) / sizeof(skip[0]); i++)
    if (strcmp(key, skip[i]) == 0)
      return false;
  return true;
}

static void ClipboardClear(void) {
  for (int i = 0; i < clipboard.count; i++)
    free(clipboard.entries[i].kv);
  memset(&clipboard, 0, sizeof(clipboard));
  haveAnchor = false;
  Region_PreviewClear();
}

static void SetAnchor(int x, int y, int z) {
  anchorX = x;
  anchorY = y;
  anchorZ = z;
  haveAnchor = true;
  Region_PreviewSet((BlockRegion){x, y, z, x + clipboard.sx - 1,
                                  y + clipboard.sy - 1, z + clipboard.sz - 1});
}

static void CaptureRegion(GameState *game, BlockRegion region) {
  ClipboardClear();
  if (region.maxX - region.minX + 1 > COPY_GADGET_MAX_DIM)
    region.maxX = region.minX + COPY_GADGET_MAX_DIM - 1;
  if (region.maxY - region.minY + 1 > COPY_GADGET_MAX_DIM)
    region.maxY = region.minY + COPY_GADGET_MAX_DIM - 1;
  if (region.maxZ - region.minZ + 1 > COPY_GADGET_MAX_DIM)
    region.maxZ = region.minZ + COPY_GADGET_MAX_DIM - 1;
  clipboard.sx = region.maxX - region.minX + 1;
  clipboard.sy = region.maxY - region.minY + 1;
  clipboard.sz = region.maxZ - region.minZ + 1;
  World *world = &game->world;
  for (int x = region.minX; x <= region.maxX; x++)
    for (int y = region.minY; y <= region.maxY; y++)
      for (int z = region.minZ; z <= region.maxZ; z++) {
        BlockId id = (BlockId)World_GetBlock(world, x, y, z);
        if (id == BLOCK_AIR)
          continue;
        BlockState *st = World_GetBlockState(world, x, y, z);
        int kvCount = 0;
        if (st != NULL)
          for (int k = 0; k < st->kvCount; k++)
            if (CopyKVKey(st->kv[k].key))
              kvCount++;
        BlockKV *kv = NULL;
        if (kvCount > 0) {
          kv = malloc((size_t)kvCount * sizeof(*kv));
          if (kv == NULL)
            continue;
          int n = 0;
          for (int k = 0; k < st->kvCount; k++)
            if (CopyKVKey(st->kv[k].key))
              kv[n++] = st->kv[k];
        }
        CopyEntry *e = &clipboard.entries[clipboard.count++];
        e->rx = x - region.minX;
        e->ry = y - region.minY;
        e->rz = z - region.minZ;
        e->block = id;
        e->facing = World_GetBlockFacing(world, x, y, z);
        e->kvCount = kvCount;
        e->kv = kv;
      }
  clipboard.valid = true;
}

static bool GadgetRegionDone(const BlockRegion *region, void *user) {
  GameState *game = user;
  if (game == NULL || region == NULL)
    return true;
  CaptureRegion(game, *region);
  if (game->hasTarget)
    SetAnchor((int)game->targetBlock.x, (int)game->targetBlock.y,
              (int)game->targetBlock.z);
  else {
    haveAnchor = false;
    Region_PreviewClear();
  }
  return true;
}

static void ApplyKV(BlockState *st, const BlockKV *kv, int count) {
  for (int i = 0; i < count; i++) {
    switch (kv[i].type) {
    case BLOCK_KV_INT:
      BlockState_SetInt(st, kv[i].key, kv[i].i);
      break;
    case BLOCK_KV_FLOAT:
      BlockState_SetFloat(st, kv[i].key, kv[i].f);
      break;
    case BLOCK_KV_BOOL:
      BlockState_SetBool(st, kv[i].key, kv[i].b);
      break;
    case BLOCK_KV_STRING:
      BlockState_SetString(st, kv[i].key, kv[i].s);
      break;
    case BLOCK_KV_ITEM:
      BlockState_SetItem(st, kv[i].key, (ItemId)kv[i].i);
      break;
    case BLOCK_KV_FLUID:
      BlockState_SetFluid(st, kv[i].key, (FluidId)kv[i].i);
      break;
    default:
      break;
    }
  }
}

static void ClearKV(BlockState *st) {
  while (st->kvCount > 0) {
    char key[BLOCK_KV_KEY_MAX];
    snprintf(key, sizeof(key), "%s", st->kv[0].key);
    BlockState_Clear(st, key);
  }
}

static void PasteAtAnchor(GameState *game) {
  if (!clipboard.valid || !haveAnchor)
    return;
  World *world = &game->world;
  for (int i = 0; i < clipboard.count; i++) {
    CopyEntry *e = &clipboard.entries[i];
    int x = anchorX + e->rx;
    int y = anchorY + e->ry;
    int z = anchorZ + e->rz;
    if (y < WORLD_HEIGHT_BASE || y >= WORLD_HEIGHT_BASE + WORLD_HEIGHT)
      continue;
    if (Player_BlockCollidesWithPlayer(&game->player, x, y, z))
      continue;
    BlockId existing = (BlockId)World_GetBlock(world, x, y, z);
    if (existing != e->block) {
      ItemId need = Item_ForBlock(e->block);
      if (need == ITEM_NONE)
        continue;
      if (Inv_Take(game->mainInv, INV_SLOTS, need, 1) == 0) {
        PullItemFromNearby(game, need);
        if (Inv_Take(game->mainInv, INV_SLOTS, need, 1) == 0)
          continue;
      }
      World_SetBlock(world, x, y, z, e->block);
    }
    World_SetBlockFacing(world, x, y, z, e->facing);
    BlockState *st = World_EnsureBlockState(world, x, y, z);
    if (st != NULL) {
      ClearKV(st);
      ApplyKV(st, e->kv, e->kvCount);
    }
  }
  for (int i = 0; i < clipboard.count; i++) {
    CopyEntry *e = &clipboard.entries[i];
    int x = anchorX + e->rx;
    int y = anchorY + e->ry;
    int z = anchorZ + e->rz;
    const MachineDef *m =
        Block_GetMachineDef((BlockId)World_GetBlock(world, x, y, z));
    if (m == NULL || m->multiblock == NULL)
      continue;
    BlockState *st = World_GetBlockState(world, x, y, z);
    if (st != NULL)
      Multiblock_TickValidateSet(world, x, y, z, m->multiblock, st);
  }
}

static void PullRequiredItems(GameState *game) {
  if (!clipboard.valid)
    return;
  ItemId ids[COPY_GADGET_MAX_VOLUME];
  uint64_t counts[COPY_GADGET_MAX_VOLUME] = {0};
  int n = 0;
  for (int i = 0; i < clipboard.count; i++) {
    ItemId id = Item_ForBlock(clipboard.entries[i].block);
    if (id == ITEM_NONE)
      continue;
    int found = -1;
    for (int k = 0; k < n; k++)
      if (ids[k] == id) {
        found = k;
        break;
      }
    if (found < 0) {
      ids[n] = id;
      found = n++;
    }
    counts[found]++;
  }
  for (int i = 0; i < n; i++) {
    U128 have = Inv_Count(game->mainInv, INV_SLOTS, ids[i]);
    if (have < (U128)counts[i])
      PullItemFromNearby(game, ids[i]);
  }
}

static bool HeldGadget(GameState *game) {
  ItemStack *held = Game_HeldStack(game);
  Item *item = Item_Get(held->id);
  return item != NULL && item->name != NULL &&
         strcmp(item->name, COPY_GADGET_NAME) == 0;
}

static bool GadgetPullKey(GameState *game, void *user) {
  (void)user;
  if (game == NULL || !clipboard.valid || !HeldGadget(game))
    return false;
  PullRequiredItems(game);
  return true;
}

static bool GadgetUse(Item *item, ItemStack *stack, GameState *game, int button,
                      bool holding) {
  (void)item;
  (void)stack;
  if (game == NULL)
    return false;
  if (button == ITEM_USE_RIGHT) {
    if (holding)
      return true;
    if (Input_ModDown(INPUT_MOD_CTRL)) {
      ClipboardClear();
      return true;
    }
    if (!clipboard.valid) {
      if (game->hasTarget) {
        int sx = (int)game->targetBlock.x;
        int sy = (int)game->targetBlock.y;
        int sz = (int)game->targetBlock.z;
        if (!Input_ModDown(INPUT_MOD_CTRL)) {
          sx += (int)game->targetNormal.x;
          sy += (int)game->targetNormal.y;
          sz += (int)game->targetNormal.z;
        }
        Region_SelectStartClick(GadgetRegionDone, game, sx, sy, sz);
      }
      return true;
    }
    if (!game->hasTarget)
      return true;
    SetAnchor((int)game->targetBlock.x, (int)game->targetBlock.y,
              (int)game->targetBlock.z);
    return true;
  }
  if (button == ITEM_USE_LEFT) {
    if (!clipboard.valid || !haveAnchor)
      return false;
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
      PasteAtAnchor(game);
    return true;
  }
  return false;
}

static void RegionCopyGadgetInit(void) {
  Item_Register((ItemDef){
      .name = COPY_GADGET_NAME,
      .icon = COPY_GADGET_ICON,
      .maxStack = 1,
      .type = ITEM_TYPE_TOOL,
      .scienceTier = (uint8_t)VOLT_ULV,
  });
  Item_RegisterUseRuleNamed(COPY_GADGET_NAME, GadgetUse);
  Input_RegisterKeybind(INPUT_PULL_NEARBY, KEYBIND_CTX_WORLD, GadgetPullKey,
                        NULL);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, RegionCopyGadgetInit);
