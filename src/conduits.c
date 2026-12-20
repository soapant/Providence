#include "block.h"
#include "game.h"
#include "gui.h"

#include "module_init.h"
#include "capability.h"
#include "items.h"
#include "machines.h"
#include "world.h"
#include <stdint.h>

#define FLUID_CONDUIT_CAPACITY 16000u
#define FLUID_CONDUIT_RATE 4000u
#define ITEM_CONDUIT_RATE 256u
#define CONDUIT_TICK_INTERVAL 4
#define CONDUIT_RR_KEY "__rr"
#define CONDUIT_FILTER_KEY_PREFIX "filter"
#define CONDUIT_FILTER_MODE_KEY "filterMode"
#define CONDUIT_FILTER_SLOTS 9

static const char *const conduitFilterKeys[CONDUIT_FILTER_SLOTS] = {
    "filter0", "filter1", "filter2", "filter3", "filter4",
    "filter5", "filter6", "filter7", "filter8"};

static bool ConduitFilterAllows(BlockState *st, bool fluid, uint32_t id) {
  if (st == NULL || id == 0)
    return true;
  bool any = false;
  bool listed = false;
  for (int i = 0; i < CONDUIT_FILTER_SLOTS; i++) {
    uint32_t v =
        fluid
            ? (uint32_t)BlockState_GetFluid(st, conduitFilterKeys[i], FLUID_NONE)
            : (uint32_t)BlockState_GetItem(st, conduitFilterKeys[i], ITEM_NONE);
    if (v == 0)
      continue;
    any = true;
    if (v == id) {
      listed = true;
      break;
    }
  }
  if (!any)
    return true;
  bool blacklist = BlockState_GetInt(st, CONDUIT_FILTER_MODE_KEY, 0) != 0;
  return blacklist ? !listed : listed;
}

static bool ConduitIsFluidFilter(World *world, int x, int y, int z) {
  BlockType *bt = Block_GetType((BlockId)World_GetBlock(world, x, y, z));
  if (bt == NULL)
    return false;
  return (bt->connectKindMask & CONNECT_KIND_MASK(CAP_FLUID)) != 0 &&
         (bt->connectKindMask & CONNECT_KIND_MASK(CAP_ITEM)) == 0;
}

static uint32_t ConduitFilterGet(World *world, int x, int y, int z, int slot) {
  if (world == NULL || slot < 0 || slot >= CONDUIT_FILTER_SLOTS)
    return 0;
  BlockState *st = World_EnsureBlockState(world, x, y, z);
  if (st == NULL)
    return 0;
  if (ConduitIsFluidFilter(world, x, y, z))
    return (uint32_t)BlockState_GetFluid(st, conduitFilterKeys[slot],
                                        FLUID_NONE);
  return (uint32_t)BlockState_GetItem(st, conduitFilterKeys[slot], ITEM_NONE);
}

static void ConduitFilterSet(World *world, int x, int y, int z, int slot,
                             uint32_t id) {
  if (world == NULL || slot < 0 || slot >= CONDUIT_FILTER_SLOTS)
    return;
  BlockState *st = World_EnsureBlockState(world, x, y, z);
  if (st == NULL)
    return;
  if (id == 0) {
    BlockState_Clear(st, conduitFilterKeys[slot]);
    return;
  }
  if (ConduitIsFluidFilter(world, x, y, z))
    BlockState_SetFluid(st, conduitFilterKeys[slot], (FluidId)id);
  else
    BlockState_SetItem(st, conduitFilterKeys[slot], (ItemId)id);
}

static bool ConduitFilterModeGet(World *world, int x, int y, int z) {
  return World_BlockStateGetInt(world, x, y, z, CONDUIT_FILTER_MODE_KEY, 0) != 0;
}

static void ConduitFilterModeSet(World *world, int x, int y, int z,
                                bool blacklist) {
  World_BlockStateSetInt(world, x, y, z, CONDUIT_FILTER_MODE_KEY,
                         blacklist ? 1 : 0);
}

static void ConduitFilterSync(GuiScreen *scr) {
  for (int i = 0; i < scr->slotCount; i++) {
    GuiSlot *s = &scr->slots[i];
    if ((s->flags & GUI_SLOT_FLAG_GHOST) == 0 || s->index < 0 ||
        s->index >= CONDUIT_FILTER_SLOTS)
      continue;
    bool fluid = ConduitIsFluidFilter(scr->boundWorld, scr->boundX,
                                      scr->boundY, scr->boundZ);
    uint32_t id = fluid
                      ? (s->ghostFluid.amount > 0 ? (uint32_t)s->ghostFluid.id
                                                 : 0u)
                      : (s->ghost.count > 0 ? (uint32_t)s->ghost.id : 0u);
    ConduitFilterSet(scr->boundWorld, scr->boundX, scr->boundY, scr->boundZ,
                     s->index, id);
  }
}

static void ConduitFilterClick(GuiSlot *slot, ItemStack *cursor, int button,
                               GuiScreen *scr, void *user) {
  (void)button;
  (void)user;
  bool fluid = ConduitIsFluidFilter(scr->boundWorld, scr->boundX, scr->boundY,
                                    scr->boundZ);
  if (fluid) {
    FluidId fid = cursor->count > 0 ? cursor->fluid.id : FLUID_NONE;
    if (fid != FLUID_NONE && fid != slot->ghostFluid.id)
      slot->ghostFluid = (FluidStack){fid, 1000};
    else
      slot->ghostFluid = (FluidStack){0};
  } else if (cursor->count > 0 && cursor->id != slot->ghost.id) {
    slot->ghost = (ItemStack){cursor->id, 1, {0, 0}};
  } else {
    slot->ghost = (ItemStack){0};
  }
  ConduitFilterSync(scr);
}

static void ConduitFilterDraw(GuiScreen *scr, void *user) {
  (void)user;
  for (int i = 0; i < scr->slotCount; i++) {
    GuiSlot *s = &scr->slots[i];
    if (s->onClick == ConduitFilterClick)
      DrawRectangle((int)s->rect.x + 2, (int)s->rect.y + 2,
                    (int)s->rect.width - 4, (int)s->rect.height - 4,
                    (Color){255, 255, 255, 40});
  }
  bool blacklist = ConduitFilterModeGet(scr->boundWorld, scr->boundX,
                                       scr->boundY, scr->boundZ);
  const char *label = blacklist ? "Blacklist" : "Whitelist";
  float fs = Ui_Scale(24);
  Vector2 ts = MeasureTextEx(Ui_Font(), label, fs, 0);
  bool hot = CheckCollisionPointRec(
      GetMousePosition(),
      (Rectangle){(float)(scr->panelX + scr->panelW) - ts.x - 10.0f,
                  (float)scr->mainY - ts.y - 4.0f, ts.x, ts.y});
  if (hot && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
    blacklist = !blacklist;
    ConduitFilterModeSet(scr->boundWorld, scr->boundX, scr->boundY,
                         scr->boundZ, blacklist);
    label = blacklist ? "Blacklist" : "Whitelist";
    ts = MeasureTextEx(Ui_Font(), label, fs, 0);
  }
  DrawTextEx(Ui_Font(), label,
             (Vector2){(float)(scr->panelX + scr->panelW) - ts.x - 10.0f,
                       (float)scr->mainY - ts.y - 4.0f},
             fs, 0, hot ? YELLOW : WHITE);
}

static bool ConduitInteract(World *world, int x, int y, int z,
                            struct GameState *game) {
  if (game == NULL)
    return false;
  GuiLayout l = Gui_MakeLayout(game->w, game->h);
  GuiScreen_Free(&game->gui);
  GuiScreen_Init(&game->gui, l.panelX, l.panelY, l.panelW, l.panelH,
                 "Conduit Filter");
  game->gui.contentY = l.contentY;
  game->gui.mainY = l.mainY;
  GuiScreen_BindWorld(&game->gui, world, x, y, z);
  game->gui.showItemList = true;
  int step = l.slotSize + l.pad;
  int gx = l.panelX + (l.panelW - 3 * step + l.pad) / 2;
  int gy = l.contentY + 8;
  bool fluidFilter = ConduitIsFluidFilter(world, x, y, z);
  for (int i = 0; i < CONDUIT_FILTER_SLOTS; i++) {
    unsigned flags = GUI_SLOT_FLAG_GHOST | GUI_SLOT_FLAG_NO_QUICK;
    if (fluidFilter)
      flags |= GUI_SLOT_FLAG_FLUID_TANK;
    int idx = Gui_AddSlotEx(
        &game->gui,
        (Rectangle){(float)(gx + (i % 3) * step), (float)(gy + (i / 3) * step),
                    (float)l.slotSize, (float)l.slotSize},
        NULL, flags, i, NULL);
    GuiSlot *s = &game->gui.slots[idx];
    s->onClick = ConduitFilterClick;
    s->stack = &s->ghost;
    uint32_t id = ConduitFilterGet(world, x, y, z, i);
    if (id == 0)
      continue;
    if (fluidFilter)
      s->ghostFluid = (FluidStack){(FluidId)id, 1000};
    else
      s->ghost = (ItemStack){(ItemId)id, 1, {0, 0}};
  }
  Gui_AppendInventory(&game->gui, game->mainInv, INV_SLOTS, l.mainX, l.mainY,
                      l.slotSize, l.pad);
  game->gui.machineIndex = -1;
  game->gui.onDraw = ConduitFilterDraw;
  game->guiOpen = true;
  game->invOpen = true;
  game->guiBlockX = x;
  game->guiBlockY = y;
  game->guiBlockZ = z;
  return true;
}

static bool ConduitHoldingWrench(GameState *game) {
  return Game_HoldingTag(game, "tool:wrench");
}

static bool ConduitCrouchInteract(World *world, int x, int y, int z,
                                  BlockDir face, struct GameState *game) {
  if (!ConduitHoldingWrench(game))
    return false;
  int packed = World_BlockStateGetInt(world, x, y, z, BLOCK_FACE_MODE_KEY, 0);
  int off = World_BlockStateGetInt(world, x, y, z, BLOCK_FACE_OFF_KEY, 0);
  int bit = 1 << (int)face;
  if (off & bit) {
    off &= ~bit;
    packed &= ~bit;
  } else if (packed & bit) {
    off |= bit;
    packed &= ~bit;
  } else {
    packed |= bit;
  }
  bool ok = World_BlockStateSetInt(world, x, y, z, BLOCK_FACE_MODE_KEY, packed);
  ok = World_BlockStateSetInt(world, x, y, z, BLOCK_FACE_OFF_KEY, off) && ok;
  if (ok)
    World_MarkDirty(world, x, y, z);
  return ok;
}

static void RouteConduitFluid(World *world, int x, int y, int z,
                              FluidCapability *self);

static void FluidConduitTick(World *world, int x, int y, int z, BlockId id,
                             uint64_t tickTime) {
  (void)id;
  (void)tickTime;
  FluidCapability self = {0};
  if (!World_GetFluidCapability(world, x, y, z, &self))
    return;
  FluidCap_Ensure(&self, 1);
  FluidStack cur = {0};
  uint32_t cap = 0;
  if (!FluidCap_Get(&self, 0, &cur, &cap))
    return;
  if (cap == 0) {
    FluidCap_Set(&self, 0, cur.id, cur.amount, FLUID_CONDUIT_CAPACITY);
    if (!FluidCap_Get(&self, 0, &cur, &cap))
      return;
  }
  BlockState *st = World_EnsureBlockState(world, x, y, z);
  int packed = st ? BlockState_GetInt(st, BLOCK_FACE_MODE_KEY, 0) : 0;
  int off = st ? BlockState_GetInt(st, BLOCK_FACE_OFF_KEY, 0) : 0;

  for (BlockDir face = BLOCK_DIR_NEG_Y; face < BLOCK_DIR_COUNT; face++) {
    int dx, dy, dz;
    BlockDir_Delta(face, &dx, &dy, &dz);
    int nx = x + dx, ny = y + dy, nz = z + dz;
    if (ny < WORLD_HEIGHT_BASE || ny >= WORLD_HEIGHT_BASE + WORLD_HEIGHT)
      continue;
    if (off & (1 << (int)face))
      continue;
    if (packed & (1 << (int)face))
      continue;
    if (!World_BlockMaybeHasCapability(world, nx, ny, nz, CAP_FLUID))
      continue;
    if (Machine_SideConfigured(world, nx, ny, nz, BlockDir_Opposite(face)))
      continue;
    FluidCapability nb = {0};
    if (!World_GetFluidCapabilityOnSide(world, nx, ny, nz,
                                        BlockDir_Opposite(face), &nb))
      continue;
    bool neighborConduit =
        Block_HasTag(Block_GetType((BlockId)World_GetBlock(world, nx, ny, nz)),
                     "conduit");
    if (neighborConduit)
      continue;
    int tanks = FluidCap_TankCount(&nb);
    for (int t = 0; t < tanks; t++) {
      FluidStack src = {0};
      uint32_t srcCap = 0;
      if (!FluidCap_Get(&nb, t, &src, &srcCap) || src.amount == 0)
        continue;
      if (!ConduitFilterAllows(st, true, src.id))
        continue;
      FluidCap_TransferOnSide(&nb, t, &self, 0, FLUID_CONDUIT_RATE,
                              BlockDir_Opposite(face), face);
    }
  }
  RouteConduitFluid(world, x, y, z, &self);
}

#define CONDUIT_BFS_MAX 128

typedef struct {
  int x, y, z;
  int dist;
  int hop;
} ConduitNode;

typedef struct {
  int hop;
  int dist;
  int mx, my, mz;
  int mside;
  int mslot;
} ConduitSink;

static int ConduitCollectSinks(World *world, int x, int y, int z,
                               CapabilityKind kind, FluidId fluid,
                               ConduitSink *sinks, int max) {
  ConduitNode q[CONDUIT_BFS_MAX];
  int qh = 0, qt = 0;
  q[qt++] = (ConduitNode){x, y, z, 0, -1};
  int sinkCount = 0;
  while (qh < qt && sinkCount < max) {
    ConduitNode n = q[qh++];
    BlockState *nst = World_EnsureBlockState(world, n.x, n.y, n.z);
    int npacked = nst ? BlockState_GetInt(nst, BLOCK_FACE_MODE_KEY, 0) : 0;
    int noff = nst ? BlockState_GetInt(nst, BLOCK_FACE_OFF_KEY, 0) : 0;
    for (int f = 0; f < BLOCK_DIR_COUNT; f++) {
      if (noff & (1 << f))
        continue;
      int dx, dy, dz;
      BlockDir_Delta((BlockDir)f, &dx, &dy, &dz);
      int nx = n.x + dx, ny = n.y + dy, nz = n.z + dz;
      if (ny < WORLD_HEIGHT_BASE || ny >= WORLD_HEIGHT_BASE + WORLD_HEIGHT)
        continue;
      BlockId nid = (BlockId)World_GetBlock(world, nx, ny, nz);
      BlockType *nbt = Block_GetType(nid);
      if (Block_HasTag(nbt, "conduit")) {
        if ((nbt->connectKindMask & CONNECT_KIND_MASK(kind)) == 0)
          continue;
        BlockState *ost = World_EnsureBlockState(world, nx, ny, nz);
        if (fluid != FLUID_NONE && !ConduitFilterAllows(ost, true, fluid))
          continue;
        int ooff = ost ? BlockState_GetInt(ost, BLOCK_FACE_OFF_KEY, 0) : 0;
        if (ooff & (1 << (int)BlockDir_Opposite((BlockDir)f)))
          continue;
        bool visited = false;
        for (int i = 0; i < qt; i++)
          if (q[i].x == nx && q[i].y == ny && q[i].z == nz) {
            visited = true;
            break;
          }
        if (visited || qt >= CONDUIT_BFS_MAX)
          continue;
        q[qt++] =
            (ConduitNode){nx, ny, nz, n.dist + 1, n.hop >= 0 ? n.hop : f};
      } else if ((npacked >> f) & 1) {
        if (sinkCount >= max)
          continue;
        if (Machine_SideConfigured(world, nx, ny, nz,
                                   BlockDir_Opposite((BlockDir)f)))
          continue;
        ConduitSink *sk = &sinks[sinkCount++];
        sk->hop = n.hop >= 0 ? n.hop : f;
        sk->dist = n.dist;
        sk->mx = nx;
        sk->my = ny;
        sk->mz = nz;
        sk->mside = (int)BlockDir_Opposite((BlockDir)f);
        sk->mslot = -1;
      }
    }
  }
  return sinkCount;
}

static void RouteConduitItem(World *world, int x, int y, int z,
                             ItemCapability *self) {
  ItemStack own = {0};
  if (!ItemCap_Get(self, 0, &own) || own.count == 0 || own.id == ITEM_NONE)
    return;
  ConduitSink sinks[CONDUIT_BFS_MAX];
  int sinkCount =
      ConduitCollectSinks(world, x, y, z, CAP_ITEM, FLUID_NONE, sinks,
                        CONDUIT_BFS_MAX);
  if (sinkCount == 0)
    return;
  BlockState *st = World_EnsureBlockState(world, x, y, z);
  int rr = st ? BlockState_GetInt(st, CONDUIT_RR_KEY, 0) : 0;
  int pos = rr % sinkCount;
  for (int k = 0; k < sinkCount; k++) {
    ConduitSink *sk = &sinks[(pos + k) % sinkCount];
    ItemCapability mcap = {0};
    int mslot = -1;
    if (Machine_SideConfigured(world, sk->mx, sk->my, sk->mz,
                              (BlockDir)sk->mside))
      continue;
    if (!Machine_AcceptsItem(world, sk->mx, sk->my, sk->mz,
                            (BlockDir)sk->mside, own, &mcap, &mslot))
      continue;
    U128 share =
        (own.count + (U128)sinkCount - 1) / (U128)sinkCount;
    U128 moved = ItemCap_TransferOnSide(
        self, 0, &mcap, mslot,
        share < ITEM_CONDUIT_RATE ? share : (U128)ITEM_CONDUIT_RATE,
        (BlockDir)sk->hop, (BlockDir)sk->mside);
    if (moved > 0) {
      if (st != NULL)
        BlockState_SetInt(st, CONDUIT_RR_KEY, rr + 1);
      return;
    }
  }
}

static void RouteConduitFluid(World *world, int x, int y, int z,
                              FluidCapability *self) {
  FluidStack own = {0};
  uint32_t ownCap = 0;
  if (!FluidCap_Get(self, 0, &own, &ownCap) || own.amount == 0 ||
      own.id == FLUID_NONE)
    return;
  ConduitSink sinks[CONDUIT_BFS_MAX];
  int sinkCount =
      ConduitCollectSinks(world, x, y, z, CAP_FLUID, own.id, sinks,
                        CONDUIT_BFS_MAX);
  if (sinkCount == 0)
    return;
  BlockState *st = World_EnsureBlockState(world, x, y, z);
  int rr = st ? BlockState_GetInt(st, CONDUIT_RR_KEY, 0) : 0;
  int pos = rr % sinkCount;
  for (int k = 0; k < sinkCount; k++) {
    ConduitSink *sk = &sinks[(pos + k) % sinkCount];
    FluidCapability mcap = {0};
    if (!World_GetFluidCapabilityOnSide(world, sk->mx, sk->my, sk->mz,
                                        (BlockDir)sk->mside, &mcap))
      continue;
    int tanks = FluidCap_TankCount(&mcap);
    uint32_t moved = 0;
    for (int t = 0; t < tanks && moved == 0; t++) {
      moved = FluidCap_TransferOnSide(self, 0, &mcap, t, FLUID_CONDUIT_RATE,
                                      (BlockDir)sk->hop, (BlockDir)sk->mside);
      FluidStack ds = {0};
      uint32_t dcap = 0;
      if (moved == 0 && FluidCap_Get(&mcap, t, &ds, &dcap) &&
          ds.amount > 0 && ds.id == own.id && ds.amount >= dcap)
        break;
    }
    if (moved > 0) {
      if (st != NULL)
        BlockState_SetInt(st, CONDUIT_RR_KEY, rr + 1);
      return;
    }
  }
}

static void ItemConduitTick(World *world, int x, int y, int z, BlockId id,
                            uint64_t tickTime) {
  (void)id;
  (void)tickTime;
  if (!World_BlockStateEnsureSlots(world, x, y, z, 1))
    return;
  ItemCapability self = {0};
  if (!World_GetItemCapability(world, x, y, z, &self))
    return;
  BlockState *st = World_EnsureBlockState(world, x, y, z);
  int packed = st ? BlockState_GetInt(st, BLOCK_FACE_MODE_KEY, 0) : 0;
  int off = st ? BlockState_GetInt(st, BLOCK_FACE_OFF_KEY, 0) : 0;

  for (BlockDir face = BLOCK_DIR_NEG_Y; face < BLOCK_DIR_COUNT; face++) {
    int dx, dy, dz;
    BlockDir_Delta(face, &dx, &dy, &dz);
    int nx = x + dx, ny = y + dy, nz = z + dz;
    if (ny < WORLD_HEIGHT_BASE || ny >= WORLD_HEIGHT_BASE + WORLD_HEIGHT)
      continue;
    if (off & (1 << (int)face))
      continue;
    if (packed & (1 << (int)face))
      continue;
    if (!World_BlockMaybeHasCapability(world, nx, ny, nz, CAP_ITEM))
      continue;
    if (Machine_SideConfigured(world, nx, ny, nz, BlockDir_Opposite(face)))
      continue;
    ItemCapability nb = {0};
    if (!World_GetItemCapabilityOnSide(world, nx, ny, nz,
                                       BlockDir_Opposite(face), &nb))
      continue;
    bool neighborConduit =
        Block_HasTag(Block_GetType((BlockId)World_GetBlock(world, nx, ny, nz)),
                     "conduit");
    if (neighborConduit)
      continue;
    int slots = ItemCap_SlotCount(&nb);
    for (int s = 0; s < slots; s++) {
      if (!ItemSlotExtractable(world, nx, ny, nz, s))
        continue;
      ItemStack src = {0};
      if (ItemCap_Get(&nb, s, &src) && !ConduitFilterAllows(st, false, src.id))
        continue;
      ItemCap_TransferOnSide(&nb, s, &self, 0, ITEM_CONDUIT_RATE,
                             BlockDir_Opposite(face), face);
    }
  }
  RouteConduitItem(world, x, y, z, &self);
}

static bool ConduitTankAccept(World *world, int x, int y, int z, int tank,
                             FluidId id) {
  (void)tank;
  BlockState *st = World_GetBlockState(world, x, y, z);
  return ConduitFilterAllows(st, true, id);
}

static BlockId RegisterConduit(const char *name, const char *tex,
                               const char *armTex, uint32_t kindMask,
                               BlockTickFn tick, bool fluidBuffer) {
  BlockDef b = {0};
  b.name = name;
  for (int f = 0; f < 6; f++)
    b.tex[f] = tex;
  b.solid = true;
  b.transparent = true;
  b.hardness = 0.5f;
  b.drop = name;
  b.slotTex = tex;
  b.armTex = armTex;
  b.connectKindMask = kindMask;
  b.connectThickness = 6.0f / 16.0f;
  b.boxSize = b.connectThickness;
  b.connectInputTint = (Color){80, 140, 255, 255};
  b.connectOutputTint = (Color){255, 140, 40, 255};
  b.tick = tick;
  b.onInteract = ConduitInteract;
  b.onCrouchInteract = ConduitCrouchInteract;
  b.tickInterval = CONDUIT_TICK_INTERVAL;
  b.tickOnPlace = true;
  if (fluidBuffer) {
    b.fluidPortCount = 1;
    b.fluidPorts[0].tank = 0;
    b.fluidPorts[0].capacity = FLUID_CONDUIT_CAPACITY;
    b.fluidPorts[0].canFill = true;
    b.fluidPorts[0].canDrain = true;
    b.fluidPorts[0].fluidTag = NULL;
    b.fluidPorts[0].sides = BLOCK_SIDE_ALL;
    b.fluidPorts[0].accept = ConduitTankAccept;
  }
  ConnectableDef def = {0};
  def.block = b;
  def.tags = "conduit";
  return Connectable_Register(&def);
}

static void Conduits_Register(void) {
  RegisterConduit("Fluid Conduit", "assets/block/fluid_conduit.png",
                  "assets/block/fluid_conduit_connector.png",
                  CONNECT_KIND_MASK(CAP_FLUID), FluidConduitTick, true);
  RegisterConduit("Item Conduit", "assets/block/item_conduit.png",
                  "assets/block/item_conduit_connector.png",
                  CONNECT_KIND_MASK(CAP_ITEM), ItemConduitTick, false);
}

REGISTER_MODULE(MODULE_PRIO_CONDUIT_CONTENT, Conduits_Register);
