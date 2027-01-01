#include "block.h"
#include "game.h"
#include "gui.h"
#include "module_init.h"
#include "capability.h"
#include "items.h"
#include "machines.h"
#include "world.h"
#include <stdint.h>

#define CONDUIT_TICK_INTERVAL 4
#define CONDUIT_RR_KEY "__rr"
#define CONDUIT_BFS_MAX 128

typedef struct {
  const char *name;
  const char *tex;
  const char *armTex;
  CapabilityKind kind;
  uint32_t connectMask;
  bool voids;
  U128 capacity;
  U128 rate;
  bool buffer;
} ConduitDef;

typedef struct {
  BlockId block;
  ConduitDef def;
} ConduitEntry;

static ConduitEntry conduitEntries[8];
static int conduitEntryCount;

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
} ConduitSink;

static const ConduitDef *ConduitDefOf(BlockId id) {
  for (int i = 0; i < conduitEntryCount; i++)
    if (conduitEntries[i].block == id)
      return &conduitEntries[i].def;
  return NULL;
}

static bool ConduitIsFluidFilter(World *world, int x, int y, int z) {
  BlockType *bt = Block_GetType((BlockId)World_GetBlock(world, x, y, z));
  if (bt == NULL)
    return false;
  return (bt->connectKindMask & CONNECT_KIND_MASK(CAP_FLUID)) != 0 &&
         (bt->connectKindMask & CONNECT_KIND_MASK(CAP_ITEM)) == 0;
}

static bool ConduitInteract(World *world, int x, int y, int z,
                            struct GameState *game) {
  if (game == NULL)
    return false;
  GuiScreen *scr = Gui_Open(game, "Conduit Filter");
  if (scr == NULL)
    return false;
  GuiLayout l = Gui_MakeLayout(game->w, game->h);
  GuiScreen_BindWorld(scr, world, x, y, z);
  scr->showItemList = true;
  int step = l.slotSize + l.pad;
  int gx = l.panelX + (l.panelW - 3 * step + l.pad) / 2;
  int gy = l.contentY + 8;
  Gui_AddFilterGrid(scr, gx, gy, 3, 3, l.slotSize, l.pad,
                    ConduitIsFluidFilter(world, x, y, z));
  Gui_AppendInventory(scr, game->mainInv, INV_SLOTS, l.mainX, l.mainY,
                      l.slotSize, l.pad);
  game->guiOpen = true;
  game->invOpen = true;
  game->guiBlockX = x;
  game->guiBlockY = y;
  game->guiBlockZ = z;
  return true;
}

static bool ConduitCrouchInteract(World *world, int x, int y, int z,
                                  BlockDir face, struct GameState *game) {
  if (!Game_HoldingTag(game, "tool:wrench"))
    return false;
  return World_CycleFaceMode(world, x, y, z, face);
}

static bool ConduitFaceTarget(World *world, int x, int y, int z, int mode,
                              int off, BlockDir face, CapabilityKind kind,
                              int *nx, int *ny, int *nz) {
  int dx, dy, dz;
  BlockDir_Delta(face, &dx, &dy, &dz);
  *nx = x + dx;
  *ny = y + dy;
  *nz = z + dz;
  if (*ny < WORLD_HEIGHT_BASE || *ny >= WORLD_HEIGHT_BASE + WORLD_HEIGHT)
    return false;
  if (off & (1 << (int)face))
    return false;
  if (mode & (1 << (int)face))
    return false;
  if (!World_BlockMaybeHasCapability(world, *nx, *ny, *nz, kind))
    return false;
  if (Machine_SideConfigured(world, *nx, *ny, *nz, BlockDir_Opposite(face)))
    return false;
  BlockType *nbt = Block_GetType((BlockId)World_GetBlock(world, *nx, *ny, *nz));
  return !Block_HasTag(nbt, "conduit");
}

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
        q[qt++] = (ConduitNode){nx, ny, nz, n.dist + 1, n.hop >= 0 ? n.hop : f};
      } else if ((npacked >> f) & 1) {
        if (sinkCount >= max)
          continue;
        if (fluid != FLUID_NONE &&
            !BlockState_FilterAllows(nst, true, (uint32_t)fluid))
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
      }
    }
  }
  return sinkCount;
}

static U128 RouteConduit(World *world, int x, int y, int z,
                         const ConduitDef *def, ItemCapability *itemCap,
                         FluidCapability *fluidCap) {
  bool fluid = def->kind == CAP_FLUID;
  ItemStack ownItem = {0};
  FluidStack ownFluid = {0};
  U128 ownCap = 0;
  FluidId filterId = FLUID_NONE;
  if (fluid) {
    if (!FluidCap_Get(fluidCap, 0, &ownFluid, &ownCap) ||
        ownFluid.amount == 0 || ownFluid.id == FLUID_NONE)
      return 0;
    filterId = ownFluid.id;
  } else if (!ItemCap_Get(itemCap, 0, &ownItem) || ownItem.count == 0 ||
             ownItem.id == ITEM_NONE) {
    return 0;
  }
  ConduitSink sinks[CONDUIT_BFS_MAX];
  int sinkCount = ConduitCollectSinks(world, x, y, z, def->kind, filterId,
                                      sinks, CONDUIT_BFS_MAX);
  if (sinkCount == 0)
    return 0;
  BlockState *st = World_EnsureBlockState(world, x, y, z);
  int rr = st ? BlockState_GetInt(st, CONDUIT_RR_KEY, 0) : 0;
  int pos = rr % sinkCount;
  for (int k = 0; k < sinkCount; k++) {
    ConduitSink *sk = &sinks[(pos + k) % sinkCount];
    U128 moved = 0;
    if (fluid) {
      FluidCapability mcap = {0};
      if (!World_GetFluidCapabilityOnSide(world, sk->mx, sk->my, sk->mz,
                                          (BlockDir)sk->mside, &mcap))
        continue;
      int tanks = FluidCap_TankCount(&mcap);
      for (int t = 0; t < tanks && moved == 0; t++) {
        moved = FluidCap_TransferOnSide(fluidCap, 0, &mcap, t, def->rate,
                                        (BlockDir)sk->hop, (BlockDir)sk->mside);
        FluidStack ds = {0};
        U128 dcap = 0;
        if (moved == 0 && FluidCap_Get(&mcap, t, &ds, &dcap) && ds.amount > 0 &&
            ds.id == ownFluid.id && ds.amount >= dcap)
          break;
      }
    } else {
      if (Machine_SideConfigured(world, sk->mx, sk->my, sk->mz,
                                 (BlockDir)sk->mside))
        continue;
      ItemCapability mcap = {0};
      int mslot = -1;
      if (!Machine_AcceptsItem(world, sk->mx, sk->my, sk->mz,
                               (BlockDir)sk->mside, ownItem, &mcap, &mslot))
        continue;
      U128 share = (ownItem.count + (U128)sinkCount - 1) / (U128)sinkCount;
      moved = ItemCap_TransferOnSide(itemCap, 0, &mcap, mslot,
                                     share < (U128)def->rate ? share
                                                             : (U128)def->rate,
                                     (BlockDir)sk->hop, (BlockDir)sk->mside);
    }
    if (moved > 0) {
      if (st != NULL)
        BlockState_SetInt(st, CONDUIT_RR_KEY, rr + 1);
      return moved;
    }
  }
  return 0;
}

static void ConduitPull(World *world, int x, int y, int z,
                        const ConduitDef *def) {
  bool fluid = def->kind == CAP_FLUID;
  BlockState *st = World_EnsureBlockState(world, x, y, z);
  int mode = st ? BlockState_GetInt(st, BLOCK_FACE_MODE_KEY, 0) : 0;
  int off = st ? BlockState_GetInt(st, BLOCK_FACE_OFF_KEY, 0) : 0;
  ItemCapability selfItem = {0};
  FluidCapability selfFluid = {0};

  if (fluid) {
    if (!World_GetFluidCapability(world, x, y, z, &selfFluid))
      return;
    FluidCap_Ensure(&selfFluid, 1);
    FluidStack cur = {0};
    U128 cap = 0;
    if (!FluidCap_Get(&selfFluid, 0, &cur, &cap))
      return;
    if (cap == 0) {
      FluidCap_Set(&selfFluid, 0, cur.id, cur.amount, def->capacity);
      if (!FluidCap_Get(&selfFluid, 0, &cur, &cap))
        return;
    }
  } else {
    if (!World_BlockStateEnsureSlots(world, x, y, z, 1))
      return;
    if (!World_GetItemCapability(world, x, y, z, &selfItem))
      return;
  }

  for (BlockDir face = BLOCK_DIR_NEG_Y; face < BLOCK_DIR_COUNT; face++) {
    int nx, ny, nz;
    if (!ConduitFaceTarget(world, x, y, z, mode, off, face, def->kind, &nx, &ny,
                           &nz))
      continue;
    BlockDir nbSide = BlockDir_Opposite(face);
    if (fluid) {
      FluidCapability nb = {0};
      if (!World_GetFluidCapabilityOnSide(world, nx, ny, nz, nbSide, &nb))
        continue;
      int tanks = FluidCap_TankCount(&nb);
      for (int t = 0; t < tanks; t++) {
        FluidStack src = {0};
        U128 srcCap = 0;
        if (!FluidCap_Get(&nb, t, &src, &srcCap) || src.amount == 0)
          continue;
        if (!BlockState_FilterAllows(st, true, (uint32_t)src.id))
          continue;
        {
          ConduitSink sinks[1];
          if (ConduitCollectSinks(world, x, y, z, CAP_FLUID, src.id, sinks, 1) ==
              0)
            continue;
        }
        FluidCap_TransferOnSide(&nb, t, &selfFluid, 0, def->rate, nbSide, face);
      }
    } else {
      ItemCapability nb = {0};
      if (!World_GetItemCapabilityOnSide(world, nx, ny, nz, nbSide, &nb))
        continue;
      int slots = ItemCap_SlotCount(&nb);
      for (int s = 0; s < slots; s++) {
        if (!ItemSlotExtractable(world, nx, ny, nz, s))
          continue;
        ItemStack src = {0};
        if (ItemCap_Get(&nb, s, &src) &&
            !BlockState_FilterAllows(st, false, (uint32_t)src.id))
          continue;
        ItemCap_TransferOnSide(&nb, s, &selfItem, 0, def->rate, nbSide, face);
      }
    }
  }
  RouteConduit(world, x, y, z, def, &selfItem, &selfFluid);
}

static void VoidConduitTick(World *world, int x, int y, int z,
                            const ConduitDef *def) {
  BlockState *st = World_EnsureBlockState(world, x, y, z);
  if (st == NULL)
    return;
  int mode = BlockState_GetInt(st, BLOCK_FACE_MODE_KEY, 0);
  int off = BlockState_GetInt(st, BLOCK_FACE_OFF_KEY, 0);
  World_BlockStateEnsureSlots(world, x, y, z, 1);
  World_BlockStateEnsureFluids(world, x, y, z, 1);
  ItemCapability selfItem = {0};
  FluidCapability selfFluid = {0};
  if (!World_GetItemCapability(world, x, y, z, &selfItem) ||
      !World_GetFluidCapability(world, x, y, z, &selfFluid))
    return;
  FluidStack selfStack = {0};
  U128 selfCap = 0;
  if (!FluidCap_Get(&selfFluid, 0, &selfStack, &selfCap) || selfCap == 0) {
    selfCap = def->capacity > 0 ? def->capacity : 16000u;
    FluidCap_Set(&selfFluid, 0, selfStack.id, selfStack.amount, selfCap);
  }
  for (BlockDir face = BLOCK_DIR_NEG_Y; face < BLOCK_DIR_COUNT; face++) {
    if (off & (1 << (int)face))
      continue;
    if (mode & (1 << (int)face))
      continue;
    int dx, dy, dz;
    BlockDir_Delta(face, &dx, &dy, &dz);
    int nx = x + dx, ny = y + dy, nz = z + dz;
    if (ny < WORLD_HEIGHT_BASE || ny >= WORLD_HEIGHT_BASE + WORLD_HEIGHT)
      continue;
    BlockDir nbSide = BlockDir_Opposite(face);
    ItemCapability nbItem = {0};
    if (World_GetItemCapabilityOnSide(world, nx, ny, nz, nbSide, &nbItem)) {
      int slots = ItemCap_SlotCount(&nbItem);
      for (int i = 0; i < slots; i++) {
        U128 moved = ItemCap_TransferOnSide(&nbItem, i, &selfItem, 0,
                                            (U128)def->rate, nbSide, face);
        if (moved > 0)
          ItemCap_Set(&selfItem, 0, (ItemStack){0});
      }
    }
    FluidCapability nbFluid = {0};
    if (World_GetFluidCapabilityOnSide(world, nx, ny, nz, nbSide, &nbFluid)) {
      int tanks = FluidCap_TankCount(&nbFluid);
      for (int i = 0; i < tanks; i++) {
        U128 moved = FluidCap_TransferOnSide(&nbFluid, i, &selfFluid, 0,
                                             def->rate, nbSide, face);
        if (moved > 0) {
          FluidStack cur = {0};
          U128 cap = 0;
          FluidCap_Get(&selfFluid, 0, &cur, &cap);
          FluidCap_Set(&selfFluid, 0, FLUID_NONE, 0, cap);
        }
      }
    }
  }
}

static void ConduitTick(World *world, int x, int y, int z, BlockId id,
                        uint64_t tickTime) {
  (void)tickTime;
  const ConduitDef *def = ConduitDefOf(id);
  if (def == NULL)
    return;
  if (def->voids) {
    VoidConduitTick(world, x, y, z, def);
    return;
  }
  ConduitPull(world, x, y, z, def);
}

static bool ConduitTankAccept(World *world, int x, int y, int z, int tank,
                              FluidId id) {
  (void)tank;
  return World_FilterAllows(world, x, y, z, true, (uint32_t)id);
}

static BlockId Conduit_Register(const ConduitDef *def) {
  if (def == NULL || conduitEntryCount >= 8)
    return BLOCK_AIR;
  BlockDef b = {0};
  b.name = def->name;
  for (int f = 0; f < 6; f++)
    b.tex[f] = def->tex;
  b.armTex = def->armTex;
  b.connectKindMask =
      def->connectMask != 0 ? def->connectMask : CONNECT_KIND_MASK(def->kind);
  b.connectThickness = 6.0f / 16.0f;
  b.boxSize = b.connectThickness;
  b.connectInputTint = (Color){80, 140, 255, 255};
  b.connectOutputTint = (Color){255, 140, 40, 255};
  b.tick = ConduitTick;
  b.tickPriority = -10;
  b.onInteract = ConduitInteract;
  b.onCrouchInteract = ConduitCrouchInteract;
  b.tickInterval = CONDUIT_TICK_INTERVAL;
  if (def->buffer) {
    b.fluidPortCount = 1;
    b.fluidPorts[0].tank = 0;
    b.fluidPorts[0].capacity = def->capacity;
    b.fluidPorts[0].canFill = true;
    b.fluidPorts[0].canDrain = true;
    b.fluidPorts[0].sides = BLOCK_SIDE_ALL;
    b.fluidPorts[0].accept = ConduitTankAccept;
  }
  ConnectableDef cdef = {0};
  cdef.block = b;
  cdef.tags = "conduit";
  BlockId id = Connectable_Register(&cdef);
  if (id == BLOCK_AIR)
    return BLOCK_AIR;
  conduitEntries[conduitEntryCount].block = id;
  conduitEntries[conduitEntryCount].def = *def;
  conduitEntryCount++;
  return id;
}

static void Conduits_Register(void) {
  Conduit_Register(&(ConduitDef){
      .name = "Fluid Conduit",
      .tex = "assets/block/fluid_conduit.png",
      .armTex = "assets/block/fluid_conduit_connector.png",
      .kind = CAP_FLUID,
      .capacity = 16000u,
      .rate = 4000u,
      .buffer = true,
  });
  Conduit_Register(&(ConduitDef){
      .name = "Void Conduit",
      .tex = "assets/block/void_conduit.png",
      .armTex = "assets/block/void_conduit_connector.png",
      .kind = CAP_ITEM,
      .connectMask = CONNECT_KIND_MASK(CAP_ITEM) | CONNECT_KIND_MASK(CAP_FLUID),
      .voids = true,
      .capacity = 16000u,
      .rate = 4000u,
      .buffer = true,
  });
  Conduit_Register(&(ConduitDef){
      .name = "Item Conduit",
      .tex = "assets/block/item_conduit.png",
      .armTex = "assets/block/item_conduit_connector.png",
      .kind = CAP_ITEM,
      .rate = 256u,
  });
}

REGISTER_MODULE(MODULE_PRIO_CONDUIT_CONTENT, Conduits_Register);
