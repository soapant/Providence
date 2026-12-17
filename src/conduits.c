#include "block.h"

#include "module_init.h"
#include "capability.h"
#include "items.h"
#include "world.h"
#include <stdint.h>

#define FLUID_CONDUIT_CAPACITY 16000u
#define FLUID_CONDUIT_RATE 4000u
#define ITEM_CONDUIT_RATE 256u
#define CONDUIT_TICK_INTERVAL 4

static bool ConduitCrouchInteract(World *world, int x, int y, int z,
                                  BlockDir face, struct GameState *game) {
  (void)game;
  BlockState *st = World_EnsureBlockState(world, x, y, z);
  if (st == NULL)
    return false;
  int packed = BlockState_GetInt(st, BLOCK_FACE_MODE_KEY, 0);
  int off = BlockState_GetInt(st, BLOCK_FACE_OFF_KEY, 0);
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
  bool ok = BlockState_SetInt(st, BLOCK_FACE_MODE_KEY, packed);
  ok = BlockState_SetInt(st, BLOCK_FACE_OFF_KEY, off) && ok;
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
    FluidCapability nb = {0};
    if (!World_GetFluidCapabilityOnSide(world, nx, ny, nz,
                                        BlockDir_Opposite(face), &nb))
      continue;
    int tanks = FluidCap_TankCount(&nb);
    for (int t = 0; t < tanks; t++) {
      if (isOutput)
        FluidCap_TransferOnSide(&self, 0, &nb, t, FLUID_CONDUIT_RATE, face,
                                BlockDir_Opposite(face));
      else
        FluidCap_TransferOnSide(&nb, t, &self, 0, FLUID_CONDUIT_RATE,
                                BlockDir_Opposite(face), face);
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
  ItemStack own = {0};
  bool ownEmpty = !ItemCap_Get(&self, 0, &own) || own.count == 0;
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
    if (isOutput && ownEmpty)
      continue;
    if (!World_BlockMaybeHasCapability(world, nx, ny, nz, CAP_ITEM))
      continue;
    ItemCapability nb = {0};
    if (!World_GetItemCapabilityOnSide(world, nx, ny, nz,
                                       BlockDir_Opposite(face), &nb))
      continue;
    int slots = ItemCap_SlotCount(&nb);
    for (int s = 0; s < slots; s++) {
      if (isOutput)
        ItemCap_TransferOnSide(&self, 0, &nb, s, ITEM_CONDUIT_RATE, face,
                               BlockDir_Opposite(face));
      else if (ItemSlotExtractable(world, nx, ny, nz, s))
        ItemCap_TransferOnSide(&nb, s, &self, 0, ITEM_CONDUIT_RATE,
                               BlockDir_Opposite(face), face);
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
  b.connectInputTint = (Color){80, 140, 255, 255};
  b.connectOutputTint = (Color){255, 140, 40, 255};
  b.tick = tick;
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
