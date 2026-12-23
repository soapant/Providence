#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "items.h"
#include "fluids.h"
#include "block.h"

struct World;

typedef enum CapabilityKind {
  CAP_ITEM = 0,
  CAP_FLUID = 1,
  CAP_ENERGY = 2,
  CAP_COUNT
} CapabilityKind;

#define CONNECT_KIND_MASK(kind) (1u << (kind))

typedef struct FluidCapability {
  struct World *world;
  int x, y, z;
  int tankCount;
} FluidCapability;

typedef struct ItemCapability {
  struct World *world;
  int x, y, z;
  int slotCount;
} ItemCapability;

typedef struct EnergyCapability {
  struct World *world;
  int x, y, z;
  int storageCount;
} EnergyCapability;

bool World_GetFluidCapability(struct World *world, int x, int y, int z,
                              FluidCapability *out);
bool World_GetItemCapability(struct World *world, int x, int y, int z,
                             ItemCapability *out);
bool World_GetEnergyCapability(struct World *world, int x, int y, int z,
                               EnergyCapability *out);
/* Cheap pre-filter: can this block possibly expose the capability kind?
   One block read (+ controller-marker fallback) instead of a full
   CapCtx init. False positives are fine (callers still do the real
   capability resolution); false negatives would break transfers. */
bool World_BlockMaybeHasCapability(struct World *world, int x, int y, int z,
                                   CapabilityKind kind);
bool World_GetFluidCapabilityOnSide(struct World *world, int x, int y, int z,
                                    BlockDir side, FluidCapability *out);
bool World_GetItemCapabilityOnSide(struct World *world, int x, int y, int z,
                                   BlockDir side, ItemCapability *out);
bool World_GetEnergyCapabilityOnSide(struct World *world, int x, int y, int z,
                                     BlockDir side, EnergyCapability *out);
bool World_SetBlockController(struct World *world, int x, int y, int z, int cx,
                              int cy, int cz);
bool World_ClearBlockController(struct World *world, int x, int y, int z);
bool World_GetBlockController(struct World *world, int x, int y, int z,
                              int *outX, int *outY, int *outZ);
bool World_ResolveBlockController(struct World *world, int x, int y, int z,
                                  int *outX, int *outY, int *outZ);
bool FluidCap_TankAllowsSide(const FluidCapability *cap, int tank,
                             BlockDir side);
bool EnergyCap_StorageAllowsSide(const EnergyCapability *cap, int storage,
                                 BlockDir side);
bool EnergyCap_StorageCanReceive(const EnergyCapability *cap, int storage);
bool EnergyCap_StorageCanExtract(const EnergyCapability *cap, int storage);
bool EnergyCap_StorageSideChecks(const EnergyCapability *cap, int storage,
                                 BlockDir side, bool *allowsSide,
                                 bool *canReceive, bool *canExtract);

int FluidCap_TankCount(const FluidCapability *cap);
bool FluidCap_Ensure(const FluidCapability *cap, int count);
bool FluidCap_Get(const FluidCapability *cap, int tank, FluidStack *out,
                  uint32_t *capacity);
bool FluidCap_Set(const FluidCapability *cap, int tank, FluidId id,
                  uint32_t amount, uint32_t capacity);
uint32_t FluidCap_Add(const FluidCapability *cap, int tank, FluidId id,
                      uint32_t amount);
uint32_t FluidCap_Remove(const FluidCapability *cap, int tank, FluidId id,
                         uint32_t amount);
uint32_t FluidCap_DrainInto(const FluidCapability *cap, int tank,
                            FluidStack *dst, uint32_t dstCapacity,
                            uint32_t max);
uint32_t FluidCap_FillFrom(const FluidCapability *cap, int tank,
                           FluidStack *src, uint32_t max);
uint32_t FluidCap_TransferOnSide(const FluidCapability *src, int srcTank,
                                 const FluidCapability *dst, int dstTank,
                                 uint32_t amount, BlockDir srcSide,
                                 BlockDir dstSide);

int ItemCap_SlotCount(const ItemCapability *cap);
bool ItemSlotExtractable(struct World *world, int x, int y, int z, int slot);
bool ItemCap_Ensure(const ItemCapability *cap, int count);
bool ItemCap_Get(const ItemCapability *cap, int slot, ItemStack *out);
bool ItemCap_Set(const ItemCapability *cap, int slot, ItemStack stack);
U128 ItemCap_TransferOnSide(const ItemCapability *src, int srcSlot,
                            const ItemCapability *dst, int dstSlot,
                            U128 maxAmount, BlockDir srcSide, BlockDir dstSide);

int EnergyCap_StorageCount(const EnergyCapability *cap);
bool EnergyCap_Ensure(const EnergyCapability *cap, int count);
bool EnergyCap_Get(const EnergyCapability *cap, int storage, U128 *amount,
                   U128 *capacity);
U128 EnergyCap_Add(const EnergyCapability *cap, int storage, U128 amount);
U128 EnergyCap_Remove(const EnergyCapability *cap, int storage, U128 amount);
bool EnergyCap_Set(const EnergyCapability *cap, int storage, U128 amount,
                   U128 capacity);
bool EnergyCap_SetEx(const EnergyCapability *cap, int storage, U128 amount,
                     U128 capacity, U128 maxReceive, U128 maxExtract);
U128 EnergyCap_Transfer(const EnergyCapability *src, int srcStorage,
                        const EnergyCapability *dst, int dstStorage,
                        U128 amount);
U128 EnergyCap_TransferOnSide(const EnergyCapability *src, int srcStorage,
                              const EnergyCapability *dst, int dstStorage,
                              U128 amount, BlockDir srcSide, BlockDir dstSide);
U128 EnergyCap_TransferOnSideBurst(const EnergyCapability *src, int srcStorage,
                                   const EnergyCapability *dst, int dstStorage,
                                   U128 amount, BlockDir srcSide,
                                   BlockDir dstSide, uint32_t srcBurst,
                                   uint32_t dstBurst);
U128 EnergyCap_PushToNeighbors(const EnergyCapability *src, int srcStorage,
                               U128 amount);
uint32_t FluidCap_PushToNeighbors(const FluidCapability *src, int srcTank,
                                  uint32_t amount);
uint64_t FluidCap_MoveCellStack(const FluidCapability *cap, int tank,
                                ItemStack *cells, ItemStack *out);
