#include "capability.h"
#include "world.h"
#include "block.h"
#include "recipes.h"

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
bool EnergyCap_Get(const EnergyCapability *cap, int storage, uint32_t *amount, uint32_t *capacity) {
  if (amount) *amount = 0;
  if (capacity) *capacity = 0;
  return cap && cap->world && World_BlockStateGetEnergy(cap->world, cap->x,cap->y,cap->z,storage,amount,capacity);
}
uint32_t EnergyCap_Add(const EnergyCapability *cap, int storage, uint32_t amount) {
  return cap && cap->world ? World_BlockStateAddEnergy(cap->world, cap->x,cap->y,cap->z,storage,amount) : 0;
}
uint32_t EnergyCap_Remove(const EnergyCapability *cap, int storage, uint32_t amount) {
  return cap && cap->world ? World_BlockStateRemoveEnergy(cap->world, cap->x,cap->y,cap->z,storage,amount) : 0;
}
bool EnergyCap_Set(const EnergyCapability *cap, int storage, uint32_t amount, uint32_t capacity) {
  return cap && cap->world && World_BlockStateSetEnergy(cap->world, cap->x,cap->y,cap->z,storage,amount,capacity);
}
