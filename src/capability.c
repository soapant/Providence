#include "capability.h"
#include "world.h"
#include "block.h"
#include "recipes.h"
#include <stdbool.h>

static BlockFacing CapFacing(struct World *world, int x, int y, int z) {
  return (BlockFacing)BlockFacing_Normalize(World_GetBlockFacing(world, x, y, z));
}

bool World_GetFluidCapability(struct World *world, int x, int y, int z, FluidCapability *out) {
  if (out) *out = (FluidCapability){0};
  if (!world || !out) return false;
  BlockId bid = (BlockId)World_GetBlock(world,x,y,z);
  if (bid == BLOCK_AIR) return false;
  BlockType *bt = Block_GetType(bid);
  const MachineDef *m = (bt && bt->machine) ? Machine_Find(bt->machine) : NULL;
  int count = m ? m->fluidTankCount : (bt ? bt->fluidPortCount : 0);
  if (count <= 0) return false;
  if (count > BLOCK_FLUID_TANKS_MAX) count = BLOCK_FLUID_TANKS_MAX;
  *out = (FluidCapability){world,x,y,z,count};
  return true;
}

bool World_GetItemCapability(struct World *world, int x, int y, int z, ItemCapability *out) {
  if (out) *out = (ItemCapability){0};
  if (!world || !out) return false;
  BlockId bid = (BlockId)World_GetBlock(world,x,y,z);
  if (bid == BLOCK_AIR) return false;
  BlockType *bt = Block_GetType(bid);
  const MachineDef *m = (bt && bt->machine) ? Machine_Find(bt->machine) : NULL;
  int count = m ? m->slotCount : World_BlockStateSlotCount(world,x,y,z);
  if (count <= 0) return false;
  *out = (ItemCapability){world,x,y,z,count};
  return true;
}

bool World_GetEnergyCapability(struct World *world, int x, int y, int z, EnergyCapability *out) {
  if (out) *out = (EnergyCapability){0};
  if (!world || !out) return false;
  BlockId bid = (BlockId)World_GetBlock(world,x,y,z);
  if (bid == BLOCK_AIR) return false;
  BlockType *bt = Block_GetType(bid);
  const MachineDef *m = (bt && bt->machine) ? Machine_Find(bt->machine) : NULL;
  int count = m ? m->energyStorageCount : (bt ? bt->energyPortCount : 0);
  if (count <= 0) return false;
  if (count > BLOCK_ENERGY_STORAGES_MAX) count = BLOCK_ENERGY_STORAGES_MAX;
  *out = (EnergyCapability){world,x,y,z,count};
  return true;
}

int FluidCap_TankCount(const FluidCapability *cap) { return cap ? cap->tankCount : 0; }
bool FluidCap_Ensure(const FluidCapability *cap, int count) { return cap && cap->world && World_BlockStateEnsureFluids(cap->world, cap->x,cap->y,cap->z,count); }
bool FluidCap_Get(const FluidCapability *cap, int tank, FluidStack *out, uint32_t *capacity) {
  return cap && cap->world && World_BlockStateGetFluid(cap->world, cap->x,cap->y,cap->z,tank,out,capacity);
}
bool FluidCap_Set(const FluidCapability *cap, int tank, FluidId id, uint32_t amount, uint32_t capacity) {
  return cap && cap->world && World_BlockStateSetFluid(cap->world, cap->x,cap->y,cap->z,tank,id,amount,capacity);
}
uint32_t FluidCap_Add(const FluidCapability *cap, int tank, FluidId id, uint32_t amount) {
  return cap && cap->world ? World_BlockStateAddFluid(cap->world, cap->x,cap->y,cap->z,tank,id,amount) : 0;
}
uint32_t FluidCap_Remove(const FluidCapability *cap, int tank, FluidId id, uint32_t amount) {
  return cap && cap->world ? World_BlockStateRemoveFluid(cap->world, cap->x,cap->y,cap->z,tank,id,amount) : 0;
}

int ItemCap_SlotCount(const ItemCapability *cap) { return cap ? cap->slotCount : 0; }
bool ItemCap_Ensure(const ItemCapability *cap, int count) { return cap && cap->world && World_BlockStateEnsureSlots(cap->world, cap->x,cap->y,cap->z,count); }
bool ItemCap_Get(const ItemCapability *cap, int slot, ItemStack *out) {
  return cap && cap->world && World_BlockStateGetSlot(cap->world, cap->x,cap->y,cap->z,slot,out);
}
bool ItemCap_Set(const ItemCapability *cap, int slot, ItemStack stack) {
  return cap && cap->world && World_BlockStateSetSlot(cap->world, cap->x,cap->y,cap->z,slot,stack);
}

int EnergyCap_StorageCount(const EnergyCapability *cap) { return cap ? cap->storageCount : 0; }
bool EnergyCap_Ensure(const EnergyCapability *cap, int count) { return cap && cap->world && World_BlockStateEnsureEnergy(cap->world, cap->x,cap->y,cap->z,count); }
bool EnergyCap_Get(const EnergyCapability *cap, int storage, uint64_t *amount, uint64_t *capacity) {
  if (amount) *amount = 0;
  if (capacity) *capacity = 0;
  return cap && cap->world && World_BlockStateGetEnergy(cap->world, cap->x,cap->y,cap->z,storage,amount,capacity);
}
static bool EnergyCanReceive(const BlockType *bt, const MachineDef *m, int storage) {
  if (m != NULL) {
    if (storage < 0 || storage >= m->energyStorageCount) return false;
    return m->energyStorages[storage].input;
  }
  if (bt == NULL) return false;
  for (int i = 0; i < bt->energyPortCount; i++) if (bt->energyPorts[i].storage == storage) return bt->energyPorts[i].canReceive;
  return false;
}

static bool EnergyCanExtract(const BlockType *bt, const MachineDef *m, int storage) {
  if (m != NULL) {
    if (storage < 0 || storage >= m->energyStorageCount) return false;
    return m->energyStorages[storage].output;
  }
  if (bt == NULL) return false;
  for (int i = 0; i < bt->energyPortCount; i++) if (bt->energyPorts[i].storage == storage) return bt->energyPorts[i].canExtract;
  return false;
}

uint64_t EnergyCap_Add(const EnergyCapability *cap, int storage, uint64_t amount) {
  if (!cap || !cap->world) return 0;
  BlockId bid = (BlockId)World_GetBlock(cap->world, cap->x, cap->y, cap->z);
  BlockType *bt = Block_GetType(bid);
  const MachineDef *m = (bt && bt->machine) ? Machine_Find(bt->machine) : NULL;
  if (!EnergyCanReceive(bt, m, storage)) return 0;
  return World_BlockStateAddEnergy(cap->world, cap->x,cap->y,cap->z,storage,amount);
}
uint64_t EnergyCap_Remove(const EnergyCapability *cap, int storage, uint64_t amount) {
  if (!cap || !cap->world) return 0;
  BlockId bid = (BlockId)World_GetBlock(cap->world, cap->x, cap->y, cap->z);
  BlockType *bt = Block_GetType(bid);
  const MachineDef *m = (bt && bt->machine) ? Machine_Find(bt->machine) : NULL;
  if (!EnergyCanExtract(bt, m, storage)) return 0;
  return World_BlockStateRemoveEnergy(cap->world, cap->x,cap->y,cap->z,storage,amount);
}
bool EnergyCap_Set(const EnergyCapability *cap, int storage, uint64_t amount, uint64_t capacity) {
  return cap && cap->world && World_BlockStateSetEnergy(cap->world, cap->x,cap->y,cap->z,storage,amount,capacity);
}
bool EnergyCap_SetEx(const EnergyCapability *cap, int storage, uint64_t amount, uint64_t capacity, uint64_t maxReceive, uint64_t maxExtract) {
  return cap && cap->world && World_BlockStateSetEnergyEx(cap->world, cap->x,cap->y,cap->z,storage,amount,capacity,maxReceive,maxExtract);
}
uint64_t EnergyCap_Transfer(const EnergyCapability *src, int srcStorage, const EnergyCapability *dst, int dstStorage, uint64_t amount) {
  if (!src || !dst || !src->world || src->world != dst->world) return 0;
  return World_BlockStateTransferEnergy(src->world, src->x,src->y,src->z,srcStorage, dst->x,dst->y,dst->z,dstStorage, amount);
}

static bool FluidPortAllowsSide(const BlockType *bt, const MachineDef *m, int tank, BlockDir side) {
  if (side < 0 || side >= BLOCK_DIR_COUNT) return false;
  if (m != NULL) {
    if (tank < 0 || tank >= m->fluidTankCount) return false;
    return BlockSide_Has(m->fluidTanks[tank].sides, side);
  }
  if (bt == NULL) return false;
  for (int i = 0; i < bt->fluidPortCount; i++) {
    if (bt->fluidPorts[i].tank == tank)
      return BlockSide_Has(bt->fluidPorts[i].sides, side);
  }
  return false;
}

static bool EnergyPortAllowsSide(const BlockType *bt, const MachineDef *m, int storage, BlockDir side) {
  if (side < 0 || side >= BLOCK_DIR_COUNT) return false;
  if (m != NULL) {
    if (storage < 0 || storage >= m->energyStorageCount) return false;
    return BlockSide_Has(m->energyStorages[storage].sides, side);
  }
  if (bt == NULL) return false;
  for (int i = 0; i < bt->energyPortCount; i++) {
    if (bt->energyPorts[i].storage == storage)
      return BlockSide_Has(bt->energyPorts[i].sides, side);
  }
  return false;
}


uint64_t EnergyCap_TransferOnSide(const EnergyCapability *src, int srcStorage, const EnergyCapability *dst, int dstStorage, uint64_t amount, BlockDir srcSide, BlockDir dstSide) {
  if (!src || !dst || !src->world || src->world != dst->world) return 0;
  if (amount == 0) return 0;
  if (srcSide < 0 || srcSide >= BLOCK_DIR_COUNT || dstSide < 0 || dstSide >= BLOCK_DIR_COUNT) return 0;
  BlockId sbid = (BlockId)World_GetBlock(src->world, src->x, src->y, src->z);
  BlockId dbid = (BlockId)World_GetBlock(dst->world, dst->x, dst->y, dst->z);
  BlockType *sbt = Block_GetType(sbid);
  BlockType *dbt = Block_GetType(dbid);
  const MachineDef *sm = (sbt && sbt->machine) ? Machine_Find(sbt->machine) : NULL;
  const MachineDef *dm = (dbt && dbt->machine) ? Machine_Find(dbt->machine) : NULL;
  BlockDir sLocal = BlockDir_WorldToLocal(srcSide, CapFacing(src->world, src->x, src->y, src->z));
  BlockDir dLocal = BlockDir_WorldToLocal(dstSide, CapFacing(dst->world, dst->x, dst->y, dst->z));
  if (!EnergyPortAllowsSide(sbt, sm, srcStorage, sLocal) || !EnergyPortAllowsSide(dbt, dm, dstStorage, dLocal)) return 0;
  if (!EnergyCanExtract(sbt, sm, srcStorage) || !EnergyCanReceive(dbt, dm, dstStorage)) return 0;
  return World_BlockStateTransferEnergy(src->world, src->x,src->y,src->z,srcStorage, dst->x,dst->y,dst->z,dstStorage, amount);
}

bool World_GetFluidCapabilityOnSide(struct World *world, int x, int y, int z, BlockDir side, FluidCapability *out) {
  if (!World_GetFluidCapability(world, x, y, z, out)) return false;
  BlockId bid = (BlockId)World_GetBlock(world,x,y,z);
  BlockType *bt = Block_GetType(bid);
  const MachineDef *m = (bt && bt->machine) ? Machine_Find(bt->machine) : NULL;
  BlockDir local = BlockDir_WorldToLocal(side, CapFacing(world,x,y,z));
  for (int t = 0; t < out->tankCount; t++) {
    if (FluidPortAllowsSide(bt, m, t, local)) return true;
  }
  *out = (FluidCapability){0};
  return false;
}

bool World_GetItemCapabilityOnSide(struct World *world, int x, int y, int z, BlockDir side, ItemCapability *out) {
  (void)side;
  return World_GetItemCapability(world, x, y, z, out);
}

bool World_GetEnergyCapabilityOnSide(struct World *world, int x, int y, int z, BlockDir side, EnergyCapability *out) {
  if (!World_GetEnergyCapability(world, x, y, z, out)) return false;
  BlockId bid = (BlockId)World_GetBlock(world,x,y,z);
  BlockType *bt = Block_GetType(bid);
  const MachineDef *m = (bt && bt->machine) ? Machine_Find(bt->machine) : NULL;
  BlockDir local = BlockDir_WorldToLocal(side, CapFacing(world,x,y,z));
  for (int s = 0; s < out->storageCount; s++) {
    if (EnergyPortAllowsSide(bt, m, s, local)) return true;
  }
  *out = (EnergyCapability){0};
  return false;
}

bool FluidCap_TankAllowsSide(const FluidCapability *cap, int tank, BlockDir side) {
  if (!cap || !cap->world) return false;
  BlockId bid = (BlockId)World_GetBlock(cap->world, cap->x, cap->y, cap->z);
  BlockType *bt = Block_GetType(bid);
  const MachineDef *m = (bt && bt->machine) ? Machine_Find(bt->machine) : NULL;
  BlockDir local = BlockDir_WorldToLocal(side, CapFacing(cap->world, cap->x, cap->y, cap->z));
  return FluidPortAllowsSide(bt, m, tank, local);
}

bool EnergyCap_StorageAllowsSide(const EnergyCapability *cap, int storage, BlockDir side) {
  if (!cap || !cap->world) return false;
  BlockId bid = (BlockId)World_GetBlock(cap->world, cap->x, cap->y, cap->z);
  BlockType *bt = Block_GetType(bid);
  const MachineDef *m = (bt && bt->machine) ? Machine_Find(bt->machine) : NULL;
  BlockDir local = BlockDir_WorldToLocal(side, CapFacing(cap->world, cap->x, cap->y, cap->z));
  return EnergyPortAllowsSide(bt, m, storage, local);
}
