#include "cable.h"
#include "capability.h"
#include "recipes.h"
#include "world.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

static CableDef cables[MAX_CABLES];
static int cableCount;

static const CableRating ratings[] = {
    {1, 2.0f / 16.0f},  {2, 4.0f / 16.0f},  {4, 6.0f / 16.0f},
    {8, 8.0f / 16.0f},  {16, 10.0f / 16.0f}, {32, 12.0f / 16.0f},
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
  BlockType *bt = Block_GetType(id);
  if (!bt || bt->shape != BLOCK_SHAPE_CABLE) return 0;
  const CableDef *cd = Cable_Find(bt->name);
  return cd ? cd->euLossPerBlock : 0;
}

static uint64_t CableMaxVoltageForBlock(BlockId id) {
  BlockType *bt = Block_GetType(id);
  if (!bt || bt->shape != BLOCK_SHAPE_CABLE) return 0;
  return VoltageTier_EuPerTick((VoltageTier)Block_GetCableMaxTier(id));
}

static VoltageTier CableNeighborTier(World *world, int x, int y, int z, BlockId nid) {
  BlockType *bt = Block_GetType(nid);
  if (!bt) return VOLT_ULV;
  const MachineDef *m = bt->machine ? Machine_Find(bt->machine) : NULL;
  if (m) return (VoltageTier)m->voltageTier;
  /* fallback: infer from max IO/capacity */
  uint64_t a=0,c=0,mr=0,me=0;
  if (World_BlockStateGetEnergyEx(world,x,y,z,0,&a,&c,&mr,&me)) {
    uint64_t v = mr > me ? mr : me;
    if (v == 0) v = c;
    for (int t = VOLT_MAX; t >= VOLT_ULV; t--) if (v >= VoltageTier_EuPerTick((VoltageTier)t)) return (VoltageTier)t;
  }
  return VOLT_ULV;
}

static void CableBurn(World *world, int x, int y, int z) {
  World_SetBlock(world, x, y, z, BLOCK_AIR);
}

static void CableTick(World *world, int x, int y, int z, BlockId id, uint64_t tickTime) {
  (void)tickTime;
  EnergyCapability self = {0};
  if (!World_GetEnergyCapability(world, x, y, z, &self)) return;
  uint64_t a=0,c=0,mr=0,me=0;
  if (!World_BlockStateGetEnergyEx(world,x,y,z,0,&a,&c,&mr,&me)) return;
  uint64_t limit = mr < me ? mr : me;
  static const int dx[6] = {-1, 1, 0, 0, 0, 0};
  static const int dy[6] = {0, 0, -1, 1, 0, 0};
  static const int dz[6] = {0, 0, 0, 0, -1, 1};
  static const BlockDir sideToN[6] = {BLOCK_DIR_NEG_X, BLOCK_DIR_POS_X, BLOCK_DIR_NEG_Y, BLOCK_DIR_POS_Y, BLOCK_DIR_NEG_Z, BLOCK_DIR_POS_Z};
  static const BlockDir sideFromN[6] = {BLOCK_DIR_POS_X, BLOCK_DIR_NEG_X, BLOCK_DIR_POS_Y, BLOCK_DIR_NEG_Y, BLOCK_DIR_POS_Z, BLOCK_DIR_NEG_Z};
  uint64_t cableMaxV = CableMaxVoltageForBlock(id);
  for (int i = 0; i < 6; i++) {
    int nx=x+dx[i], ny=y+dy[i], nz=z+dz[i];
    if (ny < WORLD_HEIGHT_BASE || ny >= WORLD_HEIGHT_BASE + WORLD_HEIGHT) continue;
    BlockId nid = (BlockId)World_GetBlock(world, nx, ny, nz);
    if (nid == BLOCK_AIR) continue;
    EnergyCapability nb = {0};
    if (!World_GetEnergyCapabilityOnSide(world, nx, ny, nz, sideFromN[i], &nb)) continue;

    /* overvoltage from non-cable neighbor (tier too high for this cable) */
    if (Block_GetShape(nid) != BLOCK_SHAPE_CABLE) {
      VoltageTier nt = CableNeighborTier(world, nx, ny, nz, nid);
      if (VoltageTier_EuPerTick(nt) > cableMaxV) { CableBurn(world, x, y, z); return; }
    }

    if (limit > 0) {
      /* overamp: burn if possible transfer exceeds remaining amp budget */
      if (Block_GetShape(nid) != BLOCK_SHAPE_CABLE) {
        uint64_t na=0,nc2=0,nmr=0,nme=0;
        if (World_BlockStateGetEnergyEx(world,nx,ny,nz,0,&na,&nc2,&nmr,&nme)) {
          uint64_t srcAvail = na < nme ? na : nme;
          uint64_t dstSpace = c > a ? c - a : 0; if (mr > 0 && dstSpace > mr) dstSpace = mr;
          uint64_t possibleIn = srcAvail < dstSpace ? srcAvail : dstSpace;
          if (possibleIn > limit) { CableBurn(world, x, y, z); return; }
          uint64_t srcAvailOut = a < me ? a : me;
          uint64_t dstSpaceOut = nc2 > na ? nc2 - na : 0; if (nmr > 0 && dstSpaceOut > nmr) dstSpaceOut = nmr;
          uint64_t possibleOut = srcAvailOut < dstSpaceOut ? srcAvailOut : dstSpaceOut;
          if (possibleOut > limit) { CableBurn(world, x, y, z); return; }
        }
      }
      uint64_t moved = EnergyCap_TransferOnSide(&nb, 0, &self, 0, limit, sideFromN[i], sideToN[i]);
      if (moved > 0) { a += moved; if (limit > moved) limit -= moved; else limit = 0; }
      if (a > 0 && limit > 0) {
        uint64_t want = limit < a ? limit : a;
        uint64_t pushed = EnergyCap_TransferOnSide(&self, 0, &nb, 0, want, sideToN[i], sideFromN[i]);
        if (pushed > 0) {
          a -= pushed; if (limit > pushed) limit -= pushed; else limit = 0;
          if (Block_GetShape(nid) != BLOCK_SHAPE_CABLE) {
            uint64_t loss = (uint64_t)CableLossForBlock(id) * (uint64_t)Block_GetCableAmps(id);
            if (loss > 0 && a > 0) {
              uint64_t newA = a > loss ? a - loss : 0;
              World_BlockStateSetEnergyEx(world,x,y,z,0,newA,c,mr,me);
              a = newA;
            }
          }
        }
      }
    }
    if (Block_GetShape(nid) == BLOCK_SHAPE_CABLE) {
      /* overvoltage between cables (different max tiers) */
      if (CableMaxVoltageForBlock(nid) > cableMaxV) { CableBurn(world, x, y, z); return; }
      uint64_t na=0,nc2=0,nmr=0,nme=0;
      if (World_BlockStateGetEnergyEx(world,nx,ny,nz,0,&na,&nc2,&nmr,&nme)) {
        uint64_t nr = nmr < nme ? nmr : nme;
        uint64_t rate = mr < me ? mr : me;
        if (nr < rate) rate = nr;
        if (a > na && rate > 0) {
          uint64_t delta = (a - na) / 2;
          if (delta > rate) delta = rate; /* clamp; do not burn on normal gradient */
          if (delta > 0) {
            uint64_t moved = EnergyCap_TransferOnSide(&self,0,&nb,0,delta,sideToN[i],sideFromN[i]);
            if (moved > 0) {
              a -= moved;
              uint64_t lossA = (uint64_t)CableLossForBlock(id) * (uint64_t)Block_GetCableAmps(id);
              uint64_t lossB = (uint64_t)CableLossForBlock(nid) * (uint64_t)Block_GetCableAmps(nid);
              uint64_t loss = lossA > lossB ? lossA : lossB;
              if (loss > 0) {
                uint64_t da=0,dc=0,dmr=0,dme=0;
                if (World_BlockStateGetEnergyEx(world,nx,ny,nz,0,&da,&dc,&dmr,&dme) && da>0) {
                  uint64_t newA = da > loss ? da - loss : 0;
                  World_BlockStateSetEnergyEx(world,nx,ny,nz,0,newA,dc,dmr,dme);
                }
              }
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
  if (cableCount >= MAX_CABLES)
    return false;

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
  _b.solid = true;
  _b.transparent = true;
  _b.shape = BLOCK_SHAPE_CABLE;
  _b.hardness = stored.hardness > 0.0f ? stored.hardness : 0.5f;
  _b.drop = stored.drop != NULL ? stored.drop : stored.name;
  _b.slotTex = stored.slotTex != NULL ? stored.slotTex : stored.sideTex;
  _b.cableAmps = stored.amps;
  _b.cableMaxTier = (uint8_t)stored.maxTier;
  _b.cableThickness = stored.amps > 0 ? Cable_ThicknessForAmps(stored.amps) : 0.0f;
  uint64_t cableRate = (uint64_t)stored.amps * (uint64_t)VoltageTier_EuPerTick(stored.maxTier) / 2;
  _b.energyPortCount = 1;
  _b.energyPorts[0].storage = 0;
  _b.energyPorts[0].capacity = cableRate;
  _b.energyPorts[0].maxReceive = cableRate;
  _b.energyPorts[0].maxExtract = cableRate;
  _b.energyPorts[0].canReceive = true;
  _b.energyPorts[0].canExtract = true;
  _b.energyPorts[0].sides = BLOCK_SIDE_ALL;
  _b.tick = CableTick;
  _b.tickInterval = 1;
  _b.tickOnPlace = true;
  BlockId bid = Block_Register(_b);

  if (bid != BLOCK_AIR) {
    char tags[32];
    snprintf(tags, sizeof(tags), "cable_%u", stored.amps);
    char euText[32];
    uint64_t maxEu = VoltageTier_EuPerTick(stored.maxTier);
    CableFormatNumber(maxEu, euText, sizeof(euText));
    const char *tierName = VoltageTier_Name(stored.maxTier);
    static const char *tierColors[VOLT_COUNT] = {
      [VOLT_ULV]="C0C0C0",[VOLT_LV]="808080",[VOLT_MV]="2196F3",[VOLT_HV]="FF9800",
      [VOLT_EV]="8A2BE2",[VOLT_IV]="1E88E5",[VOLT_LUV]="F48FB1",[VOLT_ZPM]="E53935",
      [VOLT_UV]="1B5E20",[VOLT_UHV]="FF6B6B",[VOLT_UEV]="81C784",[VOLT_UIV]="0D47A1",
      [VOLT_UMV]="9C27B0",[VOLT_UXV]="FF5500",[VOLT_OPV]="E0E0E0",[VOLT_MAX]="FFFFFF",
    };
    const char *tc = (stored.maxTier >= 0 && stored.maxTier < VOLT_COUNT && tierColors[stored.maxTier]) ? tierColors[stored.maxTier] : "FFFFFF";
    char tooltip[160];
    if (stored.euLossPerBlock == 0) {
        snprintf(tooltip, sizeof(tooltip), "%s EU/t (^%s%s^r) | ^FF5555Superconductor^r",
                 euText, tc, tierName ? tierName : "?");
    } else {
        snprintf(tooltip, sizeof(tooltip), "%s EU/t (^%s%s^r) | ^FF5555Loss: %u EU/m^r",
                 euText, tc, tierName ? tierName : "?", stored.euLossPerBlock);
    }
    ItemDef idef = {0};
    idef.name = stored.name;
    idef.displayName = stored.name;
    idef.icon = stored.sideTex;
    idef.maxStack = 64;
    idef.type = ITEM_TYPE_BLOCK;
    idef.blockId = bid;
    idef.tags = tags;
    idef.tooltip = tooltip;
    Item_Register(idef);
  }
  return true;
}

int Cable_Count(void) { return cableCount; }

const CableDef *Cable_Get(int index) {
  if (index < 0 || index >= cableCount)
    return NULL;
  return &cables[index];
}

static bool Cable_RegisterVariant(const char *material,
                                  const char *displayName, VoltageTier maxTier,
                                  const CableRating *rating, uint32_t euLossPerBlock) {
  char name[64];
  char endTex[128];
  char sideTex[128];
  snprintf(name, sizeof(name), "%s Cable %uA", displayName, rating->amps);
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

static int CableSplitCsv(char *line, char **fields, int maxFields) {
  int n = 0;
  char *p = line;
  while (n < maxFields) {
    fields[n++] = p;
    char *comma = strchr(p, ',');
    if (!comma)
      break;
    *comma = '\0';
    p = comma + 1;
  }
  return n;
}

bool Cable_RegisterMaterials(const char *csvPath) {
  if (csvPath == NULL)
    return false;
  FILE *f = fopen(csvPath, "r");
  if (f == NULL) {
    fprintf(stderr, "WARN: could not load cable materials: %s\n", csvPath);
    return false;
  }
  char line[512];
  bool any = false;
  bool header = true;
  while (fgets(line, sizeof(line), f) != NULL) {
    if (header) {
      header = false;
      continue;
    }
    size_t len = strlen(line);
    while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r'))
      line[--len] = '\0';
    if (len == 0)
      continue;
    char *fields[8];
    int n = CableSplitCsv(line, fields, 8);
    if (n < 7) continue;
    const char *tierName = fields[6];
    while (*tierName == ' ' || *tierName == '\t')
      tierName++;
    if (*tierName == '\0')
      continue;
    const VoltageTierDef *tier = VoltageTier_Find(tierName);
    if (tier == NULL) {
      fprintf(stderr, "WARN: cable material '%s' unknown tier '%s'\n",
              fields[0], tierName);
      continue;
    }
    const char *displayName = fields[5][0] != '\0' ? fields[5] : fields[0];
    uint32_t loss = 0;
    if (n >= 8 && fields[7]) loss = (uint32_t)strtoul(fields[7], NULL, 10);
    for (int i = 0; i < Cable_RatingCount(); i++)
      if (Cable_RegisterVariant(fields[0], displayName, tier->tier,
                                Cable_GetRating(i), loss))
        any = true;
  }
  fclose(f);
  return any;
}
