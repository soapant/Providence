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

static bool ConduitFilterAllows(BlockState *st, ItemId id) {
  if (st == NULL || id == ITEM_NONE)
    return true;
  bool any = false;
  bool listed = false;
  for (int i = 0; i < CONDUIT_FILTER_SLOTS; i++) {
    ItemId v = BlockState_GetItem(st, conduitFilterKeys[i], ITEM_NONE);
    if (v == ITEM_NONE)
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

static bool MachineSideConfigured(World *world, int x, int y, int z,
                                  BlockDir side) {
  const MachineDef *m =
      Block_GetMachineDef((BlockId)World_GetBlock(world, x, y, z));
  if (m == NULL || m->multiblock != NULL)
    return false;
  return Machine_SideIoMode(world, x, y, z, side) != 0;
}

static ItemId ConduitFilterGet(World *world, int x, int y, int z, int slot) {
  if (world == NULL || slot < 0 || slot >= CONDUIT_FILTER_SLOTS)
    return ITEM_NONE;
  BlockState *st = World_EnsureBlockState(world, x, y, z);
  return st != NULL ? BlockState_GetItem(st, conduitFilterKeys[slot], ITEM_NONE)
                    : ITEM_NONE;
}

static void ConduitFilterSet(World *world, int x, int y, int z, int slot,
                             ItemId id) {
  if (world == NULL || slot < 0 || slot >= CONDUIT_FILTER_SLOTS)
    return;
  BlockState *st = World_EnsureBlockState(world, x, y, z);
  if (st == NULL)
    return;
  if (id != ITEM_NONE)
    BlockState_SetItem(st, conduitFilterKeys[slot], id);
  else
    BlockState_Clear(st, conduitFilterKeys[slot]);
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
    ConduitFilterSet(scr->boundWorld, scr->boundX, scr->boundY, scr->boundZ,
                     s->index,
                     s->ghost.count > 0 ? s->ghost.id : ITEM_NONE);
  }
}

static void ConduitFilterClick(GuiSlot *slot, ItemStack *cursor, int button,
                               GuiScreen *scr, void *user) {
  (void)button;
  (void)user;
  if (cursor->count > 0 && cursor->id != slot->ghost.id)
    slot->ghost = (ItemStack){cursor->id, 1, {0, 0}};
  else
    slot->ghost = (ItemStack){0};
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
  for (int i = 0; i < CONDUIT_FILTER_SLOTS; i++) {
    int idx = Gui_AddSlotEx(
        &game->gui,
        (Rectangle){(float)(gx + (i % 3) * step), (float)(gy + (i / 3) * step),
                    (float)l.slotSize, (float)l.slotSize},
        NULL, GUI_SLOT_FLAG_GHOST | GUI_SLOT_FLAG_NO_QUICK, i, NULL);
    GuiSlot *s = &game->gui.slots[idx];
    s->onClick = ConduitFilterClick;
    s->stack = &s->ghost;
    ItemId id = ConduitFilterGet(world, x, y, z, i);
    if (id != ITEM_NONE)
      s->ghost = (ItemStack){id, 1, {0, 0}};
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
    bool isOutput = packed & (1 << (int)face);
    if (isOutput && cur.amount == 0)
      continue;
    if (!World_BlockMaybeHasCapability(world, nx, ny, nz, CAP_FLUID))
      continue;
    if (MachineSideConfigured(world, nx, ny, nz, BlockDir_Opposite(face)))
      continue;
    FluidCapability nb = {0};
    if (!World_GetFluidCapabilityOnSide(world, nx, ny, nz,
                                        BlockDir_Opposite(face), &nb))
      continue;
    bool neighborConduit =
        Block_HasTag(Block_GetType((BlockId)World_GetBlock(world, nx, ny, nz)),
                     "conduit");
    int tanks = FluidCap_TankCount(&nb);
    for (int t = 0; t < tanks; t++) {
      if (isOutput)
        FluidCap_TransferOnSide(&self, 0, &nb, t, FLUID_CONDUIT_RATE, face,
                                BlockDir_Opposite(face));
      else if (!neighborConduit)
        FluidCap_TransferOnSide(&nb, t, &self, 0, FLUID_CONDUIT_RATE,
                                BlockDir_Opposite(face), face);
    }
  }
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

static bool MachineAcceptsItem(World *world, int x, int y, int z,
                               BlockDir side, ItemStack item,
                               ItemCapability *outCap, int *outSlot) {
  ItemCapability cap = {0};
  if (!World_GetItemCapabilityOnSide(world, x, y, z, side, &cap))
    return false;
  const MachineDef *m =
      Block_GetMachineDef((BlockId)World_GetBlock(world, x, y, z));
  int slots = ItemCap_SlotCount(&cap);
  uint64_t maxs = (uint64_t)ItemStack_Max(item.id);
  bool hasSpecificHome = false;
  for (int s = 0; s < slots && !hasSpecificHome; s++) {
    const MachineSlot *ms = Machine_Slot(m, s);
    if (ms != NULL && ms->acceptTag != NULL &&
        Machine_SlotAccept(m, s, item.id, item.count))
      hasSpecificHome = true;
  }
  bool wantsInput = m != NULL && Recipes_MachineHasInput(m->id, item.id);
  int passCount = hasSpecificHome && !wantsInput ? 1 : 2;
  for (int pass = 0; pass < passCount; pass++) {
    for (int s = 0; s < slots; s++) {
      const MachineSlot *ms = Machine_Slot(m, s);
      if ((pass == 0) != (ms != NULL && ms->acceptTag != NULL))
        continue;
      ItemStack cur = {0};
      ItemCap_Get(&cap, s, &cur);
      if (cur.count != 0 &&
          !(cur.id == item.id && cur.fluid.id == item.fluid.id &&
            cur.fluid.amount == item.fluid.amount &&
            cur.instanceId == item.instanceId && cur.count < maxs))
        continue;
      if (m != NULL && !Machine_SlotAccept(m, s, item.id, item.count))
        continue;
      if (outCap != NULL)
        *outCap = cap;
      if (outSlot != NULL)
        *outSlot = s;
      return true;
    }
  }
  return false;
}

static void RouteConduitItem(World *world, int x, int y, int z,
                             ItemCapability *self) {
  ItemStack own = {0};
  if (!ItemCap_Get(self, 0, &own) || own.count == 0 || own.id == ITEM_NONE)
    return;
  ConduitNode q[CONDUIT_BFS_MAX];
  int qh = 0, qt = 0;
  q[qt++] = (ConduitNode){x, y, z, 0, -1};
  ConduitSink sinks[CONDUIT_BFS_MAX];
  int sinkCount = 0;
  while (qh < qt) {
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
        if ((nbt->connectKindMask & CONNECT_KIND_MASK(CAP_ITEM)) == 0)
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
        q[qt++] =
            (ConduitNode){nx, ny, nz, n.dist + 1, n.hop >= 0 ? n.hop : f};
      } else if ((npacked >> f) & 1) {
        if (sinkCount >= CONDUIT_BFS_MAX)
          continue;
        if (MachineSideConfigured(world, nx, ny, nz,
                                  BlockDir_Opposite((BlockDir)f)))
          continue;
        if (!MachineAcceptsItem(world, nx, ny, nz,
                                BlockDir_Opposite((BlockDir)f), own, NULL,
                                NULL))
          continue;
        {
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
  }
  if (sinkCount == 0)
    return;
  BlockState *st = World_EnsureBlockState(world, x, y, z);
  int rr = st ? BlockState_GetInt(st, CONDUIT_RR_KEY, 0) : 0;
  int pos = rr % sinkCount;
  for (int k = 0; k < sinkCount; k++) {
    ConduitSink *sk = &sinks[(pos + k) % sinkCount];
    ItemCapability mcap = {0};
    int mslot = -1;
    if (MachineSideConfigured(world, sk->mx, sk->my, sk->mz,
                              (BlockDir)sk->mside))
      continue;
    if (!MachineAcceptsItem(world, sk->mx, sk->my, sk->mz,
                            (BlockDir)sk->mside, own, &mcap, &mslot))
      continue;
    uint64_t share =
        (own.count + (uint64_t)sinkCount - 1) / (uint64_t)sinkCount;
    uint64_t moved = ItemCap_TransferOnSide(
        self, 0, &mcap, mslot, share < ITEM_CONDUIT_RATE ? share : ITEM_CONDUIT_RATE,
        (BlockDir)sk->hop, (BlockDir)sk->mside);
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
    if (MachineSideConfigured(world, nx, ny, nz, BlockDir_Opposite(face)))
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
      if (ItemCap_Get(&nb, s, &src) && !ConduitFilterAllows(st, src.id))
        continue;
      ItemCap_TransferOnSide(&nb, s, &self, 0, ITEM_CONDUIT_RATE,
                             BlockDir_Opposite(face), face);
    }
  }
  RouteConduitItem(world, x, y, z, &self);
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
