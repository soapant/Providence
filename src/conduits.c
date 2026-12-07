#include "block.h"
#include "capability.h"
#include "items.h"
#include "world.h"
#include <stdint.h>

#define FLUID_CONDUIT_CAPACITY 16000u
#define FLUID_CONDUIT_RATE 1000u
#define ITEM_CONDUIT_RATE 64u

static bool ConduitCrouchInteract(World *world, int x, int y, int z,
                                  BlockDir face, struct GameState *game) {
  (void)game;
  BlockState *st = World_EnsureBlockState(world, x, y, z);
  if (st == NULL)
    return false;
  int packed = BlockState_GetInt(st, "faceMode", 0);
  packed ^= 1 << (int)face;
  return BlockState_SetInt(st, "faceMode", packed);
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
  int packed = st ? BlockState_GetInt(st, "faceMode", 0) : 0;

  for (BlockDir face = BLOCK_DIR_NEG_Y; face < BLOCK_DIR_COUNT; face++) {
    int dx = (face == BLOCK_DIR_POS_X) - (face == BLOCK_DIR_NEG_X);
    int dy = (face == BLOCK_DIR_POS_Y) - (face == BLOCK_DIR_NEG_Y);
    int dz = (face == BLOCK_DIR_POS_Z) - (face == BLOCK_DIR_NEG_Z);
    if (packed & (1 << (int)face))
      continue;
    int nx = x + dx, ny = y + dy, nz = z + dz;
    if (ny < WORLD_HEIGHT_BASE || ny >= WORLD_HEIGHT_BASE + WORLD_HEIGHT)
      continue;
    FluidCapability nb = {0};
    if (!World_GetFluidCapabilityOnSide(world, nx, ny, nz,
                                        (BlockDir)((int)face ^ 1), &nb))
      continue;
    int tanks = FluidCap_TankCount(&nb);
    for (int t = 0; t < tanks; t++) {
      if (!FluidCap_TankAllowsSide(&nb, t, (BlockDir)((int)face ^ 1)))
        continue;
      FluidStack ns = {0};
      uint32_t ncap = 0;
      if (!FluidCap_Get(&nb, t, &ns, &ncap) || ns.amount == 0 ||
          ns.id == FLUID_NONE)
        continue;
      if (!FluidCap_Get(&self, 0, &cur, &cap))
        continue;
      if (cur.amount > 0 && cur.id != ns.id)
        continue;
      uint32_t space = cap > cur.amount ? cap - cur.amount : 0;
      uint32_t move = ns.amount < FLUID_CONDUIT_RATE ? ns.amount
                                                      : FLUID_CONDUIT_RATE;
      if (move > space)
        move = space;
      if (move == 0)
        continue;
      uint32_t removed = FluidCap_Remove(&nb, t, ns.id, move);
      uint32_t added = FluidCap_Add(&self, 0, ns.id, removed);
      if (added < removed)
        FluidCap_Add(&nb, t, ns.id, removed - added);
    }
  }

  for (BlockDir face = BLOCK_DIR_NEG_Y; face < BLOCK_DIR_COUNT; face++) {
    int dx = (face == BLOCK_DIR_POS_X) - (face == BLOCK_DIR_NEG_X);
    int dy = (face == BLOCK_DIR_POS_Y) - (face == BLOCK_DIR_NEG_Y);
    int dz = (face == BLOCK_DIR_POS_Z) - (face == BLOCK_DIR_NEG_Z);
    if (!(packed & (1 << (int)face)))
      continue;
    int nx = x + dx, ny = y + dy, nz = z + dz;
    if (ny < WORLD_HEIGHT_BASE || ny >= WORLD_HEIGHT_BASE + WORLD_HEIGHT)
      continue;
    FluidCapability nb = {0};
    if (!World_GetFluidCapabilityOnSide(world, nx, ny, nz,
                                        (BlockDir)((int)face ^ 1), &nb))
      continue;
    int tanks = FluidCap_TankCount(&nb);
    for (int t = 0; t < tanks; t++) {
      if (!FluidCap_TankAllowsSide(&nb, t, (BlockDir)((int)face ^ 1)))
        continue;
      if (!FluidCap_Get(&self, 0, &cur, &cap) || cur.amount == 0 ||
          cur.id == FLUID_NONE)
        break;
      uint32_t move = cur.amount < FLUID_CONDUIT_RATE ? cur.amount
                                                       : FLUID_CONDUIT_RATE;
      uint32_t added = FluidCap_Add(&nb, t, cur.id, move);
      if (added > 0)
        FluidCap_Remove(&self, 0, cur.id, added);
    }
  }

}

static void ItemConduitTick(World *world, int x, int y, int z, BlockId id,
                            uint64_t tickTime) {
  (void)id;
  (void)tickTime;
  ItemCapability self = {world, x, y, z, 1};
  if (!ItemCap_Ensure(&self, 1))
    return;
  BlockState *st = World_EnsureBlockState(world, x, y, z);
  int packed = st ? BlockState_GetInt(st, "faceMode", 0) : 0;

  for (BlockDir face = BLOCK_DIR_NEG_Y; face < BLOCK_DIR_COUNT; face++) {
    int dx = (face == BLOCK_DIR_POS_X) - (face == BLOCK_DIR_NEG_X);
    int dy = (face == BLOCK_DIR_POS_Y) - (face == BLOCK_DIR_NEG_Y);
    int dz = (face == BLOCK_DIR_POS_Z) - (face == BLOCK_DIR_NEG_Z);
    if (packed & (1 << (int)face))
      continue;
    int nx = x + dx, ny = y + dy, nz = z + dz;
    if (ny < WORLD_HEIGHT_BASE || ny >= WORLD_HEIGHT_BASE + WORLD_HEIGHT)
      continue;
    ItemCapability nb = {0};
    if (!World_GetItemCapabilityOnSide(world, nx, ny, nz,
                                       (BlockDir)((int)face ^ 1), &nb))
      continue;
    int slots = ItemCap_SlotCount(&nb);
    for (int s = 0; s < slots; s++) {
      ItemStack ns = {0};
      if (!ItemCap_Get(&nb, s, &ns) || ns.count == 0 || ns.id == ITEM_NONE)
        continue;
      ItemStack buf = {0};
      if (!ItemCap_Get(&self, 0, &buf))
        continue;
      if (buf.count > 0 && (buf.id != ns.id || buf.fluidId != ns.fluidId))
        continue;
      uint16_t maxStack = Item_Get(ns.id)->maxStack;
      if (maxStack == 0)
        continue;
      uint64_t space = (uint64_t)maxStack - buf.count;
      uint64_t move = ns.count < (uint64_t)ITEM_CONDUIT_RATE
                          ? ns.count
                          : (uint64_t)ITEM_CONDUIT_RATE;
      if (move > space)
        move = space;
      if (move == 0)
        continue;
      ItemStack srcStack = ns;
      ns.count -= move;
      if (ns.count == 0)
        ItemStack_Clear(&ns);
      ItemCap_Set(&nb, s, ns);
      ItemStack cur = {0};
      ItemCap_Get(&self, 0, &cur);
      if (cur.count == 0) {
        cur = srcStack;
        cur.count = move;
      } else {
        cur.count += move;
      }
      ItemCap_Set(&self, 0, cur);
    }
  }

  for (BlockDir face = BLOCK_DIR_NEG_Y; face < BLOCK_DIR_COUNT; face++) {
    int dx = (face == BLOCK_DIR_POS_X) - (face == BLOCK_DIR_NEG_X);
    int dy = (face == BLOCK_DIR_POS_Y) - (face == BLOCK_DIR_NEG_Y);
    int dz = (face == BLOCK_DIR_POS_Z) - (face == BLOCK_DIR_NEG_Z);
    if (!(packed & (1 << (int)face)))
      continue;
    int nx = x + dx, ny = y + dy, nz = z + dz;
    if (ny < WORLD_HEIGHT_BASE || ny >= WORLD_HEIGHT_BASE + WORLD_HEIGHT)
      continue;
    ItemCapability nb = {0};
    if (!World_GetItemCapabilityOnSide(world, nx, ny, nz,
                                       (BlockDir)((int)face ^ 1), &nb))
      continue;
    int slots = ItemCap_SlotCount(&nb);
    for (int s = 0; s < slots; s++) {
      ItemStack buf = {0};
      if (!ItemCap_Get(&self, 0, &buf) || buf.count == 0 ||
          buf.id == ITEM_NONE)
        break;
      ItemStack dst = {0};
      if (!ItemCap_Get(&nb, s, &dst))
        continue;
      bool compatible =
          dst.count == 0 ||
          (dst.id == buf.id && dst.fluidId == buf.fluidId &&
           (buf.fluidId == 0 || dst.fluidAmount == buf.fluidAmount));
      if (!compatible)
        continue;
      uint16_t maxStack = Item_Get(buf.id)->maxStack;
      if (maxStack == 0)
        continue;
      uint64_t space = (uint64_t)maxStack - dst.count;
      uint64_t move = buf.count < (uint64_t)ITEM_CONDUIT_RATE
                          ? buf.count
                          : (uint64_t)ITEM_CONDUIT_RATE;
      if (move > space)
        move = space;
      if (move == 0)
        continue;
      if (dst.count == 0) {
        dst = buf;
        dst.count = move;
      } else {
        dst.count += move;
      }
      ItemCap_Set(&nb, s, dst);
      buf.count -= move;
      if (buf.count == 0)
        ItemStack_Clear(&buf);
      ItemCap_Set(&self, 0, buf);
    }
  }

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
  b.tick = tick;
  b.onCrouchInteract = ConduitCrouchInteract;
  b.tickInterval = 1;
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

#if defined(__GNUC__)
#define CONDUITS_CTOR __attribute__((constructor))
#else
#define CONDUITS_CTOR
#endif

CONDUITS_CTOR static void Conduits_RegisterCtor(void) {
  RegisterConduit("Fluid Conduit", "assets/block/fluid_conduit.png",
                  "assets/block/fluid_conduit_connector.png",
                  CONNECT_KIND_MASK(CAP_FLUID), FluidConduitTick, true);
  RegisterConduit("Item Conduit", "assets/block/item_conduit.png",
                  "assets/block/item_conduit_connector.png",
                  CONNECT_KIND_MASK(CAP_ITEM), ItemConduitTick, false);
}
