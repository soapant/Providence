#include "capability.h"
#include <limits.h>
#include <string.h>
#include "world_internal.h"
#include "world.h"
#include "block.h"
#include "recipes.h"
#include "machines.h"
#include "multiblock.h"
#include <stdbool.h>

typedef struct CapCtx {
  struct World *world;
  int x, y, z;
  BlockId bid;
  BlockType *bt;
  const MachineDef *m;
  BlockFacing facing;
  int origBusKind;
} CapCtx;

bool World_GetBlockController(struct World *world, int x, int y, int z,
                              int *outX, int *outY, int *outZ) {
  if (!world)
    return false;
  return World_BlockStateReadController(world, x, y, z, outX, outY, outZ, NULL,
                                        NULL, NULL);
}

bool World_ResolveBlockController(struct World *world, int x, int y, int z,
                                  int *outX, int *outY, int *outZ) {
  if (outX)
    *outX = x;
  if (outY)
    *outY = y;
  if (outZ)
    *outZ = z;
  if (!world)
    return false;
  int cx, cy, cz;
  int32_t formed = 0;
  int ctrlHasMarkers = 0;
  if (!World_BlockStateReadController(world, x, y, z, &cx, &cy, &cz, NULL,
                                      &formed, &ctrlHasMarkers))
    return false;
  if (cx == x && cy == y && cz == z)
    return false;
  BlockId ctrlBid = (BlockId)World_GetBlock(world, cx, cy, cz);
  if (ctrlBid == BLOCK_AIR)
    return false;
  if (ctrlHasMarkers)
    return false;
  if (formed == 0)
    return false;
  if (outX)
    *outX = cx;
  if (outY)
    *outY = cy;
  if (outZ)
    *outZ = cz;
  return true;
}

bool World_SetBlockController(struct World *world, int x, int y, int z, int cx,
                              int cy, int cz) {
  if (!world)
    return false;
  if (cx == x && cy == y && cz == z)
    return false;
  if ((BlockId)World_GetBlock(world, x, y, z) == BLOCK_AIR)
    return false;
  BlockId ctrlBid = (BlockId)World_GetBlock(world, cx, cy, cz);
  if (ctrlBid == BLOCK_AIR)
    return false;
  BlockState *st = World_EnsureBlockState(world, x, y, z);
  if (!st)
    return false;
  bool ok = BlockState_SetInt(st, BLOCK_CTRL_X_KEY, (int32_t)cx);
  ok = BlockState_SetInt(st, BLOCK_CTRL_Y_KEY, (int32_t)cy) && ok;
  ok = BlockState_SetInt(st, BLOCK_CTRL_Z_KEY, (int32_t)cz) && ok;
  if (ok)
    World_MarkDirty(world, x, y, z);
  return ok;
}

bool World_ClearBlockController(struct World *world, int x, int y, int z) {
  if (!world)
    return false;
  BlockState *st = World_GetBlockState(world, x, y, z);
  if (!st)
    return true;
  bool ok = BlockState_Clear(st, BLOCK_CTRL_X_KEY);
  ok = BlockState_Clear(st, BLOCK_CTRL_Y_KEY) && ok;
  ok = BlockState_Clear(st, BLOCK_CTRL_Z_KEY) && ok;
  BlockState_Clear(st, BLOCK_CTRL_ID_KEY);
  if (ok)
    World_MarkDirty(world, x, y, z);
  return ok;
}

static bool CapCtx_Init(struct World *world, int x, int y, int z, CapCtx *out) {
  if (out)
    *out = (CapCtx){0};
  if (!world || !out)
    return false;
  out->world = world;
  out->x = x;
  out->y = y;
  out->z = z;
  out->bid = (BlockId)World_GetBlock(world, x, y, z);
  if (out->bid == BLOCK_AIR)
    return false;
  out->bt = Block_GetType(out->bid);
  out->m = Block_GetMachineDef(out->bid);
  out->origBusKind = out->bt != NULL ? out->bt->busKind : BUS_NONE;
  out->facing =
      (BlockFacing)BlockFacing_Normalize(World_GetBlockFacing(world, x, y, z));
  int cx, cy, cz;
  if (out->origBusKind == BUS_NONE &&
      World_ResolveBlockController(world, x, y, z, &cx, &cy, &cz)) {
    out->x = cx;
    out->y = cy;
    out->z = cz;
    out->bid = (BlockId)World_GetBlock(world, cx, cy, cz);
    out->bt = Block_GetType(out->bid);
    out->m = Block_GetMachineDef(out->bid);
    out->facing = (BlockFacing)BlockFacing_Normalize(
        World_GetBlockFacing(world, cx, cy, cz));
  }
  return true;
}

static BlockDir CapLocalSide(const CapCtx *ctx, BlockDir worldSide) {
  return BlockDir_WorldToLocal(worldSide,
                               ctx ? ctx->facing : BLOCK_FACING_NEG_Z);
}

static bool CapCtx_PortsAllowed(const CapCtx *ctx) {
  return ctx->m == NULL || ctx->m->multiblock == NULL ||
         ctx->origBusKind != BUS_NONE;
}

static const BlockFluidPort *BlockFluidPortFor(const CapCtx *ctx, int tank) {
  if (ctx == NULL || ctx->bt == NULL)
    return NULL;
  for (int i = 0; i < ctx->bt->fluidPortCount; i++)
    if (ctx->bt->fluidPorts[i].tank == tank)
      return &ctx->bt->fluidPorts[i];
  return NULL;
}

static const BlockEnergyPort *BlockEnergyPortFor(const CapCtx *ctx,
                                                 int storage) {
  if (ctx == NULL || ctx->bt == NULL)
    return NULL;
  for (int i = 0; i < ctx->bt->energyPortCount; i++)
    if (ctx->bt->energyPorts[i].storage == storage)
      return &ctx->bt->energyPorts[i];
  return NULL;
}

static bool FluidPortAllowsSide(const CapCtx *ctx, int tank,
                                BlockDir worldSide) {
  if (!ctx || worldSide < 0 || worldSide >= BLOCK_DIR_COUNT)
    return false;
  BlockDir side = CapLocalSide(ctx, worldSide);
  if (ctx->m != NULL) {
    if (tank < 0 || tank >= ctx->m->fluidTankCount)
      return false;
    return BlockSide_Has(ctx->m->fluidTanks[tank].sides, side);
  }
  const BlockFluidPort *port = BlockFluidPortFor(ctx, tank);
  return port != NULL && BlockSide_Has(port->sides, side);
}

static bool EnergyPortAllowsSide(const CapCtx *ctx, int storage,
                                 BlockDir worldSide) {
  if (!ctx || worldSide < 0 || worldSide >= BLOCK_DIR_COUNT)
    return false;
  BlockDir side = CapLocalSide(ctx, worldSide);
  if (ctx->m != NULL) {
    if (storage < 0 || storage >= ctx->m->energyStorageCount)
      return false;
    return BlockSide_Has(ctx->m->energyStorages[storage].sides, side);
  }
  const BlockEnergyPort *port = BlockEnergyPortFor(ctx, storage);
  return port != NULL && BlockSide_Has(port->sides, side);
}

static bool EnergyCanReceive(const CapCtx *ctx, int storage) {
  if (!ctx)
    return false;
  if (ctx->m != NULL) {
    if (storage < 0 || storage >= ctx->m->energyStorageCount)
      return false;
    return ctx->m->energyStorages[storage].input;
  }
  const BlockEnergyPort *port = BlockEnergyPortFor(ctx, storage);
  return port != NULL && port->canReceive;
}

static bool EnergyCanExtract(const CapCtx *ctx, int storage) {
  if (!ctx)
    return false;
  if (ctx->m != NULL) {
    if (storage < 0 || storage >= ctx->m->energyStorageCount)
      return false;
    return ctx->m->energyStorages[storage].output;
  }
  const BlockEnergyPort *port = BlockEnergyPortFor(ctx, storage);
  return port != NULL && port->canExtract;
}

bool World_GetFluidCapability(struct World *world, int x, int y, int z,
                              FluidCapability *out) {
  if (out)
    *out = (FluidCapability){0};
  CapCtx ctx;
  if (!out || !CapCtx_Init(world, x, y, z, &ctx))
    return false;
  if (!CapCtx_PortsAllowed(&ctx))
    return false;
  int count =
      ctx.m ? ctx.m->fluidTankCount : (ctx.bt ? ctx.bt->fluidPortCount : 0);
  if (count <= 0)
    return false;
  if (ctx.m == NULL && count > BLOCK_FLUID_TANKS_MAX)
    count = BLOCK_FLUID_TANKS_MAX;
  *out = (FluidCapability){world, ctx.x, ctx.y, ctx.z, count};
  return true;
}

bool World_GetItemCapability(struct World *world, int x, int y, int z,
                             ItemCapability *out) {
  if (out)
    *out = (ItemCapability){0};
  CapCtx ctx;
  if (!out || !CapCtx_Init(world, x, y, z, &ctx))
    return false;
  if (!CapCtx_PortsAllowed(&ctx))
    return false;
  int count = ctx.m ? ctx.m->slotCount
                    : World_BlockStateSlotCount(world, ctx.x, ctx.y, ctx.z);
  if (count <= 0)
    return false;
  *out = (ItemCapability){world, ctx.x, ctx.y, ctx.z, count};
  return true;
}

bool World_GetEnergyCapability(struct World *world, int x, int y, int z,
                               EnergyCapability *out) {
  if (out)
    *out = (EnergyCapability){0};
  CapCtx ctx;
  if (!out || !CapCtx_Init(world, x, y, z, &ctx))
    return false;
  if (!CapCtx_PortsAllowed(&ctx))
    return false;
  int count = ctx.m ? ctx.m->energyStorageCount
                    : (ctx.bt ? ctx.bt->energyPortCount : 0);
  if (count <= 0)
    return false;
  if (ctx.m == NULL && count > BLOCK_ENERGY_STORAGES_MAX)
    count = BLOCK_ENERGY_STORAGES_MAX;
  *out = (EnergyCapability){world, ctx.x, ctx.y, ctx.z, count};
  return true;
}

bool World_BlockMaybeHasCapability(struct World *world, int x, int y, int z,
                                   CapabilityKind kind) {
  if (!world || y < WORLD_HEIGHT_BASE || y >= WORLD_HEIGHT_BASE + WORLD_HEIGHT)
    return false;
  BlockId bid = (BlockId)World_GetBlock(world, x, y, z);
  if (bid == BLOCK_AIR)
    return false;
  BlockType *bt = Block_GetType(bid);
  const MachineDef *m = Block_GetMachineDef(bid);
  uint32_t mask = Block_GetConnectKindMask(bid);
  switch (kind) {
  case CAP_ITEM:
    if (m != NULL && m->slotCount > 0)
      return true;
    if (mask & CONNECT_KIND_MASK(CAP_ITEM))
      return true;
    break;
  case CAP_FLUID:
    if (m != NULL && m->fluidTankCount > 0)
      return true;
    if (bt != NULL && bt->fluidPortCount > 0)
      return true;
    if (mask & CONNECT_KIND_MASK(CAP_FLUID))
      return true;
    break;
  case CAP_ENERGY:
    if (m != NULL && m->energyStorageCount > 0)
      return true;
    if (bt != NULL && bt->energyPortCount > 0)
      return true;
    if (mask & CONNECT_KIND_MASK(CAP_ENERGY))
      return true;
    break;
  default:
    return false;
  }
  int cx, cy, cz;
  if (World_GetBlockController(world, x, y, z, &cx, &cy, &cz))
    return true;
  if (kind == CAP_ITEM)
    return World_BlockStateSlotCount(world, x, y, z) > 0;
  return false;
}

bool World_GetFluidCapabilityOnSide(struct World *world, int x, int y, int z,
                                    BlockDir side, FluidCapability *out) {
  if (out)
    *out = (FluidCapability){0};
  if (!out)
    return false;
  CapCtx ctx;
  if (!CapCtx_Init(world, x, y, z, &ctx))
    return false;
  if (!CapCtx_PortsAllowed(&ctx))
    return false;
  int count =
      ctx.m ? ctx.m->fluidTankCount : (ctx.bt ? ctx.bt->fluidPortCount : 0);
  if (count <= 0)
    return false;
  if (ctx.m == NULL && count > BLOCK_FLUID_TANKS_MAX)
    count = BLOCK_FLUID_TANKS_MAX;
  for (int t = 0; t < count; t++) {
    if (FluidPortAllowsSide(&ctx, t, side)) {
      *out = (FluidCapability){world, ctx.x, ctx.y, ctx.z, count};
      return true;
    }
  }
  return false;
}

static bool ItemPortAllowsSide(const CapCtx *ctx, int slot,
                               BlockDir worldSide) {
  if (!ctx || worldSide < 0 || worldSide >= BLOCK_DIR_COUNT)
    return false;
  BlockDir side = CapLocalSide(ctx, worldSide);
  if (ctx->m != NULL) {
    if (slot < 0 || slot >= ctx->m->slotCount)
      return false;
    return BlockSide_Has(ctx->m->slots[slot].sides, side);
  }
  return true;
}

bool World_GetItemCapabilityOnSide(struct World *world, int x, int y, int z,
                                   BlockDir side, ItemCapability *out) {
  if (out)
    *out = (ItemCapability){0};
  if (!out)
    return false;
  CapCtx ctx;
  if (!CapCtx_Init(world, x, y, z, &ctx))
    return false;
  if (!CapCtx_PortsAllowed(&ctx))
    return false;
  int count = ctx.m ? ctx.m->slotCount
                    : World_BlockStateSlotCount(world, ctx.x, ctx.y, ctx.z);
  if (count <= 0)
    return false;
  for (int t = 0; t < count; t++) {
    if (ItemPortAllowsSide(&ctx, t, side)) {
      *out = (ItemCapability){world, ctx.x, ctx.y, ctx.z, count};
      return true;
    }
  }
  return false;
}

bool World_GetEnergyCapabilityOnSide(struct World *world, int x, int y, int z,
                                     BlockDir side, EnergyCapability *out) {
  if (out)
    *out = (EnergyCapability){0};
  if (!out)
    return false;
  CapCtx ctx;
  if (!CapCtx_Init(world, x, y, z, &ctx))
    return false;
  if (!CapCtx_PortsAllowed(&ctx))
    return false;
  int count = ctx.m ? ctx.m->energyStorageCount
                    : (ctx.bt ? ctx.bt->energyPortCount : 0);
  if (count <= 0)
    return false;
  if (ctx.m == NULL && count > BLOCK_ENERGY_STORAGES_MAX)
    count = BLOCK_ENERGY_STORAGES_MAX;
  for (int s = 0; s < count; s++) {
    if (EnergyPortAllowsSide(&ctx, s, side)) {
      *out = (EnergyCapability){world, ctx.x, ctx.y, ctx.z, count};
      return true;
    }
  }
  return false;
}

int FluidCap_TankCount(const FluidCapability *cap) {
  return cap ? cap->tankCount : 0;
}

bool FluidCap_Ensure(const FluidCapability *cap, int count) {
  return cap && cap->world &&
         World_BlockStateEnsureFluids(cap->world, cap->x, cap->y, cap->z,
                                      count);
}

bool FluidCap_Get(const FluidCapability *cap, int tank, FluidStack *out,
                  U128 *capacity) {
  return cap && cap->world &&
         World_BlockStateGetFluid(cap->world, cap->x, cap->y, cap->z, tank, out,
                                  capacity);
}

bool FluidCap_Set(const FluidCapability *cap, int tank, FluidId id, U128 amount,
                  U128 capacity) {
  return cap && cap->world &&
         World_BlockStateSetFluid(cap->world, cap->x, cap->y, cap->z, tank, id,
                                  amount, capacity);
}

static bool FluidTankAccepts(const CapCtx *ctx, int tank, FluidId id);

U128 FluidCap_Add(const FluidCapability *cap, int tank, FluidId id,
                  U128 amount) {
  if (!cap || !cap->world)
    return 0;
  CapCtx ctx;
  if (!CapCtx_Init(cap->world, cap->x, cap->y, cap->z, &ctx))
    return 0;
  if (!FluidTankAccepts(&ctx, tank, id))
    return 0;
  return World_BlockStateAddFluid(cap->world, cap->x, cap->y, cap->z, tank, id,
                                  amount);
}

U128 FluidCap_Remove(const FluidCapability *cap, int tank, FluidId id,
                     U128 amount) {
  return cap && cap->world
             ? World_BlockStateRemoveFluid(cap->world, cap->x, cap->y, cap->z,
                                           tank, id, amount)
             : 0;
}

static bool FluidTankAccepts(const CapCtx *ctx, int tank, FluidId id) {
  if (ctx == NULL || ctx->bt == NULL || ctx->m != NULL)
    return true;
  for (int i = 0; i < ctx->bt->fluidPortCount; i++) {
    if (ctx->bt->fluidPorts[i].tank != tank)
      continue;
    BlockFluidAcceptFn fn = ctx->bt->fluidPorts[i].accept;
    if (fn != NULL)
      return fn(ctx->world, ctx->x, ctx->y, ctx->z, tank, id);
  }
  return true;
}

static bool FluidTankCanFill(const CapCtx *ctx, int tank) {
  if (ctx == NULL)
    return false;
  if (ctx->m != NULL)
    return tank >= 0 && tank < ctx->m->fluidTankCount &&
           ctx->m->fluidTanks[tank].input;
  const BlockFluidPort *port = BlockFluidPortFor(ctx, tank);
  return port != NULL && port->canFill;
}

static bool FluidTankCanDrain(const CapCtx *ctx, int tank) {
  if (ctx == NULL)
    return false;
  if (ctx->m != NULL)
    return tank >= 0 && tank < ctx->m->fluidTankCount &&
           ctx->m->fluidTanks[tank].output;
  const BlockFluidPort *port = BlockFluidPortFor(ctx, tank);
  return port != NULL && port->canDrain;
}

static const char *FluidTankTag(const CapCtx *ctx, int tank) {
  if (ctx == NULL)
    return NULL;
  if (ctx->m != NULL)
    return tank >= 0 && tank < ctx->m->fluidTankCount
               ? ctx->m->fluidTanks[tank].fluidTag
               : NULL;
  const BlockFluidPort *port = BlockFluidPortFor(ctx, tank);
  return port != NULL ? port->fluidTag : NULL;
}

static U128 FluidTransferWithCtx(const CapCtx *srcCtx,
                                 const FluidCapability *src, int srcTank,
                                 const CapCtx *dstCtx,
                                 const FluidCapability *dst, int dstTank,
                                 U128 amount, BlockDir srcSide,
                                 BlockDir dstSide) {
  if (!FluidPortAllowsSide(srcCtx, srcTank, srcSide))
    return 0;
  if (!FluidPortAllowsSide(dstCtx, dstTank, dstSide))
    return 0;
  if (!FluidTankCanDrain(srcCtx, srcTank))
    return 0;
  if (!FluidTankCanFill(dstCtx, dstTank))
    return 0;
  FluidStack ss = {0};
  U128 scap = 0;
  if (!FluidCap_Get(src, srcTank, &ss, &scap) || ss.amount == 0 ||
      ss.id == FLUID_NONE)
    return 0;
  if (!FluidTankAccepts(dstCtx, dstTank, ss.id))
    return 0;
  const char *fluidTag = FluidTankTag(dstCtx, dstTank);
  if (fluidTag != NULL) {
    const char *fluidName = Fluid_Get(ss.id)->name;
    if (fluidName == NULL || strcmp(fluidName, fluidTag) != 0)
      return 0;
  }
  FluidStack ds = {0};
  U128 dcap = 0;
  if (!FluidCap_Get(dst, dstTank, &ds, &dcap) || dcap == 0)
    return 0;
  if (ds.amount > 0 && ds.id != ss.id)
    return 0;
  U128 space = dcap > ds.amount ? dcap - ds.amount : 0;
  U128 move = amount < ss.amount ? amount : ss.amount;
  if (move > space)
    move = space;
  if (move == 0)
    return 0;
  U128 removed = FluidCap_Remove(src, srcTank, ss.id, move);
  U128 added = FluidCap_Add(dst, dstTank, ss.id, removed);
  if (added < removed)
    FluidCap_Add(src, srcTank, ss.id, removed - added);
  return added;
}

U128 FluidCap_DrainInto(const FluidCapability *cap, int tank, FluidStack *dst,
                        U128 dstCapacity, U128 max) {
  if (cap == NULL || dst == NULL || max == 0)
    return 0;
  FluidStack cur = {0};
  U128 tankCap = 0;
  if (!FluidCap_Get(cap, tank, &cur, &tankCap) || cur.id == FLUID_NONE ||
      cur.amount == 0)
    return 0;
  if (dst->id != FLUID_NONE && dst->id != cur.id)
    return 0;
  U128 space = dstCapacity > dst->amount ? dstCapacity - dst->amount : 0;
  if (space > max)
    space = max;
  if (space == 0)
    return 0;
  U128 moved = FluidCap_Remove(cap, tank, cur.id, space);
  if (moved > 0) {
    dst->id = cur.id;
    dst->amount += moved;
  }
  return moved;
}

U128 FluidCap_FillFrom(const FluidCapability *cap, int tank, FluidStack *src,
                       U128 max) {
  if (cap == NULL || src == NULL || src->id == FLUID_NONE || src->amount == 0 ||
      max == 0)
    return 0;
  U128 want = src->amount < max ? src->amount : max;
  U128 moved = FluidCap_Add(cap, tank, src->id, want);
  if (moved > 0) {
    src->amount -= moved;
    if (src->amount == 0)
      src->id = FLUID_NONE;
  }
  return moved;
}

U128 FluidCap_TransferOnSide(const FluidCapability *src, int srcTank,
                             const FluidCapability *dst, int dstTank,
                             U128 amount, BlockDir srcSide, BlockDir dstSide) {
  if (!src || !dst || !src->world || src->world != dst->world || amount == 0)
    return 0;
  if (srcSide < 0 || srcSide >= BLOCK_DIR_COUNT || dstSide < 0 ||
      dstSide >= BLOCK_DIR_COUNT)
    return 0;
  FluidStack peek = {0};
  U128 peekCap = 0;
  if (!FluidCap_Get(src, srcTank, &peek, &peekCap) || peek.amount == 0 ||
      peek.id == FLUID_NONE)
    return 0;
  CapCtx srcCtx, dstCtx;
  if (!CapCtx_Init(src->world, src->x, src->y, src->z, &srcCtx))
    return 0;
  if (!CapCtx_Init(dst->world, dst->x, dst->y, dst->z, &dstCtx))
    return 0;
  return FluidTransferWithCtx(&srcCtx, src, srcTank, &dstCtx, dst, dstTank,
                              amount, srcSide, dstSide);
}

bool FluidCap_TankAllowsSide(const FluidCapability *cap, int tank,
                             BlockDir side) {
  CapCtx ctx;
  if (!cap || !CapCtx_Init(cap->world, cap->x, cap->y, cap->z, &ctx))
    return false;
  return FluidPortAllowsSide(&ctx, tank, side);
}

int ItemCap_SlotCount(const ItemCapability *cap) {
  return cap ? cap->slotCount : 0;
}

bool ItemSlotExtractable(World *world, int x, int y, int z, int slot) {
  BlockId id = (BlockId)World_GetBlock(world, x, y, z);
  BlockType *bt = Block_GetType(id);
  const MachineDef *m = Block_GetMachineDef(id);
  if (Block_IsAnyBus(bt))
    return Block_ActsAsBusKind(bt, BUS_ITEM_OUTPUT);
  if (m == NULL || m->tickFn == NULL)
    return true;
  return slot >= 0 && slot < m->slotCount &&
         m->slots[slot].role == MACHINE_SLOT_OUTPUT;
}

bool ItemCap_Ensure(const ItemCapability *cap, int count) {
  return cap && cap->world &&
         World_BlockStateEnsureSlots(cap->world, cap->x, cap->y, cap->z, count);
}

bool ItemCap_Get(const ItemCapability *cap, int slot, ItemStack *out) {
  return cap && cap->world &&
         World_BlockStateGetSlot(cap->world, cap->x, cap->y, cap->z, slot, out);
}

bool ItemCap_Set(const ItemCapability *cap, int slot, ItemStack stack) {
  return cap && cap->world &&
         World_BlockStateSetSlot(cap->world, cap->x, cap->y, cap->z, slot,
                                 stack);
}

U128 ItemCap_TransferOnSide(const ItemCapability *src, int srcSlot,
                            const ItemCapability *dst, int dstSlot,
                            U128 maxAmount, BlockDir srcSide,
                            BlockDir dstSide) {
  if (!src || !dst || !src->world || src->world != dst->world || maxAmount == 0)
    return 0;
  if (srcSide < 0 || srcSide >= BLOCK_DIR_COUNT || dstSide < 0 ||
      dstSide >= BLOCK_DIR_COUNT)
    return 0;
  ItemStack ss = {0}, ds = {0};
  if (!ItemCap_Get(src, srcSlot, &ss) || ss.count == 0 || ss.id == ITEM_NONE)
    return 0;
  CapCtx srcCtx, dstCtx;
  if (!CapCtx_Init(src->world, src->x, src->y, src->z, &srcCtx))
    return 0;
  if (!CapCtx_Init(dst->world, dst->x, dst->y, dst->z, &dstCtx))
    return 0;
  if (!ItemPortAllowsSide(&srcCtx, srcSlot, srcSide))
    return 0;
  if (!ItemPortAllowsSide(&dstCtx, dstSlot, dstSide))
    return 0;
  if (!ItemCap_Get(dst, dstSlot, &ds)) {
    if (!ItemCap_Ensure(dst, dstSlot + 1))
      return 0;
    if (!ItemCap_Get(dst, dstSlot, &ds))
      return 0;
  }
  if (!ItemStack_CanMergeStack(&ds, &ss))
    return 0;
  uint32_t maxStack = (uint32_t)ItemStack_Max(ss.id);
  if (maxStack == 0)
    return 0;
  U128 space = (U128)maxStack > ds.count ? (U128)maxStack - ds.count : 0;
  U128 move = ss.count < maxAmount ? ss.count : maxAmount;
  if (move > space)
    move = space;
  if (move == 0)
    return 0;
  if (dstCtx.m != NULL && !Machine_SlotAccept(dstCtx.m, dstSlot, ss.id, move))
    return 0;
  ItemStack_MergeStack(&ds, &ss, move);
  ItemCap_Set(dst, dstSlot, ds);
  ItemCap_Set(src, srcSlot, ss);
  return move;
}

int EnergyCap_StorageCount(const EnergyCapability *cap) {
  return cap ? cap->storageCount : 0;
}

bool EnergyCap_Ensure(const EnergyCapability *cap, int count) {
  return cap && cap->world &&
         World_BlockStateEnsureEnergy(cap->world, cap->x, cap->y, cap->z,
                                      count);
}

bool EnergyCap_Get(const EnergyCapability *cap, int storage, U128 *amount,
                   U128 *capacity) {
  if (amount)
    *amount = 0;
  if (capacity)
    *capacity = 0;
  return cap && cap->world &&
         World_BlockStateGetEnergy(cap->world, cap->x, cap->y, cap->z, storage,
                                   amount, capacity);
}

bool EnergyCap_Set(const EnergyCapability *cap, int storage, U128 amount,
                   U128 capacity) {
  return cap && cap->world &&
         World_BlockStateSetEnergy(cap->world, cap->x, cap->y, cap->z, storage,
                                   amount, capacity);
}

bool EnergyCap_SetEx(const EnergyCapability *cap, int storage, U128 amount,
                     U128 capacity, U128 maxReceive, U128 maxExtract) {
  return cap && cap->world &&
         World_BlockStateSetEnergyEx(cap->world, cap->x, cap->y, cap->z,
                                     storage, amount, capacity, maxReceive,
                                     maxExtract);
}

U128 EnergyCap_Add(const EnergyCapability *cap, int storage, U128 amount) {
  CapCtx ctx;
  if (!cap || !CapCtx_Init(cap->world, cap->x, cap->y, cap->z, &ctx))
    return 0;
  if (!EnergyCanReceive(&ctx, storage))
    return 0;
  return World_BlockStateAddEnergy(cap->world, cap->x, cap->y, cap->z, storage,
                                   amount);
}

U128 EnergyCap_Remove(const EnergyCapability *cap, int storage, U128 amount) {
  CapCtx ctx;
  if (!cap || !CapCtx_Init(cap->world, cap->x, cap->y, cap->z, &ctx))
    return 0;
  if (!EnergyCanExtract(&ctx, storage))
    return 0;
  return World_BlockStateRemoveEnergy(cap->world, cap->x, cap->y, cap->z,
                                      storage, amount);
}

U128 EnergyCap_Transfer(const EnergyCapability *src, int srcStorage,
                        const EnergyCapability *dst, int dstStorage,
                        U128 amount) {
  if (!src || !dst || !src->world || src->world != dst->world)
    return 0;
  return World_BlockStateTransferEnergy(src->world, src->x, src->y, src->z,
                                        srcStorage, dst->x, dst->y, dst->z,
                                        dstStorage, amount);
}

static U128 EnergyTransferWithCtx(const CapCtx *srcCtx,
                                  const EnergyCapability *src, int srcStorage,
                                  const CapCtx *dstCtx,
                                  const EnergyCapability *dst, int dstStorage,
                                  U128 amount, BlockDir srcSide,
                                  BlockDir dstSide) {
  if (!EnergyPortAllowsSide(srcCtx, srcStorage, srcSide) ||
      !EnergyPortAllowsSide(dstCtx, dstStorage, dstSide))
    return 0;
  if (!EnergyCanExtract(srcCtx, srcStorage) ||
      !EnergyCanReceive(dstCtx, dstStorage))
    return 0;
  return World_BlockStateTransferEnergy(src->world, src->x, src->y, src->z,
                                        srcStorage, dst->x, dst->y, dst->z,
                                        dstStorage, amount);
}

static U128 EnergyCapTransferOnSideImpl(const EnergyCapability *src,
                                        int srcStorage,
                                        const EnergyCapability *dst,
                                        int dstStorage, U128 amount,
                                        BlockDir srcSide, BlockDir dstSide,
                                        uint32_t srcBurst, uint32_t dstBurst) {
  if (!src || !dst || !src->world || src->world != dst->world)
    return 0;
  if (amount == 0)
    return 0;
  if (srcSide < 0 || srcSide >= BLOCK_DIR_COUNT || dstSide < 0 ||
      dstSide >= BLOCK_DIR_COUNT)
    return 0;
  U128 peekAmt = 0, peekCap = 0;
  if (!EnergyCap_Get(src, srcStorage, &peekAmt, &peekCap) || peekAmt == 0)
    return 0;
  CapCtx srcCtx, dstCtx;
  if (!CapCtx_Init(src->world, src->x, src->y, src->z, &srcCtx))
    return 0;
  if (!CapCtx_Init(dst->world, dst->x, dst->y, dst->z, &dstCtx))
    return 0;
  if (!EnergyPortAllowsSide(&srcCtx, srcStorage, srcSide) ||
      !EnergyPortAllowsSide(&dstCtx, dstStorage, dstSide))
    return 0;
  if (!EnergyCanExtract(&srcCtx, srcStorage) ||
      !EnergyCanReceive(&dstCtx, dstStorage))
    return 0;
  return World_BlockStateTransferEnergyBurst(
      src->world, src->x, src->y, src->z, srcStorage, dst->x, dst->y, dst->z,
      dstStorage, amount, srcBurst, dstBurst);
}

U128 EnergyCap_TransferOnSide(const EnergyCapability *src, int srcStorage,
                              const EnergyCapability *dst, int dstStorage,
                              U128 amount, BlockDir srcSide, BlockDir dstSide) {
  return EnergyCapTransferOnSideImpl(src, srcStorage, dst, dstStorage, amount,
                                     srcSide, dstSide, 1, 1);
}

U128 EnergyCap_TransferOnSideBurst(const EnergyCapability *src, int srcStorage,
                                   const EnergyCapability *dst, int dstStorage,
                                   U128 amount, BlockDir srcSide,
                                   BlockDir dstSide, uint32_t srcBurst,
                                   uint32_t dstBurst) {
  return EnergyCapTransferOnSideImpl(src, srcStorage, dst, dstStorage, amount,
                                     srcSide, dstSide, srcBurst, dstBurst);
}

U128 EnergyCap_PushToNeighbors(const EnergyCapability *src, int srcStorage,
                               U128 amount) {
  if (!src || !src->world || amount == 0)
    return 0;
  CapCtx srcCtx;
  if (!CapCtx_Init(src->world, src->x, src->y, src->z, &srcCtx))
    return 0;
  U128 total = 0;
  for (BlockDir dir = BLOCK_DIR_NEG_Y; dir < BLOCK_DIR_COUNT; dir++) {
    int dx, dy, dz;
    BlockDir_Delta(dir, &dx, &dy, &dz);
    EnergyCapability dst;
    if (!World_GetEnergyCapability(src->world, src->x + dx, src->y + dy,
                                   src->z + dz, &dst))
      continue;
    CapCtx dstCtx;
    if (!CapCtx_Init(dst.world, dst.x, dst.y, dst.z, &dstCtx))
      continue;
    for (int ds = 0; ds < dst.storageCount; ds++)
      total += EnergyTransferWithCtx(&srcCtx, src, srcStorage, &dstCtx, &dst,
                                     ds, amount, dir, BlockDir_Opposite(dir));
  }
  return total;
}

U128 FluidCap_PushToNeighbors(const FluidCapability *src, int srcTank,
                              U128 amount) {
  if (!src || !src->world || amount == 0)
    return 0;
  CapCtx srcCtx;
  if (!CapCtx_Init(src->world, src->x, src->y, src->z, &srcCtx))
    return 0;
  U128 total = 0;
  for (BlockDir dir = BLOCK_DIR_NEG_Y; dir < BLOCK_DIR_COUNT; dir++) {
    int dx, dy, dz;
    BlockDir_Delta(dir, &dx, &dy, &dz);
    FluidCapability dst;
    if (!World_GetFluidCapability(src->world, src->x + dx, src->y + dy,
                                  src->z + dz, &dst))
      continue;
    CapCtx dstCtx;
    if (!CapCtx_Init(dst.world, dst.x, dst.y, dst.z, &dstCtx))
      continue;
    for (int ds = 0; ds < dst.tankCount; ds++)
      total += FluidTransferWithCtx(&srcCtx, src, srcTank, &dstCtx, &dst, ds,
                                    amount, dir, BlockDir_Opposite(dir));
  }
  return total;
}

bool EnergyCap_StorageCanReceive(const EnergyCapability *cap, int storage) {
  CapCtx ctx;
  if (!cap || !CapCtx_Init(cap->world, cap->x, cap->y, cap->z, &ctx))
    return false;
  return EnergyCanReceive(&ctx, storage);
}

bool EnergyCap_StorageCanExtract(const EnergyCapability *cap, int storage) {
  CapCtx ctx;
  if (!cap || !CapCtx_Init(cap->world, cap->x, cap->y, cap->z, &ctx))
    return false;
  return EnergyCanExtract(&ctx, storage);
}

bool EnergyCap_StorageSideChecks(const EnergyCapability *cap, int storage,
                                 BlockDir side, bool *allowsSide,
                                 bool *canReceive, bool *canExtract) {
  if (allowsSide)
    *allowsSide = false;
  if (canReceive)
    *canReceive = false;
  if (canExtract)
    *canExtract = false;
  CapCtx ctx;
  if (!cap || !CapCtx_Init(cap->world, cap->x, cap->y, cap->z, &ctx))
    return false;
  if (allowsSide)
    *allowsSide = EnergyPortAllowsSide(&ctx, storage, side);
  if (canReceive)
    *canReceive = EnergyCanReceive(&ctx, storage);
  if (canExtract)
    *canExtract = EnergyCanExtract(&ctx, storage);
  return true;
}

bool EnergyCap_StorageAllowsSide(const EnergyCapability *cap, int storage,
                                 BlockDir side) {
  CapCtx ctx;
  if (!cap || !CapCtx_Init(cap->world, cap->x, cap->y, cap->z, &ctx))
    return false;
  return EnergyPortAllowsSide(&ctx, storage, side);
}
