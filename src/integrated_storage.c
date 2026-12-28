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

bool CanAddToInventory(const ItemStack *inv, int n, ItemStack item);

#define IS_TAG "integrated_storage"
#define IS_BUS_MODE_KEY "is_bus_mode"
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

typedef struct {
  World *world;
  ISNode *nodes;
  ISNetSlot *net;
  bool online;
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
} ISTerminalCtx;

static BlockId isCable;
static BlockId isController;
static BlockId isTerminal;
static BlockId isItemBus;
static BlockId isFluidBus;
static ISNetSlot *isNetworks;
static ISTerminalEntry *isTerminalView;
static int isTerminalSort;
static Rectangle isSortBtn;

static void IS_BuildTerminalSlots(GuiScreen *s);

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

static ISItemKey IS_ItemKeyOf(const ItemStack *s) {
  if (!s) return IS_ItemKeySimple(ITEM_NONE, 0);
  return IS_ItemKey(s->id, s->instanceId, s->fluid.id, s->fluid.amount);
}

static U128 IS_ItemKeyFluidAmount(ISItemKey k) {
  return ((U128)k.fluidHi << 64) | (U128)k.fluidLo;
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

static ISNode *IS_CollectNodes(World *w, int sx, int sy, int sz) {
  ISNode *q = NULL;
  ISVisited *seen = NULL;
  hmput(seen, IS_MakeKey(sx, sy, sz), 1);
  ISNode start = {sx, sy, sz};
  arrput(q, start);
  for (int head = 0; head < arrlen(q); head++) {
    ISNode n = q[head];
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
      if (hmgeti(seen, k) >= 0)
        continue;
      hmput(seen, k, 1);
      ISNode next = {nx, ny, nz};
      arrput(q, next);
    }
  }
  hmfree(seen);
  return q;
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

bool IS_Open(ISContext *ctx, World *w, int x, int y, int z) {
  memset(ctx, 0, sizeof(*ctx));
  if (w == NULL)
    return false;
  ctx->world = w;
  ctx->nodes = IS_CollectNodes(w, x, y, z);
  if (arrlen(ctx->nodes) == 0)
    return false;
  ISNode anchor = ctx->nodes[0];
  bool hasController = false;
  for (int i = 0; i < arrlen(ctx->nodes); i++) {
    ISNode n = ctx->nodes[i];
    if (n.x < anchor.x ||
        (n.x == anchor.x &&
         (n.y < anchor.y || (n.y == anchor.y && n.z < anchor.z))))
      anchor = n;
    if (IS_IsRole((BlockId)World_GetBlock(w, n.x, n.y, n.z), isController))
      hasController = true;
  }
  if (!hasController)
    return false;
  ctx->net = IS_GetOrCreateNet(anchor.x, anchor.y, anchor.z);
  ctx->online = ctx->net != NULL;
  return ctx->online;
}

void IS_Close(ISContext *ctx) {
  arrfree(ctx->nodes);
  ctx->nodes = NULL;
}

U128 IS_StoreFluid(ISContext *ctx, FluidId id) {
  if (ctx == NULL || ctx->net == NULL || id == FLUID_NONE)
    return 0;
  ptrdiff_t idx = hmgeti(ctx->net->fluids, id);
  return idx >= 0 ? ctx->net->fluids[idx].value : 0;
}


static U128 IS_AddItemKey(ISContext *ctx, ISItemKey key, U128 amount) {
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

void IS_StoreInsertItem(ISContext *ctx, ItemStack *stack) {
  if (ctx == NULL || stack == NULL || stack->count == 0 ||
      stack->id == ITEM_NONE)
    return;
  U128 added = IS_AddItemKey(ctx, IS_ItemKeyOf(stack), stack->count);
  stack->count -= added;
  if (stack->count == 0)
    ItemStack_Clear(stack);
}

static bool IS_BusMode(World *w, int x, int y, int z) {
  BlockState *st = World_GetBlockState(w, x, y, z);
  return st != NULL && BlockState_GetInt(st, IS_BUS_MODE_KEY, 0) != 0;
}

static void IS_SetBusMode(World *w, int x, int y, int z, bool exportMode) {
  BlockState *st = World_EnsureBlockState(w, x, y, z);
  if (st != NULL) {
    BlockState_SetInt(st, IS_BUS_MODE_KEY, exportMode ? 1 : 0);
    w->stateChanges++;
  }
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

static void IS_ItemBusTick(World *w, int x, int y, int z, BlockId id,
                           uint64_t tickTime) {
  (void)id;
  (void)tickTime;
  ISContext ctx;
  if (!IS_Open(&ctx, w, x, y, z)) {
    IS_Close(&ctx);
    return;
  }
  bool exportMode = IS_BusMode(w, x, y, z);
  for (int f = 0; f < BLOCK_DIR_COUNT; f++) {
    if (!IS_ExternalFace(w, x, y, z, f))
      continue;
    int dx, dy, dz;
    BlockDir_Delta((BlockDir)f, &dx, &dy, &dz);
    int nx = x + dx, ny = y + dy, nz = z + dz;
    if (ny < WORLD_HEIGHT_BASE || ny >= WORLD_HEIGHT_BASE + WORLD_HEIGHT)
      continue;
    BlockDir nside = BlockDir_Opposite((BlockDir)f);
    if (IS_IsNetworkBlock(Block_GetType((BlockId)World_GetBlock(w, nx, ny, nz))))
      continue;
    ItemCapability nb = {0};
    if (!World_GetItemCapabilityOnSide(w, nx, ny, nz, nside, &nb))
      continue;
    int slots = ItemCap_SlotCount(&nb);
    if (exportMode) {
      for (int i = 0; i < arrlen(ctx.net->items); i++) {
        ISItemEntry e = ctx.net->items[i];
        ItemId iid = e.key.id;
        uint32_t iinst = e.key.instanceId;
        if (iinst != 0 || e.key.fluidId != FLUID_NONE || e.key.fluidLo != 0 || e.key.fluidHi != 0)
          continue;
        if (!World_FilterAllows(w, x, y, z, false, (uint32_t)iid))
          continue;
        U128 moved =
            IS_InsertIntoCap(w, &nb, iid, e.value < 64 ? e.value : 64);
        if (moved > 0)
          IS_RemoveItemKey(&ctx, e.key, moved);
      }
    } else {
      for (int s = 0; s < slots; s++) {
        if (!ItemSlotExtractable(w, nb.x, nb.y, nb.z, s))
          continue;
        ItemStack cur = {0};
        if (!ItemCap_Get(&nb, s, &cur) || cur.count == 0 ||
            cur.id == ITEM_NONE || cur.instanceId != 0 ||
            cur.fluid.id != FLUID_NONE)
          continue;
        if (!World_FilterAllows(w, x, y, z, false, (uint32_t)cur.id))
          continue;
        ItemStack got = cur;
        got.count = cur.count < 64 ? cur.count : 64;
        cur.count -= got.count;
        if (cur.count == 0)
          ItemStack_Clear(&cur);
        if (!ItemCap_Set(&nb, s, cur))
          continue;
        IS_AddItemKey(&ctx, IS_ItemKeyOf(&got), got.count);
      }
    }
  }
  IS_Close(&ctx);
}

static void IS_FluidBusTick(World *w, int x, int y, int z, BlockId id,
                            uint64_t tickTime) {
  (void)id;
  (void)tickTime;
  ISContext ctx;
  if (!IS_Open(&ctx, w, x, y, z)) {
    IS_Close(&ctx);
    return;
  }
  bool exportMode = IS_BusMode(w, x, y, z);
  for (int f = 0; f < BLOCK_DIR_COUNT; f++) {
    if (!IS_ExternalFace(w, x, y, z, f))
      continue;
    int dx, dy, dz;
    BlockDir_Delta((BlockDir)f, &dx, &dy, &dz);
    int nx = x + dx, ny = y + dy, nz = z + dz;
    if (ny < WORLD_HEIGHT_BASE || ny >= WORLD_HEIGHT_BASE + WORLD_HEIGHT)
      continue;
    BlockDir nside = BlockDir_Opposite((BlockDir)f);
    if (IS_IsNetworkBlock(Block_GetType((BlockId)World_GetBlock(w, nx, ny, nz))))
      continue;
    FluidCapability nb = {0};
    if (!World_GetFluidCapabilityOnSide(w, nx, ny, nz, nside, &nb))
      continue;
    int tanks = FluidCap_TankCount(&nb);
    if (exportMode) {
      for (int i = 0; i < arrlen(ctx.net->fluids); i++) {
        ISFluidEntry e = ctx.net->fluids[i];
        if (!World_FilterAllows(w, x, y, z, true, (uint32_t)e.key))
          continue;
        for (int t = 0; t < tanks; t++) {
          if (!FluidCap_TankAllowsSide(&nb, t, nside))
            continue;
          U128 moved = FluidCap_Add(
              &nb, t, e.key, e.value < 1000 ? e.value : 1000);
          if (moved > 0)
            IS_RemoveFluid(&ctx, e.key, moved);
        }
      }
    } else {
      for (int t = 0; t < tanks; t++) {
        if (!FluidCap_TankAllowsSide(&nb, t, nside))
          continue;
        FluidStack fs = {0};
        U128 cap = 0;
        if (!FluidCap_Get(&nb, t, &fs, &cap) || fs.id == FLUID_NONE ||
            fs.amount == 0)
          continue;
        if (!World_FilterAllows(w, x, y, z, true, (uint32_t)fs.id))
          continue;
        U128 take = fs.amount < 1000 ? fs.amount : 1000;
        U128 moved = FluidCap_Remove(&nb, t, fs.id, take);
        if (moved > 0)
          IS_AddFluid(&ctx, fs.id, moved);
      }
    }
  }
  IS_Close(&ctx);
}

static void IS_ControllerTick(World *w, int x, int y, int z, BlockId id,
                              uint64_t tickTime) {
  (void)id;
  (void)tickTime;
  EnergyCapability cap = {w, x, y, z, 0};
  if (!World_GetEnergyCapability(w, x, y, z, &cap))
    return;
  U128 amount = 0, capacity = 0;
  if (!EnergyCap_Get(&cap, 0, &amount, &capacity) || amount == 0)
    return;
  ISContext ctx;
  if (IS_Open(&ctx, w, x, y, z)) {
    EnergyCap_Remove(&cap, 0, IS_CTRL_UPKEEP);
    IS_Close(&ctx);
  }
}

static void IS_BusModeClick(GuiSlot *slot, ItemStack *cursor, int button,
                            GuiScreen *screen, void *user) {
  (void)cursor;
  (void)button;
  (void)screen;
  (void)user;
  if (slot == NULL || slot->world == NULL)
    return;
  IS_SetBusMode(slot->world, slot->wx, slot->wy, slot->wz,
                !IS_BusMode(slot->world, slot->wx, slot->wy, slot->wz));
}

static bool IS_BusInteract(World *world, int x, int y, int z,
                           struct GameState *game, bool fluid) {
  if (game == NULL)
    return false;
  GuiScreen *scr =
      Gui_Open(game, fluid ? "Integrated Fluid Bus" : "Integrated Item Bus");
  if (scr == NULL)
    return false;
  GuiLayout l = Gui_MakeLayout(game->w, game->h);
  GuiScreen_BindWorld(scr, world, x, y, z);
  int step = l.slotSize + l.pad;
  int gx = l.panelX + (l.panelW - 3 * step + l.pad) / 2;
  int gy = l.contentY + 8;
  Gui_AddFilterGrid(scr, gx, gy, 3, 3, l.slotSize, l.pad, fluid);
  Rectangle modeRect = {(float)gx, (float)(gy + 3 * step + 8),
                        (float)(3 * step - l.pad), (float)l.slotSize};
  int idx = Gui_AddSlot(scr, modeRect, NULL,
                        GUI_SLOT_FLAG_GHOST | GUI_SLOT_FLAG_NO_QUICK, 0);
  if (idx >= 0) {
    GuiSlot *ms = &scr->slots[idx];
    ms->onClick = IS_BusModeClick;
    bool exp = IS_BusMode(world, x, y, z);
    ms->ghost = (ItemStack){(ItemId)0, 0, {0, 0}};
    ms->cornerText = exp ? "Export" : "Import";
  }
  Gui_AppendInventory(scr, game->mainInv, INV_SLOTS, l.mainX, l.mainY,
                      l.slotSize, l.pad);
  game->guiBlockX = x;
  game->guiBlockY = y;
  game->guiBlockZ = z;
  return true;
}

static bool IS_ItemBusInteract(World *world, int x, int y, int z,
                               struct GameState *game) {
  return IS_BusInteract(world, x, y, z, game, false);
}

static bool IS_FluidBusInteract(World *world, int x, int y, int z,
                                struct GameState *game) {
  return IS_BusInteract(world, x, y, z, game, true);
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
    ItemStack st = {e.key.id, e.value, {e.key.fluidId, IS_ItemKeyFluidAmount(e.key)}};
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
  qsort(isTerminalView, (size_t)arrlen(isTerminalView),
        sizeof(ISTerminalEntry),
        isTerminalSort == 0 ? IS_CompareNames : IS_CompareQuantity);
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
  return strcasestr(name, needle) != NULL;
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
                  (cursor->id == res.id && cursor->count + res.count <=
                                               (U128)ItemStack_Max(res.id));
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
  /* Always store the stack as an item (including filled fluid cells). */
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
  if (game == NULL || !game->guiOpen || game->gui.screenKind != IS_TERMINAL_SCREEN_KIND)
    return false;
  Vector2 p = {x, y};
  return CheckCollisionPointRec(p, termCtx.gridViewport);
}

bool IS_TerminalExtractToInv(GameState *game, GuiSlot *slot) {
  if (game == NULL || slot == NULL) return false;
  if ((slot->flags & GUI_SLOT_FLAG_FLUID_LIST) != 0) return false;
  int vidx = slot->index;
  if (vidx < 0 || vidx >= arrlen(isTerminalView)) return false;
  ISTerminalEntry *e = &isTerminalView[vidx];
  if (e->fluid) return false;
  ISContext ctx;
  if (!IS_Open(&ctx, &game->world, game->guiBlockX, game->guiBlockY, game->guiBlockZ))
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
  if (changed) IS_RefreshTerminalGui(game);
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
          if (full > 0) IS_InvAdd(game, &empties);
          if (empties.count > 0)
            World_SpawnDrop(&game->world, game->player.camera.position, cur->id, U128_ToInt(empties.count));
          cur->count = remain;
        }
      } else {
        U128 drainedFull = full;
        U128 remainFull = cur->count - drainedFull - 1;
        if (drainedFull > 0) {
          ItemStack empties = {cur->id, drainedFull, {FLUID_NONE, 0}};
          IS_InvAdd(game, &empties);
          if (empties.count > 0)
            World_SpawnDrop(&game->world, game->player.camera.position, cur->id, U128_ToInt(empties.count));
        }
        if (remainFull > 0) {
          ItemStack stillFull = {cur->id, remainFull, {beforeFid, perCell}};
          IS_InvAdd(game, &stillFull);
          if (stillFull.count > 0)
            World_SpawnDrop(&game->world, game->player.camera.position, cur->id, U128_ToInt(stillFull.count));
        }
        cur->count = 1;
        cur->fluid.amount = perCell - partial;
        if (cur->fluid.amount == 0) cur->fluid.id = FLUID_NONE;
      }
    }
  } else {
    IS_InsertFromCursor(&ctx, cur);
  }
  bool changed = cur->count != beforeCount || cur->fluid.amount != beforeFluid || cur->fluid.id != beforeFid;
  IS_Close(&ctx);
  if (changed)
    IS_RefreshTerminalGui(game);
  return changed;
}

bool IS_InsertHeld(GameState *game) {
  bool right = IsMouseButtonPressed(MOUSE_BUTTON_RIGHT) || IsMouseButtonDown(MOUSE_BUTTON_RIGHT);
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
    if (!World_GetItemCapability(slot->world, slot->wx, slot->wy, slot->wz, &ic))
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
  if (changed && slot->stack == NULL && slot->worldBound && slot->world != NULL) {
    ItemCapability ic = {0};
    if (World_GetItemCapability(slot->world, slot->wx, slot->wy, slot->wz, &ic))
      ItemCap_Set(&ic, slot->wslot, tmp);
  }
  if (changed)
    IS_RefreshTerminalGui(game);
  return changed;
}

void IS_InvAdd(GameState *game, ItemStack *stack) {
  if (game == NULL || stack == NULL || stack->count == 0) return;
  /* Inv_Add takes by value; use InvTransferInto pattern manually */
  ItemStack *inv = game->mainInv;
  int n = INV_SLOTS;
  uint64_t maxs = (uint64_t)ItemStack_Max(stack->id);
  for (int i = 0; i < n && stack->count > 0; i++) {
    ItemStack *dst = &inv[i];
    if (dst->count == 0 || dst->id != stack->id || dst->fluid.id != stack->fluid.id ||
        dst->fluid.amount != stack->fluid.amount || dst->instanceId != stack->instanceId ||
        dst->count >= maxs)
      continue;
    U128 take = (U128)maxs - dst->count < stack->count ? (U128)maxs - dst->count : stack->count;
    dst->count += take;
    stack->count -= take;
  }
  for (int i = 0; i < n && stack->count > 0; i++) {
    ItemStack *dst = &inv[i];
    if (dst->count != 0) continue;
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
    if (sl->count > 1) sl->count--;
    else ItemStack_Clear(sl);
    return true;
  }
  return false;
}

static bool IS_TakeEmptyCellFromStore(ISContext *ctx, ItemStack *out) {
  if (ctx == NULL || ctx->net == NULL) return false;
  for (int i = 0; i < hmlen(ctx->net->items); i++) {
    ISItemEntry e = ctx->net->items[i];
    if (e.key.instanceId != 0 || e.key.fluidId != FLUID_NONE ||
        e.key.fluidLo != 0 || e.key.fluidHi != 0)
      continue;
    Item *it = Item_Get(e.key.id);
    if (it == NULL || it->fluidCapacity == 0 || e.value == 0)
      continue;
    if (IS_RemoveItemKey(ctx, e.key, 1) == 0) continue;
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
      cur->fluid.amount == stack.fluid.amount && cur->instanceId == stack.instanceId) {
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

  /* LMB on fluid in IS with no held cell: pull empty cell (inv/IS), fill from IS fluid */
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

  /* Shift+LMB: put cell itself into IS */
  if (shift && left) {
    IS_StoreInsertItem(ctx, held);
    return;
  }

  /* Shift+RMB: deposit fluid from cell into IS, keep cell */
  if (shift && right) {
    if (held->fluid.id != FLUID_NONE && held->fluid.amount > 0) {
      U128 moved = IS_AddFluid(ctx, held->fluid.id, held->fluid.amount);
      held->fluid.amount -= moved;
      if (held->fluid.amount == 0)
        held->fluid.id = FLUID_NONE;
    }
    return;
  }

  /* RMB: deposit fluid from held cell into IS, keep cell */
  if (right && held->fluid.id != FLUID_NONE && held->fluid.amount > 0) {
    U128 moved = IS_AddFluid(ctx, held->fluid.id, held->fluid.amount);
    held->fluid.amount -= moved;
    if (held->fluid.amount == 0)
      held->fluid.id = FLUID_NONE;
    return;
  }

  /* RMB on empty cell over matching fluid row: fill cell from IS */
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

  /* LMB with held cell: put fluid cell itself into IS */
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
      if (button == MOUSE_BUTTON_RIGHT && cursor->fluid.id != FLUID_NONE && cursor->fluid.amount > 0) {
        /* RMB: deposit fluid from cell(s) into IS, keep cell(s) */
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
              /* keep some filled, return drained empties */
              ItemStack empties = {cursor->id, full, {FLUID_NONE, 0}};
              if (full > 0) IS_InvAdd(t->game, &empties);
              if (empties.count > 0) World_SpawnDrop(&t->game->world, t->game->player.camera.position, cursor->id, U128_ToInt(empties.count));
              cursor->count = remain;
              /* fluid stays same per cell */
            }
          } else {
            /* partial: simplify to one partial cell + return others appropriately */
            U128 drainedFull = full;
            U128 remainFull = cursor->count - drainedFull - 1;
            if (drainedFull > 0) {
              ItemStack empties = {cursor->id, drainedFull, {FLUID_NONE, 0}};
              IS_InvAdd(t->game, &empties);
              if (empties.count > 0) World_SpawnDrop(&t->game->world, t->game->player.camera.position, cursor->id, U128_ToInt(empties.count));
            }
            if (remainFull > 0) {
              ItemStack stillFull = {cursor->id, remainFull, {cursor->fluid.id, perCell}};
              IS_InvAdd(t->game, &stillFull);
              if (stillFull.count > 0) World_SpawnDrop(&t->game->world, t->game->player.camera.position, cursor->id, U128_ToInt(stillFull.count));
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
          if (remain == 0) cursor->fluid = (FluidStack){FLUID_NONE, 0};
          else {
            ItemStack empties = {cursor->id, full, {FLUID_NONE, 0}};
            if (full > 0) IS_InvAdd(t->game, &empties);
            if (empties.count > 0) World_SpawnDrop(&t->game->world, t->game->player.camera.position, cursor->id, U128_ToInt(empties.count));
            cursor->count = remain;
          }
        } else {
          U128 drainedFull = full;
          U128 remainFull = cursor->count - drainedFull - 1;
          if (drainedFull > 0) {
            ItemStack empties = {cursor->id, drainedFull, {FLUID_NONE, 0}};
            IS_InvAdd(t->game, &empties);
            if (empties.count > 0) World_SpawnDrop(&t->game->world, t->game->player.camera.position, cursor->id, U128_ToInt(empties.count));
          }
          if (remainFull > 0) {
            ItemStack stillFull = {cursor->id, remainFull, {cursor->fluid.id, perCell}};
            IS_InvAdd(t->game, &stillFull);
            if (stillFull.count > 0) World_SpawnDrop(&t->game->world, t->game->player.camera.position, cursor->id, U128_ToInt(stillFull.count));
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
    if (screen->scrollY > screen->scrollMax) screen->scrollY = screen->scrollMax;
  }
}

static void IS_BuildTerminalSlots(GuiScreen *s) {
  ISTerminalCtx *t = &termCtx;
  s->slotCount = 0;
  s->hasScrollArea = false;
  arrsetlen(t->viewStacks, 0);
  for (int i = 0; i < arrlen(isTerminalView); i++) {
    ISTerminalEntry *e = &isTerminalView[i];
    if (!IS_MatchSearch(e, s->search))
      continue;
    ItemStack display = e->stack.id != ITEM_NONE ? e->stack
                       : (ItemStack){e->id, e->amount, {FLUID_NONE, 0}};
    if (display.id == ITEM_NONE && e->fluid)
      display = (ItemStack){ITEM_NONE, e->amount, {FLUID_NONE, 0}};
    arrput(t->viewStacks, display);
  }
  Gui_BeginScrollArea(s, t->gridViewport);
  int visible = 0;
  for (int i = 0; i < arrlen(isTerminalView); i++) {
    ISTerminalEntry *e = &isTerminalView[i];
    if (!IS_MatchSearch(e, s->search))
      continue;
    int col = visible % IS_COLS, row = visible / IS_COLS;
    Rectangle rect = {(float)(t->cx + IS_PAD + col * (IS_SLOT + IS_PAD)),
                      (float)(t->gridViewport.y + IS_PAD +
                              row * (IS_SLOT + IS_PAD)),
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
    }
    visible++;
  }
  Gui_EndScrollArea(s);
  s->scrollY = t->savedScroll;
  if (s->scrollY > s->scrollMax)
    s->scrollY = s->scrollMax;

  int step = IS_SLOT + IS_PAD;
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
  int outIdx =
      Gui_AddSlot(s, outRect, NULL,
                  GUI_SLOT_FLAG_GHOST | GUI_SLOT_FLAG_OUTPUT |
                      GUI_SLOT_FLAG_NO_QUICK,
                  200);
  if (outIdx >= 0) {
    s->slots[outIdx].onClick = IS_CraftResultClick;
    s->slots[outIdx].user = t;
  }
  Gui_AppendInventory(s, t->game->mainInv, INV_SLOTS, t->cx, t->invY,
                      IS_SLOT, IS_PAD);
}

static void IS_TerminalOnDraw(GuiScreen *s, void *user) {
  (void)user;
  ISTerminalCtx *t = &termCtx;
  Vector2 m = GetMousePosition();
  if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) &&
      CheckCollisionPointRec(m, isSortBtn)) {
    isTerminalSort = 1 - isTerminalSort;
    ISContext ctx;
    if (IS_Open(&ctx, t->world, t->x, t->y, t->z)) {
      IS_RebuildTerminalView(&ctx);
      IS_Close(&ctx);
    }
  }
  if (strcmp(s->search, t->lastSearch) != 0 ||
      isTerminalSort != t->savedSort) {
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
  GuiScreen *s = Gui_Open(game, "Integrated Storage");
  if (s == NULL) {
    IS_Close(&ctx);
    return false;
  }
  memset(&termCtx, 0, sizeof(termCtx));
  termCtx.game = game;
  termCtx.world = world;
  termCtx.x = x;
  termCtx.y = y;
  termCtx.z = z;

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
  isSortBtn = (Rectangle){s->panelX - 126.0f, s->searchRect.y + 4.0f, 120.0f, 28.0f};

  termCtx.invY = (int)s->panelY + (int)s->panelH - IS_PAD - 6 * step - 14;
  termCtx.craftY = termCtx.invY - 3 * step - 8;
  float gridTop = isSortBtn.y + isSortBtn.height + 8.0f;
  termCtx.gridViewport =
      (Rectangle){(float)termCtx.cx, gridTop, (float)gridW,
                  (float)(termCtx.craftY - gridTop - 8.0f)};
  if (termCtx.gridViewport.height < (float)(step * 3))
    termCtx.gridViewport.height = (float)(step * 3);

  IS_RebuildTerminalView(&ctx);
  IS_Close(&ctx);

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
  game->guiBlockX = x;
  game->guiBlockY = y;
  game->guiBlockZ = z;
  Game_EnterGuiMode(game);
  return true;
}

static void IS_RegisterBlock(const char *name, const char *tex, BlockId *out,
                             BlockTickFn tick, BlockInteractFn interact,
                             bool controller, bool cableShape, const char *tooltip) {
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
  b.connectKindMask = CONNECT_KIND_MASK(CAP_ITEM) | CONNECT_KIND_MASK(CAP_FLUID) |
                      CONNECT_KIND_MASK(CAP_ENERGY);
  if (cableShape) {
    b.connectThickness = 6.0f / 16.0f;
    b.boxSize = b.connectThickness;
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
    b.slotTex = tex;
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
  SaveBuf_U32(&b, 3);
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

static bool IS_ReadSavePayload(const unsigned char *data, uint32_t len,
                               uint32_t version, uint32_t netCount,
                               bool exactLen, ISNetSlot **outNets,
                               uint32_t *outSort) {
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
      if (id != ITEM_NONE && count > 0)
        hmput(slot.items, IS_ItemKey((ItemId)id, inst, (FluidId)fluidId, fluidAmt), count);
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
  if (!c.ok || (exactLen && c.p != c.end)) {
    IS_FreeNetSlots(nets);
    return false;
  }
  *outNets = nets;
  *outSort = sort;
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
  if (!SaveCursor_U32(&c, &netCount))
    return false;
  if (netCount == IS_SAVE_MAGIC) {
    if (!SaveCursor_U32(&c, &version) || !SaveCursor_U32(&c, &netCount))
      return false;
    if (!IS_ReadSavePayload(c.p, (uint32_t)(c.end - c.p), version, netCount,
                            true, &nets, &sort))
      return false;
  } else {
    if (!IS_ReadSavePayload(c.p, (uint32_t)(c.end - c.p), 1, netCount, true,
                            &nets, &sort) &&
        !IS_ReadSavePayload(c.p, (uint32_t)(c.end - c.p), 2, netCount, true,
                            &nets, &sort) &&
        !IS_ReadSavePayload(c.p, (uint32_t)(c.end - c.p), 3, netCount, true,
                            &nets, &sort)) {
      return false;
    }
  }
  hmfree(isNetworks);
  isNetworks = nets;
  isTerminalSort = sort ? 1 : 0;
  return true;
}

static void IS_Init(void) {
  IS_RegisterBlock("Integrated Storage Cable",
                   "assets/item/is_cable.png", &isCable, NULL, NULL, false,
                   true, "Carries the Integrated Storage network");
  IS_RegisterBlock("Integrated Storage Controller",
                   "assets/item/is_controller.png", &isController,
                   IS_ControllerTick, NULL, true, false,
                   "HV power input for an Integrated Storage network");
  IS_RegisterBlock("Integrated Storage Terminal",
                   "assets/item/is_terminal.png", &isTerminal, NULL,
                   IS_TerminalInteract, false, false,
                   "Access items and fluids in the network");
  IS_RegisterBlock("Integrated Storage Item Bus",
                   "assets/item/is_item_bus.png", &isItemBus,
                   IS_ItemBusTick, IS_ItemBusInteract, false, false,
                   "Transfers items between the network and adjacent blocks");
  IS_RegisterBlock("Integrated Storage Fluid Bus",
                   "assets/item/is_fluid_bus.png", &isFluidBus,
                   IS_FluidBusTick, IS_FluidBusInteract, false, false,
                   "Transfers fluids between the network and adjacent blocks");
  World_RegisterSaveSection("integrated_storage", IS_WriteSave, IS_ReadSave,
                            NULL);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, IS_Init);
