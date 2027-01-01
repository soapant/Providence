#include "cable.h"
#include "cable_internal.h"
#include "capability.h"
#include "material_data.h"
#include "module_init.h"
#include "recipes.h"
#include "world.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#define CABLE_TICK_INTERVAL 4

static CableDef cables[MAX_CABLES];
static int cableCount;

static const CableRating ratings[] = {
    {1, 2.0f / 16.0f},   {2, 4.0f / 16.0f},   {4, 6.0f / 16.0f},
    {8, 8.0f / 16.0f},   {16, 10.0f / 16.0f}, {32, 12.0f / 16.0f},
    {64, 14.0f / 16.0f},
};

int Cable_RatingCount(void) {
  return (int)(sizeof(ratings) / sizeof(ratings[0]));
}

const CableRating *Cable_GetRating(int index) {
  if (index < 0 || index >= Cable_RatingCount())
    return NULL;
  return &ratings[index];
}

float Cable_ThicknessForAmps(uint16_t amps) {
  for (int i = 0; i < Cable_RatingCount(); i++)
    if (ratings[i].amps == amps)
      return ratings[i].thickness;
  return 0.0f;
}

const CableDef *Cable_Find(const char *name) {
  if (name == NULL)
    return NULL;
  for (int i = 0; i < cableCount; i++)
    if (strcasecmp(cables[i].name, name) == 0)
      return &cables[i];
  return NULL;
}

static const char *CableDup(const char *s) { return s ? strdup(s) : NULL; }

static void CableFormatNumber(uint64_t value, char *out, size_t outSize) {
  char tmp[32];
  snprintf(tmp, sizeof(tmp), "%llu", (unsigned long long)value);
  size_t len = strlen(tmp);
  size_t oi = 0;
  for (size_t i = 0; i < len && oi + 1 < outSize; i++) {
    if (i > 0 && (len - i) % 3 == 0 && oi + 1 < outSize)
      out[oi++] = ',';
    out[oi++] = tmp[i];
  }
  out[oi] = '\0';
}

static uint32_t CableLossForBlock(BlockId id) {
  if (!Block_IsConnectable(id))
    return 0;
  uint32_t loss = Block_GetEnergyLossPerBlock(id);
  if (loss != 0)
    return loss;
  BlockType *bt = Block_GetType(id);
  if (!bt)
    return 0;
  const CableDef *cd = Cable_Find(bt->name);
  return cd ? cd->euLossPerBlock : 0;
}

static uint64_t CableMaxVoltageForBlock(BlockId id) {
  if (!Block_IsConnectable(id))
    return 0;
  return VoltageTier_EuPerTick((VoltageTier)Block_GetCableMaxTier(id));
}

static VoltageTier CableNeighborTier(World *world, int x, int y, int z,
                                     BlockId nid) {
  VoltageTier t = Block_GetEnergyStorageTier(nid, 0);
  if ((int)t >= 0)
    return t;
  U128 a = 0, c = 0, mr = 0, me = 0;
  if (World_BlockStateGetEnergyEx(world, x, y, z, 0, &a, &c, &mr, &me)) {
    U128 v = mr > me ? mr : me;
    if (v == 0)
      v = c;
    for (int tt = VOLT_MAX; tt >= VOLT_ULV; tt--)
      if (v >= VoltageTier_EuPerTick((VoltageTier)tt))
        return (VoltageTier)tt;
  }
  return VOLT_ULV;
}

static void CableBurn(World *world, int x, int y, int z) {
  World_SetBlock(world, x, y, z, BLOCK_AIR);
}

static void CableDestroyBlock(World *world, int x, int y, int z) {
  World_ClearBlockState(world, x, y, z);
  World_SetBlock(world, x, y, z, BLOCK_AIR);
}

static U128 CableTransferLoss(BlockId cableId, U128 moved) {
  U128 lossPerBlock = CableLossForBlock(cableId);
  if (lossPerBlock == 0 || moved == 0)
    return 0;
  U128 voltage = CableMaxVoltageForBlock(cableId);
  if (voltage == 0)
    voltage = 1;
  U128 amps = moved / voltage + (moved % voltage != 0 ? 1 : 0);
  U128 loss = U128_Mul(amps, lossPerBlock);
  return loss < moved ? loss : moved;
}

static bool CableDeductEnergy(World *world, int x, int y, int z, int storage,
                              U128 loss, U128 *amountOut) {
  U128 amt = 0, cap = 0, mr = 0, me = 0;
  if (amountOut != NULL)
    *amountOut = 0;
  if (!World_BlockStateGetEnergyEx(world, x, y, z, storage, &amt, &cap, &mr,
                                   &me))
    return false;
  U128 ded = loss < amt ? loss : amt;
  U128 newAmt = amt - ded;
  if (!World_BlockStateSetEnergyEx(world, x, y, z, storage, newAmt, cap, mr,
                                   me))
    return false;
  if (amountOut != NULL)
    *amountOut = newAmt;
  return true;
}

static uint64_t CableStorageVoltage(World *world, int x, int y, int z,
                                    BlockId id, int storage) {
  VoltageTier t = Block_GetEnergyStorageTier(id, storage);
  if ((int)t >= 0)
    return VoltageTier_EuPerTick(t);
  return VoltageTier_EuPerTick(CableNeighborTier(world, x, y, z, id));
}

#define CABLE_ROUTE_MAX_NODES 256
#define CABLE_ROUTE_MAX_SINKS 128

typedef struct {
  int x, y, z;
  uint32_t loss;
} CableRouteNode;

typedef struct {
  int x, y, z;
  int storage;
  BlockDir side;
  uint32_t loss;
} CableRouteSink;

static bool CableRouteNodeSeen(const CableRouteNode *nodes, int count, int x,
                               int y, int z) {
  for (int i = 0; i < count; i++)
    if (nodes[i].x == x && nodes[i].y == y && nodes[i].z == z)
      return true;
  return false;
}

static U128 CablePathLoss(BlockId cableId, U128 moved, uint32_t lossPerBlock) {
  if (lossPerBlock == 0 || moved == 0)
    return 0;
  U128 voltage = CableMaxVoltageForBlock(cableId);
  if (voltage == 0)
    voltage = 1;
  U128 amps = moved / voltage + (moved % voltage != 0 ? 1 : 0);
  return U128_Mul(amps, (U128)lossPerBlock);
}

static int CableCollectRouteSinks(World *world, int x, int y, int z,
                                  BlockId startId, CableRouteSink *sinks,
                                  int maxSinks) {
  CableRouteNode nodes[CABLE_ROUTE_MAX_NODES];
  int nodeCount = 0;
  int sinkCount = 0;
  nodes[nodeCount++] = (CableRouteNode){x, y, z, CableLossForBlock(startId)};

  for (int head = 0; head < nodeCount; head++) {
    CableRouteNode cur = nodes[head];
    for (int dir = 0; dir < 6; dir++) {
      int dx = (dir == BLOCK_DIR_POS_X) - (dir == BLOCK_DIR_NEG_X);
      int dy = (dir == BLOCK_DIR_POS_Y) - (dir == BLOCK_DIR_NEG_Y);
      int dz = (dir == BLOCK_DIR_POS_Z) - (dir == BLOCK_DIR_NEG_Z);
      int nx = cur.x + dx, ny = cur.y + dy, nz = cur.z + dz;
      if (ny < WORLD_HEIGHT_BASE || ny >= WORLD_HEIGHT_BASE + WORLD_HEIGHT)
        continue;
      BlockId nid = (BlockId)World_GetBlock(world, nx, ny, nz);
      if (nid == BLOCK_AIR)
        continue;
      bool cable = Block_IsConnectable(nid) &&
                   (Block_GetConnectKindMask(nid) & CONNECT_KIND_MASK(CAP_ENERGY)) != 0;
      if (cable) {
        if (nodeCount >= CABLE_ROUTE_MAX_NODES ||
            CableRouteNodeSeen(nodes, nodeCount, nx, ny, nz))
          continue;
        uint32_t loss = cur.loss + CableLossForBlock(nid);
        nodes[nodeCount++] = (CableRouteNode){nx, ny, nz, loss};
        continue;
      }
      if (sinkCount >= maxSinks || !World_BlockMaybeHasCapability(world, nx, ny, nz, CAP_ENERGY))
        continue;
      EnergyCapability nb = {0};
      BlockDir fromCable = (BlockDir)dir;
      if (!World_GetEnergyCapabilityOnSide(world, nx, ny, nz,
                                           BlockDir_Opposite(fromCable), &nb))
        continue;
      int storages = EnergyCap_StorageCount(&nb);
      for (int s = 0; s < storages && sinkCount < maxSinks; s++) {
        bool allows = false, canRecv = false, canExt = false;
        EnergyCap_StorageSideChecks(&nb, s, BlockDir_Opposite(fromCable),
                                    &allows, &canRecv, &canExt);
        if (!allows || !canRecv)
          continue;
        sinks[sinkCount++] = (CableRouteSink){nx, ny, nz, s, fromCable, cur.loss};
      }
    }
  }
  return sinkCount;
}

static U128 CableRouteToNetworkSinks(World *world, int x, int y, int z,
                                     BlockId cableId, EnergyCapability *self,
                                     U128 *amount, U128 transferCap) {
  if (self == NULL || amount == NULL || *amount == 0 || transferCap == 0)
    return 0;
  CableRouteSink sinks[CABLE_ROUTE_MAX_SINKS];
  int sinkCount = CableCollectRouteSinks(world, x, y, z, cableId, sinks,
                                         CABLE_ROUTE_MAX_SINKS);
  if (sinkCount <= 0)
    return 0;

  U128 remaining = *amount < transferCap ? *amount : transferCap;
  U128 sent = 0;
  U128 share = remaining / (U128)sinkCount;
  if (share == 0)
    share = 1;

  for (int i = 0; i < sinkCount && remaining > 0; i++) {
    U128 ask = share < remaining ? share : remaining;
    EnergyCapability dst = {world, sinks[i].x, sinks[i].y, sinks[i].z, 1};
    U128 moved = EnergyCap_TransferOnSide(
        self, 0, &dst, sinks[i].storage, ask, sinks[i].side,
        BlockDir_Opposite(sinks[i].side));
    if (moved == 0)
      continue;
    U128 loss = CablePathLoss(cableId, moved, sinks[i].loss);
    if (loss > 0)
      CableDeductEnergy(world, sinks[i].x, sinks[i].y, sinks[i].z,
                        sinks[i].storage, loss, NULL);
    *amount -= moved;
    remaining -= moved;
    sent += moved;
  }

  for (int i = 0; i < sinkCount && remaining > 0; i++) {
    EnergyCapability dst = {world, sinks[i].x, sinks[i].y, sinks[i].z, 1};
    U128 moved = EnergyCap_TransferOnSide(
        self, 0, &dst, sinks[i].storage, 1, sinks[i].side,
        BlockDir_Opposite(sinks[i].side));
    if (moved == 0)
      continue;
    *amount -= moved;
    remaining -= moved;
    sent += moved;
  }
  return sent;
}

static void CableTick(World *world, int x, int y, int z, BlockId id,
                      uint64_t tickTime) {
  (void)tickTime;
  EnergyCapability self = {0};
  if (!World_GetEnergyCapability(world, x, y, z, &self))
    return;
  U128 a = 0, c = 0, mr = 0, me = 0;
  if (!World_BlockStateGetEnergyEx(world, x, y, z, 0, &a, &c, &mr, &me))
    return;
  U128 limit = mr < me ? mr : me;
  U128 routeCap = limit;
  static const int dx[6] = {-1, 1, 0, 0, 0, 0};
  static const int dy[6] = {0, 0, -1, 1, 0, 0};
  static const int dz[6] = {0, 0, 0, 0, -1, 1};
  static const BlockDir sideToN[6] = {BLOCK_DIR_NEG_X, BLOCK_DIR_POS_X,
                                      BLOCK_DIR_NEG_Y, BLOCK_DIR_POS_Y,
                                      BLOCK_DIR_NEG_Z, BLOCK_DIR_POS_Z};
  static const BlockDir sideFromN[6] = {BLOCK_DIR_POS_X, BLOCK_DIR_NEG_X,
                                        BLOCK_DIR_POS_Y, BLOCK_DIR_NEG_Y,
                                        BLOCK_DIR_POS_Z, BLOCK_DIR_NEG_Z};
  uint64_t cableMaxV = CableMaxVoltageForBlock(id);
  for (int i = 0; i < 6; i++) {
    int nx = x + dx[i], ny = y + dy[i], nz = z + dz[i];
    if (ny < WORLD_HEIGHT_BASE || ny >= WORLD_HEIGHT_BASE + WORLD_HEIGHT)
      continue;
    BlockId nid = (BlockId)World_GetBlock(world, nx, ny, nz);
    if (nid == BLOCK_AIR)
      continue;
    if (!World_BlockMaybeHasCapability(world, nx, ny, nz, CAP_ENERGY))
      continue;
    EnergyCapability nb = {0};
    if (!World_GetEnergyCapabilityOnSide(world, nx, ny, nz, sideFromN[i], &nb))
      continue;
    bool nbIsEnergyConnectable =
        Block_IsConnectable(nid) &&
        (Block_GetConnectKindMask(nid) & CONNECT_KIND_MASK(CAP_ENERGY)) != 0;
    uint64_t nbMaxV = nbIsEnergyConnectable ? CableMaxVoltageForBlock(nid) : 0;
    int nbCount = EnergyCap_StorageCount(&nb);

    if (!nbIsEnergyConnectable && limit > 0) {
      for (int ns = 0; ns < nbCount && limit > 0; ns++) {
        bool allowsSide = false, canRecv = false, canExt = false;
        EnergyCap_StorageSideChecks(&nb, ns, sideFromN[i], &allowsSide,
                                    &canRecv, &canExt);
        if (!allowsSide || !canExt)
          continue;
        U128 moved = EnergyCap_TransferOnSideBurst(&nb, ns, &self, 0, limit,
                                                   sideFromN[i], sideToN[i],
                                                   CABLE_TICK_INTERVAL, 1);
        if (moved > 0) {
          a += moved;
          if (limit > moved)
            limit -= moved;
          else
            limit = 0;
          if (CableStorageVoltage(world, nx, ny, nz, nid, ns) > cableMaxV) {
            CableBurn(world, x, y, z);
            return;
          }
          U128 routed = CableRouteToNetworkSinks(
              world, x, y, z, id, &self, &a, routeCap);
          if (routed > 0)
            return;
          if (nbIsEnergyConnectable) {
            U128 loss = CableTransferLoss(id, moved);
            if (loss > 0) {
              U128 newA = a;
              if (CableDeductEnergy(world, x, y, z, 0, loss, &newA))
                a = newA;
              else
                a -= loss;
            }
          }
        }
      }
      for (int nd = 0; nd < nbCount && limit > 0; nd++) {
        bool allowsSide = false, canRecv = false, canExt = false;
        EnergyCap_StorageSideChecks(&nb, nd, sideFromN[i], &allowsSide,
                                    &canRecv, &canExt);
        if (!allowsSide || !canRecv)
          continue;
        U128 want = limit < a ? limit : a;
        if (want == 0)
          break;
        U128 pushed =
            EnergyCap_TransferOnSideBurst(&self, 0, &nb, nd, want, sideToN[i],
                                          sideFromN[i], 1, CABLE_TICK_INTERVAL);
        if (pushed > 0) {
          a -= pushed;
          if (limit > pushed)
            limit -= pushed;
          else
            limit = 0;
          if (CableStorageVoltage(world, nx, ny, nz, nid, nd) > cableMaxV) {
            CableBurn(world, x, y, z);
            return;
          }
          if (nbIsEnergyConnectable) {
            U128 loss = CableTransferLoss(id, pushed);
            if (loss > 0)
              CableDeductEnergy(world, nx, ny, nz, nd, loss, NULL);
          }
        }
      }
    }
    if (nbIsEnergyConnectable && limit > 0) {
      U128 na = 0, nc2 = 0, nmr = 0, nme = 0;
      if (World_BlockStateGetEnergyEx(world, nx, ny, nz, 0, &na, &nc2, &nmr,
                                      &nme)) {
        U128 nr = nmr < nme ? nmr : nme;
        U128 rate = mr < me ? mr : me;
        if (nr < rate)
          rate = nr;
        if (rate > limit)
          rate = limit;
        if (a > na && rate > 0) {
          U128 diff = a - na;
          U128 delta = diff / 2 + (diff & 1u ? 1u : 0u);
          if (delta > rate)
            delta = rate;
          if (delta > 0) {
            U128 moved = EnergyCap_TransferOnSide(&self, 0, &nb, 0, delta,
                                                  sideToN[i], sideFromN[i]);
            if (moved > 0) {
              a -= moved;
              if (limit > moved)
                limit -= moved;
              else
                limit = 0;
              if (cableMaxV > nbMaxV) {
                CableDestroyBlock(world, nx, ny, nz);
                return;
              }
              U128 loss = CableTransferLoss(id, moved);
              if (loss > 0)
                CableDeductEnergy(world, nx, ny, nz, 0, loss, NULL);
            }
          }
        }
      }
    }
  }
}

bool Cable_Register(CableDef def) {
  if (def.name == NULL || def.endTex == NULL || def.sideTex == NULL)
    return false;
  if (Cable_Find(def.name) != NULL)
    return true;
  if (cableCount >= MAX_CABLES) {
    fprintf(stderr, "WARN: cable registry full (%d), cannot register '%s'\n",
            MAX_CABLES, def.name);
    return false;
  }

  CableDef stored = def;
  stored.name = CableDup(def.name);
  stored.endTex = CableDup(def.endTex);
  stored.sideTex = CableDup(def.sideTex);
  stored.drop = CableDup(def.drop);
  stored.slotTex = CableDup(def.slotTex);
  cables[cableCount++] = stored;

  BlockDef _b = {0};
  _b.name = stored.name;
  _b.tex[0] = stored.endTex;
  _b.tex[1] = stored.endTex;
  _b.tex[2] = stored.sideTex;
  _b.tex[3] = stored.sideTex;
  _b.tex[4] = stored.sideTex;
  _b.tex[5] = stored.sideTex;
  _b.shape = BLOCK_SHAPE_CONNECTABLE;
  _b.hardness = stored.hardness;
  _b.drop = stored.drop;
  _b.slotTex = stored.slotTex != NULL ? stored.slotTex : stored.sideTex;
  _b.cableAmps = stored.amps;
  _b.cableMaxTier = (uint8_t)stored.maxTier;
  _b.cableThickness =
      stored.amps > 0 ? Cable_ThicknessForAmps(stored.amps) : 0.0f;
  _b.connectThickness = _b.cableThickness;
  _b.boxSize = _b.cableThickness;
  _b.connectKindMask = CONNECT_KIND_MASK(CAP_ENERGY);
  _b.energyLossPerBlock = stored.euLossPerBlock;
  uint64_t cableRate =
      (uint64_t)stored.amps * (uint64_t)VoltageTier_EuPerTick(stored.maxTier);
  uint64_t cableTickRate = cableRate * CABLE_TICK_INTERVAL;
  _b.energyPortCount = 1;
  _b.energyPorts[0].storage = 0;
  _b.energyPorts[0].capacity = cableTickRate * 4;
  _b.energyPorts[0].maxReceive = cableTickRate;
  _b.energyPorts[0].maxExtract = cableTickRate;
  _b.energyPorts[0].canReceive = true;
  _b.energyPorts[0].canExtract = true;
  _b.energyPorts[0].sides = BLOCK_SIDE_ALL;
  _b.energyPorts[0].tier = stored.maxTier;
  _b.energyPorts[0].hasTier = true;
  _b.tick = CableTick;
  _b.tickInterval = CABLE_TICK_INTERVAL;
  _b.tickPriority = -10;
  {
    char tags[32];
    if (stored.amps == 1)
      snprintf(tags, sizeof(tags), "wire_%ux,voltage_form:wire", stored.amps);
    else
      snprintf(tags, sizeof(tags), "wire_%ux", stored.amps);
    char euText[32];
    uint64_t maxEu =
        (uint64_t)stored.amps * VoltageTier_EuPerTick(stored.maxTier);
    CableFormatNumber(maxEu, euText, sizeof(euText));
    const char *tierName = VoltageTier_Name(stored.maxTier);
    const char *tc = VoltageTier_Color(stored.maxTier);
    char tooltip[160];
    if (stored.euLossPerBlock == 0) {
      snprintf(tooltip, sizeof(tooltip),
               "%s EU/t (^%s%s^r) | ^FF5555Superconductor^r", euText, tc,
               tierName ? tierName : "?");
    } else {
      char lossText[32];
      CableFormatNumber((uint64_t)stored.amps * (uint64_t)stored.euLossPerBlock,
                        lossText, sizeof(lossText));
      snprintf(tooltip, sizeof(tooltip),
               "%s EU/t (^%s%s^r) | ^FF5555Loss: %s EU/m^r", euText, tc,
               tierName ? tierName : "?", lossText);
    }
    ConnectableDef cdef = {0};
    cdef.block = _b;
    cdef.tags = tags;
    cdef.tooltip = tooltip;
    Connectable_Register(&cdef);
  }
  return true;
}

int Cable_Count(void) { return cableCount; }

const CableDef *Cable_Get(int index) {
  if (index < 0 || index >= cableCount)
    return NULL;
  return &cables[index];
}

static bool Cable_RegisterVariant(const char *material, const char *displayName,
                                  VoltageTier maxTier,
                                  const CableRating *rating,
                                  uint32_t euLossPerBlock) {
  char name[64];
  char endTex[128];
  char sideTex[128];
  snprintf(name, sizeof(name), "%s %ux Wire", displayName, rating->amps);
  snprintf(endTex, sizeof(endTex), "assets/item/cables/%s_cable_end.png",
           material);
  snprintf(sideTex, sizeof(sideTex), "assets/item/cables/%s_cable_side_%u.png",
           material, rating->amps);
  CableDef def = {0};
  def.name = name;
  def.endTex = endTex;
  def.sideTex = sideTex;
  def.hardness = 0.5f;
  def.amps = rating->amps;
  def.maxTier = maxTier;
  def.euLossPerBlock = euLossPerBlock;
  return Cable_Register(def);
}

bool Cable_RegisterMaterials(void) {
  bool any = false;
  for (int m = 0; m < MaterialData_Count(); m++) {
    const MaterialData *mat = MaterialData_Get(m);
    if (mat == NULL || mat->name[0] == '\0')
      continue;
    int vt = Material_VoltageTierIndex(mat);
    const VoltageTierDef *tier =
        vt >= 0 ? NULL : VoltageTier_Find(mat->maxTier);
    if (vt < 0 && tier == NULL) {
      if (mat->maxTier[0] != '\0')
        fprintf(stderr, "WARN: cable material '%s' unknown tier '%s'\n",
                mat->name, mat->maxTier);
      continue;
    }
    int tierIndex = vt >= 0 ? vt : (int)tier->tier;
    const char *displayName =
        mat->displayName[0] != '\0' ? mat->displayName : mat->name;
    for (int i = 0; i < Cable_RatingCount(); i++)
      if (Cable_RegisterVariant(mat->name, displayName, (VoltageTier)tierIndex,
                                Cable_GetRating(i), mat->euLossPerBlock))
        any = true;
  }
  return any;
}

static void CableMaterialsModule(void) { Cable_RegisterMaterials(); }

REGISTER_MODULE(MODULE_PRIO_CABLE_CONTENT, CableMaterialsModule);
