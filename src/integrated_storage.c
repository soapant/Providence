#include "game.h"
#include "items.h"
#include "fluids.h"
#include "world.h"
#include "block.h"
#include "block_keys.h"
#include "capability.h"
#include "gui.h"
#include "machines.h"
#include "energy_tier.h"
#include "input.h"
#include "module_init.h"
#include "save_io.h"
#include "deps/raylib.h"
#include "deps/stb_ds.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <ctype.h>

bool CanAddToInventory(const ItemStack *inv, int n, ItemStack item);

#define IS_TAG "integrated_storage"
#define IS_CTRL_UPKEEP 1
#define IS_TERMINAL_SCREEN_KIND 110
#define IS_COLS 9
#define IS_SLOT 56
#define IS_PAD 6

typedef struct {
  int32_t x, y, z;
} ISKey;

typedef struct {
  ISKey key;
  int value;
} ISVisited;

typedef struct {
  int32_t x, y, z;
} ISNode;

typedef struct {
  ItemId id;
  uint32_t instanceId;
  FluidId fluidId;
  uint64_t fluidLo;
  uint64_t fluidHi;
} ISItemKey;

typedef struct {
  ISItemKey key;
  U128 value;
} ISItemEntry;

typedef struct {
  FluidId key;
  U128 value;
} ISFluidEntry;

typedef struct {
  ISKey key;
  ISItemEntry *items;
  ISFluidEntry *fluids;
} ISNetSlot;

#define IS_PAT_KIND_EMPTY 0
#define IS_PAT_KIND_ITEM 1
#define IS_PAT_KIND_FLUID 2
#define IS_PAT_KIND_TAG 3
#define IS_PATTERN_MAX_IN 81
#define IS_PATTERN_MAX_OUT 26
#define IS_PROVIDER_SLOTS 216
#define IS_IF_ITEM_SLOTS 9
#define IS_IF_FLUID_SLOTS 9
#define IS_IF_TANK_CAPACITY 4000
#define IS_IF_KEY_MAX 24
#define IS_OUTPUT_BUS_SLOTS 54
#define IS_OUTPUT_BUS_FLUID_SLOTS 18
#define IS_OUTPUT_BUS_TANK_CAPACITY 1024000
#define IS_PROVIDER_PRIORITY_KEY "is_provider_priority"
#define IS_PROVIDER_TX_KEY "is_provider_tx"
#define IS_PROVIDER_TY_KEY "is_provider_ty"
#define IS_PROVIDER_TZ_KEY "is_provider_tz"
#define IS_PROVIDER_FACE_KEY "is_provider_face"

typedef struct {
  uint8_t kind;
  uint32_t id;
  U128 amount;
  char tag[32];
} ISPatternIO;

typedef struct {
  uint32_t shaped;
  uint32_t inCount;
  uint32_t outCount;
  ISPatternIO in[IS_PATTERN_MAX_IN];
  ISPatternIO out[IS_PATTERN_MAX_OUT];
} ISPattern;

typedef struct {
  ISPatternIO in[IS_PATTERN_MAX_IN];
  int inCount;
  ISPatternIO out[IS_PATTERN_MAX_OUT];
  int outCount;
  U128 runsRemaining;
  U128 expOut[IS_PATTERN_MAX_OUT];
  int providerX, providerY, providerZ;
  int providerSlot;
  int tx, ty, tz;
  int face;
  bool hasTarget;
  bool virtualCraft;
  bool done;
} ISJobStep;

typedef struct ISJob {
  uint64_t id;
  int targetKind;
  ItemId targetItem;
  FluidId targetFluid;
  U128 targetAmount;
  ISItemEntry *bufferItems;
  ISFluidEntry *bufferFluids;
  ISItemEntry *physItems;
  ISFluidEntry *physFluids;
  ISJobStep *steps;
  bool done;
} ISJob;

typedef struct {
  ISKey key;
  ISJob *jobs;
} ISJobNetSlot;

static void IS_PatternSerialize(const void *payload, SaveBuf *b) {
  const ISPattern *pat = (const ISPattern *)payload;
  if (!b || !pat)
    return;
  uint32_t inCount =
      pat->inCount > IS_PATTERN_MAX_IN ? IS_PATTERN_MAX_IN : pat->inCount;
  uint32_t outCount =
      pat->outCount > IS_PATTERN_MAX_OUT ? IS_PATTERN_MAX_OUT : pat->outCount;
  SaveBuf_U32(b, pat->shaped);
  SaveBuf_U32(b, inCount);
  SaveBuf_U32(b, outCount);
  for (uint32_t i = 0; i < inCount; i++) {
    SaveBuf_U32(b, pat->in[i].kind);
    SaveBuf_U32(b, pat->in[i].id);
    SaveBuf_U128(b, pat->in[i].amount);
    SaveBuf_Put(b, pat->in[i].tag, sizeof(pat->in[i].tag));
  }
  for (uint32_t i = 0; i < outCount; i++) {
    SaveBuf_U32(b, pat->out[i].kind);
    SaveBuf_U32(b, pat->out[i].id);
    SaveBuf_U128(b, pat->out[i].amount);
    SaveBuf_Put(b, pat->out[i].tag, sizeof(pat->out[i].tag));
  }
}

static void IS_PatternDeserialize(void *payload, SaveCursor *c) {
  ISPattern *pat = (ISPattern *)payload;
  if (!pat || !c)
    return;
  memset(pat, 0, sizeof(*pat));
  uint32_t shaped = 0, inCount = 0, outCount = 0;
  if (!SaveCursor_U32(c, &shaped) || !SaveCursor_U32(c, &inCount) ||
      !SaveCursor_U32(c, &outCount))
    return;
  if (inCount > IS_PATTERN_MAX_IN)
    inCount = IS_PATTERN_MAX_IN;
  if (outCount > IS_PATTERN_MAX_OUT)
    outCount = IS_PATTERN_MAX_OUT;
  pat->shaped = shaped;
  pat->inCount = inCount;
  pat->outCount = outCount;
  for (uint32_t i = 0; i < inCount; i++) {
    uint32_t kind = 0, id = 0;
    U128 amt = 0;
    if (!SaveCursor_U32(c, &kind) || !SaveCursor_U32(c, &id) ||
        !SaveCursor_U128(c, &amt) ||
        !SaveCursor_Take(c, pat->in[i].tag, sizeof(pat->in[i].tag)))
      return;
    pat->in[i].kind = (uint8_t)kind;
    pat->in[i].id = id;
    pat->in[i].amount = amt;
  }
  for (uint32_t i = 0; i < outCount; i++) {
    uint32_t kind = 0, id = 0;
    U128 amt = 0;
    if (!SaveCursor_U32(c, &kind) || !SaveCursor_U32(c, &id) ||
        !SaveCursor_U128(c, &amt) ||
        !SaveCursor_Take(c, pat->out[i].tag, sizeof(pat->out[i].tag)))
      return;
    pat->out[i].kind = (uint8_t)kind;
    pat->out[i].id = id;
    pat->out[i].amount = amt;
  }
}

static const ItemInstanceKind isPatternKind = {
    .name = "is_pattern",
    .payloadSize = sizeof(ISPattern),
    .stackCount = 0,
    .serialize = IS_PatternSerialize,
    .deserialize = IS_PatternDeserialize,
};

#define IS_WIRELESS_INSTANCE_KIND "is_wireless_terminal"

typedef struct {
  int32_t x, y, z;
  uint8_t bound;
} ISWirelessPayload;

static void IS_WirelessSerialize(const void *payload, SaveBuf *buf) {
  const ISWirelessPayload *p = (const ISWirelessPayload *)payload;
  if (buf == NULL || p == NULL)
    return;
  SaveBuf_I32(buf, p->x);
  SaveBuf_I32(buf, p->y);
  SaveBuf_I32(buf, p->z);
  SaveBuf_U8(buf, p->bound);
}

static void IS_WirelessDeserialize(void *payload, SaveCursor *cur) {
  ISWirelessPayload *p = (ISWirelessPayload *)payload;
  uint8_t bound = 0;
  if (cur == NULL || p == NULL)
    return;
  if (!SaveCursor_I32(cur, &p->x) || !SaveCursor_I32(cur, &p->y) ||
      !SaveCursor_I32(cur, &p->z) || !SaveCursor_U8(cur, &bound))
    return;
  p->bound = bound ? 1 : 0;
}

static const ItemInstanceKind isWirelessKind = {
    .name = IS_WIRELESS_INSTANCE_KIND,
    .payloadSize = sizeof(ISWirelessPayload),
    .stackCount = 0,
    .serialize = IS_WirelessSerialize,
    .deserialize = IS_WirelessDeserialize,
};

static ItemId IS_PatternItemId(void) {
  static ItemId id = ITEM_NONE;
  if (id == ITEM_NONE)
    id = Item_FromName("Encoded Pattern");
  return id;
}

static ISPattern *IS_PatternOfStack(ItemStack *stack) {
  if (stack == NULL || stack->id != IS_PatternItemId())
    return NULL;
  return (ISPattern *)ItemInstance_Get("is_pattern", stack);
}

static bool IS_MakeEncodedPattern(const ISPattern *pat, ItemStack *out) {
  if (pat == NULL || out == NULL || IS_PatternItemId() == ITEM_NONE)
    return false;
  *out = (ItemStack){IS_PatternItemId(), 1, {FLUID_NONE, 0}};
  ISPattern *payload = (ISPattern *)ItemInstance_Get("is_pattern", out);
  if (payload == NULL)
    return false;
  memset(payload, 0, sizeof(*payload));
  *payload = *pat;
  return true;
}

bool IS_MakeEncodedShapedItemPattern(const ItemId inIds[9],
                                     const uint32_t inAmts[9], ItemId outId,
                                     uint32_t outAmt, ItemStack *out) {
  if (out == NULL || outId == ITEM_NONE || outAmt == 0)
    return false;
  ISPattern pat = {0};
  pat.shaped = 1;
  pat.inCount = 9;
  pat.outCount = 1;
  for (int i = 0; i < 9; i++) {
    if (inIds[i] == ITEM_NONE || inAmts[i] == 0)
      continue;
    pat.in[i].kind = IS_PAT_KIND_ITEM;
    pat.in[i].id = (uint32_t)inIds[i];
    pat.in[i].amount = (U128)inAmts[i];
  }
  pat.out[0].kind = IS_PAT_KIND_ITEM;
  pat.out[0].id = (uint32_t)outId;
  pat.out[0].amount = (U128)outAmt;
  return IS_MakeEncodedPattern(&pat, out);
}

bool IS_PatternFirstOutput(const ItemStack *st, ItemStack *outItem,
                           FluidId *outFluid) {
  if (outItem)
    *outItem = (ItemStack){0};
  if (outFluid)
    *outFluid = FLUID_NONE;
  ISPattern *pat = IS_PatternOfStack((ItemStack *)st);
  if (pat == NULL)
    return false;
  for (uint32_t i = 0; i < pat->outCount; i++) {
    const ISPatternIO *io = &pat->out[i];
    if (io->kind == IS_PAT_KIND_EMPTY || io->amount == 0)
      continue;
    if (io->kind == IS_PAT_KIND_FLUID) {
      if (outFluid)
        *outFluid = (FluidId)io->id;
      return true;
    }
    ItemId id = io->kind == IS_PAT_KIND_TAG ? Recipe_FindItemForTag(io->tag)
                                            : (ItemId)io->id;
    if (id == ITEM_NONE)
      continue;
    if (outItem)
      *outItem = (ItemStack){id, 1, {FLUID_NONE, 0}};
    return true;
  }
  return false;
}

static void IS_AppendPatternLine(char *buf, size_t cap, const char *line) {
  size_t len = strlen(buf);
  if (len >= cap)
    return;
  if (len > 0 && len + 1 < cap) {
    buf[len++] = '\n';
    buf[len] = '\0';
  }
  if (len < cap)
    strncat(buf + len, line, cap - len - 1);
}

static void IS_FormatPatternIO(char *line, size_t cap, const ISPatternIO *io) {
  char amt[48];
  U128_Format(amt, sizeof(amt), io->amount);
  char namebuf[64];
  const char *name = "?";
  if (io->kind == IS_PAT_KIND_FLUID) {
    Fluid *fl = Fluid_Get((FluidId)io->id);
    name = (fl && fl->displayName) ? fl->displayName
           : (fl && fl->name)      ? fl->name
                                   : "?";
  } else if (io->kind == IS_PAT_KIND_TAG) {
    snprintf(namebuf, sizeof(namebuf), "%s", io->tag);
    name = namebuf;
  } else {
    Item *it = Item_Get((ItemId)io->id);
    name = (it != NULL && it->displayName) ? it->displayName
           : (it && it->name)              ? it->name
                                           : "?";
  }
  snprintf(line, cap, "%s %s", amt, name);
}

bool IS_PatternTooltipText(const ItemStack *st, char *buf, size_t cap) {
  if (buf == NULL || cap == 0)
    return false;
  buf[0] = '\0';
  ISPattern *pat = IS_PatternOfStack((ItemStack *)st);
  if (pat == NULL)
    return false;
  char line[96];
  bool anyIn = false;
  bool anyOut = false;
  for (uint32_t i = 0; i < pat->inCount; i++) {
    const ISPatternIO *io = &pat->in[i];
    if (io->kind == IS_PAT_KIND_EMPTY || io->amount == 0)
      continue;
    IS_FormatPatternIO(line, sizeof(line), io);
    IS_AppendPatternLine(buf, cap, line);
    anyIn = true;
  }
  for (uint32_t i = 0; i < pat->outCount; i++) {
    const ISPatternIO *io = &pat->out[i];
    if (io->kind != IS_PAT_KIND_EMPTY && io->amount > 0)
      anyOut = true;
  }
  if (!anyOut) {
    buf[0] = '\0';
    return false;
  }
  if (anyIn)
    IS_AppendPatternLine(buf, cap, "->");
  for (uint32_t i = 0; i < pat->outCount; i++) {
    const ISPatternIO *io = &pat->out[i];
    if (io->kind == IS_PAT_KIND_EMPTY || io->amount == 0)
      continue;
    IS_FormatPatternIO(line, sizeof(line), io);
    IS_AppendPatternLine(buf, cap, line);
  }
  return true;
}

static void IS_PatternIOFromIngredient(const Ingredient *ing, ISPatternIO *io) {
  memset(io, 0, sizeof(*io));
  if (ing == NULL || ing->amount == 0)
    return;
  io->amount = (U128)ing->amount;
  if (ing->kind == INGREDIENT_FLUID && ing->fluid != FLUID_NONE) {
    io->kind = IS_PAT_KIND_FLUID;
    io->id = (uint32_t)ing->fluid;
  } else if (ing->kind == INGREDIENT_TAG && ing->tagCount > 0) {
    io->kind = IS_PAT_KIND_TAG;
    strncpy(io->tag, ing->tags[0], sizeof(io->tag) - 1);
  } else if (ing->item != ITEM_NONE) {
    io->kind = IS_PAT_KIND_ITEM;
    io->id = (uint32_t)ing->item;
  }
}

typedef struct {
  World *world;
  ISNode *nodes;
  ISNetSlot *net;
  ISKey anchor;
  bool hasAnchor;
  bool online;
  bool nodesBorrowed;
} ISContext;

typedef struct {
  bool fluid;
  ItemId id;
  uint32_t instanceId;
  U128 amount;
  ItemStack stack;
} ISTerminalEntry;

typedef struct {
  GameState *game;
  World *world;
  int x, y, z;
  ItemStack craft[9];
  ItemStack *viewStacks;
  int cx, gridW, invY, craftY;
  Rectangle gridViewport;
  float savedScroll;
  int savedSort;
  char lastSearch[64];
  bool patternMode;
  bool encShaped;
  ISPatternIO encIn[IS_PATTERN_MAX_IN];
  ISPatternIO encOut[IS_PATTERN_MAX_OUT];
  ISPatternIO encShapeIn[9];
  ISPatternIO encShapeOut;
  ItemStack encInView[IS_PATTERN_MAX_IN];
  ItemStack encOutView[IS_PATTERN_MAX_OUT];
  ItemStack encShapeView[9];
  ItemStack encShapeOutView;
  ItemStack encEncodedOut;
  int encInOffset;
  int encOutOffset;
} ISTerminalCtx;

static BlockId isCable;
static BlockId isController;
static BlockId isTerminal;
static BlockId isProvider;
static BlockId isInterface;
static BlockId isOutputBus;
static ISNetSlot *isNetworks;
static ISJobNetSlot *isJobNetworks;
static uint64_t isNextJobId = 1;
static uint32_t isTopoVersion = 1;
static ISVisited *isSeenBuf;
static ISNode *isCollectBuf;
static ISKey *isOtherKeysBuf;
static ISTerminalEntry *isTerminalView;
static int isTerminalSort;
static Rectangle isSortBtn;
static Rectangle isPatternBtn;
static Rectangle isJobsBtn;
static Rectangle isEncodeBtn;

static void IS_BuildTerminalSlots(GuiScreen *s);
static bool IS_TerminalInteract(World *world, int x, int y, int z,
                                struct GameState *game);
static bool IS_TerminalOpenContext(ISContext *ctx, struct GameState *game,
                                   const char *title, int bx, int by, int bz,
                                   bool detached);
static bool IS_OpenAnchor(ISContext *ctx, World *w, int ax, int ay, int az);
static void IS_OpenConfirm(GameState *game, int targetKind, ItemId item,
                           FluidId fluid);
static void IS_OpenJobs(GameState *game);

static void IS_InvAdd(GameState *game, ItemStack *stack);
static ISTerminalCtx termCtx;

static ISKey IS_MakeKey(int x, int y, int z) {
  ISKey k = {0};
  k.x = x;
  k.y = y;
  k.z = z;
  return k;
}

static ISItemKey IS_ItemKey(ItemId id, uint32_t instanceId, FluidId fluidId,
                            U128 fluidAmount) {
  ISItemKey k = {0};
  k.id = id;
  k.instanceId = instanceId;
  k.fluidId = fluidId;
  k.fluidLo = (uint64_t)fluidAmount;
  k.fluidHi = (uint64_t)(fluidAmount >> 64);
  return k;
}

static ISItemKey IS_ItemKeySimple(ItemId id, uint32_t instanceId) {
  return IS_ItemKey(id, instanceId, FLUID_NONE, 0);
}

static ISItemKey IS_NormalizeKey(ISItemKey k);

static ISItemKey IS_ItemKeyOf(const ItemStack *s) {
  if (!s)
    return IS_ItemKeySimple(ITEM_NONE, 0);
  return IS_NormalizeKey(
      IS_ItemKey(s->id, s->instanceId, s->fluid.id, s->fluid.amount));
}

static U128 IS_ItemKeyFluidAmount(ISItemKey k) {
  return ((U128)k.fluidHi << 64) | (U128)k.fluidLo;
}

static ISItemKey IS_NormalizeKey(ISItemKey k) {
  ISItemKey out =
      IS_ItemKey(k.id, k.instanceId, k.fluidId, IS_ItemKeyFluidAmount(k));
  const Item *it = out.id != ITEM_NONE ? Item_Get(out.id) : NULL;
  if (it != NULL) {
    if (it->instanceKind == NULL)
      out.instanceId = 0;
    if (it->fluidCapacity == 0) {
      out.fluidId = FLUID_NONE;
      out.fluidLo = 0;
      out.fluidHi = 0;
    }
  }
  if (out.fluidId == FLUID_NONE) {
    out.fluidLo = 0;
    out.fluidHi = 0;
  }
  return out;
}

static bool IS_IsRole(BlockId id, BlockId role) {
  return id != BLOCK_AIR && id == role;
}

static bool IS_IsNetworkBlock(BlockType *bt) {
  if (bt == NULL)
    return false;
  if (Block_HasTag(bt, IS_TAG))
    return true;
  return false;
}

static bool IS_FaceOpen(World *w, int x, int y, int z, int face) {
  BlockState *st = World_GetBlockState(w, x, y, z);
  if (st == NULL)
    return true;
  int off = BlockState_GetInt(st, BLOCK_FACE_OFF_KEY, 0);
  return (off & (1 << face)) == 0;
}

typedef struct {
  ISKey key;
  ISKey anchor;
  uint32_t version;
} ISAnchorCacheEntry;

static ISAnchorCacheEntry *isAnchorCache = NULL;

typedef struct {
  ISKey key;
  ISNode *nodes;
  uint32_t version;
} ISNodeCacheEntry;

static ISNodeCacheEntry *isNodeCache = NULL;

static void IS_InvalidateTopo(void) {
  isTopoVersion++;
}

static void IS_NetworkBlockChanged(World *world, int x, int y, int z, BlockId oldId,
                                   BlockId newId) {
  (void)world; (void)x; (void)y; (void)z; (void)oldId; (void)newId;
  IS_InvalidateTopo();
}

static void IS_NetworkNeighborChanged(World *world, int x, int y, int z, int nx,
                                      int ny, int nz, BlockId nid,
                                      uint64_t tickTime) {
  (void)world; (void)x; (void)y; (void)z; (void)nx; (void)ny; (void)nz;
  (void)nid; (void)tickTime;
  IS_InvalidateTopo();
}

static bool IS_AnchorCacheGet(ISKey pos, ISKey *outAnchor) {
  if (outAnchor) *outAnchor = (ISKey){0};
  ptrdiff_t idx = hmgeti(isAnchorCache, pos);
  if (idx < 0) return false;
  ISAnchorCacheEntry e = isAnchorCache[idx];
  if (e.version != isTopoVersion) return false;
  if (outAnchor) *outAnchor = e.anchor;
  return true;
}

static void IS_AnchorCachePut(ISKey pos, ISKey anchor) {
  ISAnchorCacheEntry e = {pos, anchor, isTopoVersion};
  hmputs(isAnchorCache, e);
}

static ISNode *IS_CollectNodes(World *w, int sx, int sy, int sz) {
  arrsetlen(isCollectBuf, 0);
  hmfree(isSeenBuf);
  isSeenBuf = NULL;
  hmput(isSeenBuf, IS_MakeKey(sx, sy, sz), 1);
  ISNode start = {sx, sy, sz};
  arrput(isCollectBuf, start);
  for (int head = 0; head < arrlen(isCollectBuf); head++) {
    ISNode n = isCollectBuf[head];
    for (int f = 0; f < BLOCK_DIR_COUNT; f++) {
      if (!IS_FaceOpen(w, n.x, n.y, n.z, f))
        continue;
      int dx, dy, dz;
      BlockDir_Delta((BlockDir)f, &dx, &dy, &dz);
      int nx = n.x + dx, ny = n.y + dy, nz = n.z + dz;
      if (ny < WORLD_HEIGHT_BASE || ny >= WORLD_HEIGHT_BASE + WORLD_HEIGHT)
        continue;
      BlockId nid = (BlockId)World_GetBlock(w, nx, ny, nz);
      if (!IS_IsNetworkBlock(Block_GetType(nid)))
        continue;
      if (!IS_FaceOpen(w, nx, ny, nz, (int)BlockDir_Opposite((BlockDir)f)))
        continue;
      ISKey k = IS_MakeKey(nx, ny, nz);
      if (hmgeti(isSeenBuf, k) >= 0)
        continue;
      hmput(isSeenBuf, k, 1);
      ISNode next = {nx, ny, nz};
      arrput(isCollectBuf, next);
    }
  }
  hmfree(isSeenBuf);
  isSeenBuf = NULL;
  ISNode *out = NULL;
  for (int i = 0; i < arrlen(isCollectBuf); i++) arrput(out, isCollectBuf[i]);
  arrsetlen(isCollectBuf, 0);
  return out;
}

ISNetSlot *IS_GetOrCreateNet(int ax, int ay, int az) {
  ISKey k = IS_MakeKey(ax, ay, az);
  ptrdiff_t idx = hmgeti(isNetworks, k);
  if (idx < 0) {
    ISNetSlot empty = {0};
    empty.key = k;
    empty.items = NULL;
    empty.fluids = NULL;
    hmputs(isNetworks, empty);
    idx = hmgeti(isNetworks, k);
  }
  return idx >= 0 ? &isNetworks[idx] : NULL;
}

static bool IS_KeyLess(ISKey a, ISKey b) {
  if (a.x != b.x)
    return a.x < b.x;
  if (a.y != b.y)
    return a.y < b.y;
  return a.z < b.z;
}

static bool IS_KeyInNodes(ISNode *nodes, ISKey key) {
  for (int i = 0; i < arrlen(nodes); i++)
    if (nodes[i].x == key.x && nodes[i].y == key.y && nodes[i].z == key.z)
      return true;
  return false;
}

static void IS_MergeSlotInto(ISNetSlot *dst, ISNetSlot *src) {
  for (int i = 0; i < hmlen(src->items); i++) {
    ISItemEntry e = src->items[i];
    e.key = IS_NormalizeKey(e.key);
    ptrdiff_t idx = hmgeti(dst->items, e.key);
    if (idx >= 0)
      dst->items[idx].value += e.value;
    else
      hmput(dst->items, e.key, e.value);
  }
  for (int i = 0; i < hmlen(src->fluids); i++) {
    ISFluidEntry e = src->fluids[i];
    ptrdiff_t idx = hmgeti(dst->fluids, e.key);
    if (idx >= 0)
      dst->fluids[idx].value += e.value;
    else
      hmput(dst->fluids, e.key, e.value);
  }
}

static ISNetSlot *IS_FindNet(int ax, int ay, int az) {
  ptrdiff_t idx = hmgeti(isNetworks, IS_MakeKey(ax, ay, az));
  return idx >= 0 ? &isNetworks[idx] : NULL;
}

static void IS_SetContextAnchor(ISContext *ctx, ISKey anchor) {
  if (ctx == NULL)
    return;
  ctx->anchor = anchor;
  ctx->hasAnchor = true;
}

static bool IS_OpenAnchor(ISContext *ctx, World *w, int ax, int ay, int az) {
  memset(ctx, 0, sizeof(*ctx));
  if (w == NULL)
    return false;
  ctx->world = w;
  ctx->net = IS_FindNet(ax, ay, az);
  if (ctx->net == NULL)
    return false;
  IS_SetContextAnchor(ctx, IS_MakeKey(ax, ay, az));
  ctx->online = true;
  return true;
}

static bool IS_OpenAnchorCached(ISContext *ctx, World *w, ISKey anchor) {
  if (!IS_OpenAnchor(ctx, w, anchor.x, anchor.y, anchor.z))
    return false;
  ptrdiff_t nidx = hmgeti(isNodeCache, anchor);
  if (nidx >= 0 && isNodeCache[nidx].version == isTopoVersion) {
    ctx->nodes = isNodeCache[nidx].nodes;
    ctx->nodesBorrowed = true;
  } else {
    ISNode *nodes = IS_CollectNodes(w, anchor.x, anchor.y, anchor.z);
    ptrdiff_t ex = hmgeti(isNodeCache, anchor);
    if (ex >= 0) {
      arrfree(isNodeCache[ex].nodes);
      isNodeCache[ex].nodes = nodes;
      isNodeCache[ex].version = isTopoVersion;
    } else {
      ISNodeCacheEntry ne = {anchor, nodes, isTopoVersion};
      hmputs(isNodeCache, ne);
    }
    ctx->nodes = nodes;
    ctx->nodesBorrowed = true;
  }
  return true;
}

bool IS_Open(ISContext *ctx, World *w, int x, int y, int z) {
  memset(ctx, 0, sizeof(*ctx));
  if (w == NULL)
    return false;
  ctx->world = w;
  ISKey pos = IS_MakeKey(x, y, z);
  ISKey cachedAnchor;
  if (IS_AnchorCacheGet(pos, &cachedAnchor) &&
      IS_OpenAnchorCached(ctx, w, cachedAnchor))
    return true;
  /* miss: full rebuild below */

  ctx->nodes = IS_CollectNodes(w, x, y, z);
  if (arrlen(ctx->nodes) == 0)
    return IS_OpenAnchor(ctx, w, x, y, z);
  bool hasController = false;
  ISKey controllerAnchor = IS_MakeKey(x, y, z);
  bool haveControllerAnchor = false;
  for (int i = 0; i < arrlen(ctx->nodes); i++) {
    ISNode n = ctx->nodes[i];
    if (IS_IsRole((BlockId)World_GetBlock(w, n.x, n.y, n.z), isController)) {
      hasController = true;
      ISKey ck = IS_MakeKey(n.x, n.y, n.z);
      if (!haveControllerAnchor || IS_KeyLess(ck, controllerAnchor)) {
        controllerAnchor = ck;
        haveControllerAnchor = true;
      }
    }
  }
  if (!hasController) {
    for (int i = 0; i < arrlen(ctx->nodes); i++)
      IS_AnchorCachePut(IS_MakeKey(ctx->nodes[i].x, ctx->nodes[i].y, ctx->nodes[i].z), pos);
    return IS_OpenAnchor(ctx, w, x, y, z);
  }
  ISKey anchor = controllerAnchor;
  arrsetlen(isOtherKeysBuf, 0);
  for (int i = 0; i < hmlen(isNetworks); i++) {
    ISKey k = isNetworks[i].key;
    if (!IS_KeyInNodes(ctx->nodes, k))
      continue;
    if (!(k.x == anchor.x && k.y == anchor.y && k.z == anchor.z))
      arrput(isOtherKeysBuf, k);
  }
  ctx->net = IS_GetOrCreateNet(anchor.x, anchor.y, anchor.z);
  if (!ctx->net)
    return false;
  for (int oi = 0; oi < arrlen(isOtherKeysBuf); oi++) {
    ISKey ok = isOtherKeysBuf[oi];
    ptrdiff_t sidx = hmgeti(isNetworks, ok);
    if (sidx >= 0) {
      IS_MergeSlotInto(ctx->net, &isNetworks[sidx]);
      hmfree(isNetworks[sidx].items);
      hmfree(isNetworks[sidx].fluids);
      (void)hmdel(isNetworks, ok);
    }
  }
  arrsetlen(isOtherKeysBuf, 0);
  for (int i = 0; i < arrlen(ctx->nodes); i++)
    IS_AnchorCachePut(IS_MakeKey(ctx->nodes[i].x, ctx->nodes[i].y, ctx->nodes[i].z), anchor);
  /* cache node list for this anchor */
  {
    ptrdiff_t nidx = hmgeti(isNodeCache, anchor);
    if (nidx >= 0) {
      arrfree(isNodeCache[nidx].nodes);
      isNodeCache[nidx].nodes = ctx->nodes;
      isNodeCache[nidx].version = isTopoVersion;
    } else {
      ISNodeCacheEntry ne = {anchor, ctx->nodes, isTopoVersion};
      hmputs(isNodeCache, ne);
    }
  }
  ctx->nodesBorrowed = true;
  IS_SetContextAnchor(ctx, anchor);
  ctx->online = ctx->net != NULL;
  return ctx->online;
}

void IS_Close(ISContext *ctx) {
  if (ctx == NULL) return;
  if (!ctx->nodesBorrowed)
    arrfree(ctx->nodes);
  ctx->nodes = NULL;
  ctx->nodesBorrowed = false;
}

U128 IS_StoreFluid(ISContext *ctx, FluidId id) {
  if (ctx == NULL || ctx->net == NULL || id == FLUID_NONE)
    return 0;
  ptrdiff_t idx = hmgeti(ctx->net->fluids, id);
  return idx >= 0 ? ctx->net->fluids[idx].value : 0;
}

U128 IS_StoreItem(ISContext *ctx, ItemId id) {
  if (ctx == NULL || ctx->net == NULL || id == ITEM_NONE)
    return 0;
  ISItemKey key = IS_ItemKeySimple(id, 0);
  ptrdiff_t idx = hmgeti(ctx->net->items, key);
  return idx >= 0 ? ctx->net->items[idx].value : 0;
}

static U128 IS_AddItemKey(ISContext *ctx, ISItemKey key, U128 amount) {
  key = IS_NormalizeKey(key);
  if (ctx == NULL || ctx->net == NULL || key.id == ITEM_NONE || amount == 0)
    return 0;
  ptrdiff_t idx = hmgeti(ctx->net->items, key);
  if (idx >= 0)
    ctx->net->items[idx].value += amount;
  else
    hmput(ctx->net->items, key, amount);
  ctx->world->stateChanges++;
  return amount;
}

U128 IS_AddItem(ISContext *ctx, ItemId id, uint32_t instanceId, U128 amount) {
  return IS_AddItemKey(ctx, IS_ItemKeySimple(id, instanceId), amount);
}

static U128 IS_RemoveItemKey(ISContext *ctx, ISItemKey key, U128 max) {
  key = IS_NormalizeKey(key);
  if (ctx == NULL || ctx->net == NULL || key.id == ITEM_NONE || max == 0)
    return 0;
  ptrdiff_t idx = hmgeti(ctx->net->items, key);
  if (idx < 0)
    return 0;
  U128 have = ctx->net->items[idx].value;
  U128 moved = have < max ? have : max;
  if (moved == 0)
    return 0;
  if (have == moved)
    (void)hmdel(ctx->net->items, key);
  else
    ctx->net->items[idx].value = have - moved;
  ctx->world->stateChanges++;
  return moved;
}

U128 IS_RemoveItem(ISContext *ctx, ItemId id, uint32_t instanceId, U128 max) {
  return IS_RemoveItemKey(ctx, IS_ItemKeySimple(id, instanceId), max);
}

U128 IS_AddFluid(ISContext *ctx, FluidId id, U128 amount) {
  if (ctx == NULL || ctx->net == NULL || id == FLUID_NONE || amount == 0)
    return 0;
  ptrdiff_t idx = hmgeti(ctx->net->fluids, id);
  if (idx >= 0)
    ctx->net->fluids[idx].value += amount;
  else
    hmput(ctx->net->fluids, id, amount);
  ctx->world->stateChanges++;
  return amount;
}

U128 IS_RemoveFluid(ISContext *ctx, FluidId id, U128 max) {
  if (ctx == NULL || ctx->net == NULL || id == FLUID_NONE || max == 0)
    return 0;
  ptrdiff_t idx = hmgeti(ctx->net->fluids, id);
  if (idx < 0)
    return 0;
  U128 have = ctx->net->fluids[idx].value;
  U128 moved = have < max ? have : max;
  if (moved == 0)
    return 0;
  if (have == moved)
    (void)hmdel(ctx->net->fluids, id);
  else
    ctx->net->fluids[idx].value = have - moved;
  ctx->world->stateChanges++;
  return moved;
}

static U128 ISJob_AddItemKey(ISJob *job, ISItemKey key, U128 amount) {
  key = IS_NormalizeKey(key);
  if (!job || key.id == ITEM_NONE || amount == 0)
    return 0;
  ptrdiff_t idx = hmgeti(job->bufferItems, key);
  if (idx >= 0)
    job->bufferItems[idx].value += amount;
  else
    hmput(job->bufferItems, key, amount);
  return amount;
}

static U128 ISJob_RemoveItemKey(ISJob *job, ISItemKey key, U128 max) {
  key = IS_NormalizeKey(key);
  if (!job || key.id == ITEM_NONE || max == 0)
    return 0;
  ptrdiff_t idx = hmgeti(job->bufferItems, key);
  if (idx < 0)
    return 0;
  U128 have = job->bufferItems[idx].value;
  U128 moved = have < max ? have : max;
  if (have == moved)
    (void)hmdel(job->bufferItems, key);
  else
    job->bufferItems[idx].value = have - moved;
  return moved;
}

static U128 ISJob_CountItemKey(ISJob *job, ISItemKey key) {
  key = IS_NormalizeKey(key);
  if (!job)
    return 0;
  ptrdiff_t idx = hmgeti(job->bufferItems, key);
  return idx >= 0 ? job->bufferItems[idx].value : 0;
}

static U128 ISJob_AddFluid(ISJob *job, FluidId id, U128 amount) {
  if (!job || id == FLUID_NONE || amount == 0)
    return 0;
  ptrdiff_t idx = hmgeti(job->bufferFluids, id);
  if (idx >= 0)
    job->bufferFluids[idx].value += amount;
  else
    hmput(job->bufferFluids, id, amount);
  return amount;
}

static U128 ISJob_RemoveFluid(ISJob *job, FluidId id, U128 max) {
  if (!job || id == FLUID_NONE || max == 0)
    return 0;
  ptrdiff_t idx = hmgeti(job->bufferFluids, id);
  if (idx < 0)
    return 0;
  U128 have = job->bufferFluids[idx].value;
  U128 moved = have < max ? have : max;
  if (have == moved)
    (void)hmdel(job->bufferFluids, id);
  else
    job->bufferFluids[idx].value = have - moved;
  return moved;
}

static U128 ISJob_CountFluid(ISJob *job, FluidId id) {
  if (!job)
    return 0;
  ptrdiff_t idx = hmgeti(job->bufferFluids, id);
  return idx >= 0 ? job->bufferFluids[idx].value : 0;
}

static U128 ISJob_AddPhysItem(ISJob *job, ISItemKey key, U128 amount) {
  if (!job || key.id == ITEM_NONE || amount == 0)
    return 0;
  ptrdiff_t idx = hmgeti(job->physItems, key);
  if (idx >= 0)
    job->physItems[idx].value += amount;
  else
    hmput(job->physItems, key, amount);
  return amount;
}

static U128 ISJob_RemovePhysItem(ISJob *job, ISItemKey key, U128 max) {
  if (!job || key.id == ITEM_NONE || max == 0)
    return 0;
  ptrdiff_t idx = hmgeti(job->physItems, key);
  if (idx < 0)
    return 0;
  U128 have = job->physItems[idx].value;
  U128 moved = have < max ? have : max;
  if (have == moved)
    (void)hmdel(job->physItems, key);
  else
    job->physItems[idx].value = have - moved;
  return moved;
}

static U128 ISJob_CountPhysItem(ISJob *job, ISItemKey key) {
  if (!job)
    return 0;
  ptrdiff_t idx = hmgeti(job->physItems, key);
  return idx >= 0 ? job->physItems[idx].value : 0;
}

static U128 ISJob_AddPhysFluid(ISJob *job, FluidId id, U128 amount) {
  if (!job || id == FLUID_NONE || amount == 0)
    return 0;
  ptrdiff_t idx = hmgeti(job->physFluids, id);
  if (idx >= 0)
    job->physFluids[idx].value += amount;
  else
    hmput(job->physFluids, id, amount);
  return amount;
}

static U128 ISJob_RemovePhysFluid(ISJob *job, FluidId id, U128 max) {
  if (!job || id == FLUID_NONE || max == 0)
    return 0;
  ptrdiff_t idx = hmgeti(job->physFluids, id);
  if (idx < 0)
    return 0;
  U128 have = job->physFluids[idx].value;
  U128 moved = have < max ? have : max;
  if (have == moved)
    (void)hmdel(job->physFluids, id);
  else
    job->physFluids[idx].value = have - moved;
  return moved;
}

static U128 ISJob_CountPhysFluid(ISJob *job, FluidId id) {
  if (!job)
    return 0;
  ptrdiff_t idx = hmgeti(job->physFluids, id);
  return idx >= 0 ? job->physFluids[idx].value : 0;
}

static void IS_FreeJobContents(ISJob *job) {
  if (!job)
    return;
  hmfree(job->bufferItems);
  hmfree(job->bufferFluids);
  hmfree(job->physItems);
  hmfree(job->physFluids);
  arrfree(job->steps);
  job->bufferItems = NULL;
  job->bufferFluids = NULL;
  job->physItems = NULL;
  job->physFluids = NULL;
  job->steps = NULL;
}

typedef struct {
  int px, py, pz;
  int slot;
  int priority;
  ISPattern pat;
} ISPatInst;

static bool IS_EntryHasPattern(ISPatInst *pats, int pc, ISTerminalEntry *e);

static int IS_PatInstCompare(const void *a, const void *b) {
  const ISPatInst *pa = (const ISPatInst *)a;
  const ISPatInst *pb = (const ISPatInst *)b;
  if (pa->priority != pb->priority)
    return pb->priority - pa->priority;
  if (pa->px != pb->px)
    return pa->px - pb->px;
  if (pa->py != pb->py)
    return pa->py - pb->py;
  if (pa->pz != pb->pz)
    return pa->pz - pb->pz;
  return pa->slot - pb->slot;
}

static bool IS_PatternIOConcrete(const ISPatternIO *io) {
  if (io == NULL || io->amount == 0)
    return false;
  if (io->kind == IS_PAT_KIND_ITEM)
    return io->id != ITEM_NONE;
  if (io->kind == IS_PAT_KIND_FLUID)
    return io->id != FLUID_NONE;
  if (io->kind == IS_PAT_KIND_TAG)
    return io->tag[0] != '\0';
  return false;
}

static bool IS_PatternVirtualCraftable(const ISPattern *pat) {
  if (pat == NULL || !pat->shaped)
    return false;
  bool hasOut = false;
  for (uint32_t i = 0; i < pat->outCount && i < IS_PATTERN_MAX_OUT; i++) {
    const ISPatternIO *io = &pat->out[i];
    if (io->kind == IS_PAT_KIND_EMPTY || io->amount == 0)
      continue;
    if (io->kind != IS_PAT_KIND_ITEM || io->id == ITEM_NONE)
      return false;
    hasOut = true;
  }
  if (!hasOut)
    return false;
  for (uint32_t i = 0; i < pat->inCount && i < IS_PATTERN_MAX_IN; i++) {
    const ISPatternIO *io = &pat->in[i];
    if (io->kind == IS_PAT_KIND_EMPTY || io->amount == 0)
      continue;
    if (io->kind == IS_PAT_KIND_FLUID)
      return false;
    if (!IS_PatternIOConcrete(io))
      return false;
  }
  return true;
}

static ISPatInst *IS_CollectPatterns(ISContext *ctx, int *outCount) {
  ISPatInst *list = NULL;
  if (outCount)
    *outCount = 0;
  if (!ctx || !ctx->world || !ctx->nodes)
    return NULL;
  for (int n = 0; n < arrlen(ctx->nodes); n++) {
    ISNode node = ctx->nodes[n];
    BlockId bid = (BlockId)World_GetBlock(ctx->world, node.x, node.y, node.z);
    if (!IS_IsRole(bid, isProvider))
      continue;
    BlockState *pst = World_GetBlockState(ctx->world, node.x, node.y, node.z);
    int prio = pst ? BlockState_GetInt(pst, IS_PROVIDER_PRIORITY_KEY, 0) : 0;
    for (int slot = 0; slot < IS_PROVIDER_SLOTS; slot++) {
      ItemStack st = {0};
      if (!World_BlockStateGetSlot(ctx->world, node.x, node.y, node.z, slot,
                                   &st))
        continue;
      ISPattern *pat = IS_PatternOfStack(&st);
      if (!pat)
        continue;
      if (pat->shaped && !IS_PatternVirtualCraftable(pat))
        continue;
      ISPatInst inst = {0};
      inst.px = node.x;
      inst.py = node.y;
      inst.pz = node.z;
      inst.slot = slot;
      inst.priority = prio;
      inst.pat = *pat;
      arrput(list, inst);
    }
  }
  if (arrlen(list) > 1)
    qsort(list, (size_t)arrlen(list), sizeof(ISPatInst), IS_PatInstCompare);
  if (outCount)
    *outCount = arrlen(list);
  return list;
}

typedef struct {
  uint32_t id;
  U128 amt;
} ISPoolEntry;

typedef struct {
  ISPatInst *pats;
  int patCount;
  ISPoolEntry *stockItems;
  ISPoolEntry *prodItems;
  ISPoolEntry *stockFluids;
  ISPoolEntry *prodFluids;
  ISJob *job;
  ISPatternIO *missing;
  int visitKind[512];
  uint32_t visitId[512];
  int visitCount;
} ISPlanner;

static U128 IS_PoolTake(ISPoolEntry **pool, uint32_t id, U128 need) {
  if (!pool || need == 0)
    return 0;
  for (int i = 0; i < arrlen(*pool); i++) {
    if ((*pool)[i].id != id)
      continue;
    U128 take = (*pool)[i].amt < need ? (*pool)[i].amt : need;
    (*pool)[i].amt -= take;
    return take;
  }
  return 0;
}

static U128 IS_PoolPeek(ISPoolEntry *pool, uint32_t id) {
  for (int i = 0; i < arrlen(pool); i++)
    if (pool[i].id == id)
      return pool[i].amt;
  return 0;
}

static void IS_PoolAdd(ISPoolEntry **pool, uint32_t id, U128 amt) {
  if (!pool || id == 0 || amt == 0)
    return;
  for (int i = 0; i < arrlen(*pool); i++) {
    if ((*pool)[i].id == id) {
      (*pool)[i].amt += amt;
      return;
    }
  }
  ISPoolEntry e = {id, amt};
  arrput(*pool, e);
}

static void IS_PlannerAddMissing(ISPlanner *pl, ISPatternIO *io,
                                 U128 shortfall) {
  if (!pl || !io || io->kind == IS_PAT_KIND_EMPTY || shortfall == 0)
    return;
  for (int i = 0; i < arrlen(pl->missing); i++) {
    ISPatternIO *m = &pl->missing[i];
    if (m->kind == io->kind && m->id == io->id &&
        strcmp(m->tag, io->tag) == 0 &&
        (io->kind != IS_PAT_KIND_ITEM || m->amount == io->amount)) {
      m->amount += shortfall;
      return;
    }
  }
  ISPatternIO e = *io;
  e.amount = shortfall;
  arrput(pl->missing, e);
}

static bool IS_VisitingHas(ISPlanner *pl, int kind, uint32_t id) {
  for (int i = 0; i < pl->visitCount; i++)
    if (pl->visitKind[i] == kind && pl->visitId[i] == id)
      return true;
  return false;
}

static U128 IS_PlanDemandItem(ISPlanner *pl, ItemId id, U128 need);
static U128 IS_PlanDemandFluid(ISPlanner *pl, FluidId id, U128 need);
static U128 IS_PlanDemandTag(ISPlanner *pl, const char *tag, U128 need,
                             ItemId *outConcrete);

static const ISPatInst *IS_FindPatternItem(ISPlanner *pl, ItemId id,
                                           U128 *outAmt) {
  for (int i = 0; i < pl->patCount; i++) {
    const ISPatInst *pat = &pl->pats[i];
    for (uint32_t o = 0; o < pat->pat.outCount; o++) {
      const ISPatternIO *io = &pat->pat.out[o];
      if (io->kind == IS_PAT_KIND_ITEM && io->id == (uint32_t)id &&
          io->amount > 0) {
        if (outAmt)
          *outAmt = io->amount;
        return pat;
      }
    }
  }
  return NULL;
}

static const ISPatInst *IS_FindPatternFluid(ISPlanner *pl, FluidId id,
                                            U128 *outAmt) {
  for (int i = 0; i < pl->patCount; i++) {
    const ISPatInst *pat = &pl->pats[i];
    for (uint32_t o = 0; o < pat->pat.outCount; o++) {
      const ISPatternIO *io = &pat->pat.out[o];
      if (io->kind == IS_PAT_KIND_FLUID && io->id == (uint32_t)id &&
          io->amount > 0) {
        if (outAmt)
          *outAmt = io->amount;
        return pat;
      }
    }
  }
  return NULL;
}

static void IS_CreditOutputs(ISPlanner *pl, const ISPatInst *pat, U128 runs) {
  for (uint32_t o = 0; o < pat->pat.outCount; o++) {
    const ISPatternIO *io = &pat->pat.out[o];
    if (io->amount == 0)
      continue;
    if (io->kind == IS_PAT_KIND_ITEM)
      IS_PoolAdd(&pl->prodItems, io->id, io->amount * runs);
    else if (io->kind == IS_PAT_KIND_FLUID)
      IS_PoolAdd(&pl->prodFluids, io->id, io->amount * runs);
  }
}

static void IS_StepAddInput(ISJobStep *step, const ISPatternIO *io) {
  if (step == NULL || io == NULL || !IS_PatternIOConcrete(io))
    return;
  if (io->kind == IS_PAT_KIND_ITEM) {
    for (int i = 0; i < step->inCount; i++) {
      ISPatternIO *ex = &step->in[i];
      if (ex->kind == IS_PAT_KIND_ITEM && ex->id == io->id) {
        ex->amount += io->amount;
        return;
      }
    }
  } else if (io->kind == IS_PAT_KIND_FLUID) {
    for (int i = 0; i < step->inCount; i++) {
      ISPatternIO *ex = &step->in[i];
      if (ex->kind == IS_PAT_KIND_FLUID && ex->id == io->id) {
        ex->amount += io->amount;
        return;
      }
    }
  } else if (io->kind == IS_PAT_KIND_TAG) {
    for (int i = 0; i < step->inCount; i++) {
      ISPatternIO *ex = &step->in[i];
      if (ex->kind == IS_PAT_KIND_TAG && strcmp(ex->tag, io->tag) == 0) {
        ex->amount += io->amount;
        return;
      }
    }
  }
  if (step->inCount < IS_PATTERN_MAX_IN)
    step->in[step->inCount++] = *io;
}

static U128 IS_PlanDemandItem(ISPlanner *pl, ItemId id, U128 need) {
  if (!pl || id == ITEM_NONE || need == 0)
    return 0;
  U128 satisfied = 0;
  U128 take = IS_PoolTake(&pl->prodItems, (uint32_t)id, need);
  satisfied += take;
  need -= take;
  if (need > 0) {
    take = IS_PoolTake(&pl->stockItems, (uint32_t)id, need);
    if (take > 0) {
      ISJob_AddItemKey(pl->job, IS_ItemKeySimple(id, 0), take);
      satisfied += take;
      need -= take;
    }
  }
  if (need == 0)
    return satisfied;
  if (IS_VisitingHas(pl, IS_PAT_KIND_ITEM, (uint32_t)id) ||
      pl->visitCount >= 500) {
    ISPatternIO io = {0};
    io.kind = IS_PAT_KIND_ITEM;
    io.id = (uint32_t)id;
    io.amount = need;
    IS_PlannerAddMissing(pl, &io, need);
    return satisfied;
  }
  U128 outAmt = 0;
  const ISPatInst *pat = IS_FindPatternItem(pl, id, &outAmt);
  if (!pat || outAmt == 0) {
    ISPatternIO io = {0};
    io.kind = IS_PAT_KIND_ITEM;
    io.id = (uint32_t)id;
    io.amount = need;
    IS_PlannerAddMissing(pl, &io, need);
    return satisfied;
  }
  U128 runs = (need + outAmt - 1) / outAmt;
  pl->visitKind[pl->visitCount] = IS_PAT_KIND_ITEM;
  pl->visitId[pl->visitCount] = (uint32_t)id;
  pl->visitCount++;
  ISJobStep step = {0};
  step.providerX = pat->px;
  step.providerY = pat->py;
  step.providerZ = pat->pz;
  step.providerSlot = pat->slot;
  step.runsRemaining = runs;
  step.virtualCraft = pat->pat.shaped != 0;
  for (uint32_t ii = 0; ii < pat->pat.inCount; ii++) {
    const ISPatternIO *pio = &pat->pat.in[ii];
    if (pio->kind == IS_PAT_KIND_EMPTY || pio->amount == 0)
      continue;
    ISPatternIO conc = {0};
    U128 want = pio->amount * runs;
    if (pio->kind == IS_PAT_KIND_ITEM) {
      IS_PlanDemandItem(pl, (ItemId)pio->id, want);
      conc.kind = IS_PAT_KIND_ITEM;
      conc.id = pio->id;
      conc.amount = pio->amount;
    } else if (pio->kind == IS_PAT_KIND_FLUID) {
      IS_PlanDemandFluid(pl, (FluidId)pio->id, want);
      conc.kind = IS_PAT_KIND_FLUID;
      conc.id = pio->id;
      conc.amount = pio->amount;
    } else if (pio->kind == IS_PAT_KIND_TAG) {
      ItemId cid = ITEM_NONE;
      IS_PlanDemandTag(pl, pio->tag, want, &cid);
      if (cid != ITEM_NONE) {
        conc.kind = IS_PAT_KIND_ITEM;
        conc.id = (uint32_t)cid;
      } else {
        conc = *pio;
      }
      conc.amount = pio->amount;
    } else {
      continue;
    }
    IS_StepAddInput(&step, &conc);
  }
  pl->visitCount--;
  for (uint32_t o = 0;
       o < pat->pat.outCount && step.outCount < IS_PATTERN_MAX_OUT; o++) {
    const ISPatternIO *io = &pat->pat.out[o];
    if (!IS_PatternIOConcrete(io))
      continue;
    step.out[step.outCount++] = *io;
  }
  arrput(pl->job->steps, step);
  IS_CreditOutputs(pl, pat, runs);
  take = IS_PoolTake(&pl->prodItems, (uint32_t)id, need);
  satisfied += take;
  return satisfied;
}

static U128 IS_PlanDemandFluid(ISPlanner *pl, FluidId id, U128 need) {
  if (!pl || id == FLUID_NONE || need == 0)
    return 0;
  U128 satisfied = 0;
  U128 take = IS_PoolTake(&pl->prodFluids, (uint32_t)id, need);
  satisfied += take;
  need -= take;
  if (need > 0) {
    take = IS_PoolTake(&pl->stockFluids, (uint32_t)id, need);
    if (take > 0) {
      ISJob_AddFluid(pl->job, id, take);
      satisfied += take;
      need -= take;
    }
  }
  if (need == 0)
    return satisfied;
  if (IS_VisitingHas(pl, IS_PAT_KIND_FLUID, (uint32_t)id) ||
      pl->visitCount >= 500) {
    ISPatternIO io = {0};
    io.kind = IS_PAT_KIND_FLUID;
    io.id = (uint32_t)id;
    io.amount = need;
    IS_PlannerAddMissing(pl, &io, need);
    return satisfied;
  }
  U128 outAmt = 0;
  const ISPatInst *pat = IS_FindPatternFluid(pl, id, &outAmt);
  if (!pat || outAmt == 0) {
    ISPatternIO io = {0};
    io.kind = IS_PAT_KIND_FLUID;
    io.id = (uint32_t)id;
    io.amount = need;
    IS_PlannerAddMissing(pl, &io, need);
    return satisfied;
  }
  U128 runs = (need + outAmt - 1) / outAmt;
  pl->visitKind[pl->visitCount] = IS_PAT_KIND_FLUID;
  pl->visitId[pl->visitCount] = (uint32_t)id;
  pl->visitCount++;
  ISJobStep step = {0};
  step.providerX = pat->px;
  step.providerY = pat->py;
  step.providerZ = pat->pz;
  step.providerSlot = pat->slot;
  step.runsRemaining = runs;
  step.virtualCraft = pat->pat.shaped != 0;
  for (uint32_t ii = 0; ii < pat->pat.inCount; ii++) {
    const ISPatternIO *pio = &pat->pat.in[ii];
    if (pio->kind == IS_PAT_KIND_EMPTY || pio->amount == 0)
      continue;
    ISPatternIO conc = {0};
    U128 want = pio->amount * runs;
    if (pio->kind == IS_PAT_KIND_ITEM) {
      IS_PlanDemandItem(pl, (ItemId)pio->id, want);
      conc.kind = IS_PAT_KIND_ITEM;
      conc.id = pio->id;
      conc.amount = pio->amount;
    } else if (pio->kind == IS_PAT_KIND_FLUID) {
      IS_PlanDemandFluid(pl, (FluidId)pio->id, want);
      conc.kind = IS_PAT_KIND_FLUID;
      conc.id = pio->id;
      conc.amount = pio->amount;
    } else if (pio->kind == IS_PAT_KIND_TAG) {
      ItemId cid = ITEM_NONE;
      IS_PlanDemandTag(pl, pio->tag, want, &cid);
      if (cid != ITEM_NONE) {
        conc.kind = IS_PAT_KIND_ITEM;
        conc.id = (uint32_t)cid;
      } else {
        conc = *pio;
      }
      conc.amount = pio->amount;
    } else {
      continue;
    }
    IS_StepAddInput(&step, &conc);
  }
  pl->visitCount--;
  for (uint32_t o = 0;
       o < pat->pat.outCount && step.outCount < IS_PATTERN_MAX_OUT; o++) {
    const ISPatternIO *io = &pat->pat.out[o];
    if (!IS_PatternIOConcrete(io))
      continue;
    step.out[step.outCount++] = *io;
  }
  arrput(pl->job->steps, step);
  IS_CreditOutputs(pl, pat, runs);
  take = IS_PoolTake(&pl->prodFluids, (uint32_t)id, need);
  satisfied += take;
  return satisfied;
}

static U128 IS_PlanDemandTag(ISPlanner *pl, const char *tag, U128 need,
                             ItemId *outConcrete) {
  if (outConcrete)
    *outConcrete = ITEM_NONE;
  if (!pl || !tag || !tag[0] || need == 0)
    return 0;
  ItemId *cands = NULL;
  for (int i = 0; i < arrlen(pl->stockItems); i++) {
    ItemId id = (ItemId)pl->stockItems[i].id;
    if (!Item_HasTag(id, tag))
      continue;
    bool seen = false;
    for (int j = 0; j < arrlen(cands); j++)
      if (cands[j] == id) {
        seen = true;
        break;
      }
    if (!seen)
      arrput(cands, id);
  }
  for (int i = 0; i < pl->patCount; i++) {
    for (uint32_t o = 0; o < pl->pats[i].pat.outCount; o++) {
      const ISPatternIO *io = &pl->pats[i].pat.out[o];
      if (io->kind != IS_PAT_KIND_ITEM || io->amount == 0)
        continue;
      ItemId id = (ItemId)io->id;
      if (!Item_HasTag(id, tag))
        continue;
      bool seen = false;
      for (int j = 0; j < arrlen(cands); j++)
        if (cands[j] == id) {
          seen = true;
          break;
        }
      if (!seen)
        arrput(cands, id);
    }
  }
  ItemId best = ITEM_NONE;
  U128 bestStock = 0;
  bool bestHasPat = false;
  for (int i = 0; i < arrlen(cands); i++) {
    ItemId id = cands[i];
    U128 stock = IS_PoolPeek(pl->stockItems, (uint32_t)id) +
                 IS_PoolPeek(pl->prodItems, (uint32_t)id);
    U128 dummy = 0;
    bool hasPat = IS_FindPatternItem(pl, id, &dummy) != NULL;
    bool better = false;
    if (best == ITEM_NONE)
      better = true;
    else if (stock >= need && bestStock < need)
      better = true;
    else if ((stock >= need) == (bestStock >= need)) {
      if (hasPat && !bestHasPat && stock < need)
        better = true;
      else if (stock > bestStock)
        better = true;
    }
    if (better) {
      best = id;
      bestStock = stock;
      bestHasPat = hasPat;
    }
    (void)bestHasPat;
  }
  arrfree(cands);
  if (best == ITEM_NONE) {
    ISPatternIO io = {0};
    io.kind = IS_PAT_KIND_TAG;
    strncpy(io.tag, tag, sizeof(io.tag) - 1);
    io.amount = need;
    IS_PlannerAddMissing(pl, &io, need);
    return 0;
  }
  if (outConcrete)
    *outConcrete = best;
  return IS_PlanDemandItem(pl, best, need);
}

typedef struct {
  ISJob *job;
  ISPatternIO *missing;
} ISPlanResult;

static ISPlanResult IS_PlanJob(ISContext *ctx, int targetKind, ItemId tItem,
                               FluidId tFluid, U128 amount) {
  ISPlanResult res = {0};
  if (!ctx || !ctx->net || amount == 0)
    return res;
  ISPlanner pl = {0};
  pl.pats = IS_CollectPatterns(ctx, &pl.patCount);
  for (int i = 0; i < hmlen(ctx->net->items); i++) {
    ISItemEntry e = ctx->net->items[i];
    if (e.key.instanceId == 0 && e.key.fluidId == FLUID_NONE &&
        e.key.fluidLo == 0 && e.key.fluidHi == 0 && e.value > 0)
      IS_PoolAdd(&pl.stockItems, (uint32_t)e.key.id, e.value);
  }
  for (int i = 0; i < hmlen(ctx->net->fluids); i++) {
    ISFluidEntry e = ctx->net->fluids[i];
    if (e.key != FLUID_NONE && e.value > 0)
      IS_PoolAdd(&pl.stockFluids, (uint32_t)e.key, e.value);
  }
  pl.job = (ISJob *)calloc(1, sizeof(ISJob));
  if (!pl.job) {
    arrfree(pl.pats);
    arrfree(pl.stockItems);
    arrfree(pl.prodItems);
    arrfree(pl.stockFluids);
    arrfree(pl.prodFluids);
    return res;
  }
  pl.job->targetKind = targetKind;
  pl.job->targetItem = tItem;
  pl.job->targetFluid = tFluid;
  pl.job->targetAmount = amount;
  if (targetKind == IS_PAT_KIND_FLUID) {
    for (int i = 0; i < arrlen(pl.stockFluids); i++)
      if (pl.stockFluids[i].id == (uint32_t)tFluid)
        pl.stockFluids[i].amt = 0;
  } else {
    for (int i = 0; i < arrlen(pl.stockItems); i++)
      if (pl.stockItems[i].id == (uint32_t)tItem)
        pl.stockItems[i].amt = 0;
  }
  if (targetKind == IS_PAT_KIND_FLUID)
    IS_PlanDemandFluid(&pl, tFluid, amount);
  else
    IS_PlanDemandItem(&pl, tItem, amount);
  res.job = pl.job;
  res.missing = pl.missing;
  arrfree(pl.pats);
  arrfree(pl.stockItems);
  arrfree(pl.prodItems);
  arrfree(pl.stockFluids);
  arrfree(pl.prodFluids);
  return res;
}

static ISJobNetSlot *IS_GetJobNet(ISKey key, bool create) {
  ptrdiff_t idx = hmgeti(isJobNetworks, key);
  if (idx >= 0)
    return &isJobNetworks[idx];
  if (!create)
    return NULL;
  ISJobNetSlot empty = {0};
  empty.key = key;
  hmputs(isJobNetworks, empty);
  idx = hmgeti(isJobNetworks, key);
  return idx >= 0 ? &isJobNetworks[idx] : NULL;
}

static void IS_DumpJobBuffer(ISContext *ctx, ISJob *job) {
  if (!ctx || !job)
    return;
  for (int i = 0; i < hmlen(job->bufferItems); i++) {
    ISItemEntry e = job->bufferItems[i];
    U128 phys = ISJob_CountPhysItem(job, e.key);
    U128 dump = e.value > phys ? e.value - phys : 0;
    if (dump > 0)
      IS_AddItemKey(ctx, e.key, dump);
  }
  for (int i = 0; i < hmlen(job->bufferFluids); i++) {
    ISFluidEntry e = job->bufferFluids[i];
    U128 phys = ISJob_CountPhysFluid(job, e.key);
    U128 dump = e.value > phys ? e.value - phys : 0;
    if (dump > 0)
      IS_AddFluid(ctx, e.key, dump);
  }
}

static bool IS_CommitJob(ISContext *ctx, ISJob *job) {
  if (!ctx || !ctx->net || !job)
    return false;
  if (arrlen(job->steps) == 0) {
    IS_FreeJobContents(job);
    free(job);
    return true;
  }
  int nItems = hmlen(job->bufferItems);
  int nFluids = hmlen(job->bufferFluids);
  for (int i = 0; i < nItems; i++) {
    ISItemEntry e = job->bufferItems[i];
    U128 moved = IS_RemoveItemKey(ctx, e.key, e.value);
    if (moved != e.value) {
      for (int j = 0; j < i; j++)
        IS_AddItemKey(ctx, job->bufferItems[j].key, job->bufferItems[j].value);
      return false;
    }
  }
  for (int i = 0; i < nFluids; i++) {
    ISFluidEntry e = job->bufferFluids[i];
    U128 moved = IS_RemoveFluid(ctx, e.key, e.value);
    if (moved != e.value) {
      for (int j = 0; j < nItems; j++)
        IS_AddItemKey(ctx, job->bufferItems[j].key, job->bufferItems[j].value);
      for (int j = 0; j < i; j++)
        IS_AddFluid(ctx, job->bufferFluids[j].key, job->bufferFluids[j].value);
      return false;
    }
  }
  job->id = isNextJobId++;
  ISJobNetSlot *jn = IS_GetJobNet(ctx->net->key, true);
  if (!jn)
    return false;
  arrput(jn->jobs, *job);
  free(job);
  return true;
}

static bool IS_CancelJob(ISContext *ctx, uint64_t jobId) {
  if (!ctx || !ctx->net)
    return false;
  ISJobNetSlot *jn = IS_GetJobNet(ctx->net->key, false);
  if (!jn)
    return false;
  for (int i = 0; i < arrlen(jn->jobs); i++) {
    if (jn->jobs[i].id != jobId)
      continue;
    IS_DumpJobBuffer(ctx, &jn->jobs[i]);
    IS_FreeJobContents(&jn->jobs[i]);
    arrdel(jn->jobs, i);
    return true;
  }
  return false;
}

bool IS_RequestCraft(World *w, int x, int y, int z, int targetKind, ItemId item,
                     FluidId fluid, U128 amount) {
  ISContext ctx;
  if (!IS_Open(&ctx, w, x, y, z)) {
    IS_Close(&ctx);
    return false;
  }
  ISPlanResult plan = IS_PlanJob(&ctx, targetKind, item, fluid, amount);
  bool ok = false;
  if (arrlen(plan.missing) == 0 && plan.job != NULL) {
    ok = IS_CommitJob(&ctx, plan.job);
    if (!ok) {
      IS_FreeJobContents(plan.job);
      free(plan.job);
    }
  } else if (plan.job) {
    IS_FreeJobContents(plan.job);
    free(plan.job);
  }
  arrfree(plan.missing);
  IS_Close(&ctx);
  return ok;
}

int IS_ActiveJobCount(World *w, int x, int y, int z) {
  ISContext ctx;
  if (!IS_Open(&ctx, w, x, y, z)) {
    IS_Close(&ctx);
    return 0;
  }
  ISJobNetSlot *jn = IS_GetJobNet(ctx.net->key, false);
  int n = jn ? arrlen(jn->jobs) : 0;
  IS_Close(&ctx);
  return n;
}

void IS_StoreInsertItem(ISContext *ctx, ItemStack *stack) {
  if (ctx == NULL || stack == NULL || stack->count == 0 ||
      stack->id == ITEM_NONE)
    return;
  U128 added = IS_AddItemKey(ctx, IS_ItemKeyOf(stack), stack->count);
  stack->count -= added;
  if (stack->count == 0)
    ItemStack_Clear(stack);
}

static bool IS_ExternalFace(World *w, int x, int y, int z, int f) {
  BlockState *st = World_GetBlockState(w, x, y, z);
  int mask = st ? BlockState_GetInt(st, BLOCK_FACE_MODE_KEY, 0) : 0;
  if (mask != 0 && ((mask >> f) & 1) == 0)
    return false;
  return IS_FaceOpen(w, x, y, z, f);
}

static U128 IS_InsertIntoCap(World *w, const ItemCapability *cap, ItemId id,
                             U128 amount) {
  int n = ItemCap_SlotCount(cap);
  U128 left = amount;
  const MachineDef *m =
      Block_GetMachineDef((BlockId)World_GetBlock(w, cap->x, cap->y, cap->z));
  U128 max = ItemStack_Max(id);
  for (int slot = 0; slot < n && left > 0; slot++) {
    ItemStack cur = {0};
    if (!ItemCap_Get(cap, slot, &cur))
      continue;
    if (cur.count > 0 && cur.id != id)
      continue;
    U128 space = cur.count == 0 ? max : (cur.count < max ? max - cur.count : 0);
    U128 move = left < space ? left : space;
    if (move == 0)
      continue;
    if (m != NULL && !Machine_SlotAccept(m, slot, id, cur.count + move))
      continue;
    cur.id = id;
    cur.count += move;
    if (!ItemCap_Set(cap, slot, cur))
      continue;
    left -= move;
  }
  return amount - left;
}

static void IS_ControllerTick(World *w, int x, int y, int z, BlockId id,
                              uint64_t tickTime) {
  (void)id;
  EnergyCapability cap = {w, x, y, z, 0};
  if (!World_GetEnergyCapability(w, x, y, z, &cap))
    return;
  U128 amount = 0, capacity = 0;
  if (!EnergyCap_Get(&cap, 0, &amount, &capacity) || amount == 0)
    return;
  if ((tickTime % 20ull) != 0ull)
    return;
  ISContext ctx;
  if (IS_Open(&ctx, w, x, y, z)) {
    EnergyCap_Remove(&cap, 0, (U128)(IS_CTRL_UPKEEP * 20));
    IS_Close(&ctx);
  }
}

static bool IS_ProviderGetTarget(World *w, int x, int y, int z, int *tx,
                                 int *ty, int *tz, int *face) {
  BlockState *st = World_GetBlockState(w, x, y, z);
  if (st == NULL || BlockState_GetInt(st, "is_provider_has_target", 0) == 0)
    return false;
  if (tx)
    *tx = BlockState_GetInt(st, IS_PROVIDER_TX_KEY, x);
  if (ty)
    *ty = BlockState_GetInt(st, IS_PROVIDER_TY_KEY, y);
  if (tz)
    *tz = BlockState_GetInt(st, IS_PROVIDER_TZ_KEY, z);
  if (face)
    *face = BlockState_GetInt(st, IS_PROVIDER_FACE_KEY, 0);
  return true;
}

static void IS_ProviderSetTarget(World *w, int x, int y, int z, int tx, int ty,
                                 int tz, int face) {
  BlockState *st = World_EnsureBlockState(w, x, y, z);
  if (st == NULL)
    return;
  BlockState_SetInt(st, "is_provider_has_target", 1);
  BlockState_SetInt(st, IS_PROVIDER_TX_KEY, tx);
  BlockState_SetInt(st, IS_PROVIDER_TY_KEY, ty);
  BlockState_SetInt(st, IS_PROVIDER_TZ_KEY, tz);
  BlockState_SetInt(st, IS_PROVIDER_FACE_KEY, face);
  w->stateChanges++;
}

static bool IS_StepBufferHas(ISJob *job, ISJobStep *step, ISContext *ctx,
                             bool allowGeneral) {
  for (int i = 0; i < step->inCount; i++) {
    const ISPatternIO *io = &step->in[i];
    U128 have = 0;
    if (io->kind == IS_PAT_KIND_ITEM) {
      have = ISJob_CountItemKey(job, IS_ItemKeySimple((ItemId)io->id, 0));
      if (allowGeneral)
        have += IS_StoreItem(ctx, (ItemId)io->id);
    } else if (io->kind == IS_PAT_KIND_FLUID) {
      have = ISJob_CountFluid(job, (FluidId)io->id);
      if (allowGeneral)
        have += IS_StoreFluid(ctx, (FluidId)io->id);
    } else {
      return false;
    }
    if (have < io->amount)
      return false;
  }
  return true;
}

static void IS_ConsumeStepInputs(ISContext *ctx, ISJob *job, ISJobStep *step,
                                 bool allowGeneral, U128 *physRemoved) {
  for (int i = 0; i < step->inCount; i++) {
    const ISPatternIO *io = &step->in[i];
    U128 need = io->amount;
    if (io->kind == IS_PAT_KIND_ITEM) {
      ISItemKey key = IS_ItemKeySimple((ItemId)io->id, 0);
      U128 got = ISJob_RemoveItemKey(job, key, need);
      U128 physAvail = ISJob_CountPhysItem(job, key);
      U128 physTake = got < physAvail ? got : physAvail;
      if (physRemoved)
        physRemoved[i] = physTake;
      if (physTake > 0) {
        ISJob_RemovePhysItem(job, key, physTake);
        IS_RemoveItem(ctx, (ItemId)io->id, 0, physTake);
      }
      need -= got;
      if (need > 0 && allowGeneral)
        IS_RemoveItem(ctx, (ItemId)io->id, 0, need);
    } else if (io->kind == IS_PAT_KIND_FLUID) {
      U128 got = ISJob_RemoveFluid(job, (FluidId)io->id, need);
      U128 physAvail = ISJob_CountPhysFluid(job, (FluidId)io->id);
      U128 physTake = got < physAvail ? got : physAvail;
      if (physRemoved)
        physRemoved[i] = physTake;
      if (physTake > 0) {
        ISJob_RemovePhysFluid(job, (FluidId)io->id, physTake);
        IS_RemoveFluid(ctx, (FluidId)io->id, physTake);
      }
      need -= got;
      if (need > 0 && allowGeneral)
        IS_RemoveFluid(ctx, (FluidId)io->id, need);
    }
  }
}

static void IS_RefundStepInputs(ISJob *job, ISJobStep *step,
                                const U128 *physRemoved) {
  for (int i = 0; i < step->inCount; i++) {
    const ISPatternIO *io = &step->in[i];
    if (io->kind == IS_PAT_KIND_ITEM) {
      ISJob_AddItemKey(job, IS_ItemKeySimple((ItemId)io->id, 0), io->amount);
      if (physRemoved && physRemoved[i] > 0)
        ISJob_AddPhysItem(job, IS_ItemKeySimple((ItemId)io->id, 0),
                          physRemoved[i]);
    } else if (io->kind == IS_PAT_KIND_FLUID) {
      ISJob_AddFluid(job, (FluidId)io->id, io->amount);
      if (physRemoved && physRemoved[i] > 0)
        ISJob_AddPhysFluid(job, (FluidId)io->id, physRemoved[i]);
    }
  }
}

static bool IS_MachineBusyForStep(World *w, int tx, int ty, int tz, int face,
                                  ISJobStep *step) {
  BlockDir nside = BlockDir_Opposite((BlockDir)face);
  ItemCapability ic = {0};
  if (World_GetItemCapabilityOnSide(w, tx, ty, tz, nside, &ic)) {
    int slots = ItemCap_SlotCount(&ic);
    for (int s = 0; s < slots; s++) {
      ItemStack cur = {0};
      if (!ItemCap_Get(&ic, s, &cur) || cur.count == 0 || cur.id == ITEM_NONE)
        continue;
      for (int i = 0; i < step->inCount; i++)
        if (step->in[i].kind == IS_PAT_KIND_ITEM &&
            step->in[i].id == (uint32_t)cur.id)
          return true;
    }
  }
  FluidCapability fc = {0};
  if (World_GetFluidCapabilityOnSide(w, tx, ty, tz, nside, &fc)) {
    int tanks = FluidCap_TankCount(&fc);
    for (int t = 0; t < tanks; t++) {
      FluidStack fs = {0};
      U128 capv = 0;
      if (!FluidCap_Get(&fc, t, &fs, &capv) || fs.id == FLUID_NONE ||
          fs.amount == 0)
        continue;
      for (int i = 0; i < step->inCount; i++)
        if (step->in[i].kind == IS_PAT_KIND_FLUID &&
            step->in[i].id == (uint32_t)fs.id)
          return true;
    }
  }
  return false;
}

static bool IS_SimPushItems(World *w, int tx, int ty, int tz, int face,
                            ISJobStep *step) {
  bool any = false;
  for (int i = 0; i < step->inCount; i++)
    if (step->in[i].kind == IS_PAT_KIND_ITEM) {
      any = true;
      break;
    }
  if (!any)
    return true;
  ItemCapability cap = {0};
  BlockDir nside = BlockDir_Opposite((BlockDir)face);
  if (!World_GetItemCapabilityOnSide(w, tx, ty, tz, nside, &cap))
    return false;
  int n = ItemCap_SlotCount(&cap);
  ItemStack *sim = NULL;
  for (int i = 0; i < n; i++) {
    ItemStack cur = {0};
    if (!ItemCap_Get(&cap, i, &cur))
      cur = (ItemStack){0};
    arrput(sim, cur);
  }
  const MachineDef *m =
      Block_GetMachineDef((BlockId)World_GetBlock(w, tx, ty, tz));
  bool ok = true;
  for (int ii = 0; ii < step->inCount && ok; ii++) {
    const ISPatternIO *io = &step->in[ii];
    if (io->kind != IS_PAT_KIND_ITEM)
      continue;
    U128 left = io->amount;
    U128 maxStack = (U128)ItemStack_Max((ItemId)io->id);
    for (int sl = 0; sl < n && left > 0; sl++) {
      ItemStack *cur = &sim[sl];
      if (cur->count > 0 &&
          (cur->id != (ItemId)io->id || cur->instanceId != 0 ||
           cur->fluid.id != FLUID_NONE))
        continue;
      U128 space = cur->count == 0
                       ? maxStack
                       : (cur->count < maxStack ? maxStack - cur->count : 0);
      if (space == 0)
        continue;
      U128 move = left < space ? left : space;
      if (m != NULL &&
          !Machine_SlotAccept(m, sl, (ItemId)io->id, cur->count + move))
        continue;
      cur->id = (ItemId)io->id;
      cur->count += move;
      left -= move;
    }
    if (left > 0)
      ok = false;
  }
  arrfree(sim);
  return ok;
}

static bool IS_SimPushFluids(World *w, int tx, int ty, int tz, int face,
                             ISJobStep *step) {
  bool any = false;
  for (int i = 0; i < step->inCount; i++)
    if (step->in[i].kind == IS_PAT_KIND_FLUID) {
      any = true;
      break;
    }
  if (!any)
    return true;
  FluidCapability cap = {0};
  BlockDir nside = BlockDir_Opposite((BlockDir)face);
  if (!World_GetFluidCapabilityOnSide(w, tx, ty, tz, nside, &cap))
    return false;
  int tanks = FluidCap_TankCount(&cap);
  FluidStack *sim = NULL;
  U128 *caps = NULL;
  for (int t = 0; t < tanks; t++) {
    FluidStack fs = {0};
    U128 c = 0;
    if (!FluidCap_Get(&cap, t, &fs, &c))
      fs = (FluidStack){0};
    arrput(sim, fs);
    arrput(caps, c);
  }
  bool ok = true;
  for (int ii = 0; ii < step->inCount && ok; ii++) {
    const ISPatternIO *io = &step->in[ii];
    if (io->kind != IS_PAT_KIND_FLUID)
      continue;
    U128 left = io->amount;
    for (int t = 0; t < tanks && left > 0; t++) {
      if (!FluidCap_TankAllowsSide(&cap, t, nside))
        continue;
      FluidStack *cur = &sim[t];
      if (cur->amount > 0 && cur->id != (FluidId)io->id)
        continue;
      U128 space = caps[t] > cur->amount ? caps[t] - cur->amount : 0;
      U128 move = left < space ? left : space;
      cur->id = (FluidId)io->id;
      cur->amount += move;
      left -= move;
    }
    if (left > 0)
      ok = false;
  }
  arrfree(sim);
  arrfree(caps);
  return ok;
}

static bool IS_PushStepBatch(World *w, ISJobStep *step, int tx, int ty, int tz,
                             int face) {
  BlockDir nside = BlockDir_Opposite((BlockDir)face);
  for (int i = 0; i < step->inCount; i++) {
    const ISPatternIO *io = &step->in[i];
    if (io->kind == IS_PAT_KIND_ITEM) {
      ItemCapability cap = {0};
      if (!World_GetItemCapabilityOnSide(w, tx, ty, tz, nside, &cap))
        return false;
      U128 moved = IS_InsertIntoCap(w, &cap, (ItemId)io->id, io->amount);
      if (moved != io->amount)
        return false;
    } else if (io->kind == IS_PAT_KIND_FLUID) {
      FluidCapability cap = {0};
      if (!World_GetFluidCapabilityOnSide(w, tx, ty, tz, nside, &cap))
        return false;
      U128 left = io->amount;
      int tanks = FluidCap_TankCount(&cap);
      for (int t = 0; t < tanks && left > 0; t++) {
        if (!FluidCap_TankAllowsSide(&cap, t, nside))
          continue;
        U128 moved = FluidCap_Add(&cap, t, (FluidId)io->id, left);
        left -= moved;
      }
      if (left > 0)
        return false;
    }
  }
  return true;
}

static void IS_AccountPulledItem(ISContext *ctx, int px, int py, int pz,
                                 const ItemStack *got) {
  (void)ctx;
  if (!got || got->id == ITEM_NONE)
    return;
  ISJobNetSlot *jn = IS_GetJobNet(ctx->net->key, false);
  if (!jn)
    return;
  U128 left = got->count;
  for (int ji = 0; ji < arrlen(jn->jobs) && left > 0; ji++) {
    ISJob *job = &jn->jobs[ji];
    for (int si = 0; si < arrlen(job->steps) && left > 0; si++) {
      ISJobStep *step = &job->steps[si];
      if (step->providerX != px || step->providerY != py ||
          step->providerZ != pz)
        continue;
      for (int oi = 0; oi < step->outCount && left > 0; oi++) {
        if (step->expOut[oi] == 0)
          continue;
        const ISPatternIO *io = &step->out[oi];
        if (io->kind != IS_PAT_KIND_ITEM || io->id != (uint32_t)got->id)
          continue;
        U128 move = left < step->expOut[oi] ? left : step->expOut[oi];
        step->expOut[oi] -= move;
        left -= move;
        ISJob_AddItemKey(job, IS_ItemKeySimple(got->id, 0), move);
        ISJob_AddPhysItem(job, IS_ItemKeySimple(got->id, 0), move);
      }
    }
  }
}

static void IS_AccountPulledFluid(ISContext *ctx, int px, int py, int pz,
                                  FluidId fid, U128 amount) {
  if (fid == FLUID_NONE || amount == 0)
    return;
  ISJobNetSlot *jn = IS_GetJobNet(ctx->net->key, false);
  if (!jn)
    return;
  U128 left = amount;
  for (int ji = 0; ji < arrlen(jn->jobs) && left > 0; ji++) {
    ISJob *job = &jn->jobs[ji];
    for (int si = 0; si < arrlen(job->steps) && left > 0; si++) {
      ISJobStep *step = &job->steps[si];
      if (step->providerX != px || step->providerY != py ||
          step->providerZ != pz)
        continue;
      for (int oi = 0; oi < step->outCount && left > 0; oi++) {
        if (step->expOut[oi] == 0)
          continue;
        const ISPatternIO *io = &step->out[oi];
        if (io->kind != IS_PAT_KIND_FLUID || io->id != (uint32_t)fid)
          continue;
        U128 move = left < step->expOut[oi] ? left : step->expOut[oi];
        step->expOut[oi] -= move;
        left -= move;
        ISJob_AddFluid(job, fid, move);
        ISJob_AddPhysFluid(job, fid, move);
      }
    }
  }
}

static void IS_ProviderPull(ISContext *ctx, int px, int py, int pz) {
  World *w = ctx->world;
  int tx = 0, ty = 0, tz = 0, face = 0;
  if (!IS_ProviderGetTarget(w, px, py, pz, &tx, &ty, &tz, &face))
    return;
  if ((BlockId)World_GetBlock(w, tx, ty, tz) == BLOCK_AIR)
    return;
  BlockDir nside = BlockDir_Opposite((BlockDir)face);
  const MachineDef *m =
      Block_GetMachineDef((BlockId)World_GetBlock(w, tx, ty, tz));
  ItemCapability ic = {0};
  if (World_GetItemCapabilityOnSide(w, tx, ty, tz, nside, &ic)) {
    int slots = ItemCap_SlotCount(&ic);
    for (int s = 0; s < slots; s++) {
      if (m != NULL) {
        const MachineSlot *ms = Machine_Slot(m, s);
        if (!ms || ms->role != MACHINE_SLOT_OUTPUT)
          continue;
      } else if (!ItemSlotExtractable(w, tx, ty, tz, s)) {
        continue;
      }
      ItemStack cur = {0};
      if (!ItemCap_Get(&ic, s, &cur) || cur.count == 0 || cur.id == ITEM_NONE)
        continue;
      ItemStack got = cur;
      if (!ItemCap_Set(&ic, s, (ItemStack){0}))
        continue;
      IS_AddItemKey(ctx, IS_ItemKeyOf(&got), got.count);
      IS_AccountPulledItem(ctx, px, py, pz, &got);
    }
  }
  FluidCapability fc = {0};
  if (World_GetFluidCapabilityOnSide(w, tx, ty, tz, nside, &fc)) {
    int tanks = FluidCap_TankCount(&fc);
    for (int t = 0; t < tanks; t++) {
      if (!FluidCap_TankAllowsSide(&fc, t, nside))
        continue;
      if (m != NULL && t < m->fluidTankCount && !m->fluidTanks[t].output)
        continue;
      FluidStack fs = {0};
      U128 capv = 0;
      if (!FluidCap_Get(&fc, t, &fs, &capv) || fs.id == FLUID_NONE ||
          fs.amount == 0)
        continue;
      U128 moved = FluidCap_Remove(&fc, t, fs.id, fs.amount);
      if (moved > 0) {
        FluidId fid = fs.id;
        IS_AddFluid(ctx, fid, moved);
        IS_AccountPulledFluid(ctx, px, py, pz, fid, moved);
      }
    }
  }
}

static bool IS_StepDone(ISJobStep *step) {
  if (step->runsRemaining > 0)
    return false;
  for (int i = 0; i < step->outCount; i++)
    if (step->expOut[i] > 0)
      return false;
  return true;
}

static void IS_ProviderBuildGuiSlots(GuiScreen *scr, GuiLayout *l,
                                     struct GameState *game,
                                     const MachineDef *m,
                                     ItemStack *previewSlots, bool bound) {
  (void)game;
  (void)previewSlots;
  (void)bound;
  int cols = 9;
  int step = l->slotSize + l->pad;
  int rows = (m->slotCount + cols - 1) / cols;
  int gx = l->panelX + l->pad;
  int gy = l->contentY;
  int availH = l->mainY - l->contentY - 8;
  if (availH < l->slotSize)
    availH = l->slotSize;
  Rectangle viewport = {(float)gx, (float)gy, (float)(cols * step),
                        (float)availH};
  Gui_BeginScrollArea(scr, viewport);
  ItemId pat = Item_FromName("Encoded Pattern");
  for (int i = 0; i < m->slotCount; i++) {
    int col = i % cols, row = i / cols;
    Rectangle rect = {(float)(gx + col * step), (float)(gy + row * step),
                      (float)l->slotSize, (float)l->slotSize};
    int idx = Gui_AddMachineSlotBound(scr, rect, m, i);
    if (idx >= 0) {
      scr->slots[idx].scrolled = true;
      if (pat != ITEM_NONE)
        scr->slots[idx].ghost = (ItemStack){pat, 1, {0, 0}};
    }
  }
  scr->scrollContentH = rows * step;
  Gui_EndScrollArea(scr);
}

static void IS_ProviderTick(World *w, int x, int y, int z, BlockId id,
                            uint64_t tickTime) {
  (void)id;
  ISContext ctx;
  if (!IS_Open(&ctx, w, x, y, z)) {
    IS_Close(&ctx);
    return;
  }
  IS_ProviderPull(&ctx, x, y, z);
  ISJobNetSlot *jn = IS_GetJobNet(ctx.net->key, false);
  if (!jn || arrlen(jn->jobs) == 0) {
    IS_Close(&ctx);
    return;
  }
  int budget = 8;
  int start = (int)(tickTime % (uint64_t)(arrlen(jn->jobs) > 0 ? arrlen(jn->jobs) : 1));
  if (jn) {
    int totalJobs = arrlen(jn->jobs);
    for (int jnpass = 0; jnpass < totalJobs && budget > 0; jnpass++) {
      int ji = (start + jnpass) % totalJobs;
      ISJob *job = &jn->jobs[ji];
      for (int si = 0; si < arrlen(job->steps); si++) {
        ISJobStep *step = &job->steps[si];
        if (step->done)
          continue;
        if (IS_StepDone(step)) {
          step->done = true;
          continue;
        }
        if (step->providerX != x || step->providerY != y ||
            step->providerZ != z)
          continue;
        if (step->virtualCraft) {
          while (step->runsRemaining > 0 &&
                 IS_StepBufferHas(job, step, &ctx, false)) {
            U128 physRemoved[IS_PATTERN_MAX_IN];
            memset(physRemoved, 0, sizeof(physRemoved));
            IS_ConsumeStepInputs(&ctx, job, step, false, physRemoved);
            bool produced = false;
            for (int oi = 0; oi < step->outCount; oi++) {
              const ISPatternIO *io = &step->out[oi];
              if (io->kind == IS_PAT_KIND_ITEM && io->amount > 0) {
                IS_AddItemKey(&ctx, IS_ItemKeySimple((ItemId)io->id, 0),
                              io->amount);
                ISJob_AddItemKey(job, IS_ItemKeySimple((ItemId)io->id, 0),
                                 io->amount);
                ISJob_AddPhysItem(job, IS_ItemKeySimple((ItemId)io->id, 0),
                                  io->amount);
                produced = true;
              } else if (io->kind == IS_PAT_KIND_FLUID && io->amount > 0) {
                IS_AddFluid(&ctx, (FluidId)io->id, io->amount);
                ISJob_AddFluid(job, (FluidId)io->id, io->amount);
                ISJob_AddPhysFluid(job, (FluidId)io->id, io->amount);
                produced = true;
              }
            }
            if (!produced) {
              IS_RefundStepInputs(job, step, physRemoved);
              break;
            }
            step->runsRemaining--;
            budget--;
          }
          if (IS_StepDone(step))
            step->done = true;
          continue;
        }
        bool primaryPending = step->outCount > 0 && step->expOut[0] > 0;
        bool wantDispatch = step->runsRemaining > 0 || primaryPending;
        if (!wantDispatch)
          continue;
        if (primaryPending && step->runsRemaining > 0) {
          if (step->hasTarget &&
              IS_MachineBusyForStep(w, step->tx, step->ty, step->tz, step->face,
                                    step))
            continue;
          if (!step->hasTarget)
            continue;
          memset(step->expOut, 0, sizeof(step->expOut));
        }
        bool allowGeneral = step->runsRemaining == 0 && primaryPending;
        if (!IS_StepBufferHas(job, step, &ctx, allowGeneral))
          continue;
        int tx = step->tx, ty = step->ty, tz = step->tz, face = step->face;
        bool haveTarget = step->hasTarget;
        if (!haveTarget) {
          bool found = false;
          for (int f = 0; f < BLOCK_DIR_COUNT && !found; f++) {
            if (!IS_ExternalFace(w, x, y, z, f))
              continue;
            int dx, dy, dz;
            BlockDir_Delta((BlockDir)f, &dx, &dy, &dz);
            int nx = x + dx, ny = y + dy, nz = z + dz;
            if (ny < WORLD_HEIGHT_BASE ||
                ny >= WORLD_HEIGHT_BASE + WORLD_HEIGHT)
              continue;
            if (IS_IsNetworkBlock(
                    Block_GetType((BlockId)World_GetBlock(w, nx, ny, nz))))
              continue;
            if (!IS_SimPushItems(w, nx, ny, nz, f, step) ||
                !IS_SimPushFluids(w, nx, ny, nz, f, step))
              continue;
            tx = nx;
            ty = ny;
            tz = nz;
            face = f;
            found = true;
          }
          if (!found)
            continue;
        } else {
          if (!IS_SimPushItems(w, tx, ty, tz, face, step) ||
              !IS_SimPushFluids(w, tx, ty, tz, face, step))
            continue;
        }
        if (allowGeneral && IS_MachineBusyForStep(w, tx, ty, tz, face, step))
          continue;
        U128 physRemoved[IS_PATTERN_MAX_IN];
        memset(physRemoved, 0, sizeof(physRemoved));
        IS_ConsumeStepInputs(&ctx, job, step, allowGeneral, physRemoved);
        if (!IS_PushStepBatch(w, step, tx, ty, tz, face)) {
          IS_RefundStepInputs(job, step, physRemoved);
          continue;
        }
        if (step->runsRemaining > 0)
          step->runsRemaining--;
        for (int oi = 0; oi < step->outCount; oi++)
          step->expOut[oi] += step->out[oi].amount;
        step->hasTarget = true;
        step->tx = tx;
        step->ty = ty;
        step->tz = tz;
        step->face = face;
        IS_ProviderSetTarget(w, x, y, z, tx, ty, tz, face);
        budget--;
      }
      bool allDone = arrlen(job->steps) > 0;
      for (int si = 0; si < arrlen(job->steps); si++)
        if (!job->steps[si].done)
          allDone = false;
      if (allDone) {
        IS_DumpJobBuffer(&ctx, job);
        IS_FreeJobContents(job);
        arrdel(jn->jobs, ji);
      }
    }
  }
  IS_Close(&ctx);
}

static int IS_CompareNames(const void *a, const void *b) {
  const ISTerminalEntry *ea = a, *eb = b;
  const char *na = "", *nb = "";
  if (ea->fluid) {
    Fluid *f = Fluid_Get((FluidId)ea->id);
    na = f && f->displayName ? f->displayName : (f ? f->name : "");
  } else {
    Item *it = Item_Get(ea->id);
    na = it && it->displayName ? it->displayName : (it ? it->name : "");
  }
  if (eb->fluid) {
    Fluid *f = Fluid_Get((FluidId)eb->id);
    nb = f && f->displayName ? f->displayName : (f ? f->name : "");
  } else {
    Item *it = Item_Get(eb->id);
    nb = it && it->displayName ? it->displayName : (it ? it->name : "");
  }
  int c = strcasecmp(na, nb);
  if (c != 0)
    return c;
  if (ea->fluid != eb->fluid)
    return ea->fluid ? 1 : -1;
  return ea->id < eb->id ? -1 : (ea->id > eb->id ? 1 : 0);
}

static int IS_CompareQuantity(const void *a, const void *b) {
  const ISTerminalEntry *ea = a, *eb = b;
  if (ea->amount > eb->amount)
    return -1;
  if (ea->amount < eb->amount)
    return 1;
  return IS_CompareNames(a, b);
}

void IS_RebuildTerminalView(ISContext *ctx) {
  arrfree(isTerminalView);
  if (ctx == NULL || ctx->net == NULL)
    return;
  for (int i = 0; i < hmlen(ctx->net->items); i++) {
    ISItemEntry e = ctx->net->items[i];
    if (e.value == 0)
      continue;
    ItemStack st = {
        e.key.id, e.value, {e.key.fluidId, IS_ItemKeyFluidAmount(e.key)}};
    st.instanceId = e.key.instanceId;
    ISTerminalEntry te = {false, st.id, st.instanceId, st.count, st};
    arrput(isTerminalView, te);
  }
  for (int i = 0; i < hmlen(ctx->net->fluids); i++) {
    ISFluidEntry e = ctx->net->fluids[i];
    if (e.value == 0)
      continue;
    ItemStack fst = {0};
    ISTerminalEntry te = {true, (ItemId)e.key, 0, e.value, fst};
    arrput(isTerminalView, te);
  }
  qsort(isTerminalView, (size_t)arrlen(isTerminalView), sizeof(ISTerminalEntry),
        isTerminalSort == 0 ? IS_CompareNames : IS_CompareQuantity);
}

static bool IS_StrCaseContains(const char *hay, const char *needle) {
  if (hay == NULL || needle == NULL)
    return false;
  size_t nlen = strlen(needle);
  if (nlen == 0)
    return true;
  for (const char *p = hay; *p != '\0'; p++) {
    size_t i = 0;
    while (needle[i] != '\0' && p[i] != '\0' &&
           tolower((unsigned char)p[i]) == tolower((unsigned char)needle[i]))
      i++;
    if (needle[i] == '\0')
      return true;
  }
  return false;
}

static bool IS_MatchSearch(const ISTerminalEntry *e, const char *needle) {
  if (needle == NULL || needle[0] == '\0')
    return true;
  const char *name = "";
  if (e->fluid) {
    Fluid *f = Fluid_Get((FluidId)e->id);
    name = f && f->displayName ? f->displayName : (f ? f->name : "");
  } else {
    Item *it = Item_Get(e->id);
    name = it && it->displayName ? it->displayName : (it ? it->name : "");
  }
  return IS_StrCaseContains(name, needle);
}

static bool IS_IngredientMatches(const Ingredient *ing, ItemId id) {
  if (ing == NULL || ing->amount == 0 || ing->kind == INGREDIENT_FLUID)
    return false;
  if (ing->kind == INGREDIENT_ITEM && ing->item == id)
    return true;
  return Item_HasTag(id, (const char *)ing->tags);
}

bool IS_AutoFillCraft(ISContext *ctx, ItemStack craft[9]) {
  int recipeCount = Recipes_Count();
  for (int ri = 0; ri < recipeCount; ri++) {
    const Recipe *r = Recipes_Get(ri);
    if (r == NULL || strcmp(r->machine, RECIPE_MACHINE_CRAFTING_TABLE) != 0 ||
        !r->shaped || r->inputCount > 9)
      continue;
    bool ok = true;
    ItemStack fill[9] = {{0}};
    for (int c = 0; c < 9; c++) {
      const Ingredient *ing =
          c < r->inputCount && r->inputs[c].amount > 0 ? &r->inputs[c] : NULL;
      ItemStack cur = craft[c];
      if (cur.count == 0 && ing == NULL)
        continue;
      if (cur.count > 0 && ing == NULL) {
        ok = false;
        break;
      }
      if (cur.count > 0) {
        if (!IS_IngredientMatches(ing, cur.id)) {
          ok = false;
          break;
        }
        fill[c] = cur;
        continue;
      }
      U128 have = 0;
      ItemId found = ITEM_NONE;
      for (int i = 0; i < hmlen(ctx->net->items); i++) {
        ISItemEntry e = ctx->net->items[i];
        if (e.key.instanceId == 0 && e.key.fluidId == FLUID_NONE &&
            e.key.fluidLo == 0 && e.key.fluidHi == 0 &&
            IS_IngredientMatches(ing, e.key.id)) {
          found = e.key.id;
          have = e.value;
          break;
        }
      }
      if (found == ITEM_NONE || have < (U128)ing->amount) {
        ok = false;
        break;
      }
      fill[c] = (ItemStack){found, (U128)ing->amount, {0, 0}};
    }
    if (!ok)
      continue;
    for (int c = 0; c < 9; c++) {
      if (craft[c].count == 0 && fill[c].count > 0)
        IS_RemoveItem(ctx, fill[c].id, fill[c].instanceId, (U128)fill[c].count);
      craft[c] = fill[c];
    }
    return true;
  }
  return false;
}

static void IS_CraftResultClick(GuiSlot *slot, ItemStack *cursor, int button,
                                GuiScreen *screen, void *user) {
  (void)button;
  (void)screen;
  ISTerminalCtx *t = user;
  if (t == NULL || slot == NULL)
    return;
  ISContext ctx;
  if (!IS_Open(&ctx, t->world, t->x, t->y, t->z))
    return;
  const Recipe *r = Recipes_Match(RECIPE_MACHINE_CRAFTING_TABLE, t->craft, 9);
  if (r != NULL) {
    ItemStack res = {0};
    if (Ingredient_ToStack(Recipe_Output(r), &res) && res.count > 0) {
      bool fits = cursor->count == 0 ||
                  (cursor->id == res.id &&
                   cursor->count + res.count <= (U128)ItemStack_Max(res.id));
      if (fits) {
        Recipes_Consume(r, t->craft, 9);
        if (cursor->count == 0)
          *cursor = res;
        else
          cursor->count += res.count;
        IS_AutoFillCraft(&ctx, t->craft);
      }
    }
  } else {
    IS_AutoFillCraft(&ctx, t->craft);
  }
  IS_Close(&ctx);
}

static void IS_InsertFromCursor(ISContext *ctx, ItemStack *cursor) {
  if (cursor == NULL || cursor->count == 0)
    return;
  IS_StoreInsertItem(ctx, cursor);
}

static void IS_RefreshTerminalGui(GameState *game) {
  if (game == NULL || !game->guiOpen)
    return;
  ISContext ctx;
  if (!IS_Open(&ctx, &game->world, game->guiBlockX, game->guiBlockY,
               game->guiBlockZ))
    return;
  IS_RebuildTerminalView(&ctx);
  IS_Close(&ctx);
  termCtx.savedScroll = game->gui.scrollY;
  game->gui.slotCount = 0;
  IS_BuildTerminalSlots(&game->gui);
  game->gui.scrollY = termCtx.savedScroll;
  if (game->gui.scrollY > game->gui.scrollMax)
    game->gui.scrollY = game->gui.scrollMax;
}

bool IS_TerminalGridHit(GameState *game, float x, float y) {
  if (game == NULL || !game->guiOpen ||
      game->gui.screenKind != IS_TERMINAL_SCREEN_KIND)
    return false;
  Vector2 p = {x, y};
  return CheckCollisionPointRec(p, termCtx.gridViewport);
}

bool IS_TerminalExtractToInv(GameState *game, GuiSlot *slot) {
  if (game == NULL || slot == NULL)
    return false;
  if ((slot->flags & GUI_SLOT_FLAG_FLUID_LIST) != 0)
    return false;
  int vidx = slot->index;
  if (vidx < 0 || vidx >= arrlen(isTerminalView))
    return false;
  ISTerminalEntry *e = &isTerminalView[vidx];
  if (e->fluid)
    return false;
  ISContext ctx;
  if (!IS_Open(&ctx, &game->world, game->guiBlockX, game->guiBlockY,
               game->guiBlockZ))
    return false;
  U128 max = ItemStack_Max(e->id);
  U128 moved = IS_RemoveItemKey(&ctx, IS_ItemKeyOf(&e->stack), max);
  bool changed = false;
  if (moved > 0) {
    ItemStack got = e->stack;
    got.count = moved;
    U128 requested = moved;
    IS_InvAdd(game, &got);
    U128 remaining = got.count;
    if (remaining > 0) {
      IS_AddItemKey(&ctx, IS_ItemKeyOf(&e->stack), remaining);
    }
    changed = remaining < requested;
  }
  IS_RebuildTerminalView(&ctx);
  IS_Close(&ctx);
  if (changed)
    IS_RefreshTerminalGui(game);
  return changed;
}

bool IS_InsertHeldButton(GameState *game, int button) {
  if (game == NULL || game->cursorStack.count == 0)
    return false;
  ISContext ctx;
  if (!IS_Open(&ctx, &game->world, game->guiBlockX, game->guiBlockY,
               game->guiBlockZ))
    return false;
  ItemStack *cur = &game->cursorStack;
  U128 beforeCount = cur->count;
  U128 beforeFluid = cur->fluid.amount;
  FluidId beforeFid = cur->fluid.id;
  bool right = button == GUI_MOUSE_RIGHT;
  Item *it = Item_Get(cur->id);
  bool cell = it != NULL && it->fluidCapacity > 0;
  if (right && cell && cur->fluid.id != FLUID_NONE && cur->fluid.amount > 0) {
    U128 perCell = cur->fluid.amount;
    U128 total = perCell * cur->count;
    U128 moved = IS_AddFluid(&ctx, cur->fluid.id, total);
    if (moved > 0) {
      U128 full = moved / perCell;
      U128 partial = moved % perCell;
      if (partial == 0) {
        U128 remain = cur->count - full;
        if (remain == 0) {
          cur->fluid = (FluidStack){FLUID_NONE, 0};
        } else {
          ItemStack empties = {cur->id, full, {FLUID_NONE, 0}};
          if (full > 0)
            IS_InvAdd(game, &empties);
          if (empties.count > 0)
            World_SpawnDrop(&game->world, game->player.camera.position, cur->id,
                            U128_ToInt(empties.count));
          cur->count = remain;
        }
      } else {
        U128 drainedFull = full;
        U128 remainFull = cur->count - drainedFull - 1;
        if (drainedFull > 0) {
          ItemStack empties = {cur->id, drainedFull, {FLUID_NONE, 0}};
          IS_InvAdd(game, &empties);
          if (empties.count > 0)
            World_SpawnDrop(&game->world, game->player.camera.position, cur->id,
                            U128_ToInt(empties.count));
        }
        if (remainFull > 0) {
          ItemStack stillFull = {cur->id, remainFull, {beforeFid, perCell}};
          IS_InvAdd(game, &stillFull);
          if (stillFull.count > 0)
            World_SpawnDrop(&game->world, game->player.camera.position, cur->id,
                            U128_ToInt(stillFull.count));
        }
        cur->count = 1;
        cur->fluid.amount = perCell - partial;
        if (cur->fluid.amount == 0)
          cur->fluid.id = FLUID_NONE;
      }
    }
  } else {
    IS_InsertFromCursor(&ctx, cur);
  }
  bool changed = cur->count != beforeCount ||
                 cur->fluid.amount != beforeFluid || cur->fluid.id != beforeFid;
  IS_Close(&ctx);
  if (changed)
    IS_RefreshTerminalGui(game);
  return changed;
}

bool IS_InsertHeld(GameState *game) {
  bool right = IsMouseButtonPressed(MOUSE_BUTTON_RIGHT) ||
               IsMouseButtonDown(MOUSE_BUTTON_RIGHT);
  return IS_InsertHeldButton(game, right ? GUI_MOUSE_RIGHT : GUI_MOUSE_LEFT);
}

bool IS_QuickDeposit(GameState *game, GuiSlot *slot) {
  if (game == NULL || slot == NULL)
    return false;
  ItemStack *st = slot->stack;
  ItemStack tmp = {0};
  if (st == NULL) {
    if (!slot->worldBound || slot->world == NULL)
      return false;
    ItemCapability ic = {0};
    if (!World_GetItemCapability(slot->world, slot->wx, slot->wy, slot->wz,
                                 &ic))
      return false;
    ItemCap_Get(&ic, slot->wslot, &tmp);
    st = &tmp;
  }
  if (st->count == 0)
    return false;
  ISContext ctx;
  if (!IS_Open(&ctx, &game->world, game->guiBlockX, game->guiBlockY,
               game->guiBlockZ))
    return false;
  U128 before = st->count;
  IS_InsertFromCursor(&ctx, st);
  bool changed = st->count != before;
  IS_Close(&ctx);
  if (changed && slot->stack == NULL && slot->worldBound &&
      slot->world != NULL) {
    ItemCapability ic = {0};
    if (World_GetItemCapability(slot->world, slot->wx, slot->wy, slot->wz, &ic))
      ItemCap_Set(&ic, slot->wslot, tmp);
  }
  if (changed)
    IS_RefreshTerminalGui(game);
  return changed;
}

void IS_InvAdd(GameState *game, ItemStack *stack) {
  if (game == NULL || stack == NULL || stack->count == 0)
    return;
  ItemStack *inv = game->mainInv;
  int n = INV_SLOTS;
  uint64_t maxs = (uint64_t)ItemStack_Max(stack->id);
  for (int i = 0; i < n && stack->count > 0; i++) {
    ItemStack *dst = &inv[i];
    if (dst->count == 0 || dst->id != stack->id ||
        dst->fluid.id != stack->fluid.id ||
        dst->fluid.amount != stack->fluid.amount ||
        dst->instanceId != stack->instanceId || dst->count >= maxs)
      continue;
    U128 take = (U128)maxs - dst->count < stack->count ? (U128)maxs - dst->count
                                                       : stack->count;
    dst->count += take;
    stack->count -= take;
  }
  for (int i = 0; i < n && stack->count > 0; i++) {
    ItemStack *dst = &inv[i];
    if (dst->count != 0)
      continue;
    U128 place = (U128)maxs < stack->count ? (U128)maxs : stack->count;
    *dst = *stack;
    dst->count = place;
    stack->count -= place;
  }
}

static bool IS_TakeEmptyCellFromMain(GameState *game, ItemStack *out) {
  for (int i = 0; i < INV_SLOTS && game != NULL; i++) {
    ItemStack *sl = &game->mainInv[i];
    Item *it = Item_Get(sl->id);
    if (it == NULL || it->fluidCapacity == 0 || sl->count == 0)
      continue;
    if (sl->fluid.id != FLUID_NONE && sl->fluid.amount > 0)
      continue;
    *out = *sl;
    out->count = 1;
    if (sl->count > 1)
      sl->count--;
    else
      ItemStack_Clear(sl);
    return true;
  }
  return false;
}

static bool IS_TakeEmptyCellFromStore(ISContext *ctx, ItemStack *out) {
  if (ctx == NULL || ctx->net == NULL)
    return false;
  for (int i = 0; i < hmlen(ctx->net->items); i++) {
    ISItemEntry e = ctx->net->items[i];
    if (e.key.instanceId != 0 || e.key.fluidId != FLUID_NONE ||
        e.key.fluidLo != 0 || e.key.fluidHi != 0)
      continue;
    Item *it = Item_Get(e.key.id);
    if (it == NULL || it->fluidCapacity == 0 || e.value == 0)
      continue;
    if (IS_RemoveItemKey(ctx, e.key, 1) == 0)
      continue;
    *out = (ItemStack){e.key.id, 1, {FLUID_NONE, 0}};
    return true;
  }
  return false;
}

static void IS_GiveToCursorOrInv(GameState *game, ItemStack stack) {
  ItemStack *cur = &game->cursorStack;
  if (ItemStack_IsEmpty(cur)) {
    *cur = stack;
    return;
  }
  if (cur->id == stack.id && cur->fluid.id == stack.fluid.id &&
      cur->fluid.amount == stack.fluid.amount &&
      cur->instanceId == stack.instanceId) {
    U128 max = (U128)ItemStack_Max(stack.id);
    if (cur->count + stack.count <= max) {
      cur->count += stack.count;
      return;
    }
  }
  IS_InvAdd(game, &stack);
  if (stack.count > 0)
    World_SpawnDrop(&game->world, game->player.camera.position, stack.id,
                    U128_ToInt(stack.count));
}

static void IS_FluidCellStoreClick(ISContext *ctx, GameState *game,
                                   GuiSlot *slot, bool left, bool right) {
  (void)slot;
  FluidId fid = (FluidId)slot->fluidEntry;
  ItemStack *held = &game->cursorStack;
  Item *cell = Item_Get(held->id);
  bool heldCell = cell != NULL && cell->fluidCapacity > 0 && held->count > 0;
  bool shift = Input_ModDown(INPUT_MOD_SHIFT);

  if (left && fid != FLUID_NONE && !heldCell) {
    ItemStack src = {0};
    bool fromInv = IS_TakeEmptyCellFromMain(game, &src);
    if (!fromInv && !IS_TakeEmptyCellFromStore(ctx, &src))
      return;
    Item *srcItem = Item_Get(src.id);
    U128 cap = U128_FromU64(srcItem ? srcItem->fluidCapacity : 0);
    U128 move = IS_RemoveFluid(ctx, fid, cap);
    if (move == 0) {
      if (fromInv)
        IS_GiveToCursorOrInv(game, src);
      else
        IS_AddItem(ctx, src.id, 0, 1);
      return;
    }
    src.fluid = (FluidStack){fid, move};
    IS_GiveToCursorOrInv(game, src);
    return;
  }

  if (!heldCell)
    return;
  U128 cap = U128_FromU64(cell->fluidCapacity);

  if (shift && left) {
    IS_StoreInsertItem(ctx, held);
    return;
  }

  if (shift && right) {
    if (held->fluid.id != FLUID_NONE && held->fluid.amount > 0) {
      U128 moved = IS_AddFluid(ctx, held->fluid.id, held->fluid.amount);
      held->fluid.amount -= moved;
      if (held->fluid.amount == 0)
        held->fluid.id = FLUID_NONE;
    }
    return;
  }

  if (right && held->fluid.id != FLUID_NONE && held->fluid.amount > 0) {
    U128 moved = IS_AddFluid(ctx, held->fluid.id, held->fluid.amount);
    held->fluid.amount -= moved;
    if (held->fluid.amount == 0)
      held->fluid.id = FLUID_NONE;
    return;
  }

  if (right && fid != FLUID_NONE &&
      (held->fluid.id == FLUID_NONE || held->fluid.amount == 0)) {
    if (held->count > 1)
      return;
    U128 space = cap > held->fluid.amount ? cap - held->fluid.amount : 0;
    U128 move = IS_RemoveFluid(ctx, fid, space);
    if (move == 0)
      return;
    held->fluid = (FluidStack){fid, held->fluid.amount + move};
    return;
  }

  if (left) {
    IS_StoreInsertItem(ctx, held);
    return;
  }
}

static void IS_TerminalSlotClick(GuiSlot *slot, ItemStack *cursor, int button,
                                 GuiScreen *screen, void *user) {
  ISTerminalCtx *t = (ISTerminalCtx *)user;
  if (t == NULL || slot == NULL)
    return;
  ISContext ctx;
  if (!IS_Open(&ctx, t->world, t->x, t->y, t->z))
    return;
  int vidx = slot->index;
  bool hit = vidx >= 0 && vidx < arrlen(isTerminalView) &&
             CheckCollisionPointRec(GetMousePosition(), slot->rect);
  if (hit) {
    ISTerminalEntry *e = &isTerminalView[vidx];
    if (button == MOUSE_BUTTON_LEFT && Input_ModDown(INPUT_MOD_SHIFT)) {
      int pc = 0;
      ISPatInst *pats = IS_CollectPatterns(&ctx, &pc);
      bool craftable = IS_EntryHasPattern(pats, pc, e);
      arrfree(pats);
      if (craftable) {
        IS_Close(&ctx);
        if (e->fluid)
          IS_OpenConfirm(t->game, IS_PAT_KIND_FLUID, ITEM_NONE, (FluidId)e->id);
        else
          IS_OpenConfirm(t->game, IS_PAT_KIND_ITEM, e->id, FLUID_NONE);
        return;
      }
    }
    Item *heldItem = Item_Get(cursor->id);
    bool heldCell = heldItem != NULL && heldItem->fluidCapacity > 0;
    if (e->fluid) {
      IS_FluidCellStoreClick(&ctx, t->game, slot, button == MOUSE_BUTTON_LEFT,
                             button == MOUSE_BUTTON_RIGHT);
    } else if (cursor->count == 0) {
      U128 max = ItemStack_Max(e->id);
      U128 want = (button == MOUSE_BUTTON_RIGHT) ? 1 : max;
      U128 moved = IS_RemoveItemKey(&ctx, IS_ItemKeyOf(&e->stack), want);
      if (moved > 0) {
        *cursor = e->stack;
        cursor->count = moved;
      }
    } else if (heldCell) {
      if (button == MOUSE_BUTTON_RIGHT && cursor->fluid.id != FLUID_NONE &&
          cursor->fluid.amount > 0) {
        U128 perCell = cursor->fluid.amount;
        U128 total = perCell * cursor->count;
        U128 moved = IS_AddFluid(&ctx, cursor->fluid.id, total);
        if (moved > 0) {
          U128 full = moved / perCell;
          U128 partial = moved % perCell;
          if (partial == 0) {
            U128 remain = cursor->count - full;
            if (remain == 0) {
              cursor->fluid = (FluidStack){FLUID_NONE, 0};
            } else {
              ItemStack empties = {cursor->id, full, {FLUID_NONE, 0}};
              if (full > 0)
                IS_InvAdd(t->game, &empties);
              if (empties.count > 0)
                World_SpawnDrop(&t->game->world,
                                t->game->player.camera.position, cursor->id,
                                U128_ToInt(empties.count));
              cursor->count = remain;
            }
          } else {
            U128 drainedFull = full;
            U128 remainFull = cursor->count - drainedFull - 1;
            if (drainedFull > 0) {
              ItemStack empties = {cursor->id, drainedFull, {FLUID_NONE, 0}};
              IS_InvAdd(t->game, &empties);
              if (empties.count > 0)
                World_SpawnDrop(&t->game->world,
                                t->game->player.camera.position, cursor->id,
                                U128_ToInt(empties.count));
            }
            if (remainFull > 0) {
              ItemStack stillFull = {
                  cursor->id, remainFull, {cursor->fluid.id, perCell}};
              IS_InvAdd(t->game, &stillFull);
              if (stillFull.count > 0)
                World_SpawnDrop(&t->game->world,
                                t->game->player.camera.position, cursor->id,
                                U128_ToInt(stillFull.count));
            }
            cursor->count = 1;
            cursor->fluid.amount = perCell - partial;
          }
        }
      } else {
        IS_StoreInsertItem(&ctx, cursor);
      }
    } else {
      IS_InsertFromCursor(&ctx, cursor);
    }
  } else {
    Item *heldItem = Item_Get(cursor->id);
    bool heldCell = heldItem != NULL && heldItem->fluidCapacity > 0;
    if (heldCell && button == MOUSE_BUTTON_RIGHT &&
        cursor->fluid.id != FLUID_NONE && cursor->fluid.amount > 0) {
      U128 perCell = cursor->fluid.amount;
      U128 total = perCell * cursor->count;
      U128 moved = IS_AddFluid(&ctx, cursor->fluid.id, total);
      if (moved > 0) {
        U128 full = moved / perCell;
        U128 partial = moved % perCell;
        if (partial == 0) {
          U128 remain = cursor->count - full;
          if (remain == 0)
            cursor->fluid = (FluidStack){FLUID_NONE, 0};
          else {
            ItemStack empties = {cursor->id, full, {FLUID_NONE, 0}};
            if (full > 0)
              IS_InvAdd(t->game, &empties);
            if (empties.count > 0)
              World_SpawnDrop(&t->game->world, t->game->player.camera.position,
                              cursor->id, U128_ToInt(empties.count));
            cursor->count = remain;
          }
        } else {
          U128 drainedFull = full;
          U128 remainFull = cursor->count - drainedFull - 1;
          if (drainedFull > 0) {
            ItemStack empties = {cursor->id, drainedFull, {FLUID_NONE, 0}};
            IS_InvAdd(t->game, &empties);
            if (empties.count > 0)
              World_SpawnDrop(&t->game->world, t->game->player.camera.position,
                              cursor->id, U128_ToInt(empties.count));
          }
          if (remainFull > 0) {
            ItemStack stillFull = {
                cursor->id, remainFull, {cursor->fluid.id, perCell}};
            IS_InvAdd(t->game, &stillFull);
            if (stillFull.count > 0)
              World_SpawnDrop(&t->game->world, t->game->player.camera.position,
                              cursor->id, U128_ToInt(stillFull.count));
          }
          cursor->count = 1;
          cursor->fluid.amount = perCell - partial;
        }
      }
    } else {
      IS_InsertFromCursor(&ctx, cursor);
    }
  }
  IS_RebuildTerminalView(&ctx);
  IS_Close(&ctx);
  if (screen) {
    t->savedScroll = screen->scrollY;
    screen->slotCount = 0;
    IS_BuildTerminalSlots(screen);
    screen->scrollY = t->savedScroll;
    if (screen->scrollY > screen->scrollMax)
      screen->scrollY = screen->scrollMax;
  }
}

static ItemId IS_FirstFluidContainer(void) {
  static ItemId id = ITEM_NONE;
  static bool tried = false;
  if (!tried) {
    tried = true;
    for (ItemId i = 1; i < (ItemId)Item_Count(); i++) {
      Item *it = Item_Get(i);
      if (it && it->fluidCapacity > 0) {
        id = i;
        break;
      }
    }
  }
  return id;
}

static void IS_SyncOneEncoderView(ISPatternIO *io, ItemStack *view) {
  memset(view, 0, sizeof(*view));
  if (!io || io->kind == IS_PAT_KIND_EMPTY || io->amount == 0)
    return;
  if (io->kind == IS_PAT_KIND_FLUID) {
    ItemId cont = IS_FirstFluidContainer();
    view->id = cont;
    view->count = io->amount;
    view->fluid.id = (FluidId)io->id;
    view->fluid.amount = io->amount;
  } else if (io->kind == IS_PAT_KIND_TAG) {
    ItemId id = Recipe_FindItemForTag(io->tag);
    view->id = id;
    view->count = io->amount;
  } else {
    view->id = (ItemId)io->id;
    view->count = io->amount;
  }
}

static void IS_SyncEncoderViews(void) {
  ISTerminalCtx *t = &termCtx;
  for (int i = 0; i < IS_PATTERN_MAX_IN; i++)
    IS_SyncOneEncoderView(&t->encIn[i], &t->encInView[i]);
  for (int i = 0; i < IS_PATTERN_MAX_OUT; i++)
    IS_SyncOneEncoderView(&t->encOut[i], &t->encOutView[i]);
  for (int i = 0; i < 9; i++)
    IS_SyncOneEncoderView(&t->encShapeIn[i], &t->encShapeView[i]);
  IS_SyncOneEncoderView(&t->encShapeOut, &t->encShapeOutView);
}

static ISPatternIO *IS_EncoderIO(int side, int idx) {
  ISTerminalCtx *t = &termCtx;
  if (side == 0 && idx >= 0 && idx < IS_PATTERN_MAX_IN)
    return &t->encIn[idx];
  if (side == 1 && idx >= 0 && idx < IS_PATTERN_MAX_OUT)
    return &t->encOut[idx];
  if (side == 2 && idx >= 0 && idx < 9)
    return &t->encShapeIn[idx];
  if (side == 3 && idx == 0)
    return &t->encShapeOut;
  return NULL;
}

static void IS_EncoderRebuild(GuiScreen *screen) {
  if (!screen)
    return;
  ISTerminalCtx *t = &termCtx;
  float saved = screen->scrollY;
  screen->slotCount = 0;
  IS_SyncEncoderViews();
  IS_BuildTerminalSlots(screen);
  screen->scrollY = saved;
  if (screen->scrollY > screen->scrollMax)
    screen->scrollY = screen->scrollMax;
  (void)t;
}

static void IS_EncoderSlotClick(GuiSlot *slot, ItemStack *cursor, int button,
                                GuiScreen *screen, void *user) {
  (void)slot;
  int packed = (int)(intptr_t)user;
  int side = packed >> 16;
  int idx = packed & 0xffff;
  ISPatternIO *io = IS_EncoderIO(side, idx);
  if (!io || !cursor)
    return;
  bool ctrl = Input_ModDown(INPUT_MOD_CTRL);
  bool shift = Input_ModDown(INPUT_MOD_SHIFT);
  U128 step = shift ? (U128)64 : (U128)1;
  bool occupied = io->kind != IS_PAT_KIND_EMPTY && io->amount > 0;
  if (button == GUI_MOUSE_RIGHT) {
    if (occupied) {
      if (io->amount <= step)
        memset(io, 0, sizeof(*io));
      else
        io->amount -= step;
      IS_EncoderRebuild(screen);
    }
    return;
  }
  if (ctrl) {
    if (occupied) {
      io->amount += step;
      IS_EncoderRebuild(screen);
    }
    return;
  }
  if (occupied) {
    memset(io, 0, sizeof(*io));
    IS_EncoderRebuild(screen);
    return;
  }
  if (cursor->count == 0 || cursor->id == ITEM_NONE)
    return;
  Item *held = Item_Get(cursor->id);
  memset(io, 0, sizeof(*io));
  if (held && held->fluidCapacity > 0 && cursor->fluid.id != FLUID_NONE &&
      cursor->fluid.amount > 0) {
    io->kind = IS_PAT_KIND_FLUID;
    io->id = (uint32_t)cursor->fluid.id;
    io->amount = cursor->fluid.amount;
  } else {
    io->kind = IS_PAT_KIND_ITEM;
    io->id = (uint32_t)cursor->id;
    io->amount = cursor->count;
  }
  IS_EncoderRebuild(screen);
}

static bool IS_DoEncode(void) {
  ISTerminalCtx *t = &termCtx;
  ISPattern pat = {0};
  if (t->encShaped) {
    bool anyIn = false;
    for (int i = 0; i < 9; i++)
      if (t->encShapeIn[i].kind != IS_PAT_KIND_EMPTY &&
          t->encShapeIn[i].amount > 0)
        anyIn = true;
    if (!anyIn || t->encShapeOut.kind == IS_PAT_KIND_EMPTY ||
        t->encShapeOut.amount == 0)
      return false;
    pat.shaped = 1;
    pat.inCount = 9;
    for (int i = 0; i < 9; i++)
      pat.in[i] = t->encShapeIn[i];
    pat.outCount = 1;
    pat.out[0] = t->encShapeOut;
  } else {
    if (t->encOut[0].kind == IS_PAT_KIND_EMPTY || t->encOut[0].amount == 0)
      return false;
    for (int i = 0; i < IS_PATTERN_MAX_IN; i++) {
      if (t->encIn[i].kind == IS_PAT_KIND_EMPTY || t->encIn[i].amount == 0)
        continue;
      if (pat.inCount < IS_PATTERN_MAX_IN)
        pat.in[pat.inCount++] = t->encIn[i];
    }
    for (int i = 0; i < IS_PATTERN_MAX_OUT; i++) {
      if (t->encOut[i].kind == IS_PAT_KIND_EMPTY || t->encOut[i].amount == 0)
        continue;
      if (pat.outCount < IS_PATTERN_MAX_OUT)
        pat.out[pat.outCount++] = t->encOut[i];
    }
    if (pat.inCount == 0 || pat.outCount == 0)
      return false;
  }
  ItemStack made = {0};
  if (!IS_MakeEncodedPattern(&pat, &made))
    return false;
  t->encEncodedOut = made;
  return true;
}

bool IS_TerminalPatternModeActive(GameState *game) {
  return game != NULL && game->guiOpen &&
         game->gui.screenKind == IS_TERMINAL_SCREEN_KIND && termCtx.patternMode;
}

bool IS_PatternFillFromRecipe(GameState *game, const Recipe *r) {
  if (!IS_TerminalPatternModeActive(game) || !r)
    return false;
  ISTerminalCtx *t = &termCtx;
  memset(t->encIn, 0, sizeof(t->encIn));
  memset(t->encOut, 0, sizeof(t->encOut));
  memset(t->encShapeIn, 0, sizeof(t->encShapeIn));
  memset(&t->encShapeOut, 0, sizeof(t->encShapeOut));
  memset(&t->encEncodedOut, 0, sizeof(t->encEncodedOut));
  t->encInOffset = 0;
  t->encOutOffset = 0;
  if (strcmp(r->machine, RECIPE_MACHINE_CRAFTING_TABLE) == 0) {
    t->encShaped = true;
    for (int i = 0; i < 9 && i < r->inputCount; i++) {
      if (r->inputNonconsumable && r->inputNonconsumable[i])
        continue;
      IS_PatternIOFromIngredient(&r->inputs[i], &t->encShapeIn[i]);
    }
    if (r->outputCount > 0)
      IS_PatternIOFromIngredient(&r->outputs[0], &t->encShapeOut);
  } else {
    t->encShaped = false;
    int n = 0;
    for (int i = 0; i < r->inputCount && n < IS_PATTERN_MAX_IN; i++) {
      if (r->inputNonconsumable && r->inputNonconsumable[i])
        continue;
      ISPatternIO io = {0};
      IS_PatternIOFromIngredient(&r->inputs[i], &io);
      if (io.kind != IS_PAT_KIND_EMPTY)
        t->encIn[n++] = io;
    }
    n = 0;
    for (int i = 0; i < r->outputCount && n < IS_PATTERN_MAX_OUT; i++) {
      ISPatternIO io = {0};
      IS_PatternIOFromIngredient(&r->outputs[i], &io);
      if (io.kind != IS_PAT_KIND_EMPTY)
        t->encOut[n++] = io;
    }
  }
  IS_SyncEncoderViews();
  t->savedScroll = 0;
  game->gui.slotCount = 0;
  IS_BuildTerminalSlots(&game->gui);
  game->gui.scrollY = 0;
  return true;
}

static const U128 isItemAmounts[] = {1, 10, 64, 256, 1024, 4096, 16384, 65536};
static const U128 isFluidAmounts[] = {1000,    10000,   64000,    256000,
                                      1024000, 4096000, 16384000, 65536000};
#define IS_AMOUNT_STEPS 8
#define IS_CONFIRM_SCREEN_KIND 111
#define IS_JOBS_SCREEN_KIND 112

typedef struct {
  int targetKind;
  ItemId item;
  FluidId fluid;
  int amountIdx;
  U128 stockCount;
  char error[128];
  ISPlanResult plan;
} ISConfirmCtx;

static ISConfirmCtx isConfirm;
static Rectangle isConfirmMinus, isConfirmPlus, isConfirmStart, isConfirmCancel;
static void IS_OpenJobs(GameState *game);

static void IS_FreePlan(ISPlanResult *pl) {
  if (!pl)
    return;
  if (pl->job) {
    IS_FreeJobContents(pl->job);
    free(pl->job);
    pl->job = NULL;
  }
  arrfree(pl->missing);
  pl->missing = NULL;
}

static U128 IS_ConfirmAmount(void) {
  int idx = isConfirm.amountIdx;
  if (idx < 0)
    idx = 0;
  if (idx >= IS_AMOUNT_STEPS)
    idx = IS_AMOUNT_STEPS - 1;
  return isConfirm.targetKind == IS_PAT_KIND_FLUID ? isFluidAmounts[idx]
                                                   : isItemAmounts[idx];
}

static void IS_RebuildConfirmPlan(GameState *game) {
  IS_FreePlan(&isConfirm.plan);
  isConfirm.error[0] = '\0';
  isConfirm.stockCount = 0;
  ISContext ctx;
  if (!IS_Open(&ctx, &game->world, termCtx.x, termCtx.y, termCtx.z)) {
    IS_Close(&ctx);
    return;
  }
  isConfirm.stockCount = isConfirm.targetKind == IS_PAT_KIND_FLUID
                             ? IS_StoreFluid(&ctx, isConfirm.fluid)
                             : IS_StoreItem(&ctx, isConfirm.item);
  isConfirm.plan = IS_PlanJob(&ctx, isConfirm.targetKind, isConfirm.item,
                              isConfirm.fluid, IS_ConfirmAmount());
  IS_Close(&ctx);
}

static const char *IS_TargetName(int kind, ItemId item, FluidId fluid) {
  if (kind == IS_PAT_KIND_FLUID) {
    Fluid *f = Fluid_Get(fluid);
    return f && f->displayName ? f->displayName
                               : (f && f->name ? f->name : "Fluid");
  }
  Item *it = Item_Get(item);
  return it && it->displayName ? it->displayName
                               : (it && it->name ? it->name : "Item");
}

static void IS_ConfirmOnDraw(GuiScreen *scr, void *user) {
  (void)user;
  GameState *game = termCtx.game;
  Vector2 m = GetMousePosition();
  float cx = scr->panelX + scr->panelW * 0.5f;
  float y = scr->panelY + 56.0f;
  char amtBuf[64];
  U128_Format(amtBuf, sizeof(amtBuf), IS_ConfirmAmount());
  char line[256];
  {
    ItemStack iconSt = {0};
    if (isConfirm.targetKind == IS_PAT_KIND_FLUID)
      iconSt =
          (ItemStack){IS_FirstFluidContainer(), 1, {isConfirm.fluid, 1000}};
    else
      iconSt = (ItemStack){isConfirm.item, 1, {FLUID_NONE, 0}};
    if (iconSt.id != ITEM_NONE)
      DrawStackIcon(&iconSt, scr->panelX + 16, scr->panelY + 40, 40.0f, false);
  }
  snprintf(line, sizeof(line), "Craft %s x %s",
           IS_TargetName(isConfirm.targetKind, isConfirm.item, isConfirm.fluid),
           amtBuf);
  DrawTextEx(Ui_Font(), line, (Vector2){scr->panelX + 64, y + 8}, Ui_Scale(22),
             0, WHITE);
  y += Ui_Scale(36);
  isConfirmMinus = (Rectangle){scr->panelX + 16, y, 48, 36};
  isConfirmPlus = (Rectangle){scr->panelX + 72, y, 48, 36};
  DrawRectangleRec(isConfirmMinus, CheckCollisionPointRec(m, isConfirmMinus)
                                       ? (Color){70, 90, 120, 255}
                                       : (Color){45, 55, 70, 255});
  DrawRectangleRec(isConfirmPlus, CheckCollisionPointRec(m, isConfirmPlus)
                                      ? (Color){70, 90, 120, 255}
                                      : (Color){45, 55, 70, 255});
  DrawTextEx(Ui_Font(), "-",
             (Vector2){isConfirmMinus.x + 18, isConfirmMinus.y + 6},
             Ui_Scale(24), 0, WHITE);
  DrawTextEx(Ui_Font(), "+",
             (Vector2){isConfirmPlus.x + 16, isConfirmPlus.y + 6}, Ui_Scale(24),
             0, WHITE);
  {
    char sb[64], nb[48];
    U128_Format(nb, sizeof(nb), isConfirm.stockCount);
    snprintf(sb, sizeof(sb), "In storage: %s", nb);
    DrawTextEx(Ui_Font(), sb,
               (Vector2){isConfirmPlus.x + 56, isConfirmPlus.y + 8},
               Ui_Scale(20), 0, WHITE);
  }
  y += 52.0f;
  int missCount = arrlen(isConfirm.plan.missing);
  if (missCount > 0) {
    for (int i = 0; i < missCount && i < 10; i++) {
      ISPatternIO *mi = &isConfirm.plan.missing[i];
      char ab[48];
      U128_Format(ab, sizeof(ab), mi->amount);
      if (mi->kind == IS_PAT_KIND_TAG) {
        const char *rot = mi->tag;
        char rotBuf[64];
        int seen = 0, want = 0, total = 0;
        for (ItemId id = 1; id < (ItemId)Item_Count(); id++)
          if (Item_HasTag(id, mi->tag))
            total++;
        if (total > 0)
          want = (int)(GetTime() * 2.0) % total;
        for (ItemId id = 1; id < (ItemId)Item_Count(); id++) {
          if (!Item_HasTag(id, mi->tag))
            continue;
          if (seen == want) {
            Item *it = Item_Get(id);
            snprintf(rotBuf, sizeof(rotBuf), "%s",
                     it && it->displayName ? it->displayName : mi->tag);
            rot = rotBuf;
            break;
          }
          seen++;
        }
        snprintf(line, sizeof(line), "Missing: %s (tag %s) x %s", rot, mi->tag,
                 ab);
      } else if (mi->kind == IS_PAT_KIND_FLUID) {
        char fab[48];
        FormatFluidAmount(fab, (int)sizeof(fab), mi->amount);
        snprintf(line, sizeof(line), "Missing: %s x %s",
                 IS_TargetName(IS_PAT_KIND_FLUID, ITEM_NONE, (FluidId)mi->id),
                 fab);
      } else {
        snprintf(line, sizeof(line), "Missing: %s x %s",
                 IS_TargetName(IS_PAT_KIND_ITEM, (ItemId)mi->id, FLUID_NONE),
                 ab);
      }
      DrawTextEx(Ui_Font(), line, (Vector2){scr->panelX + 16, y}, Ui_Scale(20),
                 0, RED);
      y += Ui_Scale(28);
    }
    if (missCount > 10) {
      snprintf(line, sizeof(line), "+%d more missing", missCount - 10);
      DrawTextEx(Ui_Font(), line, (Vector2){scr->panelX + 16, y}, Ui_Scale(20),
                 0, RED);
      y += Ui_Scale(28);
    }
  } else {
    DrawTextEx(Ui_Font(), "All ingredients available (stock + patterns).",
               (Vector2){scr->panelX + 16, y}, Ui_Scale(20), 0, WHITE);
    y += Ui_Scale(28);
  }
  if (isConfirm.plan.job) {
    ISJob *job = isConfirm.plan.job;
    for (int i = 0; i < arrlen(job->steps) && i < 8; i++) {
      ISJobStep *st = &job->steps[i];
      const char *oname =
          st->outCount > 0
              ? IS_TargetName(st->out[0].kind, (ItemId)st->out[0].id,
                              (FluidId)st->out[0].id)
              : "?";
      char rb[48];
      U128_Format(rb, sizeof(rb), st->runsRemaining);
      snprintf(line, sizeof(line), "%s x%s runs @%d,%d,%d slot %d", oname, rb,
               st->providerX, st->providerY, st->providerZ, st->providerSlot);
      DrawTextEx(Ui_Font(), line, (Vector2){scr->panelX + 16, y}, Ui_Scale(20),
                 0, WHITE);
      y += Ui_Scale(28);
    }
    if (arrlen(job->steps) > 8) {
      snprintf(line, sizeof(line), "+%d more steps",
               (int)arrlen(job->steps) - 8);
      DrawTextEx(Ui_Font(), line, (Vector2){scr->panelX + 16, y}, Ui_Scale(20),
                 0, WHITE);
      y += Ui_Scale(28);
    }
    if (arrlen(job->steps) == 0)
      y += Ui_Scale(28);
  }
  if (isConfirm.error[0] != '\0') {
    DrawTextEx(Ui_Font(), isConfirm.error,
               (Vector2){scr->panelX + 16, scr->panelY + scr->panelH - 124},
               Ui_Scale(20), 0, RED);
  }
  isConfirmStart =
      (Rectangle){cx - 140, scr->panelY + scr->panelH - 76, 128, 40};
  isConfirmCancel =
      (Rectangle){cx + 12, scr->panelY + scr->panelH - 76, 128, 40};
  bool canStart = missCount == 0 && isConfirm.plan.job != NULL;
  DrawRectangleRec(isConfirmStart,
                   canStart ? (CheckCollisionPointRec(m, isConfirmStart)
                                   ? (Color){70, 140, 90, 255}
                                   : (Color){45, 95, 60, 255})
                            : (Color){90, 50, 50, 255});
  DrawRectangleRec(isConfirmCancel, CheckCollisionPointRec(m, isConfirmCancel)
                                        ? (Color){70, 90, 120, 255}
                                        : (Color){45, 55, 70, 255});
  DrawTextEx(Ui_Font(), "Start",
             (Vector2){isConfirmStart.x + 36, isConfirmStart.y + 8},
             Ui_Scale(22), 0, WHITE);
  DrawTextEx(Ui_Font(), "Cancel",
             (Vector2){isConfirmCancel.x + 28, isConfirmCancel.y + 8},
             Ui_Scale(22), 0, WHITE);
  if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
    if (CheckCollisionPointRec(m, isConfirmMinus)) {
      if (isConfirm.amountIdx > 0)
        isConfirm.amountIdx--;
      IS_RebuildConfirmPlan(game);
    } else if (CheckCollisionPointRec(m, isConfirmPlus)) {
      if (isConfirm.amountIdx < IS_AMOUNT_STEPS - 1)
        isConfirm.amountIdx++;
      IS_RebuildConfirmPlan(game);
    } else if (CheckCollisionPointRec(m, isConfirmCancel)) {
      IS_FreePlan(&isConfirm.plan);
      IS_TerminalInteract(termCtx.world, termCtx.x, termCtx.y, termCtx.z, game);
    } else if (CheckCollisionPointRec(m, isConfirmStart)) {
      if (canStart) {
        ISContext ctx;
        if (IS_Open(&ctx, &game->world, termCtx.x, termCtx.y, termCtx.z)) {
          ISJob *job = isConfirm.plan.job;
          isConfirm.plan.job = NULL;
          if (IS_CommitJob(&ctx, job)) {
            IS_FreePlan(&isConfirm.plan);
            IS_Close(&ctx);
            IS_TerminalInteract(termCtx.world, termCtx.x, termCtx.y, termCtx.z,
                                game);
          } else {
            isConfirm.plan.job = job;
            IS_Close(&ctx);
            IS_RebuildConfirmPlan(game);
            snprintf(isConfirm.error, sizeof(isConfirm.error),
                     "Could not reserve ingredients (stock changed?)");
          }
        } else {
          snprintf(isConfirm.error, sizeof(isConfirm.error),
                   "Network unreachable from this terminal");
        }
      } else {
      }
    }
  }
}

static void IS_OpenConfirm(GameState *game, int targetKind, ItemId item,
                           FluidId fluid) {
  if (!game)
    return;
  IS_FreePlan(&isConfirm.plan);
  memset(&isConfirm, 0, sizeof(isConfirm));
  isConfirm.targetKind = targetKind;
  isConfirm.item = item;
  isConfirm.fluid = fluid;
  isConfirm.amountIdx = 0;
  IS_RebuildConfirmPlan(game);
  GuiScreen *s = Gui_Open(game, "Confirm Craft");
  if (!s)
    return;
  s->slotCount = 0;
  s->hasScrollArea = false;
  s->screenKind = IS_CONFIRM_SCREEN_KIND;
  s->onDraw = IS_ConfirmOnDraw;
  s->ctx = &isConfirm;
  game->guiOpen = true;
  game->invOpen = true;
  game->guiBlockX = termCtx.x;
  game->guiBlockY = termCtx.y;
  game->guiBlockZ = termCtx.z;
  Game_EnterGuiMode(game);
}

typedef struct {
  int kind;
  ItemId item;
  FluidId fluid;
  U128 stored;
  U128 crafting;
  U128 scheduled;
  U128 missing;
  ItemStack stack;
} ISJobViewNode;

static ISJobViewNode *isJobNodes;
static uint64_t isJobSelectedId;
static Rectangle isJobTabRects[32];
static uint64_t isJobTabIds[32];
static int isJobTabCount;
static Rectangle isJobCancelBtn;
static int isJobScroll;

static void IS_FormatU128Short(char *buf, size_t cap, U128 v) {
  if ((uint64_t)(v >> 64) == 0)
    snprintf(buf, cap, "%llu", (unsigned long long)(uint64_t)v);
  else
    U128_Format(buf, (int)cap, v);
}

static void IS_FormatJobAmount(char *buf, int cap, int kind, U128 v) {
  if (kind == IS_PAT_KIND_FLUID)
    FormatFluidAmount(buf, cap, v);
  else
    IS_FormatU128Short(buf, (size_t)cap, v);
}

static int IS_FindProducerStep(ISJob *job, int kind, uint32_t id, bool *used) {
  for (int i = 0; i < arrlen(job->steps); i++) {
    if (used && used[i])
      continue;
    ISJobStep *s = &job->steps[i];
    for (int o = 0; o < s->outCount; o++) {
      if (s->out[o].kind == kind && s->out[o].id == id)
        return i;
    }
  }
  return -1;
}

static void IS_JobStepRemainingForOut(ISJobStep *s, int kind, uint32_t id,
                                      U128 *crafting, U128 *scheduled) {
  U128 c = 0, p = 0;
  for (int o = 0; o < s->outCount; o++) {
    if (s->out[o].kind != kind || s->out[o].id != id)
      continue;
    c += s->expOut[o];
    if (s->runsRemaining > 0)
      p += s->out[o].amount * s->runsRemaining;
  }
  if (crafting)
    *crafting = c;
  if (scheduled)
    *scheduled = p;
}

static void IS_JobAddStepInputs(ISContext *ctx, ISJob *job, int stepIdx,
                                bool *used, int stepCount);

static void IS_JobAddNode(ISContext *ctx, ISJob *job, int kind, ItemId item,
                          FluidId fluid, U128 need, bool *used, int stepCount) {
  ISJobViewNode n = {0};
  n.kind = kind;
  n.item = item;
  n.fluid = fluid;
  uint32_t id = (kind == IS_PAT_KIND_FLUID) ? (uint32_t)fluid : (uint32_t)item;
  int psi = IS_FindProducerStep(job, kind, id, used);
  if (psi >= 0) {
    IS_JobStepRemainingForOut(&job->steps[psi], kind, id, &n.crafting,
                              &n.scheduled);
  } else {
    n.scheduled = 0;
    n.crafting = 0;
  }
  U128 total = n.crafting + n.scheduled;
  if (total == 0)
    total = need;
  U128 have = 0;
  if (kind == IS_PAT_KIND_FLUID) {
    have = IS_StoreFluid(ctx, fluid);
    n.stack = (ItemStack){
        IS_FirstFluidContainer(), 1, {fluid, total > 0 ? total : 1}};
  } else {
    have = IS_StoreItem(ctx, item);
    n.stack = (ItemStack){item, 1, {FLUID_NONE, 0}};
  }
  if (psi >= 0) {
    n.stored = (have < total) ? have : total;
  } else {
    n.stored = (have < total) ? have : total;
    if (total > n.stored)
      n.missing = total - n.stored;
  }
  arrput(isJobNodes, n);
  if (psi >= 0)
    IS_JobAddStepInputs(ctx, job, psi, used, stepCount);
}

static void IS_JobAddStepInputs(ISContext *ctx, ISJob *job, int stepIdx,
                                bool *used, int stepCount) {
  if (stepIdx < 0 || stepIdx >= stepCount || used[stepIdx])
    return;
  used[stepIdx] = true;
  ISJobStep *s = &job->steps[stepIdx];
  for (int i = 0; i < s->inCount; i++) {
    ISPatternIO *in = &s->in[i];
    if (in->kind == IS_PAT_KIND_EMPTY)
      continue;
    U128 need = in->amount * s->runsRemaining;
    if (in->kind == IS_PAT_KIND_FLUID) {
      IS_JobAddNode(ctx, job, IS_PAT_KIND_FLUID, ITEM_NONE, (FluidId)in->id,
                    need, used, stepCount);
    } else if (in->kind == IS_PAT_KIND_ITEM) {
      IS_JobAddNode(ctx, job, IS_PAT_KIND_ITEM, (ItemId)in->id, FLUID_NONE,
                    need, used, stepCount);
    } else if (in->kind == IS_PAT_KIND_TAG) {
      ISJobViewNode n = {0};
      n.kind = IS_PAT_KIND_TAG;
      n.missing = need;
      n.stack = (ItemStack){0};
      arrput(isJobNodes, n);
    }
  }
}

static void IS_BuildJobNodes(ISContext *ctx, ISJob *job) {
  arrsetlen(isJobNodes, 0);
  if (!ctx || !job)
    return;
  int stepCount = arrlen(job->steps);
  bool *used = NULL;
  if (stepCount > 0) {
    used = (bool *)calloc((size_t)stepCount, 1);
    if (!used)
      return;
  }
  uint32_t tid = (job->targetKind == IS_PAT_KIND_FLUID)
                     ? (uint32_t)job->targetFluid
                     : (uint32_t)job->targetItem;
  U128 crafting = 0, scheduled = 0;
  int psi = IS_FindProducerStep(job, job->targetKind, tid, NULL);
  if (psi >= 0)
    IS_JobStepRemainingForOut(&job->steps[psi], job->targetKind, tid, &crafting,
                              &scheduled);
  U128 need = job->targetAmount;
  if (crafting + scheduled > need)
    need = crafting + scheduled;
  if (job->targetKind == IS_PAT_KIND_FLUID)
    IS_JobAddNode(ctx, job, IS_PAT_KIND_FLUID, ITEM_NONE, job->targetFluid,
                  need, used, stepCount);
  else
    IS_JobAddNode(ctx, job, IS_PAT_KIND_ITEM, job->targetItem, FLUID_NONE, need,
                  used, stepCount);
  free(used);
}

static ISJob *IS_FindJobById(ISJobNetSlot *jn, uint64_t id) {
  if (!jn || id == 0)
    return NULL;
  for (int i = 0; i < arrlen(jn->jobs); i++)
    if (jn->jobs[i].id == id)
      return &jn->jobs[i];
  return NULL;
}

static void IS_JobsOnDraw(GuiScreen *s, void *user) {
  (void)user;
  ISTerminalCtx *t = &termCtx;
  Vector2 m = GetMousePosition();
  isJobTabCount = 0;

  ISContext ctx;
  ISJobNetSlot *jn = NULL;
  if (IS_Open(&ctx, &t->game->world, t->x, t->y, t->z)) {
    jn = IS_GetJobNet(ctx.net->key, false);
  } else {
    IS_Close(&ctx);
    return;
  }

  if (jn == NULL || arrlen(jn->jobs) == 0) {
    isJobSelectedId = 0;
    arrsetlen(isJobNodes, 0);
    DrawTextEx(Ui_Font(), "No jobs active",
               (Vector2){s->panelX + 16, s->panelY + 56}, Ui_Scale(22), 0,
               WHITE);
    IS_Close(&ctx);
    return;
  }

  if (IS_FindJobById(jn, isJobSelectedId) == NULL)
    isJobSelectedId = jn->jobs[0].id;

  int step = IS_SLOT + IS_PAD;
  int tabsX = (int)s->panelX - 8 - IS_SLOT;
  int tabsY = (int)s->panelY + 40;
  int maxTabs = 32;
  for (int i = 0; i < arrlen(jn->jobs) && i < maxTabs; i++) {
    ISJob *job = &jn->jobs[i];
    Rectangle r = {(float)tabsX, (float)(tabsY + i * step), (float)IS_SLOT,
                   (float)IS_SLOT};
    isJobTabRects[isJobTabCount] = r;
    isJobTabIds[isJobTabCount] = job->id;
    isJobTabCount++;
    bool sel = (job->id == isJobSelectedId);
    bool hot = CheckCollisionPointRec(m, r);
    Ui_DrawPanel(UI_PANEL_SLOT, r,
                 sel ? WHITE
                     : (hot ? (Color){230, 230, 230, 255}
                            : (Color){190, 190, 190, 255}));
    if (sel)
      DrawRectangleLinesEx(r, 2.0f, YELLOW);
    ItemStack icon = {0};
    if (job->targetKind == IS_PAT_KIND_FLUID)
      icon = (ItemStack){IS_FirstFluidContainer(), 1, {job->targetFluid, 1}};
    else
      icon = (ItemStack){job->targetItem, 1, {FLUID_NONE, 0}};
    if (icon.id != ITEM_NONE)
      DrawStackIcon(&icon, r.x + 4, r.y + 4, (float)IS_SLOT - 8, false);
    if (hot && IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
      isJobSelectedId = job->id;
  }

  ISJob *selJob = IS_FindJobById(jn, isJobSelectedId);
  if (!selJob) {
    IS_Close(&ctx);
    return;
  }
  IS_BuildJobNodes(&ctx, selJob);

  int gridX = (int)s->panelX + IS_PAD;
  int gridY = (int)s->panelY + 52;
  int gridW = (int)s->panelW - IS_PAD * 2;
  int cols = gridW / (IS_SLOT + (int)Ui_Scale(150));
  if (cols < 1)
    cols = 1;
  if (cols > 3)
    cols = 3;
  int cellW = gridW / cols;
  int maxCellW = IS_SLOT + (int)Ui_Scale(170);
  if (cellW > maxCellW)
    cellW = maxCellW;
  int cellH = IS_SLOT + 16;
  int cancelH = 66;
  int gridH = (int)s->panelH - (gridY - (int)s->panelY) - IS_PAD - cancelH - 8;
  if (gridH < cellH)
    gridH = cellH;
  int rowsVis = gridH / cellH;
  if (rowsVis < 1)
    rowsVis = 1;
  int totalRows = (arrlen(isJobNodes) + cols - 1) / cols;
  int maxScroll = totalRows - rowsVis;
  if (maxScroll < 0)
    maxScroll = 0;
  if (isJobScroll < 0)
    isJobScroll = 0;
  if (isJobScroll > maxScroll)
    isJobScroll = maxScroll;
  Rectangle gridRect = {(float)gridX, (float)gridY, (float)(cols * cellW),
                        (float)(rowsVis * cellH)};
  if (CheckCollisionPointRec(m, gridRect)) {
    float wheel = Ui_WheelMove();
    if (wheel > 0 && isJobScroll > 0)
      isJobScroll--;
    if (wheel < 0 && isJobScroll < maxScroll)
      isJobScroll++;
  }

  BeginScissorMode((int)gridRect.x, (int)gridRect.y, (int)gridRect.width,
                   (int)gridRect.height);
  for (int i = 0; i < arrlen(isJobNodes); i++) {
    int row = i / cols - isJobScroll;
    int col = i % cols;
    if (row < -1 || row > rowsVis)
      continue;
    Rectangle r = {(float)(gridX + col * cellW), (float)(gridY + row * cellH),
                   (float)(cellW - 2), (float)(cellH - 2)};
    ISJobViewNode *n = &isJobNodes[i];
    bool hot = CheckCollisionPointRec(m, r);
    Ui_DrawPanel(UI_PANEL_SLOT, r, WHITE);
    if (n->crafting > 0)
      DrawRectangle((int)r.x + 1, (int)r.y + 1, (int)r.width - 2,
                    (int)r.height - 2, (Color){40, 120, 40, 90});
    else if (n->scheduled > 0)
      DrawRectangle((int)r.x + 1, (int)r.y + 1, (int)r.width - 2,
                    (int)r.height - 2, (Color){120, 110, 30, 90});
    if (n->missing > 0)
      DrawRectangle((int)r.x + 1, (int)r.y + 1, (int)r.width - 2,
                    (int)r.height - 2, (Color){180, 40, 40, 90});
    if (hot)
      DrawRectangle((int)r.x + 1, (int)r.y + 1, (int)r.width - 2,
                    (int)r.height - 2, (Color){255, 255, 255, 20});

    int iconSz = IS_SLOT - 8;
    int iconX = (int)r.x + (int)r.width - iconSz - 6;
    int iconY = (int)r.y + ((int)r.height - iconSz) / 2;
    if (n->stack.id != ITEM_NONE)
      DrawStackIcon(&n->stack, (float)iconX, (float)iconY, (float)iconSz,
                    false);

    float fs = Ui_Scale(18);
    float lineH = fs + 3.0f;
    char lines[4][64];
    Color lcolors[4];
    int lc = 0;
    if (n->stored > 0) {
      char v[24];
      IS_FormatJobAmount(v, (int)sizeof(v), n->kind, n->stored);
      snprintf(lines[lc], sizeof(lines[lc]), "Stored: %s", v);
      lcolors[lc++] = (Color){210, 210, 210, 255};
    }
    if (n->crafting > 0) {
      char v[24];
      IS_FormatJobAmount(v, (int)sizeof(v), n->kind, n->crafting);
      snprintf(lines[lc], sizeof(lines[lc]), "Crafting: %s", v);
      lcolors[lc++] = (Color){120, 255, 120, 255};
    }
    if (n->scheduled > 0) {
      char v[24];
      IS_FormatJobAmount(v, (int)sizeof(v), n->kind, n->scheduled);
      snprintf(lines[lc], sizeof(lines[lc]), "Scheduled: %s", v);
      lcolors[lc++] = (Color){255, 230, 120, 255};
    }
    if (n->missing > 0) {
      char v[24];
      IS_FormatJobAmount(v, (int)sizeof(v), n->kind, n->missing);
      snprintf(lines[lc], sizeof(lines[lc]), "Missing: %s", v);
      lcolors[lc++] = (Color){255, 120, 120, 255};
    }
    float textH = (lc > 0) ? (lc * lineH - 3.0f) : 0.0f;
    float ty = r.y + ((float)r.height - textH) * 0.5f;
    float textX = r.x + 8.0f;
    for (int li = 0; li < lc; li++) {
      DrawTextEx(Ui_Font(), lines[li], (Vector2){textX, ty + li * lineH}, fs, 0,
                 lcolors[li]);
    }

    if (hot) {
      DrawRectangleLinesEx(r, 1.0f, YELLOW);
      static char tipLines[5][64];
      const char *tlines[5];
      Color tcolors[5];
      int tl = 0;
      const char *name = (n->kind == IS_PAT_KIND_FLUID)
                             ? Fluid_Get(n->fluid)->name
                             : Item_Get(n->item)->name;
      if (!name)
        name = "?";
      snprintf(tipLines[tl], sizeof(tipLines[tl]), "%s", name);
      tlines[tl] = tipLines[tl];
      tcolors[tl] = WHITE;
      tl++;
      if (n->stored > 0) {
        char v[40];
        IS_FormatJobAmount(v, (int)sizeof(v), n->kind, n->stored);
        snprintf(tipLines[tl], sizeof(tipLines[tl]), "Stored: %s", v);
        tlines[tl] = tipLines[tl];
        tcolors[tl] = (Color){210, 210, 210, 255};
        tl++;
      }
      if (n->crafting > 0) {
        char v[40];
        IS_FormatJobAmount(v, (int)sizeof(v), n->kind, n->crafting);
        snprintf(tipLines[tl], sizeof(tipLines[tl]), "Crafting: %s", v);
        tlines[tl] = tipLines[tl];
        tcolors[tl] = (Color){120, 255, 120, 255};
        tl++;
      }
      if (n->scheduled > 0) {
        char v[40];
        IS_FormatJobAmount(v, (int)sizeof(v), n->kind, n->scheduled);
        snprintf(tipLines[tl], sizeof(tipLines[tl]), "Scheduled: %s", v);
        tlines[tl] = tipLines[tl];
        tcolors[tl] = (Color){255, 230, 120, 255};
        tl++;
      }
      if (n->missing > 0) {
        char v[40];
        IS_FormatJobAmount(v, (int)sizeof(v), n->kind, n->missing);
        snprintf(tipLines[tl], sizeof(tipLines[tl]), "Missing: %s", v);
        tlines[tl] = tipLines[tl];
        tcolors[tl] = (Color){255, 120, 120, 255};
        tl++;
      }
      Gui_QueueTooltip((Rectangle){m.x + 12.0f, m.y + 12.0f, 280.0f,
                                   10.0f + 18.0f * (float)tl},
                       tlines, tcolors, tl);
    }
  }
  EndScissorMode();

  isJobCancelBtn = (Rectangle){
      (float)gridX, (float)(gridY + rowsVis * cellH + 8), 180.0f, 54.0f};
  bool chot = CheckCollisionPointRec(m, isJobCancelBtn);
  DrawRectangleRec(isJobCancelBtn,
                   chot ? (Color){120, 60, 60, 255} : (Color){80, 45, 45, 255});
  DrawRectangleLinesEx(isJobCancelBtn, 1.0f, (Color){160, 100, 100, 255});
  const char *cl = "Cancel";
  float cfs = Ui_Scale(27);
  Vector2 cts = MeasureTextEx(Ui_Font(), cl, cfs, 0);
  DrawTextEx(Ui_Font(), cl,
             (Vector2){isJobCancelBtn.x + (isJobCancelBtn.width - cts.x) * 0.5f,
                       isJobCancelBtn.y + (isJobCancelBtn.height - cfs) * 0.5f},
             cfs, 0, WHITE);
  if (chot && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
    uint64_t cancelId = isJobSelectedId;
    IS_CancelJob(&ctx, cancelId);
    IS_Close(&ctx);
    IS_OpenJobs(t->game);
    return;
  }

  IS_Close(&ctx);
}

static void IS_OpenJobs(GameState *game) {
  if (!game)
    return;
  GuiScreen *s = Gui_Open(game, "Jobs");
  if (!s)
    return;
  s->panelY = 8.0f;
  s->panelH = (float)(game->h - 16);
  s->slotCount = 0;
  s->hasScrollArea = false;
  s->screenKind = IS_JOBS_SCREEN_KIND;
  s->onDraw = IS_JobsOnDraw;
  s->ctx = &termCtx;
  s->showSearch = false;
  s->contentY = 24;
  s->showItemList = true;
  isJobScroll = 0;

  ISContext ctx;
  if (IS_Open(&ctx, &game->world, termCtx.x, termCtx.y, termCtx.z)) {
    ISJobNetSlot *jn = IS_GetJobNet(ctx.net->key, false);
    if (jn && arrlen(jn->jobs) > 0) {
      if (IS_FindJobById(jn, isJobSelectedId) == NULL)
        isJobSelectedId = jn->jobs[0].id;
    } else {
      isJobSelectedId = 0;
    }
    IS_Close(&ctx);
  }
  game->guiOpen = true;
  game->invOpen = true;
  game->guiBlockX = termCtx.x;
  game->guiBlockY = termCtx.y;
  game->guiBlockZ = termCtx.z;
  Game_EnterGuiMode(game);
}

bool IS_SlotCraftable(GameState *game, GuiSlot *slot) {
  if (!game || !slot || slot->index < 0 ||
      slot->index >= arrlen(isTerminalView))
    return false;
  ISTerminalEntry *e = &isTerminalView[slot->index];
  ISContext ctx;
  if (!IS_Open(&ctx, &game->world, termCtx.x, termCtx.y, termCtx.z))
    return false;
  int pc = 0;
  ISPatInst *pats = IS_CollectPatterns(&ctx, &pc);
  bool has = false;
  for (int i = 0; i < pc && !has; i++) {
    for (uint32_t o = 0; o < pats[i].pat.outCount; o++) {
      const ISPatternIO *io = &pats[i].pat.out[o];
      if (e->fluid && io->kind == IS_PAT_KIND_FLUID &&
          io->id == (uint32_t)e->id)
        has = true;
      if (!e->fluid && io->kind == IS_PAT_KIND_ITEM &&
          io->id == (uint32_t)e->id)
        has = true;
    }
  }
  arrfree(pats);
  IS_Close(&ctx);
  return has;
}

bool IS_OpenCraftPopupForSlot(GameState *game, GuiSlot *slot) {
  if (!game || !slot || slot->index < 0 ||
      slot->index >= arrlen(isTerminalView))
    return false;
  if (!IS_SlotCraftable(game, slot))
    return false;
  ISTerminalEntry *e = &isTerminalView[slot->index];
  if (e->fluid)
    IS_OpenConfirm(game, IS_PAT_KIND_FLUID, ITEM_NONE, (FluidId)e->id);
  else
    IS_OpenConfirm(game, IS_PAT_KIND_ITEM, e->id, FLUID_NONE);
  return true;
}

static bool IS_EntryHasPattern(ISPatInst *pats, int pc, ISTerminalEntry *e) {
  for (int i = 0; i < pc; i++) {
    for (uint32_t o = 0; o < pats[i].pat.outCount; o++) {
      const ISPatternIO *io = &pats[i].pat.out[o];
      if (e->fluid && io->kind == IS_PAT_KIND_FLUID &&
          io->id == (uint32_t)e->id)
        return true;
      if (!e->fluid && io->kind == IS_PAT_KIND_ITEM &&
          io->id == (uint32_t)e->id)
        return true;
    }
  }
  return false;
}

typedef struct {
  int craftX;
  float y0;
  Rectangle inRect;
  Rectangle outRect;
  Rectangle arrowRect;
  Rectangle encOutRect;
  Rectangle outBlockRect;
  int outBlockX;
  Rectangle gridView;
} ISPatternRects;

static ISPatternRects IS_GetPatternRects(ISTerminalCtx *t) {
  ISPatternRects R = {0};
  int step = IS_SLOT + IS_PAD;
  if (t->encShaped) {
    R.y0 = (float)t->craftY - (float)step;
    R.craftX = t->cx + (t->gridW - 4 * step + IS_PAD) / 2;
    R.outBlockX = R.craftX + 3 * step + IS_PAD;
    R.outRect = (Rectangle){(float)R.outBlockX, R.y0 + (float)step,
                            (float)IS_SLOT, (float)IS_SLOT};
    R.outBlockRect = R.outRect;
    R.arrowRect = (Rectangle){R.outRect.x, R.outRect.y + (float)IS_SLOT + 6.0f,
                              (float)IS_SLOT, 40.0f};
    R.encOutRect = (Rectangle){R.outRect.x, R.arrowRect.y + 44.0f,
                               (float)IS_SLOT, (float)IS_SLOT};
  } else {
    int totalW = 7 * step - IS_PAD;
    R.y0 = (float)t->craftY - 2.0f * (float)step;
    R.craftX = t->cx + (t->gridW - totalW) / 2;
    R.outBlockX = R.craftX + 4 * step;
    R.inRect = (Rectangle){(float)R.craftX, R.y0, (float)(3 * step - IS_PAD),
                           (float)(3 * step - IS_PAD)};
    R.outBlockRect =
        (Rectangle){(float)R.outBlockX, R.y0, (float)(3 * step - IS_PAD),
                    (float)(3 * step - IS_PAD)};
    R.outRect = R.outBlockRect;
    R.arrowRect = (Rectangle){(float)(R.outBlockX + step),
                              R.y0 + (float)(3 * step - IS_PAD) + 4.0f,
                              (float)IS_SLOT, 40.0f};
    R.encOutRect =
        (Rectangle){(float)(R.outBlockX + step), R.arrowRect.y + 44.0f,
                    (float)IS_SLOT, (float)IS_SLOT};
  }

  if (t->encShaped)
    R.inRect = (Rectangle){(float)R.craftX, R.y0, (float)(3 * step),
                           (float)(3 * step)};
  R.gridView = t->gridViewport;
  R.gridView.height = R.y0 - t->gridViewport.y - 8.0f;
  if (R.gridView.height < (float)step)
    R.gridView.height = (float)step;
  return R;
}

static void IS_BuildTerminalSlots(GuiScreen *s) {
  ISTerminalCtx *t = &termCtx;
  s->slotCount = 0;
  s->hasScrollArea = false;
  if (t->patternMode)
    IS_SyncEncoderViews();
  arrsetlen(t->viewStacks, 0);
  for (int i = 0; i < arrlen(isTerminalView); i++) {
    ISTerminalEntry *e = &isTerminalView[i];
    if (!IS_MatchSearch(e, s->search))
      continue;
    ItemStack display = e->stack.id != ITEM_NONE
                            ? e->stack
                            : (ItemStack){e->id, e->amount, {FLUID_NONE, 0}};
    if (display.id == ITEM_NONE && e->fluid)
      display = (ItemStack){ITEM_NONE, e->amount, {FLUID_NONE, 0}};
    arrput(t->viewStacks, display);
  }
  ISPatInst *termPats = NULL;
  int termPatCount = 0;
  {
    ISContext pctx;
    if (IS_Open(&pctx, t->world, t->x, t->y, t->z)) {
      termPats = IS_CollectPatterns(&pctx, &termPatCount);
      IS_Close(&pctx);
    }
  }
  Rectangle gridView = t->gridViewport;
  if (t->patternMode)
    gridView = IS_GetPatternRects(t).gridView;
  Gui_BeginScrollArea(s, gridView);
  int visible = 0;
  for (int i = 0; i < arrlen(isTerminalView); i++) {
    ISTerminalEntry *e = &isTerminalView[i];
    if (!IS_MatchSearch(e, s->search))
      continue;
    int col = visible % IS_COLS, row = visible / IS_COLS;
    Rectangle rect = {
        (float)(t->cx + IS_PAD + col * (IS_SLOT + IS_PAD)),
        (float)(t->gridViewport.y + IS_PAD + row * (IS_SLOT + IS_PAD)),
        (float)IS_SLOT, (float)IS_SLOT};
    unsigned flags = GUI_SLOT_FLAG_ITEM_LIST | GUI_SLOT_FLAG_NO_QUICK;
    if (e->fluid)
      flags |= GUI_SLOT_FLAG_FLUID_LIST;
    int idx = Gui_AddSlot(s, rect, NULL, flags, i);
    if (idx >= 0) {
      GuiSlot *sl = &s->slots[idx];
      sl->stack = &t->viewStacks[visible];
      if (e->fluid)
        sl->fluidEntry = (FluidId)e->id;
      sl->onClick = IS_TerminalSlotClick;
      sl->user = t;
      if (termPatCount > 0 && IS_EntryHasPattern(termPats, termPatCount, e))
        sl->cornerText = "+";
    }
    visible++;
  }
  arrfree(termPats);
  Gui_EndScrollArea(s);
  s->scrollY = t->savedScroll;
  if (s->scrollY > s->scrollMax)
    s->scrollY = s->scrollMax;

  int step = IS_SLOT + IS_PAD;
  if (t->patternMode) {
    ISPatternRects R = IS_GetPatternRects(t);
    isEncodeBtn = R.arrowRect;
    if (t->encShaped) {
      for (int i = 0; i < 9; i++) {
        int col = i % 3, row = i / 3;
        Rectangle rect = {(float)(R.craftX + col * step),
                          (float)(R.y0 + row * step), (float)IS_SLOT,
                          (float)IS_SLOT};
        unsigned flags = GUI_SLOT_FLAG_NO_QUICK;
        if (t->encShapeIn[i].kind == IS_PAT_KIND_FLUID)
          flags |= GUI_SLOT_FLAG_FLUID_LIST;
        int idx = Gui_AddSlot(s, rect, &t->encShapeView[i], flags, 3000 + i);
        if (idx >= 0) {
          GuiSlot *sl = &s->slots[idx];
          if (t->encShapeIn[i].kind == IS_PAT_KIND_FLUID)
            sl->fluidEntry = (FluidId)t->encShapeIn[i].id;
          sl->onClick = IS_EncoderSlotClick;
          sl->user = (void *)(intptr_t)(2 << 16 | i);
        }
      }
      {
        unsigned flags = GUI_SLOT_FLAG_NO_QUICK | GUI_SLOT_FLAG_OUTPUT;
        if (t->encShapeOut.kind == IS_PAT_KIND_FLUID)
          flags |= GUI_SLOT_FLAG_FLUID_LIST;
        int idx = Gui_AddSlot(s, R.outRect, &t->encShapeOutView, flags, 3100);
        if (idx >= 0) {
          GuiSlot *sl = &s->slots[idx];
          if (t->encShapeOut.kind == IS_PAT_KIND_FLUID)
            sl->fluidEntry = (FluidId)t->encShapeOut.id;
          sl->onClick = IS_EncoderSlotClick;
          sl->user = (void *)(intptr_t)(3 << 16);
        }
      }
    } else {
      int inMaxRow = (IS_PATTERN_MAX_IN / 3) - 3;
      if (inMaxRow < 0)
        inMaxRow = 0;
      int inRow = t->encInOffset / step;
      if (inRow < 0)
        inRow = 0;
      if (inRow > inMaxRow)
        inRow = inMaxRow;
      t->encInOffset = inRow * step;
      for (int row = 0; row < 3; row++) {
        for (int col = 0; col < 3; col++) {
          int actual = (inRow + row) * 3 + col;
          if (actual >= IS_PATTERN_MAX_IN)
            continue;
          Rectangle rect = {(float)(R.craftX + col * step),
                            (float)(R.y0 + row * step), (float)IS_SLOT,
                            (float)IS_SLOT};
          unsigned flags = GUI_SLOT_FLAG_NO_QUICK;
          if (t->encIn[actual].kind == IS_PAT_KIND_FLUID)
            flags |= GUI_SLOT_FLAG_FLUID_LIST;
          int idx =
              Gui_AddSlot(s, rect, &t->encInView[actual], flags, 1000 + actual);
          if (idx >= 0) {
            GuiSlot *sl = &s->slots[idx];
            if (t->encIn[actual].kind == IS_PAT_KIND_FLUID)
              sl->fluidEntry = (FluidId)t->encIn[actual].id;
            sl->onClick = IS_EncoderSlotClick;
            sl->user = (void *)(intptr_t)actual;
          }
        }
      }

      int outMaxRow = ((IS_PATTERN_MAX_OUT + 2) / 3) - 3;
      if (outMaxRow < 0)
        outMaxRow = 0;
      int outRow = t->encOutOffset / step;
      if (outRow < 0)
        outRow = 0;
      if (outRow > outMaxRow)
        outRow = outMaxRow;
      t->encOutOffset = outRow * step;
      for (int row = 0; row < 3; row++) {
        for (int col = 0; col < 3; col++) {
          int actual = (outRow + row) * 3 + col;
          if (actual >= IS_PATTERN_MAX_OUT)
            continue;
          Rectangle rect = {(float)(R.outBlockX + col * step),
                            (float)(R.y0 + row * step), (float)IS_SLOT,
                            (float)IS_SLOT};
          unsigned flags = GUI_SLOT_FLAG_NO_QUICK;
          if (t->encOut[actual].kind == IS_PAT_KIND_FLUID)
            flags |= GUI_SLOT_FLAG_FLUID_LIST;
          int idx = Gui_AddSlot(s, rect, &t->encOutView[actual], flags,
                                2000 + actual);
          if (idx >= 0) {
            GuiSlot *sl = &s->slots[idx];
            if (t->encOut[actual].kind == IS_PAT_KIND_FLUID)
              sl->fluidEntry = (FluidId)t->encOut[actual].id;
            sl->onClick = IS_EncoderSlotClick;
            sl->user = (void *)(intptr_t)(1 << 16 | actual);
          }
        }
      }
    }
    int encIdx = Gui_AddSlot(s, R.encOutRect, &t->encEncodedOut, 0, 4000);
    if (encIdx >= 0) {
      ItemId pat = Item_FromName("Encoded Pattern");
      if (pat != ITEM_NONE)
        s->slots[encIdx].ghost = (ItemStack){pat, 1, {0, 0}};
    }
  } else {
    int craftX = t->cx + (t->gridW - 4 * step + IS_PAD) / 2;
    for (int c = 0; c < 9; c++) {
      int col = c % 3, row = c / 3;
      Rectangle rect = {(float)(craftX + col * step),
                        (float)(t->craftY + row * step), (float)IS_SLOT,
                        (float)IS_SLOT};
      Gui_AddSlot(s, rect, &t->craft[c], 0, 100 + c);
    }
    Rectangle outRect = {(float)(craftX + 3 * step + IS_PAD),
                         (float)(t->craftY + step), (float)IS_SLOT,
                         (float)IS_SLOT};
    int outIdx = Gui_AddSlot(s, outRect, NULL,
                             GUI_SLOT_FLAG_GHOST | GUI_SLOT_FLAG_OUTPUT |
                                 GUI_SLOT_FLAG_NO_QUICK,
                             200);
    if (outIdx >= 0) {
      s->slots[outIdx].onClick = IS_CraftResultClick;
      s->slots[outIdx].user = t;
    }
  }
  Gui_AppendInventory(s, t->game->mainInv, INV_SLOTS, t->cx, t->invY, IS_SLOT,
                      IS_PAD);
}

static void IS_TerminalOnDraw(GuiScreen *s, void *user) {
  (void)user;
  ISTerminalCtx *t = &termCtx;
  Vector2 m = GetMousePosition();
  if (t->patternMode) {
    ISPatternRects R = IS_GetPatternRects(t);
    isEncodeBtn = R.arrowRect;
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) &&
        CheckCollisionPointRec(m, isEncodeBtn)) {
      if (IS_DoEncode()) {
        t->savedScroll = s->scrollY;
        s->slotCount = 0;
        IS_BuildTerminalSlots(s);
        s->scrollY = t->savedScroll;
        if (s->scrollY > s->scrollMax)
          s->scrollY = s->scrollMax;
      }
    }
    if (!Input_ModDown(INPUT_MOD_CTRL)) {
      float wheel = Ui_WheelMove();
      if (wheel != 0.0f && !t->encShaped) {
        int step = IS_SLOT + IS_PAD;
        int dir = (wheel > 0.0f) ? -1 : 1;
        if (CheckCollisionPointRec(m, R.inRect)) {
          int maxRow = (IS_PATTERN_MAX_IN / 3) - 3;
          if (maxRow < 0)
            maxRow = 0;
          int row = t->encInOffset / step + dir;
          if (row < 0)
            row = 0;
          if (row > maxRow)
            row = maxRow;
          int off = row * step;
          if (off != t->encInOffset) {
            t->encInOffset = off;
            IS_EncoderRebuild(s);
          }
        } else if (CheckCollisionPointRec(m, R.outBlockRect)) {
          int maxRow = ((IS_PATTERN_MAX_OUT + 2) / 3) - 3;
          if (maxRow < 0)
            maxRow = 0;
          int row = t->encOutOffset / step + dir;
          if (row < 0)
            row = 0;
          if (row > maxRow)
            row = maxRow;
          int off = row * step;
          if (off != t->encOutOffset) {
            t->encOutOffset = off;
            IS_EncoderRebuild(s);
          }
        }
      }
    }
    if (Input_ModDown(INPUT_MOD_CTRL)) {
      float wheel = Ui_WheelMove();
      if (wheel != 0.0f) {
        int hv = -1;
        GuiSlot *hsl = Gui_HitTest(s, m, &hv);
        if (hsl && hsl->onClick == IS_EncoderSlotClick) {
          int packed = (int)(intptr_t)hsl->user;
          ISPatternIO *io = IS_EncoderIO(packed >> 16, packed & 0xffff);
          if (io && io->kind != IS_PAT_KIND_EMPTY) {
            U128 stepv = Input_ModDown(INPUT_MOD_SHIFT) ? (U128)64 : (U128)1;
            if (wheel > 0)
              io->amount += stepv;
            else if (io->amount <= stepv)
              memset(io, 0, sizeof(*io));
            else
              io->amount -= stepv;
            IS_SyncEncoderViews();
            t->savedScroll = s->scrollY;
            s->slotCount = 0;
            IS_BuildTerminalSlots(s);
            s->scrollY = t->savedScroll;
            if (s->scrollY > s->scrollMax)
              s->scrollY = s->scrollMax;
          }
        }
      }
    }
  }
  if (!t->patternMode && !s->searchActive && !t->game->guiSearchActive &&
      !t->game->recipeView.open && IsKeyPressed(KEY_C)) {
    int hv = -1;
    GuiSlot *hsl = Gui_HitTest(s, m, &hv);
    if (hsl && hsl->index >= 0 && hsl->index < arrlen(isTerminalView)) {
      ISTerminalEntry *e = &isTerminalView[hsl->index];
      if (e->fluid)
        IS_OpenConfirm(t->game, IS_PAT_KIND_FLUID, ITEM_NONE, (FluidId)e->id);
      else
        IS_OpenConfirm(t->game, IS_PAT_KIND_ITEM, e->id, FLUID_NONE);
      return;
    }
  }
  if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) &&
      CheckCollisionPointRec(m, isJobsBtn)) {
    IS_OpenJobs(t->game);
    return;
  }
  if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) &&
      CheckCollisionPointRec(m, isPatternBtn)) {
    t->patternMode = !t->patternMode;
    if (!t->patternMode) {
      ISContext ctx;
      if (IS_Open(&ctx, t->world, t->x, t->y, t->z)) {
        IS_RebuildTerminalView(&ctx);
        IS_Close(&ctx);
      }
    }
    t->savedScroll = s->scrollY;
    s->slotCount = 0;
    IS_BuildTerminalSlots(s);
    s->scrollY = t->savedScroll;
    if (s->scrollY > s->scrollMax)
      s->scrollY = s->scrollMax;
  }
  if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) &&
      CheckCollisionPointRec(m, isSortBtn)) {
    isTerminalSort = 1 - isTerminalSort;
    ISContext ctx;
    if (IS_Open(&ctx, t->world, t->x, t->y, t->z)) {
      IS_RebuildTerminalView(&ctx);
      IS_Close(&ctx);
    }
  }
  if (strcmp(s->search, t->lastSearch) != 0 || isTerminalSort != t->savedSort) {
    snprintf(t->lastSearch, sizeof(t->lastSearch), "%s", s->search);
    t->savedSort = isTerminalSort;
    t->savedScroll = s->scrollY;
    IS_BuildTerminalSlots(s);
  }
  const char *sortLabel = isTerminalSort == 0 ? "Sort: Name" : "Sort: Qty";
  DrawRectangleRec(isSortBtn, CheckCollisionPointRec(m, isSortBtn)
                                  ? (Color){70, 90, 120, 255}
                                  : (Color){45, 55, 70, 255});
  DrawTextEx(Ui_Font(), sortLabel,
             (Vector2){isSortBtn.x + 8,
                       isSortBtn.y + (isSortBtn.height - Ui_Scale(18)) * 0.5f},
             Ui_Scale(18), 0, WHITE);
  DrawRectangleRec(isPatternBtn, CheckCollisionPointRec(m, isPatternBtn)
                                     ? (Color){70, 90, 120, 255}
                                     : (Color){45, 55, 70, 255});
  DrawTextEx(
      Ui_Font(), t->patternMode ? "Storage" : "Pattern",
      (Vector2){isPatternBtn.x + 8,
                isPatternBtn.y + (isPatternBtn.height - Ui_Scale(18)) * 0.5f},
      Ui_Scale(18), 0, WHITE);
  DrawRectangleRec(isJobsBtn, CheckCollisionPointRec(m, isJobsBtn)
                                  ? (Color){70, 90, 120, 255}
                                  : (Color){45, 55, 70, 255});
  DrawTextEx(Ui_Font(), "Jobs",
             (Vector2){isJobsBtn.x + 8,
                       isJobsBtn.y + (isJobsBtn.height - Ui_Scale(18)) * 0.5f},
             Ui_Scale(18), 0, WHITE);
  {
    float sepY = t->patternMode ? IS_GetPatternRects(t).y0 - 5.0f
                                : (float)t->craftY - 5.0f;
    DrawLineEx((Vector2){(float)t->cx, sepY},
               (Vector2){(float)(t->cx + t->gridW), sepY}, 2.0f,
               (Color){105, 105, 105, 255});
  }
  if (t->patternMode) {
    ISPatternRects R = IS_GetPatternRects(t);
    bool arrowHot = CheckCollisionPointRec(m, R.arrowRect);
    Color ac =
        arrowHot ? (Color){195, 195, 195, 255} : (Color){128, 128, 128, 255};
    float ax = R.arrowRect.x, ay = R.arrowRect.y, aw = R.arrowRect.width;
    float cx = ax + aw * 0.5f;
    DrawRectangle((int)(cx - 8.0f), (int)ay, 16, 16, ac);
    for (int i = 0; i < 6; i++) {
      float halfW = 18.0f - (float)i * 3.0f;
      DrawRectangle((int)(cx - halfW), (int)(ay + 16.0f) + i * 4,
                    (int)(halfW * 2.0f), 4, ac);
    }
    if (!t->encShaped) {
      Color dc = {128, 128, 128, 255};
      float gx = (float)(R.craftX + 3 * (IS_SLOT + IS_PAD)) + 8.0f;
      float gy = R.y0 + (float)(IS_SLOT + IS_PAD) + 28.0f;
      DrawRectangle((int)gx, (int)(gy - 8.0f), 16, 16, dc);
      for (int i = 0; i < 6; i++) {
        float halfH = 18.0f - (float)i * 3.0f;
        DrawRectangle((int)(gx + 16.0f) + i * 4, (int)(gy - halfH), 4,
                      (int)(halfH * 2.0f), dc);
      }
    }
  }
}

static bool IS_TerminalOpenContext(ISContext *ctx, struct GameState *game,
                                   const char *title, int bx, int by, int bz,
                                   bool detached) {
  if (ctx == NULL || game == NULL || !ctx->online)
    return false;
  GuiScreen *s = Gui_Open(game, title ? title : "Integrated Storage");
  if (s == NULL)
    return false;
  memset(&termCtx, 0, sizeof(termCtx));
  termCtx.encShaped = true;
  termCtx.game = game;
  termCtx.world = ctx->world;
  termCtx.x = bx;
  termCtx.y = by;
  termCtx.z = bz;

  int step = IS_SLOT + IS_PAD;
  int gridW = IS_COLS * step + IS_PAD;
  s->panelW = (float)(gridW + IS_PAD * 2);
  s->panelX = (float)((game->w - (int)s->panelW) / 2);
  if (s->panelX < 4.0f)
    s->panelX = 4.0f;
  s->panelY = 20.0f;
  s->panelH = (float)(game->h - 40);
  termCtx.cx = (int)s->panelX + IS_PAD;
  termCtx.gridW = gridW;
  s->contentY = 24;
  s->showSearch = true;
  s->showItemList = true;
  s->searchPlaceholder = "search...";
  s->searchRect = (Rectangle){(float)termCtx.cx, 24.0f, (float)gridW, 36.0f};
  isSortBtn =
      (Rectangle){s->panelX - 126.0f, s->searchRect.y + 4.0f, 120.0f, 28.0f};
  isPatternBtn = (Rectangle){isSortBtn.x, isSortBtn.y + 36.0f, 120.0f, 28.0f};
  isJobsBtn = (Rectangle){isSortBtn.x, isPatternBtn.y + 36.0f, 120.0f, 28.0f};

  termCtx.invY = (int)s->panelY + (int)s->panelH - IS_PAD - 6 * step - 14;
  termCtx.craftY = termCtx.invY - 3 * step - 8;
  float gridTop = isSortBtn.y + isSortBtn.height + 8.0f;
  termCtx.gridViewport = (Rectangle){(float)termCtx.cx, gridTop, (float)gridW,
                                     (float)(termCtx.craftY - gridTop - 8.0f)};
  if (termCtx.gridViewport.height < (float)(step * 3))
    termCtx.gridViewport.height = (float)(step * 3);

  IS_RebuildTerminalView(ctx);
  IS_Close(ctx);

  termCtx.savedSort = -1;
  IS_BuildTerminalSlots(s);
  termCtx.lastSearch[0] = 0;
  snprintf(termCtx.lastSearch, sizeof(termCtx.lastSearch), "%s", s->search);
  termCtx.savedSort = isTerminalSort;

  s->onDraw = IS_TerminalOnDraw;
  s->ctx = &termCtx;
  s->screenKind = IS_TERMINAL_SCREEN_KIND;
  game->guiOpen = true;
  game->invOpen = true;
  game->guiBlockX = termCtx.x;
  game->guiBlockY = termCtx.y;
  game->guiBlockZ = termCtx.z;
  GuiScreen *gs = &game->gui;
  gs->detached = detached;
  Game_EnterGuiMode(game);
  return true;
}

static bool IS_TerminalInteract(World *world, int x, int y, int z,
                                struct GameState *game) {
  if (game == NULL)
    return false;
  ISContext ctx;
  if (!IS_Open(&ctx, world, x, y, z)) {
    IS_Close(&ctx);
    return false;
  }
  bool ok =
      IS_TerminalOpenContext(&ctx, game, "Integrated Storage", x, y, z, false);
  if (!ok)
    IS_Close(&ctx);
  return ok;
}

static ItemId IS_WirelessTerminalItemId(void) {
  static ItemId id = ITEM_NONE;
  if (id == ITEM_NONE)
    id = Item_FromName("Wireless Integrated Storage Terminal");
  return id;
}

static bool IS_OpenWirelessPayload(GameState *game, ISWirelessPayload *p) {
  if (game == NULL || p == NULL || !p->bound)
    return false;
  ISContext ctx;
  if (!IS_Open(&ctx, &game->world, p->x, p->y, p->z) &&
      !IS_OpenAnchor(&ctx, &game->world, p->x, p->y, p->z))
    return false;
  if (ctx.hasAnchor) {
    p->x = ctx.anchor.x;
    p->y = ctx.anchor.y;
    p->z = ctx.anchor.z;
    p->bound = 1;
  }
  bool ok = IS_TerminalOpenContext(&ctx, game, "Wireless Integrated Storage",
                                   p->x, p->y, p->z, true);
  if (!ok)
    IS_Close(&ctx);
  return ok;
}

static bool IS_WirelessTerminalKeybind(GameState *game, void *user) {
  (void)user;
  if (game == NULL || game->guiOpen || game->invOpen)
    return false;
  ItemId id = IS_WirelessTerminalItemId();
  if (id == ITEM_NONE)
    return false;
  ItemStack *st = Game_HeldStack(game);
  if (st == NULL || st->id != id)
    st = Game_FindInventoryStack(game, id);
  if (st == NULL || st->id != id)
    return false;
  ISWirelessPayload *p =
      (ISWirelessPayload *)ItemInstance_Get(IS_WIRELESS_INSTANCE_KIND, st);
  if (p == NULL || !p->bound)
    return false;
  return IS_OpenWirelessPayload(game, p);
}

static bool IS_WirelessTerminalUse(Item *item, ItemStack *stack,
                                   GameState *game, int button, bool holding) {
  (void)item;
  (void)holding;
  if (button != ITEM_USE_RIGHT || game == NULL || stack == NULL)
    return false;
  if (stack->id != IS_WirelessTerminalItemId())
    return false;
  ISWirelessPayload *p =
      (ISWirelessPayload *)ItemInstance_Get(IS_WIRELESS_INSTANCE_KIND, stack);
  if (p == NULL)
    return false;

  if (game->hasTarget) {
    int bx = (int)game->targetBlock.x;
    int by = (int)game->targetBlock.y;
    int bz = (int)game->targetBlock.z;
    BlockId bid = (BlockId)World_GetBlock(&game->world, bx, by, bz);
    if (IS_IsRole(bid, isTerminal) || IS_IsRole(bid, isController) ||
        (Block_GetType(bid) && Block_HasTag(Block_GetType(bid), IS_TAG))) {
      ISContext ctx;
      if (IS_Open(&ctx, &game->world, bx, by, bz)) {
        p->x = ctx.anchor.x;
        p->y = ctx.anchor.y;
        p->z = ctx.anchor.z;
        p->bound = 1;
        bool ok = IS_TerminalOpenContext(
            &ctx, game, "Wireless Integrated Storage", ctx.anchor.x,
            ctx.anchor.y, ctx.anchor.z, true);
        if (!ok)
          IS_Close(&ctx);
        return ok;
      }
      IS_Close(&ctx);
    }
  }

  if (!p->bound)
    return true;

  (void)IS_OpenWirelessPayload(game, p);
  return true;
}

static void IS_RegisterBlock(const char *name, const char *tex, BlockId *out,
                             BlockTickFn tick, BlockInteractFn interact,
                             bool controller, bool cableShape,
                             const char *tooltip) {
  BlockDef b = {0};
  b.name = name;
  for (int f = 0; f < 6; f++)
    b.tex[f] = tex;
  b.hardness = 2.0f;
  b.minTier = (uint8_t)VOLT_HV;
  b.tooltip = tooltip;
  b.tick = tick;
  b.tickInterval = 1;
  b.tickOnPlace = tick != NULL;
  b.onInteract = interact;
  b.onPlaced = IS_NetworkBlockChanged;
  b.onRemoved = IS_NetworkBlockChanged;
  b.onNeighborChanged = IS_NetworkNeighborChanged;
  b.connectKindMask = CONNECT_KIND_MASK(CAP_ITEM) |
                      CONNECT_KIND_MASK(CAP_FLUID) |
                      CONNECT_KIND_MASK(CAP_ENERGY);
  if (cableShape) {
    b.connectThickness = 6.0f / 16.0f;
    b.boxSize = b.connectThickness;
    b.armTex = "assets/item/is_cable_connector.png";
  }
  if (controller) {
    b.energyPortCount = 1;
    b.energyPorts[0].storage = 0;
    b.energyPorts[0].capacity = 100000;
    b.energyPorts[0].maxReceive = 10000;
    b.energyPorts[0].maxExtract = 0;
    b.energyPorts[0].canReceive = true;
    b.energyPorts[0].canExtract = false;
    b.energyPorts[0].sides = BLOCK_SIDE_ALL;
    b.energyPorts[0].tier = VOLT_HV;
    b.energyPorts[0].hasTier = true;
  }
  BlockId id;
  if (cableShape) {
    ConnectableDef cdef = {b, tooltip, IS_TAG};
    id = Connectable_Register(&cdef);
  } else {
    b.shape = BLOCK_SHAPE_CUBE;
    b.solid = true;
    b.transparent = true;
    b.drop = name;
    b.tags = IS_TAG;
    id = Block_Register(b);
    if (id != BLOCK_AIR) {
      ItemDef idef = {0};
      idef.name = name;
      idef.displayName = name;
      idef.icon = tex;
      idef.maxStack = 64;
      idef.type = ITEM_TYPE_BLOCK;
      idef.blockId = id;
      idef.tags = IS_TAG;
      idef.tooltip = tooltip;
      Item_Register(idef);
    }
  }
  *out = id;
  if (id != BLOCK_AIR) {
    Item *it = Item_Get(Item_FromName(name));
    if (it != NULL)
      it->scienceTier = (uint8_t)VOLT_HV;
  }
}

#define IS_SAVE_MAGIC 0x49535632u

static bool IS_WriteSave(World *w, uint32_t *len, unsigned char **data,
                         void *ud) {
  (void)w;
  (void)ud;
  SaveBuf b;
  SaveBuf_Init(&b);
  uint32_t sort = (uint32_t)(isTerminalSort != 0 ? 1 : 0);
  SaveBuf_U32(&b, IS_SAVE_MAGIC);
  SaveBuf_U32(&b, 6);
  SaveBuf_U32(&b, (uint32_t)hmlen(isNetworks));
  for (int i = 0; i < hmlen(isNetworks); i++) {
    ISNetSlot *net = &isNetworks[i];
    SaveBuf_I32(&b, net->key.x);
    SaveBuf_I32(&b, net->key.y);
    SaveBuf_I32(&b, net->key.z);
    SaveBuf_U32(&b, (uint32_t)hmlen(net->items));
    for (int j = 0; j < hmlen(net->items); j++) {
      SaveBuf_U32(&b, (uint32_t)net->items[j].key.id);
      SaveBuf_U32(&b, net->items[j].key.instanceId);
      SaveBuf_U128(&b, net->items[j].value);
      SaveBuf_U32(&b, (uint32_t)net->items[j].key.fluidId);
      SaveBuf_U128(&b, IS_ItemKeyFluidAmount(net->items[j].key));
    }
    SaveBuf_U32(&b, (uint32_t)hmlen(net->fluids));
    for (int j = 0; j < hmlen(net->fluids); j++) {
      SaveBuf_U32(&b, (uint32_t)net->fluids[j].key);
      SaveBuf_U128(&b, net->fluids[j].value);
    }
  }
  SaveBuf_U32(&b, sort);
  SaveBuf_U32(&b, (uint32_t)hmlen(isJobNetworks));
  for (int i = 0; i < hmlen(isJobNetworks); i++) {
    ISJobNetSlot *jn = &isJobNetworks[i];
    SaveBuf_I32(&b, jn->key.x);
    SaveBuf_I32(&b, jn->key.y);
    SaveBuf_I32(&b, jn->key.z);
    SaveBuf_U32(&b, (uint32_t)arrlen(jn->jobs));
    for (int ji = 0; ji < arrlen(jn->jobs); ji++) {
      ISJob *job = &jn->jobs[ji];
      SaveBuf_U64(&b, job->id);
      SaveBuf_U32(&b, (uint32_t)job->targetKind);
      SaveBuf_U32(&b, (uint32_t)job->targetItem);
      SaveBuf_U32(&b, (uint32_t)job->targetFluid);
      SaveBuf_U128(&b, job->targetAmount);
      SaveBuf_U32(&b, (uint32_t)hmlen(job->bufferItems));
      for (int bi = 0; bi < hmlen(job->bufferItems); bi++) {
        ISItemEntry *be = &job->bufferItems[bi];
        SaveBuf_U32(&b, (uint32_t)be->key.id);
        SaveBuf_U32(&b, be->key.instanceId);
        SaveBuf_U32(&b, (uint32_t)be->key.fluidId);
        SaveBuf_U128(&b, IS_ItemKeyFluidAmount(be->key));
        SaveBuf_U128(&b, be->value);
      }
      SaveBuf_U32(&b, (uint32_t)hmlen(job->bufferFluids));
      for (int bi = 0; bi < hmlen(job->bufferFluids); bi++) {
        ISFluidEntry *be = &job->bufferFluids[bi];
        SaveBuf_U32(&b, (uint32_t)be->key);
        SaveBuf_U128(&b, be->value);
      }
      SaveBuf_U32(&b, (uint32_t)hmlen(job->physItems));
      for (int bi = 0; bi < hmlen(job->physItems); bi++) {
        ISItemEntry *be = &job->physItems[bi];
        SaveBuf_U32(&b, (uint32_t)be->key.id);
        SaveBuf_U32(&b, be->key.instanceId);
        SaveBuf_U32(&b, (uint32_t)be->key.fluidId);
        SaveBuf_U128(&b, IS_ItemKeyFluidAmount(be->key));
        SaveBuf_U128(&b, be->value);
      }
      SaveBuf_U32(&b, (uint32_t)hmlen(job->physFluids));
      for (int bi = 0; bi < hmlen(job->physFluids); bi++) {
        ISFluidEntry *be = &job->physFluids[bi];
        SaveBuf_U32(&b, (uint32_t)be->key);
        SaveBuf_U128(&b, be->value);
      }
      SaveBuf_U32(&b, (uint32_t)arrlen(job->steps));
      for (int si = 0; si < arrlen(job->steps); si++) {
        ISJobStep *st = &job->steps[si];
        SaveBuf_I32(&b, st->providerX);
        SaveBuf_I32(&b, st->providerY);
        SaveBuf_I32(&b, st->providerZ);
        SaveBuf_I32(&b, st->providerSlot);
        SaveBuf_U32(&b, (uint32_t)st->inCount);
        for (int ii = 0; ii < st->inCount; ii++) {
          SaveBuf_U32(&b, st->in[ii].kind);
          SaveBuf_U32(&b, st->in[ii].id);
          SaveBuf_U128(&b, st->in[ii].amount);
          SaveBuf_Put(&b, st->in[ii].tag, sizeof(st->in[ii].tag));
        }
        SaveBuf_U32(&b, (uint32_t)st->outCount);
        for (int oi = 0; oi < st->outCount; oi++) {
          SaveBuf_U32(&b, st->out[oi].kind);
          SaveBuf_U32(&b, st->out[oi].id);
          SaveBuf_U128(&b, st->out[oi].amount);
          SaveBuf_Put(&b, st->out[oi].tag, sizeof(st->out[oi].tag));
          SaveBuf_U128(&b, st->expOut[oi]);
        }
        SaveBuf_U128(&b, st->runsRemaining);
        SaveBuf_I32(&b, st->tx);
        SaveBuf_I32(&b, st->ty);
        SaveBuf_I32(&b, st->tz);
        SaveBuf_I32(&b, st->face);
        SaveBuf_U32(&b, st->hasTarget ? 1 : 0);
        SaveBuf_U32(&b, st->virtualCraft ? 1 : 0);
        SaveBuf_U32(&b, st->done ? 1 : 0);
      }
    }
  }
  if (!b.ok) {
    SaveBuf_Free(&b);
    return false;
  }
  *len = (uint32_t)b.len;
  *data = b.data;
  return true;
}

static void IS_FreeNetSlots(ISNetSlot *nets) {
  for (int n = 0; n < hmlen(nets); n++) {
    hmfree(nets[n].items);
    hmfree(nets[n].fluids);
  }
  hmfree(nets);
}

static bool IS_ReadPatternIO(SaveCursor *c, ISPatternIO *io) {
  uint32_t kind = 0, id = 0;
  U128 amt = 0;
  if (!SaveCursor_U32(c, &kind) || !SaveCursor_U32(c, &id) ||
      !SaveCursor_U128(c, &amt) ||
      !SaveCursor_Take(c, io->tag, sizeof(io->tag)))
    return false;
  io->kind = (uint8_t)kind;
  io->id = id;
  io->amount = amt;
  return true;
}

static void IS_FreeJobNets(ISJobNetSlot *nets) {
  for (int i = 0; i < hmlen(nets); i++) {
    for (int ji = 0; ji < arrlen(nets[i].jobs); ji++)
      IS_FreeJobContents(&nets[i].jobs[ji]);
    arrfree(nets[i].jobs);
  }
  hmfree(nets);
}

static void IS_FreeAllJobs(void) {
  IS_FreeJobNets(isJobNetworks);
  isJobNetworks = NULL;
}

static bool IS_ReadSavePayload(const unsigned char *data, uint32_t len,
                               uint32_t version, uint32_t netCount,
                               bool exactLen, ISNetSlot **outNets,
                               uint32_t *outSort, ISJobNetSlot **outJobs) {
  SaveCursor c = {data, data + len, true};
  ISNetSlot *nets = NULL;
  for (uint32_t i = 0; i < netCount; i++) {
    int32_t ax = 0, ay = 0, az = 0;
    uint32_t itemCount = 0, fluidCount = 0;
    if (!SaveCursor_I32(&c, &ax) || !SaveCursor_I32(&c, &ay) ||
        !SaveCursor_I32(&c, &az) || !SaveCursor_U32(&c, &itemCount)) {
      IS_FreeNetSlots(nets);
      return false;
    }
    ISNetSlot slot = {0};
    slot.key = IS_MakeKey(ax, ay, az);
    slot.items = NULL;
    slot.fluids = NULL;
    for (uint32_t j = 0; j < itemCount; j++) {
      uint32_t id = 0;
      uint32_t inst = 0;
      uint32_t fluidId = 0;
      U128 fluidAmt = 0;
      U128 count = 0;
      if (!SaveCursor_U32(&c, &id) ||
          (version >= 2 && !SaveCursor_U32(&c, &inst)) ||
          !SaveCursor_U128(&c, &count)) {
        hmfree(slot.items);
        hmfree(slot.fluids);
        IS_FreeNetSlots(nets);
        return false;
      }
      if (version >= 3) {
        if (!SaveCursor_U32(&c, &fluidId) || !SaveCursor_U128(&c, &fluidAmt)) {
          hmfree(slot.items);
          hmfree(slot.fluids);
          IS_FreeNetSlots(nets);
          return false;
        }
      }
      if (id != ITEM_NONE && count > 0) {
        ISItemKey nk = IS_NormalizeKey(
            IS_ItemKey((ItemId)id, inst, (FluidId)fluidId, fluidAmt));
        ptrdiff_t eidx = hmgeti(slot.items, nk);
        if (eidx >= 0)
          slot.items[eidx].value += count;
        else
          hmput(slot.items, nk, count);
      }
    }
    if (!SaveCursor_U32(&c, &fluidCount)) {
      hmfree(slot.items);
      hmfree(slot.fluids);
      IS_FreeNetSlots(nets);
      return false;
    }
    for (uint32_t j = 0; j < fluidCount; j++) {
      uint32_t id = 0;
      U128 amount = 0;
      if (!SaveCursor_U32(&c, &id) || !SaveCursor_U128(&c, &amount)) {
        hmfree(slot.items);
        hmfree(slot.fluids);
        IS_FreeNetSlots(nets);
        return false;
      }
      if (id != FLUID_NONE && amount > 0)
        hmput(slot.fluids, (FluidId)id, amount);
    }
    hmputs(nets, slot);
  }
  uint32_t sort = 0;
  (void)SaveCursor_U32(&c, &sort);
  ISJobNetSlot *jobNets = NULL;
  if (c.ok && version >= 4) {
    uint32_t jobNetCount = 0;
    if (!SaveCursor_U32(&c, &jobNetCount) || jobNetCount > 100000) {
      c.ok = false;
    } else {
      for (uint32_t jn_i = 0; jn_i < jobNetCount && c.ok; jn_i++) {
        ISJobNetSlot jn = {0};
        uint32_t jobCount = 0;
        if (!SaveCursor_I32(&c, &jn.key.x) || !SaveCursor_I32(&c, &jn.key.y) ||
            !SaveCursor_I32(&c, &jn.key.z) || !SaveCursor_U32(&c, &jobCount) ||
            jobCount > 100000) {
          c.ok = false;
          break;
        }
        for (uint32_t ji = 0; ji < jobCount && c.ok; ji++) {
          ISJob job = {0};
          uint32_t bufItemCount = 0, bufFluidCount = 0, stepCount = 0;
          uint32_t tk = 0, ti = 0, tf = 0;
          if (!SaveCursor_U64(&c, &job.id) || !SaveCursor_U32(&c, &tk) ||
              !SaveCursor_U32(&c, &ti) || !SaveCursor_U32(&c, &tf) ||
              !SaveCursor_U128(&c, &job.targetAmount) ||
              !SaveCursor_U32(&c, &bufItemCount) || bufItemCount > 1000000) {
            c.ok = false;
            break;
          }
          job.targetKind = (int)tk;
          job.targetItem = (ItemId)ti;
          job.targetFluid = (FluidId)tf;
          for (uint32_t bi = 0; bi < bufItemCount && c.ok; bi++) {
            uint32_t iid = 0, inst = 0, fid = 0;
            U128 famt = 0, val = 0;
            if (!SaveCursor_U32(&c, &iid) || !SaveCursor_U32(&c, &inst) ||
                !SaveCursor_U32(&c, &fid) || !SaveCursor_U128(&c, &famt) ||
                !SaveCursor_U128(&c, &val)) {
              c.ok = false;
              break;
            }
            if (iid != ITEM_NONE && val > 0)
              hmput(job.bufferItems,
                    IS_ItemKey((ItemId)iid, inst, (FluidId)fid, famt), val);
          }
          if (!c.ok)
            break;
          if (!SaveCursor_U32(&c, &bufFluidCount) || bufFluidCount > 1000000) {
            c.ok = false;
            break;
          }
          for (uint32_t bi = 0; bi < bufFluidCount && c.ok; bi++) {
            uint32_t fid = 0;
            U128 val = 0;
            if (!SaveCursor_U32(&c, &fid) || !SaveCursor_U128(&c, &val)) {
              c.ok = false;
              break;
            }
            if (fid != FLUID_NONE && val > 0)
              hmput(job.bufferFluids, (FluidId)fid, val);
          }
          if (!c.ok)
            break;
          if (c.ok && version >= 5) {
            uint32_t physItemCount = 0, physFluidCount = 0;
            if (!SaveCursor_U32(&c, &physItemCount) ||
                physItemCount > 1000000) {
              c.ok = false;
            } else {
              for (uint32_t bi = 0; bi < physItemCount && c.ok; bi++) {
                uint32_t iid = 0, inst = 0, fid = 0;
                U128 famt = 0, val = 0;
                if (!SaveCursor_U32(&c, &iid) || !SaveCursor_U32(&c, &inst) ||
                    !SaveCursor_U32(&c, &fid) || !SaveCursor_U128(&c, &famt) ||
                    !SaveCursor_U128(&c, &val)) {
                  c.ok = false;
                  break;
                }
                if (iid != ITEM_NONE && val > 0)
                  hmput(job.physItems,
                        IS_ItemKey((ItemId)iid, inst, (FluidId)fid, famt), val);
              }
            }
            if (c.ok && (!SaveCursor_U32(&c, &physFluidCount) ||
                         physFluidCount > 1000000)) {
              c.ok = false;
            } else if (c.ok) {
              for (uint32_t bi = 0; bi < physFluidCount && c.ok; bi++) {
                uint32_t fid = 0;
                U128 val = 0;
                if (!SaveCursor_U32(&c, &fid) || !SaveCursor_U128(&c, &val)) {
                  c.ok = false;
                  break;
                }
                if (fid != FLUID_NONE && val > 0)
                  hmput(job.physFluids, (FluidId)fid, val);
              }
            }
          }
          if (!c.ok)
            break;
          if (!SaveCursor_U32(&c, &stepCount) || stepCount > 100000) {
            c.ok = false;
            break;
          }
          for (uint32_t si = 0; si < stepCount && c.ok; si++) {
            ISJobStep st = {0};
            uint32_t inCount = 0, outCount = 0, hasT = 0, doneF = 0;
            if (!SaveCursor_I32(&c, &st.providerX) ||
                !SaveCursor_I32(&c, &st.providerY) ||
                !SaveCursor_I32(&c, &st.providerZ) ||
                !SaveCursor_I32(&c, &st.providerSlot) ||
                !SaveCursor_U32(&c, &inCount) || inCount > IS_PATTERN_MAX_IN) {
              c.ok = false;
              break;
            }
            st.inCount = (int)inCount;
            for (uint32_t ii = 0; ii < inCount && c.ok; ii++)
              c.ok = IS_ReadPatternIO(&c, &st.in[ii]);
            if (!c.ok)
              break;
            if (!SaveCursor_U32(&c, &outCount) ||
                outCount > IS_PATTERN_MAX_OUT) {
              c.ok = false;
              break;
            }
            st.outCount = (int)outCount;
            for (uint32_t oi = 0; oi < outCount && c.ok; oi++) {
              c.ok = IS_ReadPatternIO(&c, &st.out[oi]) &&
                     SaveCursor_U128(&c, &st.expOut[oi]);
            }
            if (!c.ok)
              break;
            uint32_t vCraft = 0;
            if (!SaveCursor_U128(&c, &st.runsRemaining) ||
                !SaveCursor_I32(&c, &st.tx) || !SaveCursor_I32(&c, &st.ty) ||
                !SaveCursor_I32(&c, &st.tz) || !SaveCursor_I32(&c, &st.face) ||
                !SaveCursor_U32(&c, &hasT)) {
              c.ok = false;
              break;
            }
            if (version >= 6) {
              if (!SaveCursor_U32(&c, &vCraft) || !SaveCursor_U32(&c, &doneF)) {
                c.ok = false;
                break;
              }
            } else {
              if (!SaveCursor_U32(&c, &doneF)) {
                c.ok = false;
                break;
              }
            }
            st.hasTarget = hasT != 0;
            st.virtualCraft = vCraft != 0;
            st.done = doneF != 0;
            arrput(job.steps, st);
          }
          arrput(jn.jobs, job);
          if (!c.ok)
            break;
        }
        hmputs(jobNets, jn);
      }
    }
  }
  if (!c.ok || (exactLen && c.p != c.end)) {
    IS_FreeNetSlots(nets);
    IS_FreeJobNets(jobNets);
    return false;
  }
  *outNets = nets;
  *outSort = sort;
  if (outJobs)
    *outJobs = jobNets;
  else
    IS_FreeJobNets(jobNets);
  return true;
}

static bool IS_ReadSave(World *w, const unsigned char *data, uint32_t len,
                        void *ud) {
  (void)w;
  (void)ud;
  SaveCursor c = {data, data + len, true};
  uint32_t netCount = 0;
  uint32_t version = 1;
  uint32_t sort = 0;
  ISNetSlot *nets = NULL;
  ISJobNetSlot *jobNets = NULL;
  if (!SaveCursor_U32(&c, &netCount))
    return false;
  if (netCount == IS_SAVE_MAGIC) {
    if (!SaveCursor_U32(&c, &version) || !SaveCursor_U32(&c, &netCount))
      return false;
    if (!IS_ReadSavePayload(c.p, (uint32_t)(c.end - c.p), version, netCount,
                            true, &nets, &sort, &jobNets))
      return false;
  } else {
    if (!IS_ReadSavePayload(c.p, (uint32_t)(c.end - c.p), 1, netCount, true,
                            &nets, &sort, &jobNets) &&
        !IS_ReadSavePayload(c.p, (uint32_t)(c.end - c.p), 2, netCount, true,
                            &nets, &sort, &jobNets) &&
        !IS_ReadSavePayload(c.p, (uint32_t)(c.end - c.p), 3, netCount, true,
                            &nets, &sort, &jobNets) &&
        !IS_ReadSavePayload(c.p, (uint32_t)(c.end - c.p), 4, netCount, true,
                            &nets, &sort, &jobNets) &&
        !IS_ReadSavePayload(c.p, (uint32_t)(c.end - c.p), 5, netCount, true,
                            &nets, &sort, &jobNets)) {
      return false;
    }
  }
  hmfree(isNetworks);
  isNetworks = nets;
  IS_FreeAllJobs();
  isJobNetworks = jobNets;
  if (jobNets) {
    for (int i = 0; i < hmlen(jobNets); i++)
      for (int ji = 0; ji < arrlen(jobNets[i].jobs); ji++)
        if (jobNets[i].jobs[ji].id >= isNextJobId)
          isNextJobId = jobNets[i].jobs[ji].id + 1;
  }
  isTerminalSort = sort ? 1 : 0;
  return true;
}

static void IS_InterfaceItemIdKey(int i, char *buf, size_t n) {
  snprintf(buf, n, "is_if_i%d", i);
}

static void IS_InterfaceItemAmtKey(int i, char *buf, size_t n) {
  snprintf(buf, n, "is_if_n%d", i);
}

static void IS_InterfaceFluidIdKey(int i, char *buf, size_t n) {
  snprintf(buf, n, "is_if_f%d", i);
}

static void IS_InterfaceFluidAmtKey(int i, char *buf, size_t n) {
  snprintf(buf, n, "is_if_m%d", i);
}

static void IS_InterfaceSlotClick(GuiSlot *slot, ItemStack *cursor, int button,
                                  GuiScreen *scr, void *user) {
  (void)user;
  if (slot == NULL || scr == NULL || scr->boundWorld == NULL)
    return;
  bool fluid = (slot->flags & GUI_SLOT_FLAG_FLUID_TANK) != 0;
  char idKey[IS_IF_KEY_MAX];
  char amtKey[IS_IF_KEY_MAX];
  if (fluid) {
    IS_InterfaceFluidIdKey(slot->index, idKey, sizeof(idKey));
    IS_InterfaceFluidAmtKey(slot->index, amtKey, sizeof(amtKey));
  } else {
    IS_InterfaceItemIdKey(slot->index, idKey, sizeof(idKey));
    IS_InterfaceItemAmtKey(slot->index, amtKey, sizeof(amtKey));
  }
  BlockState *st = World_EnsureBlockState(scr->boundWorld, scr->boundX,
                                          scr->boundY, scr->boundZ);
  if (st == NULL)
    return;
  bool clear =
      button == GUI_MOUSE_RIGHT || cursor == NULL || cursor->count == 0;
  if (!fluid) {
    if (!clear && cursor->id != ITEM_NONE) {
      U128 amt = cursor->count;
      U128 max = ItemStack_Max(cursor->id);
      if (max > 0 && amt > max)
        amt = max;
      BlockState_SetItem(st, idKey, cursor->id);
      BlockState_SetInt(st, amtKey, U128_ToInt(amt));
      slot->ghost = (ItemStack){cursor->id, amt, {FLUID_NONE, 0}};
    } else {
      BlockState_Clear(st, idKey);
      BlockState_Clear(st, amtKey);
      slot->ghost = (ItemStack){0};
    }
  } else {
    FluidId fid = clear ? FLUID_NONE : cursor->fluid.id;
    if (fid != FLUID_NONE) {
      U128 amt = cursor->fluid.amount;
      if (amt == 0 || amt > IS_IF_TANK_CAPACITY)
        amt = IS_IF_TANK_CAPACITY;
      BlockState_SetFluid(st, idKey, fid);
      BlockState_SetInt(st, amtKey, U128_ToInt(amt));
      slot->ghostFluid = (FluidStack){fid, amt};
    } else {
      BlockState_Clear(st, idKey);
      BlockState_Clear(st, amtKey);
      slot->ghostFluid = (FluidStack){0};
    }
  }
  scr->boundWorld->stateChanges++;
}

static bool IS_InterfaceSlotWheel(GuiSlot *slot, int dir, GuiScreen *scr) {
  if (slot == NULL || scr == NULL || scr->boundWorld == NULL || dir == 0)
    return false;
  bool fluid = (slot->flags & GUI_SLOT_FLAG_FLUID_TANK) != 0;
  char idKey[IS_IF_KEY_MAX];
  char amtKey[IS_IF_KEY_MAX];
  if (fluid) {
    IS_InterfaceFluidIdKey(slot->index, idKey, sizeof(idKey));
    IS_InterfaceFluidAmtKey(slot->index, amtKey, sizeof(amtKey));
  } else {
    IS_InterfaceItemIdKey(slot->index, idKey, sizeof(idKey));
    IS_InterfaceItemAmtKey(slot->index, amtKey, sizeof(amtKey));
  }
  BlockState *st = World_GetBlockState(scr->boundWorld, scr->boundX,
                                       scr->boundY, scr->boundZ);
  if (st == NULL)
    return false;
  int32_t amt = BlockState_GetInt(st, amtKey, 0);
  if (amt <= 0)
    amt = 1;
  amt += dir;
  if (!fluid) {
    ItemId want = (ItemId)BlockState_GetItem(st, idKey, ITEM_NONE);
    if (want == ITEM_NONE)
      return false;
    int32_t maxAmt = U128_ToInt(ItemStack_Max(want));
    if (amt < 1)
      amt = 1;
    if (maxAmt > 0 && amt > maxAmt)
      amt = maxAmt;
    BlockState_SetInt(st, amtKey, amt);
    slot->ghost = (ItemStack){want, (U128)amt, {FLUID_NONE, 0}};
  } else {
    FluidId want = (FluidId)BlockState_GetFluid(st, idKey, FLUID_NONE);
    if (want == FLUID_NONE)
      return false;
    if (amt < 1)
      amt = 1;
    if (amt > IS_IF_TANK_CAPACITY)
      amt = IS_IF_TANK_CAPACITY;
    BlockState_SetInt(st, amtKey, amt);
    slot->ghostFluid = (FluidStack){want, (U128)amt};
  }
  scr->boundWorld->stateChanges++;
  return true;
}

static void IS_InterfaceDrawFilters(GuiScreen *scr,
                                    const struct MachineDef *m) {
  (void)m;
  if (scr == NULL)
    return;
  if (scr->hasScrollArea)
    BeginScissorMode((int)scr->scrollRect.x, (int)scr->scrollRect.y,
                     (int)scr->scrollRect.width, (int)scr->scrollRect.height);
  for (int i = 0; i < scr->slotCount; i++) {
    GuiSlot *s = &scr->slots[i];
    if (s->onClick != IS_InterfaceSlotClick)
      continue;
    float y = s->rect.y - (s->scrolled ? (float)scr->scrollY : 0);
    DrawRectangle((int)s->rect.x + 2, (int)y + 2, (int)s->rect.width - 4,
                  (int)s->rect.height - 4, (Color){255, 255, 255, 80});
    DrawRectangleLinesEx((Rectangle){s->rect.x + 2, y + 2, s->rect.width - 4,
                                     s->rect.height - 4},
                         1, (Color){220, 220, 220, 170});
  }
  if (scr->hasScrollArea)
    EndScissorMode();
}

static void IS_InterfaceBuildGuiSlots(GuiScreen *scr, GuiLayout *l,
                                      struct GameState *game,
                                      const struct MachineDef *m,
                                      ItemStack *previewSlots, bool bound) {
  (void)game;
  (void)previewSlots;
  (void)bound;
  if (scr == NULL || l == NULL || m == NULL)
    return;
  int cols = 9;
  int step = l->slotSize + l->pad;
  int gx = l->panelX + l->pad;
  int gy = l->contentY;
  int availH = l->mainY - l->contentY - 8;
  if (availH < l->slotSize)
    availH = l->slotSize;
  Rectangle viewport = {(float)gx, (float)gy, (float)(cols * step),
                        (float)availH};
  Gui_BeginScrollArea(scr, viewport);
  BlockState *st = scr->bound
                       ? World_GetBlockState(scr->boundWorld, scr->boundX,
                                             scr->boundY, scr->boundZ)
                       : NULL;
  int row = 0;
  for (int i = 0; i < IS_IF_FLUID_SLOTS; i++) {
    int col = i % cols;
    int r = i / cols;
    Rectangle rect = {(float)(gx + col * step), (float)(gy + (row + r) * step),
                      (float)l->slotSize, (float)l->slotSize};
    int idx = Gui_AddSlotEx(scr, rect, NULL,
                            GUI_SLOT_FLAG_FLUID_TANK | GUI_SLOT_FLAG_GHOST |
                                GUI_SLOT_FLAG_NO_QUICK,
                            i, NULL);
    if (idx >= 0) {
      GuiSlot *s = &scr->slots[idx];
      s->scrolled = true;
      s->onClick = IS_InterfaceSlotClick;
      s->onWheel = IS_InterfaceSlotWheel;
      s->fluidTank = i;
      s->fluidCapacity = IS_IF_TANK_CAPACITY;
      char idKey[IS_IF_KEY_MAX];
      char amtKey[IS_IF_KEY_MAX];
      IS_InterfaceFluidIdKey(i, idKey, sizeof(idKey));
      IS_InterfaceFluidAmtKey(i, amtKey, sizeof(amtKey));
      FluidId want = (FluidId)BlockState_GetFluid(st, idKey, FLUID_NONE);
      int32_t amt = BlockState_GetInt(st, amtKey, 0);
      if (want != FLUID_NONE)
        s->ghostFluid =
            (FluidStack){want, amt > 0 ? (U128)amt : IS_IF_TANK_CAPACITY};
    }
  }
  row = (IS_IF_FLUID_SLOTS + cols - 1) / cols;
  for (int i = 0; i < IS_IF_FLUID_SLOTS; i++) {
    int col = i % cols;
    int r = i / cols;
    Rectangle rect = {(float)(gx + col * step), (float)(gy + (row + r) * step),
                      (float)l->slotSize, (float)l->slotSize};
    int idx = Gui_AddFluidStorage(scr, rect, i, IS_IF_TANK_CAPACITY);
    if (idx >= 0)
      scr->slots[idx].scrolled = true;
  }
  row += (IS_IF_FLUID_SLOTS + cols - 1) / cols;
  for (int i = 0; i < IS_IF_ITEM_SLOTS; i++) {
    int col = i % cols;
    int r = i / cols;
    Rectangle rect = {(float)(gx + col * step), (float)(gy + (row + r) * step),
                      (float)l->slotSize, (float)l->slotSize};
    int idx = Gui_AddSlotEx(
        scr, rect, NULL, GUI_SLOT_FLAG_GHOST | GUI_SLOT_FLAG_NO_QUICK, i, NULL);
    if (idx >= 0) {
      GuiSlot *s = &scr->slots[idx];
      s->scrolled = true;
      s->onClick = IS_InterfaceSlotClick;
      s->onWheel = IS_InterfaceSlotWheel;
      s->stack = &s->ghost;
      char idKey[IS_IF_KEY_MAX];
      char amtKey[IS_IF_KEY_MAX];
      IS_InterfaceItemIdKey(i, idKey, sizeof(idKey));
      IS_InterfaceItemAmtKey(i, amtKey, sizeof(amtKey));
      ItemId want = (ItemId)BlockState_GetItem(st, idKey, ITEM_NONE);
      int32_t amt = BlockState_GetInt(st, amtKey, 0);
      if (want != ITEM_NONE)
        s->ghost = (ItemStack){want, amt > 0 ? (U128)amt : 1, {FLUID_NONE, 0}};
    }
  }
  row += (IS_IF_ITEM_SLOTS + cols - 1) / cols;
  for (int i = 0; i < IS_IF_ITEM_SLOTS; i++) {
    int col = i % cols;
    int r = i / cols;
    Rectangle rect = {(float)(gx + col * step), (float)(gy + (row + r) * step),
                      (float)l->slotSize, (float)l->slotSize};
    int idx = Gui_AddMachineSlotBound(scr, rect, m, i);
    if (idx >= 0)
      scr->slots[idx].scrolled = true;
  }
  row += (IS_IF_ITEM_SLOTS + cols - 1) / cols;
  scr->scrollContentH = row * step;
  Gui_EndScrollArea(scr);
}

static void IS_InterfaceTick(World *w, int x, int y, int z, BlockId id,
                             uint64_t tickTime) {
  (void)id;
  (void)tickTime;
  BlockState *st = World_GetBlockState(w, x, y, z);
  bool hasConfig = false;
  if (st != NULL) {
    for (int i = 0; i < IS_IF_ITEM_SLOTS && !hasConfig; i++) {
      char idKey[IS_IF_KEY_MAX]; char amtKey[IS_IF_KEY_MAX];
      IS_InterfaceItemIdKey(i,idKey,sizeof(idKey)); IS_InterfaceItemAmtKey(i,amtKey,sizeof(amtKey));
      if (BlockState_GetItem(st,idKey,ITEM_NONE) != ITEM_NONE || BlockState_GetInt(st,amtKey,0) > 0) hasConfig = true;
    }
    for (int i = 0; i < IS_IF_FLUID_SLOTS && !hasConfig; i++) {
      char idKey[IS_IF_KEY_MAX]; char amtKey[IS_IF_KEY_MAX];
      IS_InterfaceFluidIdKey(i,idKey,sizeof(idKey)); IS_InterfaceFluidAmtKey(i,amtKey,sizeof(amtKey));
      if (BlockState_GetFluid(st,idKey,FLUID_NONE) != FLUID_NONE || BlockState_GetInt(st,amtKey,0) > 0) hasConfig = true;
    }
  }
  bool hasContents = false;
  for (int i = 0; i < IS_IF_ITEM_SLOTS && !hasContents; i++) {
    ItemStack cur = {0};
    if (World_BlockStateGetSlot(w, x, y, z, i, &cur) && cur.count > 0 && cur.id != ITEM_NONE) hasContents = true;
  }
  for (int i = 0; i < IS_IF_FLUID_SLOTS && !hasContents; i++) {
    FluidStack fs = {0}; U128 cap = 0;
    if (World_BlockStateGetFluid(w, x, y, z, i, &fs, &cap) && fs.amount > 0 && fs.id != FLUID_NONE) hasContents = true;
  }
  if (!hasConfig && !hasContents) return;
  ISContext ctx;
  if (!IS_Open(&ctx, w, x, y, z)) {
    IS_Close(&ctx);
    return;
  }
  World_BlockStateEnsureSlots(w, x, y, z, IS_IF_ITEM_SLOTS);
  World_BlockStateEnsureFluids(w, x, y, z, IS_IF_FLUID_SLOTS);
  for (int i = 0; i < IS_IF_ITEM_SLOTS; i++) {
    char idKey[IS_IF_KEY_MAX];
    char amtKey[IS_IF_KEY_MAX];
    IS_InterfaceItemIdKey(i, idKey, sizeof(idKey));
    IS_InterfaceItemAmtKey(i, amtKey, sizeof(amtKey));
    BlockState *st = World_GetBlockState(w, x, y, z);
    ItemId want = (ItemId)BlockState_GetItem(st, idKey, ITEM_NONE);
    int32_t wantAmt32 = BlockState_GetInt(st, amtKey, 0);
    U128 wantAmt = wantAmt32 > 0 ? (U128)wantAmt32 : 0;
    if (want != ITEM_NONE) {
      U128 max = ItemStack_Max(want);
      if (max > 0 && wantAmt > max)
        wantAmt = max;
    }
    ItemStack cur = {0};
    if (!World_BlockStateGetSlot(w, x, y, z, i, &cur))
      continue;
    bool plain = cur.instanceId == 0 && cur.fluid.id == FLUID_NONE;
    bool match = want != ITEM_NONE && cur.id == want && plain;
    if (cur.count > 0 && cur.id != ITEM_NONE &&
        (!match || cur.count > wantAmt)) {
      U128 flush = match ? (cur.count - wantAmt) : cur.count;
      U128 moved = IS_AddItemKey(&ctx, IS_ItemKeyOf(&cur), flush);
      if (moved > 0) {
        cur.count -= moved;
        if (cur.count == 0)
          ItemStack_Clear(&cur);
        World_BlockStateSetSlot(w, x, y, z, i, cur);
      }
    }
    if (want != ITEM_NONE && wantAmt > 0) {
      ItemStack now = {0};
      if (World_BlockStateGetSlot(w, x, y, z, i, &now) &&
          (now.count == 0 || (now.id == want && now.instanceId == 0 &&
                              now.fluid.id == FLUID_NONE)) &&
          now.count < wantAmt) {
        U128 got = IS_RemoveItem(&ctx, want, 0, wantAmt - now.count);
        if (got > 0) {
          now.id = want;
          now.count += got;
          now.durability = 0;
          now.instanceId = 0;
          now.fluid = (FluidStack){0};
          World_BlockStateSetSlot(w, x, y, z, i, now);
        }
      }
    }
  }
  for (int i = 0; i < IS_IF_FLUID_SLOTS; i++) {
    FluidStack fs = {0};
    U128 cap = 0;
    if (!World_BlockStateGetFluid(w, x, y, z, i, &fs, &cap))
      continue;
    if (cap == 0)
      cap = IS_IF_TANK_CAPACITY;
    char idKey[IS_IF_KEY_MAX];
    char amtKey[IS_IF_KEY_MAX];
    IS_InterfaceFluidIdKey(i, idKey, sizeof(idKey));
    IS_InterfaceFluidAmtKey(i, amtKey, sizeof(amtKey));
    BlockState *st = World_GetBlockState(w, x, y, z);
    FluidId want = (FluidId)BlockState_GetFluid(st, idKey, FLUID_NONE);
    int32_t wantAmt32 = BlockState_GetInt(st, amtKey, 0);
    U128 wantAmt = wantAmt32 > 0 ? (U128)wantAmt32 : 0;
    if (wantAmt > cap)
      wantAmt = cap;
    bool match = want != FLUID_NONE && fs.id == want;
    if (fs.amount > 0 && fs.id != FLUID_NONE &&
        (!match || fs.amount > wantAmt)) {
      U128 flush = match ? (fs.amount - wantAmt) : fs.amount;
      U128 moved = IS_AddFluid(&ctx, fs.id, flush);
      if (moved > 0) {
        fs.amount -= moved;
        if (fs.amount == 0)
          fs.id = FLUID_NONE;
        World_BlockStateSetFluid(w, x, y, z, i, fs.id, fs.amount, cap);
      }
    }
    if (want != FLUID_NONE && wantAmt > 0) {
      FluidStack now = {0};
      U128 cap2 = 0;
      if (World_BlockStateGetFluid(w, x, y, z, i, &now, &cap2) &&
          (now.amount == 0 || now.id == want) && now.amount < wantAmt) {
        U128 got = IS_RemoveFluid(&ctx, want, wantAmt - now.amount);
        if (got > 0) {
          now.id = want;
          now.amount += got;
          World_BlockStateSetFluid(w, x, y, z, i, now.id, now.amount,
                                   cap2 > 0 ? cap2 : cap);
        }
      }
    }
  }
  IS_Close(&ctx);
}

static void IS_RegisterInterface(void) {
  static MachineSlot ifSlots[IS_IF_ITEM_SLOTS];
  for (int i = 0; i < IS_IF_ITEM_SLOTS; i++)
    ifSlots[i] = (MachineSlot){.role = MACHINE_SLOT_INPUT};
  static MachineDef def = {0};
  snprintf(def.id, sizeof(def.id), "%s", "integrated_storage_interface");
  snprintf(def.name, sizeof(def.name), "%s", "Integrated Storage Interface");
  def.slots = ifSlots;
  def.slotCount = IS_IF_ITEM_SLOTS;
  for (int i = 0; i < IS_IF_FLUID_SLOTS; i++)
    def.fluidTanks[i] = (MachineFluidTankDef){
        .capacity = IS_IF_TANK_CAPACITY, .input = true, .output = true};
  def.fluidTankCount = IS_IF_FLUID_SLOTS;
  def.voltageTier = (uint8_t)VOLT_HV;
  def.buildGuiSlots = IS_InterfaceBuildGuiSlots;
  def.onDraw = IS_InterfaceDrawFilters;
  def.noRecipeOverlay = true;
  BlockDef b = {0};
  b.name = def.name;
  for (int f = 0; f < 6; f++)
    b.tex[f] = "assets/item/is_interface.png";
  b.hardness = 2.0f;
  b.minTier = (uint8_t)VOLT_HV;
  b.tooltip =
      "Stocks configured items and fluids from the Integrated Storage network";
  b.tick = IS_InterfaceTick;
  b.tickInterval = 1;
  b.tickOnPlace = true;
  b.onRemoved = IS_NetworkBlockChanged;
  b.onInteract = MachineInteractDefault;
  b.connectKindMask = CONNECT_KIND_MASK(CAP_ITEM) |
                      CONNECT_KIND_MASK(CAP_FLUID) |
                      CONNECT_KIND_MASK(CAP_ENERGY);
  b.shape = BLOCK_SHAPE_CUBE;
  b.solid = true;
  b.transparent = true;
  b.drop = def.name;
  b.tags = IS_TAG;
  isInterface = Machine_RegisterBlock(&def, &b, NULL);
  if (isInterface != BLOCK_AIR) {
    Item *it = Item_Get(Item_FromName(def.name));
    if (it != NULL)
      it->scienceTier = (uint8_t)VOLT_HV;
  }
}

static void IS_OutputBusBuildGuiSlots(GuiScreen *scr, GuiLayout *l,
                                      struct GameState *game,
                                      const struct MachineDef *m,
                                      ItemStack *previewSlots, bool bound) {
  (void)game;
  (void)previewSlots;
  (void)bound;
  if (scr == NULL || l == NULL || m == NULL)
    return;
  int cols = 9;
  int step = l->slotSize + l->pad;
  int gx = l->panelX + l->pad;
  int gy = l->contentY;
  int availH = l->mainY - l->contentY - 8;
  if (availH < l->slotSize)
    availH = l->slotSize;
  Rectangle viewport = {(float)gx, (float)gy, (float)(cols * step),
                        (float)availH};
  Gui_BeginScrollArea(scr, viewport);
  int row = 0;
  for (int i = 0; i < IS_OUTPUT_BUS_FLUID_SLOTS; i++) {
    int col = i % cols;
    int r = i / cols;
    Rectangle rect = {(float)(gx + col * step), (float)(gy + (row + r) * step),
                      (float)l->slotSize, (float)l->slotSize};
    int idx = Gui_AddFluidStorage(scr, rect, i, IS_OUTPUT_BUS_TANK_CAPACITY);
    if (idx >= 0)
      scr->slots[idx].scrolled = true;
  }
  row += (IS_OUTPUT_BUS_FLUID_SLOTS + cols - 1) / cols;
  for (int i = 0; i < IS_OUTPUT_BUS_SLOTS; i++) {
    int col = i % cols;
    int r = i / cols;
    Rectangle rect = {(float)(gx + col * step), (float)(gy + (row + r) * step),
                      (float)l->slotSize, (float)l->slotSize};
    int idx = Gui_AddMachineSlotBound(scr, rect, m, i);
    if (idx >= 0)
      scr->slots[idx].scrolled = true;
  }
  row += (IS_OUTPUT_BUS_SLOTS + cols - 1) / cols;
  scr->scrollContentH = row * step;
  Gui_EndScrollArea(scr);
}

static void IS_OutputBusTick(World *w, int x, int y, int z, BlockId id,
                             uint64_t tickTime) {
  (void)id;
  (void)tickTime;
  bool hasItems = false, hasFluids = false;
  for (int i = 0; i < IS_OUTPUT_BUS_SLOTS && !hasItems; i++) {
    ItemStack cur = {0};
    if (World_BlockStateGetSlot(w, x, y, z, i, &cur) && cur.count > 0 && cur.id != ITEM_NONE)
      hasItems = true;
  }
  for (int i = 0; i < IS_OUTPUT_BUS_FLUID_SLOTS && !hasFluids; i++) {
    FluidStack fs = {0}; U128 cap = 0;
    if (World_BlockStateGetFluid(w, x, y, z, i, &fs, &cap) && fs.amount > 0 && fs.id != FLUID_NONE)
      hasFluids = true;
  }
  if (!hasItems && !hasFluids) return;
  ISContext ctx;
  if (!IS_Open(&ctx, w, x, y, z)) {
    IS_Close(&ctx);
    return;
  }
  World_BlockStateEnsureSlots(w, x, y, z, IS_OUTPUT_BUS_SLOTS);
  World_BlockStateEnsureFluids(w, x, y, z, IS_OUTPUT_BUS_FLUID_SLOTS);
  for (int i = 0; i < IS_OUTPUT_BUS_SLOTS; i++) {
    ItemStack cur = {0};
    if (!World_BlockStateGetSlot(w, x, y, z, i, &cur) || cur.count == 0 ||
        cur.id == ITEM_NONE)
      continue;
    U128 moved = IS_AddItemKey(&ctx, IS_ItemKeyOf(&cur), cur.count);
    if (moved > 0) {
      cur.count -= moved;
      if (cur.count == 0)
        ItemStack_Clear(&cur);
      World_BlockStateSetSlot(w, x, y, z, i, cur);
    }
  }
  for (int i = 0; i < IS_OUTPUT_BUS_FLUID_SLOTS; i++) {
    FluidStack fs = {0};
    U128 cap = 0;
    if (!World_BlockStateGetFluid(w, x, y, z, i, &fs, &cap) || fs.amount == 0 ||
        fs.id == FLUID_NONE)
      continue;
    if (cap == 0)
      cap = IS_OUTPUT_BUS_TANK_CAPACITY;
    U128 moved = IS_AddFluid(&ctx, fs.id, fs.amount);
    if (moved > 0) {
      fs.amount -= moved;
      if (fs.amount == 0)
        fs.id = FLUID_NONE;
      World_BlockStateSetFluid(w, x, y, z, i, fs.id, fs.amount, cap);
    }
  }
  IS_Close(&ctx);
}

static void IS_RegisterOutputBus(void) {
  static MachineSlot busSlots[IS_OUTPUT_BUS_SLOTS];
  for (int i = 0; i < IS_OUTPUT_BUS_SLOTS; i++)
    busSlots[i] = (MachineSlot){.role = MACHINE_SLOT_INPUT};
  static MachineDef def = {0};
  snprintf(def.id, sizeof(def.id), "%s", "integrated_storage_output_bus");
  snprintf(def.name, sizeof(def.name), "%s", "Integrated Storage Output Bus");
  def.slots = busSlots;
  def.slotCount = IS_OUTPUT_BUS_SLOTS;
  for (int i = 0; i < IS_OUTPUT_BUS_FLUID_SLOTS; i++)
    def.fluidTanks[i] = (MachineFluidTankDef){
        .capacity = IS_OUTPUT_BUS_TANK_CAPACITY, .input = true};
  def.fluidTankCount = IS_OUTPUT_BUS_FLUID_SLOTS;
  def.voltageTier = (uint8_t)VOLT_HV;
  def.buildGuiSlots = IS_OutputBusBuildGuiSlots;
  def.noRecipeOverlay = true;
  BlockDef b = {0};
  b.name = def.name;
  b.tex[0] = "assets/block/casings/hv_machine_casing_top.png";
  b.tex[1] = "assets/block/casings/hv_machine_casing_bottom.png";
  b.tex[2] = "assets/block/casings/hv_machine_casing_side.png";
  b.tex[3] = "assets/block/casings/hv_machine_casing_side.png";
  b.tex[4] = "assets/block/casings/hv_machine_casing_side.png";
  b.tex[5] = "assets/block/casings/hv_machine_casing_side.png";
  b.overlayTex = "assets/item/is_output_bus.png";
  b.hardness = 2.0f;
  b.minTier = (uint8_t)VOLT_HV;
  b.tooltip =
      "Outputs items and fluids directly into the Integrated Storage network";
  b.tick = IS_OutputBusTick;
  b.tickInterval = 1;
  b.tickOnPlace = true;
  b.onRemoved = IS_NetworkBlockChanged;
  b.onInteract = MachineInteractDefault;
  b.connectKindMask = CONNECT_KIND_MASK(CAP_ITEM) |
                      CONNECT_KIND_MASK(CAP_FLUID) |
                      CONNECT_KIND_MASK(CAP_ENERGY);
  b.busKind = BUS_ITEM_OUTPUT;
  b.busKindMask = (1u << BUS_ITEM_OUTPUT) | (1u << BUS_FLUID_OUTPUT);
  b.shape = BLOCK_SHAPE_CUBE;
  b.solid = true;
  b.transparent = true;
  b.drop = def.name;
  b.tags = IS_TAG;
  isOutputBus = Machine_RegisterBlock(&def, &b, NULL);
  if (isOutputBus != BLOCK_AIR) {
    Item *it = Item_Get(Item_FromName(def.name));
    if (it != NULL)
      it->scienceTier = (uint8_t)VOLT_HV;
  }
}

static void IS_RegisterProvider(void) {
  static MachineSlot provSlots[IS_PROVIDER_SLOTS];
  for (int i = 0; i < IS_PROVIDER_SLOTS; i++) {
    provSlots[i] = (MachineSlot){
        .role = MACHINE_SLOT_INPUT,
        .acceptTag = "integrated_storage_pattern",
    };
  }
  static MachineDef def = {0};
  def.id[0] = '\0';
  snprintf(def.id, sizeof(def.id), "%s", "integrated_storage_pattern_provider");
  snprintf(def.name, sizeof(def.name), "%s",
           "Integrated Storage Pattern Provider");
  def.slots = provSlots;
  def.slotCount = IS_PROVIDER_SLOTS;
  def.voltageTier = (uint8_t)VOLT_HV;
  def.buildGuiSlots = IS_ProviderBuildGuiSlots;
  def.noRecipeOverlay = true;
  BlockDef b = {0};
  b.name = def.name;
  for (int f = 0; f < 6; f++)
    b.tex[f] = "assets/item/is_provider.png";
  b.hardness = 2.0f;
  b.minTier = (uint8_t)VOLT_HV;
  b.tooltip = "Holds patterns for autocrafting; pushes to and pulls from the "
              "adjacent machine";
  b.tick = IS_ProviderTick;
  b.tickInterval = 4;
  b.tickOnPlace = true;
  b.onRemoved = IS_NetworkBlockChanged;
  b.onInteract = MachineInteractDefault;
  b.connectKindMask = CONNECT_KIND_MASK(CAP_ITEM) |
                      CONNECT_KIND_MASK(CAP_FLUID) |
                      CONNECT_KIND_MASK(CAP_ENERGY);
  b.shape = BLOCK_SHAPE_CUBE;
  b.solid = true;
  b.transparent = true;
  b.drop = def.name;
  b.tags = IS_TAG;
  isProvider = Machine_RegisterBlock(&def, &b, NULL);
  if (isProvider != BLOCK_AIR) {
    Item *it = Item_Get(Item_FromName(def.name));
    if (it != NULL)
      it->scienceTier = (uint8_t)VOLT_HV;
  }
}

static void IS_Init(void) {
  IS_RegisterBlock("Integrated Storage Cable", "assets/item/is_cable.png",
                   &isCable, NULL, NULL, false, true,
                   "Carries the Integrated Storage network");
  IS_RegisterBlock("Integrated Storage Controller",
                   "assets/item/is_controller.png", &isController,
                   IS_ControllerTick, NULL, true, false,
                   "HV power input for an Integrated Storage network");
  IS_RegisterBlock("Integrated Storage Terminal", "assets/item/is_terminal.png",
                   &isTerminal, NULL, IS_TerminalInteract, false, false,
                   "Access items and fluids in the network");
  ItemInstance_RegisterKind(&isPatternKind);
  ItemInstance_RegisterKind(&isWirelessKind);
  {
    ItemDef pdef = {0};
    pdef.name = "Encoded Pattern";
    pdef.displayName = "Encoded Pattern";
    pdef.icon = "assets/item/is_pattern.png";
    pdef.maxStack = 1;
    pdef.type = ITEM_TYPE_MATERIAL;
    pdef.instanceKind = "is_pattern";
    pdef.tags = "integrated_storage_pattern";
    pdef.tooltip = "Pattern for Integrated Storage autocrafting";
    Item_Register(pdef);
    Item *pit = Item_Get(Item_FromName("Encoded Pattern"));
    if (pit != NULL)
      pit->scienceTier = (uint8_t)VOLT_HV;
  }
  {
    ItemDef wdef = {0};
    wdef.name = "Wireless Integrated Storage Terminal";
    wdef.displayName = "Wireless Integrated Storage Terminal";
    wdef.icon = "assets/item/is_wireless_terminal.png";
    wdef.maxStack = 1;
    wdef.type = ITEM_TYPE_MATERIAL;
    wdef.tags = IS_TAG;
    wdef.instanceKind = IS_WIRELESS_INSTANCE_KIND;
    wdef.tooltip = "Right-click a terminal or controller to bind. Right-click "
                   "to access storage remotely";
    Item_Register(wdef);
    Item *wit = Item_Get(Item_FromName("Wireless Integrated Storage Terminal"));
    if (wit != NULL)
      wit->scienceTier = (uint8_t)VOLT_HV;
    Item_RegisterUseRuleNamed(wdef.name, IS_WirelessTerminalUse);
    {
      InputAction action = Input_RegisterAction(
          "world.wireless_terminal", "Wireless Terminal", "World",
          INPUT_CTX_WORLD, Input_KeyFromName("X"), 0);
      if (action != INPUT_ACTION_INVALID)
        Input_RegisterKeybind(action, KEYBIND_CTX_WORLD,
                              IS_WirelessTerminalKeybind, NULL);
    }
  }
  IS_RegisterProvider();
  IS_RegisterInterface();
  IS_RegisterOutputBus();
  World_RegisterSaveSection("integrated_storage", IS_WriteSave, IS_ReadSave,
                            NULL);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, IS_Init);
