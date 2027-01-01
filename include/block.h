#pragma once
#include "deps/raylib.h"
#include "energy_tier.h"
#include "fluids.h"
#include <stdint.h>
#include <stdbool.h>

#define TEXTURE_SIZE 16
#define ATLAS_SIZE 256
#define BLOCK_FLUID_TANKS_MAX 18
#define BLOCK_ENERGY_STORAGES_MAX 8

typedef uint16_t BlockId;

typedef enum BlockFacing {
  BLOCK_FACING_NEG_X = 0,
  BLOCK_FACING_NEG_Z = 1,
  BLOCK_FACING_POS_X = 2,
  BLOCK_FACING_POS_Z = 3,
  BLOCK_FACING_COUNT = 4
} BlockFacing;

typedef enum BusKind {
  BUS_NONE = 0,
  BUS_ITEM_INPUT,
  BUS_ITEM_OUTPUT,
  BUS_FLUID_INPUT,
  BUS_FLUID_OUTPUT,
  BUS_ENERGY_INPUT,
  BUS_ENERGY_OUTPUT,
  BUS_PROVIDENCE,
  BUS_PARALLEL,
} BusKind;

typedef enum BlockDir {
  BLOCK_DIR_NEG_Y = 0,
  BLOCK_DIR_POS_Y = 1,
  BLOCK_DIR_NEG_X = 2,
  BLOCK_DIR_POS_X = 3,
  BLOCK_DIR_NEG_Z = 4,
  BLOCK_DIR_POS_Z = 5,
  BLOCK_DIR_COUNT = 6
} BlockDir;

typedef enum BlockShape {
  BLOCK_SHAPE_CUBE = 0,
  BLOCK_SHAPE_CONNECTABLE = 1,
  BLOCK_SHAPE_COUNT = 2
} BlockShape;

#define BLOCK_SHAPE_CABLE BLOCK_SHAPE_CONNECTABLE

#define BLOCK_SIDE_NONE 0u
#define BLOCK_SIDE_NEG_Y (1u << BLOCK_DIR_NEG_Y)
#define BLOCK_SIDE_POS_Y (1u << BLOCK_DIR_POS_Y)
#define BLOCK_SIDE_NEG_X (1u << BLOCK_DIR_NEG_X)
#define BLOCK_SIDE_POS_X (1u << BLOCK_DIR_POS_X)
#define BLOCK_SIDE_NEG_Z (1u << BLOCK_DIR_NEG_Z)
#define BLOCK_SIDE_POS_Z (1u << BLOCK_DIR_POS_Z)
#define BLOCK_SIDE_ALL                                                         \
  (BLOCK_SIDE_NEG_Y | BLOCK_SIDE_POS_Y | BLOCK_SIDE_NEG_X | BLOCK_SIDE_POS_X | \
   BLOCK_SIDE_NEG_Z | BLOCK_SIDE_POS_Z)

static inline uint8_t BlockSide_FromDir(BlockDir dir) {
  return (dir >= 0 && dir < BLOCK_DIR_COUNT) ? (uint8_t)(1u << dir) : 0u;
}

static inline BlockDir BlockDir_Opposite(BlockDir dir) {
  return (BlockDir)((int)dir ^ 1);
}

static inline void BlockDir_Delta(BlockDir dir, int *x, int *y, int *z) {
  *x = (dir == BLOCK_DIR_POS_X) - (dir == BLOCK_DIR_NEG_X);
  *y = (dir == BLOCK_DIR_POS_Y) - (dir == BLOCK_DIR_NEG_Y);
  *z = (dir == BLOCK_DIR_POS_Z) - (dir == BLOCK_DIR_NEG_Z);
}

static inline bool BlockSide_Has(uint8_t sides, BlockDir dir) {
  if (sides == 0)
    return true;
  return (sides & BlockSide_FromDir(dir)) != 0;
}

struct World;
struct BlockState;
struct GameState;
struct MachineDef;
typedef void (*BlockTickFn)(struct World *world, int x, int y, int z,
                            BlockId id, uint64_t tickTime);
typedef void (*BlockTickDefFn)(struct World *world, int x, int y, int z,
                               BlockId id, uint64_t tickTime, void *def);
typedef void (*BlockRandomTickFn)(struct World *world, int x, int y, int z,
                                  BlockId id, uint64_t tickTime);
typedef void (*BlockNeighborFn)(struct World *world, int x, int y, int z,
                                int nx, int ny, int nz, BlockId nid,
                                uint64_t tickTime);
typedef bool (*BlockInteractFn)(struct World *world, int x, int y, int z,
                                struct GameState *game);
typedef bool (*BlockCrouchInteractFn)(struct World *world, int x, int y, int z,
                                      BlockDir face, struct GameState *game);
typedef void (*BlockPlacedFn)(struct World *world, int x, int y, int z,
                              BlockId id, BlockId oldId);
typedef void (*BlockBrokenFn)(struct World *world, int x, int y, int z,
                              BlockId id, BlockId newId,
                              struct BlockState *state);
typedef void (*BlockRemovedFn)(struct World *world, int x, int y, int z,
                               BlockId id, BlockId newId);
typedef void (*BlockSaveFn)(struct World *world, int x, int y, int z,
                            BlockId id, struct BlockState *state);
typedef void (*BlockLoadFn)(struct World *world, int x, int y, int z,
                            BlockId id, struct BlockState *state,
                            int savedSchemaVersion);

typedef struct {
  float u0, v0, u1, v1;
} FaceUV;

typedef bool (*BlockFluidAcceptFn)(struct World *world, int x, int y, int z,
                                   int tank, FluidId id);

typedef struct {
  int tank;
  U128 capacity;
  bool canFill;
  bool canDrain;
  const char *fluidTag;
  uint8_t sides;
  BlockFluidAcceptFn accept;
} BlockFluidPort;

typedef struct {
  int storage;
  uint64_t capacity;
  uint64_t maxReceive;
  uint64_t maxExtract;
  bool canReceive;
  bool canExtract;
  uint8_t sides;
  VoltageTier tier;
  bool hasTier;
} BlockEnergyPort;

typedef struct {
  const char *name;
  const char *tex[6];
  bool solid;
  bool transparent;
  float boxSize;
  BlockShape shape;
  float hardness;
  uint8_t ctmInset;
  const char *drop;
  const char *dropItem;
  uint8_t dropChance;
  const char *bonusDrop;
  uint8_t bonusChance;
  uint8_t light;
  BlockTickFn tick;
  BlockTickDefFn tickDef;
  void *tickDefData;
  uint16_t tickInterval;
  bool tickOnPlace;
  BlockRandomTickFn randomTick;
  BlockNeighborFn onNeighborChanged;
  bool tickOnNeighborChange;
  BlockInteractFn onInteract;
  BlockCrouchInteractFn onCrouchInteract;
  const char *machine;
  const char *interact;
  BlockPlacedFn onPlaced;
  BlockBrokenFn onBroken;
  BlockRemovedFn onRemoved;
  BlockSaveFn onSave;
  BlockLoadFn onLoad;
  int schemaVersion;
  int fluidPortCount;
  BlockFluidPort fluidPorts[BLOCK_FLUID_TANKS_MAX];
  int energyPortCount;
  BlockEnergyPort energyPorts[BLOCK_ENERGY_STORAGES_MAX];
  const char *slotTex;
  const char *armTex;
  const char *overlayTex;
  const char *casingBlock;
  uint16_t cableAmps;
  uint8_t cableMaxTier;
  float cableThickness;
  uint32_t connectKindMask;
  float connectThickness;
  uint32_t energyLossPerBlock;
  Color connectInputTint;
  Color connectOutputTint;
  int busKind;
  uint32_t busKindMask;
  uint8_t minTier;
  bool isOreBlock;
  int32_t materialIndex;
  const char *tags;
  const char *tooltip;
  int8_t tickPriority;
} BlockDef;

typedef struct {
  const char *name;
  uint16_t tiles[6];
  bool solid;
  bool transparent;
  float boxSize;
  BlockShape shape;
  float hardness;
  uint8_t ctmInset;
  BlockId drop;
  const char *dropItemName;
  uint16_t dropItemId;
  uint8_t dropChance;
  const char *bonusDrop;
  uint8_t bonusChance;
  uint8_t light;
  BlockTickFn tick;
  BlockTickDefFn tickDef;
  void *tickDefData;
  uint16_t tickInterval;
  bool tickOnPlace;
  BlockRandomTickFn randomTick;
  BlockNeighborFn onNeighborChanged;
  bool tickOnNeighborChange;
  BlockInteractFn onInteract;
  BlockCrouchInteractFn onCrouchInteract;
  const char *machine;
  const char *tags;
  const char *tooltip;
  BlockPlacedFn onPlaced;
  BlockBrokenFn onBroken;
  BlockRemovedFn onRemoved;
  BlockSaveFn onSave;
  BlockLoadFn onLoad;
  int schemaVersion;
  int fluidPortCount;
  BlockFluidPort fluidPorts[BLOCK_FLUID_TANKS_MAX];
  int energyPortCount;
  BlockEnergyPort energyPorts[BLOCK_ENERGY_STORAGES_MAX];
  uint16_t slotTile;
  bool hasSlotTex;
  uint16_t armTile;
  bool hasArmTex;
  uint16_t overlayTile;
  bool hasOverlayTex;
  uint16_t cableAmps;
  uint8_t cableMaxTier;
  float cableThickness;
  uint32_t connectKindMask;
  float connectThickness;
  uint32_t energyLossPerBlock;
  Color connectInputTint;
  Color connectOutputTint;
  int16_t machineIndex;
  int busKind;
  uint32_t busKindMask;
  uint8_t minTier;
  int32_t materialIndex;
  Color mapColor;
  int8_t tickPriority;
} BlockType;

typedef struct {
  BlockDef block;
  const char *tooltip;
  const char *tags;
} ConnectableDef;

#define BLOCK_AIR ((BlockId)0)

#define BLOCK_TEX_ALL(p) {(p), (p), (p), (p), (p), (p)}
#define BLOCK_TEX_TB(top, side) {(top), (top), (side), (side), (side), (side)}
#define BLOCK_TEX_TBS(top, bottom, side)                                       \
  {(top), (bottom), (side), (side), (side), (side)}
#define BLOCK_TEX_TBF(top, side, front)                                        \
  {(top), (top), (side), (front), (side), (side)}

void Block_InitRegistry(void);
void Block_FlushPendingAtlas(void);
BlockId Block_Register(BlockDef def);
BlockType *Block_GetType(BlockId id);
float Block_TypeBoxSize(const BlockType *bt);
bool Block_HasTag(const BlockType *bt, const char *tag);
bool Block_IsDecor(const BlockType *bt);
bool Block_DecorConnects(const BlockType *self, BlockId neighbor);
FaceUV Block_InsetFaceUV(FaceUV uv, uint8_t mask, int texels);
const BlockDef *Block_GetDef(BlockId id);
BlockType *Block_MinerGatherableBelow(struct World *world, int x, int y, int z,
                                      uint16_t *out);
BlockType *Block_MinerGatherable(BlockId below, uint16_t *out);
BlockId Block_FromName(const char *name);
const char *Block_FilterSlotKey(int slot);
FaceUV Block_GetFaceUV(BlockId id, int face);
FaceUV Block_GetSlotUV(BlockId id);
bool Block_HasSlotTex(BlockId id);
bool Block_IsSolid(BlockId id);
bool Block_IsTransparent(BlockId id);
BlockShape Block_GetShape(BlockId id);
bool Block_IsConnectable(BlockId id);
BlockDir Block_PickArmDir(BlockId id, int bx, int by, int bz, Vector3 origin,
                          Vector3 dir);
FaceUV Block_GetArmUV(BlockId id);
bool Block_HasArmTex(BlockId id);
FaceUV Block_GetOverlayUV(BlockId id);
bool Block_HasOverlayTex(BlockId id);
bool Block_ConnectsTo(BlockId selfId, BlockId neighborId);
bool Block_IsCable(BlockId id);
Color Block_GetMapColor(BlockId id);
uint32_t Block_GetConnectKindMask(BlockId id);
float Block_GetConnectThickness(BlockId id);
uint32_t Block_GetEnergyLossPerBlock(BlockId id);
VoltageTier Block_GetEnergyStorageTier(BlockId id, int storage);
BlockId Connectable_Register(const ConnectableDef *def);
const struct MachineDef *Block_GetMachineDef(BlockId id);
uint16_t Block_GetCableAmps(BlockId id);
uint8_t Block_GetCableMaxTier(BlockId id);
float Block_GetCableThickness(BlockId id);
uint8_t Block_GetLight(BlockId id);
BlockId Block_Count(void);
bool Block_ActsAsBusKind(const BlockType *bt, BusKind kind);
bool Block_IsAnyBus(const BlockType *bt);
void Block_LoadCoreData(const char *handPath);
void Block_UnloadRegistry(void);
Texture2D Block_GetAtlasTexture(void);
bool Block_Interact(struct World *world, int x, int y, int z,
                    struct GameState *game);
void Block_RegisterInteractHandler(const char *name, BlockInteractFn fn);
void MachineOnBroken(struct World *w, int x, int y, int z, BlockId id,
                     BlockId newId, struct BlockState *st);

int BlockFacing_Normalize(int facing);
BlockFacing BlockFacing_FromForward(Vector3 forward);
void BlockFacing_ToXZ(BlockFacing facing, int *dx, int *dz);
BlockFacing BlockFacing_Opposite(BlockFacing facing);
BlockFacing BlockFacing_RotateY(BlockFacing facing, int steps);
int BlockFacing_TextureFace(BlockFacing facing, int geomFace);
BlockDir BlockDir_RotateY(BlockDir dir, int steps);
BlockDir BlockDir_LocalToWorld(BlockDir local, BlockFacing facing);
BlockDir BlockDir_WorldToLocal(BlockDir world, BlockFacing facing);

int BlockDir_IsHorizontal(BlockDir dir);
void BlockDir_ToOffset(BlockDir dir, int *dx, int *dy, int *dz);
BlockDir BlockDir_FromNormal(Vector3 normal);
