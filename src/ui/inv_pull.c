#include "inv_internal.h"

#define PULL_RADIUS 16
#define PULL_MAX_SOURCES 1024
#define PULL_MAX_GROUPS 64

typedef struct {
  int x, y, z;
  int dist2;
} PullSource;

typedef struct {
  const Ingredient *ing;
  uint64_t need;
  U128 have;
} PullGroup;

void DrawPullButton(Rectangle r, bool hot) {
  Ui_DrawPanel(UI_PANEL_SLOT, r, Ui_Tint(hot));
  Font font = Ui_Font();
  const char *icon = "\xEF\x81\xA3";
  float fs = Ui_Scale(28);
  float scale = fs / (float)font.baseSize;
  int cpSize = 0;
  int cp = GetCodepointNext(icon, &cpSize);
  int gi = GetGlyphIndex(font, cp);
  Rectangle ink = GetGlyphAtlasRec(font, cp);
  Vector2 pos = {r.x + (r.width - ink.width * scale) / 2.0f -
                     font.glyphs[gi].offsetX * scale,
                 r.y + (r.height - ink.height * scale) / 2.0f -
                     font.glyphs[gi].offsetY * scale};
  DrawTextEx(font, icon, pos, fs, 0, hot ? YELLOW : WHITE);
}

static int PullSourceCmp(const void *a, const void *b) {
  const PullSource *sa = (const PullSource *)a;
  const PullSource *sb = (const PullSource *)b;
  return (sa->dist2 > sb->dist2) - (sa->dist2 < sb->dist2);
}

static int PullBlockSlots(BlockType *bt, const MachineDef *m) {
  if (m != NULL && m->slotCount > 0)
    return m->slotCount;
  if (bt != NULL && (bt->connectKindMask & CONNECT_KIND_MASK(CAP_ITEM)) != 0)
    return 1;
  return 0;
}

static int CollectPullSources(GameState *game, PullSource *out, int max) {
  Vector3 p = game->player.camera.position;
  int px = (int)p.x, py = (int)p.y, pz = (int)p.z;
  int n = 0;
  for (int dx = -PULL_RADIUS; dx <= PULL_RADIUS; dx++)
    for (int dz = -PULL_RADIUS; dz <= PULL_RADIUS; dz++)
      for (int dy = -PULL_RADIUS; dy <= PULL_RADIUS; dy++) {
        int x = px + dx, y = py + dy, z = pz + dz;
        if (y < WORLD_HEIGHT_BASE || y >= WORLD_HEIGHT_BASE + WORLD_HEIGHT)
          continue;
        if (game->guiOpen && x == game->guiBlockX && y == game->guiBlockY &&
            z == game->guiBlockZ)
          continue;
        BlockId id = (BlockId)World_GetBlock(&game->world, x, y, z);
        if (id == BLOCK_AIR)
          continue;
        BlockType *bt = Block_GetType(id);
        const MachineDef *m = Block_GetMachineDef(id);
        if (PullBlockSlots(bt, m) <= 0)
          continue;
        if (n >= max)
          continue;
        out[n].x = x;
        out[n].y = y;
        out[n].z = z;
        out[n].dist2 = dx * dx + dy * dy + dz * dz;
        n++;
      }
  qsort(out, (size_t)n, sizeof(*out), PullSourceCmp);
  return n;
}

static U128 InvRoomFor(const ItemStack *inv, int n, ItemId id) {
  uint64_t maxs = ItemMaxStack(id);
  U128 room = 0;
  ItemStack probe = {id, 0, {0, 0}};
  for (int i = 0; i < n; i++) {
    if (inv[i].count == 0)
      room += maxs;
    else if (StacksMatch(inv[i], probe) && inv[i].count < maxs)
      room += maxs - inv[i].count;
  }
  return room;
}

static void PullGroupFromSources(GameState *game, const PullSource *src,
                                 int srcCount, PullGroup *g, bool uncapped) {
  U128 want = uncapped ? (U128)UINT64_MAX
                       : (g->have < g->need ? (U128)g->need - g->have : 0);
  for (int s = 0; s < srcCount && want > 0; s++) {
    BlockId id =
        (BlockId)World_GetBlock(&game->world, src[s].x, src[s].y, src[s].z);
    if (id == BLOCK_AIR)
      continue;
    BlockType *bt = Block_GetType(id);
    const MachineDef *m = Block_GetMachineDef(id);
    int slots = PullBlockSlots(bt, m);
    for (int sl = 0; sl < slots && want > 0; sl++) {
      if (!ItemSlotExtractable(&game->world, src[s].x, src[s].y, src[s].z, sl))
        continue;
      ItemStack cur = {0};
      if (!World_BlockStateGetSlot(&game->world, src[s].x, src[s].y, src[s].z,
                                   sl, &cur))
        continue;
      if (cur.count == 0 || cur.id == ITEM_NONE || cur.fluid.id != 0)
        continue;
      if (!Ingredient_MatchesItem(g->ing, cur.id))
        continue;
      U128 take = cur.count < want ? cur.count : (U128)want;
      U128 room = InvRoomFor(game->mainInv, INV_SLOTS, cur.id);
      if (take > room)
        take = room;
      if (take == 0)
        continue;
      ItemStack add = cur;
      add.count = take;
      Inv_Add(game->mainInv, INV_SLOTS, add);
      cur.count -= take;
      if (cur.count == 0)
        ItemStack_Clear(&cur);
      World_BlockStateSetSlot(&game->world, src[s].x, src[s].y, src[s].z, sl,
                              cur);
      g->have += take;
      want -= take;
    }
  }
}

uint64_t PullFromNearby(GameState *game, const Recipe *r, bool uncapped) {
  if (game == NULL || r == NULL)
    return 0;
  PullGroup groups[PULL_MAX_GROUPS];
  int groupCount = 0;
  for (int i = 0; i < r->inputCount && groupCount < PULL_MAX_GROUPS; i++) {
    const Ingredient *ing = &r->inputs[i];
    if (ing->amount == 0 || ing->kind == INGREDIENT_FLUID)
      continue;
    bool dup = false;
    for (int j = 0; j < groupCount; j++)
      if (RecipeView_SameIngredient(ing, groups[j].ing)) {
        groups[j].need += ing->amount;
        dup = true;
        break;
      }
    if (dup)
      continue;
    groups[groupCount].ing = ing;
    groups[groupCount].need = ing->amount;
    groups[groupCount].have = 0;
    groupCount++;
  }
  if (groupCount == 0)
    return 0;
  PullSource *sources = malloc(sizeof(*sources) * PULL_MAX_SOURCES);
  if (sources == NULL)
    return 0;
  int srcCount = CollectPullSources(game, sources, PULL_MAX_SOURCES);
  U128 total = 0;
  for (int g = 0; g < groupCount; g++) {
    PullGroupFromSources(game, sources, srcCount, &groups[g], uncapped);
    total += groups[g].have;
  }
  free(sources);
  return U128_ToU64(total);
}

static void PullRawEntry(GameState *game, const PullSource *src, int srcCount,
                         const Ingredient *ing, uint64_t need, bool tool) {
  U128 have = 0;
  for (int i = 0; i < INV_SLOTS; i++) {
    ItemStack *sl = &game->mainInv[i];
    if (sl->count == 0 || !Ingredient_MatchesItem(ing, sl->id))
      continue;
    if (tool) {
      Item *it = Item_Get(sl->id);
      if (it == NULL || it->durability == 0)
        continue;
      have += sl->durability != 0 ? sl->durability : it->durability;
    } else {
      have += sl->count;
    }
  }
  if (have >= need)
    return;
  U128 want = (U128)need - have;
  for (int s = 0; s < srcCount && want > 0; s++) {
    BlockId id =
        (BlockId)World_GetBlock(&game->world, src[s].x, src[s].y, src[s].z);
    if (id == BLOCK_AIR)
      continue;
    BlockType *bt = Block_GetType(id);
    const MachineDef *m = Block_GetMachineDef(id);
    int slots = PullBlockSlots(bt, m);
    for (int sl = 0; sl < slots && want > 0; sl++) {
      if (!ItemSlotExtractable(&game->world, src[s].x, src[s].y, src[s].z, sl))
        continue;
      ItemStack cur = {0};
      if (!World_BlockStateGetSlot(&game->world, src[s].x, src[s].y, src[s].z,
                                   sl, &cur))
        continue;
      if (cur.count == 0 || cur.id == ITEM_NONE || cur.fluid.id != 0)
        continue;
      if (!Ingredient_MatchesItem(ing, cur.id))
        continue;
      uint64_t dur = 0;
      if (tool) {
        Item *it = Item_Get(cur.id);
        if (it == NULL || it->durability == 0)
          continue;
        dur = cur.durability != 0 ? cur.durability : it->durability;
      }
      U128 room = InvRoomFor(game->mainInv, INV_SLOTS, cur.id);
      if (room == 0)
        continue;
      U128 take = cur.count < room ? cur.count : room;
      if (!tool && take > want)
        take = want;
      ItemStack add = cur;
      add.count = take;
      Inv_Add(game->mainInv, INV_SLOTS, add);
      cur.count -= take;
      if (cur.count == 0)
        ItemStack_Clear(&cur);
      World_BlockStateSetSlot(&game->world, src[s].x, src[s].y, src[s].z, sl,
                              cur);
      if (tool) {
        have += dur * take;
        want = have < need ? (U128)need - have : 0;
      } else {
        want -= take;
      }
    }
  }
}

#define NEARBY_CACHE_MAX 2048
#define NEARBY_CACHE_TTL 0.5

typedef struct {
  ItemStack items[NEARBY_CACHE_MAX];
  int count;
  double scannedAt;
  Vector3 pos;
  bool valid;
} NearbyItemCache;

static NearbyItemCache nearbyCache;

int NearbyItemsGet(GameState *game, const ItemStack **out) {
  if (out != NULL)
    *out = nearbyCache.items;
  if (game == NULL)
    return 0;
  Vector3 pos = game->player.camera.position;
  double now = GetTime();
  if (nearbyCache.valid && now - nearbyCache.scannedAt < NEARBY_CACHE_TTL &&
      pos.x == nearbyCache.pos.x && pos.y == nearbyCache.pos.y &&
      pos.z == nearbyCache.pos.z)
    return nearbyCache.count;
  PullSource *sources = malloc(sizeof(*sources) * PULL_MAX_SOURCES);
  if (sources == NULL)
    return nearbyCache.count;
  int srcCount = CollectPullSources(game, sources, PULL_MAX_SOURCES);
  int n = 0;
  for (int s = 0; s < srcCount; s++) {
    BlockId id = (BlockId)World_GetBlock(&game->world, sources[s].x,
                                         sources[s].y, sources[s].z);
    if (id == BLOCK_AIR)
      continue;
    BlockType *bt = Block_GetType(id);
    const MachineDef *m = Block_GetMachineDef(id);
    int slots = PullBlockSlots(bt, m);
    for (int sl = 0; sl < slots && n < NEARBY_CACHE_MAX; sl++) {
      if (!ItemSlotExtractable(&game->world, sources[s].x, sources[s].y,
                               sources[s].z, sl))
        continue;
      ItemStack cur = {0};
      if (!World_BlockStateGetSlot(&game->world, sources[s].x, sources[s].y,
                                   sources[s].z, sl, &cur))
        continue;
      if (cur.count == 0 || cur.id == ITEM_NONE || cur.fluid.id != 0)
        continue;
      nearbyCache.items[n++] = cur;
    }
  }
  free(sources);
  nearbyCache.count = n;
  nearbyCache.scannedAt = now;
  nearbyCache.pos = pos;
  nearbyCache.valid = true;
  return n;
}

void PullChainFromNearby(GameState *game, ItemId id, uint32_t amount) {
  if (game == NULL || id == ITEM_NONE)
    return;
  ChainRawEntry raw[CHAIN_RAW_MAX];
  const ItemStack *nearby = NULL;
  int nearbyCount = NearbyItemsGet(game, &nearby);
  int n = ChainRawCostEx(id, amount > 0 ? amount : 1, game->mainInv, INV_SLOTS,
                         nearby, nearbyCount, raw, CHAIN_RAW_MAX);
  if (n <= 0)
    return;
  PullSource *sources = malloc(sizeof(*sources) * PULL_MAX_SOURCES);
  if (sources == NULL)
    return;
  int srcCount = CollectPullSources(game, sources, PULL_MAX_SOURCES);
  for (int i = 0; i < n; i++) {
    if (raw[i].need == 0)
      continue;
    if (raw[i].tag != NULL) {
      Ingredient ing = {
          .kind = INGREDIENT_TAG, .amount = raw[i].need, .tagCount = 1};
      ing.tags = malloc(sizeof(*ing.tags));
      if (ing.tags == NULL)
        continue;
      snprintf(ing.tags[0], RECIPE_TAG_LEN, "%s", raw[i].tag);
      PullRawEntry(game, sources, srcCount, &ing, raw[i].need, raw[i].tool);
      free(ing.tags);
    } else {
      Ingredient ing = {
          .kind = INGREDIENT_ITEM, .item = raw[i].id, .amount = raw[i].need};
      PullRawEntry(game, sources, srcCount, &ing, raw[i].need, raw[i].tool);
    }
  }
  free(sources);
}

uint64_t PullItemFromNearby(GameState *game, ItemId id) {
  if (game == NULL || id == ITEM_NONE)
    return 0;
  PullSource *sources = malloc(sizeof(*sources) * PULL_MAX_SOURCES);
  if (sources == NULL)
    return 0;
  int srcCount = CollectPullSources(game, sources, PULL_MAX_SOURCES);
  U128 pulled = 0;
  for (int s = 0; s < srcCount; s++) {
    BlockId bid = (BlockId)World_GetBlock(&game->world, sources[s].x,
                                          sources[s].y, sources[s].z);
    if (bid == BLOCK_AIR)
      continue;
    BlockType *bt = Block_GetType(bid);
    const MachineDef *m = Block_GetMachineDef(bid);
    int slots = PullBlockSlots(bt, m);
    for (int sl = 0; sl < slots; sl++) {
      if (!ItemSlotExtractable(&game->world, sources[s].x, sources[s].y,
                               sources[s].z, sl))
        continue;
      ItemStack cur = {0};
      if (!World_BlockStateGetSlot(&game->world, sources[s].x, sources[s].y,
                                   sources[s].z, sl, &cur))
        continue;
      if (cur.count == 0 || cur.id != id)
        continue;
      U128 room = InvRoomFor(game->mainInv, INV_SLOTS, id);
      if (room == 0) {
        free(sources);
        return U128_ToU64(pulled);
      }
      U128 take = cur.count < room ? cur.count : room;
      ItemStack add = cur;
      add.count = take;
      Inv_Add(game->mainInv, INV_SLOTS, add);
      cur.count -= take;
      if (cur.count == 0)
        ItemStack_Clear(&cur);
      World_BlockStateSetSlot(&game->world, sources[s].x, sources[s].y,
                              sources[s].z, sl, cur);
      pulled += take;
    }
  }
  free(sources);
  return U128_ToU64(pulled);
}

uint64_t PullFluidCellsFromNearby(GameState *game, FluidId fluid) {
  if (game == NULL || fluid == FLUID_NONE)
    return 0;
  PullSource *sources = malloc(sizeof(*sources) * PULL_MAX_SOURCES);
  if (sources == NULL)
    return 0;
  int srcCount = CollectPullSources(game, sources, PULL_MAX_SOURCES);
  uint64_t pulled = 0;
  for (int s = 0; s < srcCount; s++) {
    BlockId bid = (BlockId)World_GetBlock(&game->world, sources[s].x,
                                          sources[s].y, sources[s].z);
    if (bid == BLOCK_AIR)
      continue;
    BlockType *bt = Block_GetType(bid);
    const MachineDef *m = Block_GetMachineDef(bid);
    int slots = PullBlockSlots(bt, m);
    for (int sl = 0; sl < slots; sl++) {
      if (!ItemSlotExtractable(&game->world, sources[s].x, sources[s].y,
                               sources[s].z, sl))
        continue;
      ItemStack cur = {0};
      if (!World_BlockStateGetSlot(&game->world, sources[s].x, sources[s].y,
                                   sources[s].z, sl, &cur))
        continue;
      if (cur.count == 0 || cur.id == ITEM_NONE || cur.fluid.id != fluid ||
          cur.fluid.amount == 0)
        continue;
      U128 room = InvRoomFor(game->mainInv, INV_SLOTS, cur.id);
      U128 take = cur.count < room ? cur.count : room;
      if (take == 0)
        continue;
      ItemStack add = cur;
      add.count = take;
      if (!Inv_Add(game->mainInv, INV_SLOTS, add))
        continue;
      cur.count -= take;
      if (cur.count == 0)
        ItemStack_Clear(&cur);
      World_BlockStateSetSlot(&game->world, sources[s].x, sources[s].y,
                              sources[s].z, sl, cur);
      pulled += U128_ToU64(take);
    }
  }
  free(sources);
  return pulled;
}

uint64_t PullItemFromNearbyToHotbar(GameState *game, ItemId id) {
  if (game == NULL || id == ITEM_NONE)
    return 0;
  uint64_t pulled = PullItemFromNearby(game, id);
  if (pulled == 0)
    return 0;
  ItemStack *hot = Game_HeldStack(game);
  if (hot->id == id && hot->count > 0)
    return pulled;
  int best = -1;
  for (int i = 0; i < MAIN_INV_SLOTS; i++) {
    ItemStack *sl = &game->mainInv[i];
    if (sl->id != id || sl->count == 0)
      continue;
    if (best < 0 || sl->count > game->mainInv[best].count)
      best = i;
  }
  if (best < 0)
    return pulled;
  ItemStack tmp = *hot;
  *hot = game->mainInv[best];
  game->mainInv[best] = tmp;
  return pulled;
}

static int PushSlotPriority(const MachineDef *m, int slot) {
  if (m == NULL)
    return 0;
  const MachineSlot *s = Machine_Slot(m, slot);
  if (s == NULL)
    return 0;
  if (s->takeOnly || s->role == MACHINE_SLOT_OUTPUT)
    return 3;
  if (s->role == MACHINE_SLOT_AUX)
    return 0;
  if (m->recipeId == NULL || m->recipeId[0] == '\0')
    return 0;
  if (s->role == MACHINE_SLOT_NONCONSUMABLE)
    return 1;
  return 2;
}

uint64_t PushItemToNearby(GameState *game, ItemId id, uint64_t amount) {
  if (game == NULL || id == ITEM_NONE || amount == 0)
    return 0;
  PullSource *sources = malloc(sizeof(*sources) * PULL_MAX_SOURCES);
  if (sources == NULL)
    return 0;
  int srcCount = CollectPullSources(game, sources, PULL_MAX_SOURCES);
  uint64_t moved = 0;
  for (int priority = 0; priority < 3 && moved < amount; priority++) {
    for (int s = 0; s < srcCount && moved < amount; s++) {
      BlockId bid = (BlockId)World_GetBlock(&game->world, sources[s].x,
                                            sources[s].y, sources[s].z);
      if (bid == BLOCK_AIR)
        continue;
      BlockType *bt = Block_GetType(bid);
      const MachineDef *m = Block_GetMachineDef(bid);
      int slots = PullBlockSlots(bt, m);
      for (int sl = 0; sl < slots && moved < amount; sl++) {
        if (PushSlotPriority(m, sl) != priority)
          continue;
        ItemStack cur = {0};
        if (!World_BlockStateGetSlot(&game->world, sources[s].x, sources[s].y,
                                     sources[s].z, sl, &cur))
          continue;
        if (cur.count > 0 && cur.id != id)
          continue;
        if (m != NULL && !Machine_SlotAccept(m, sl, id, amount - moved))
          continue;
        uint64_t maxs = ItemMaxStack(id);
        uint64_t room =
            cur.count == 0 ? maxs : (cur.count < maxs ? maxs - cur.count : 0);
        if (room == 0)
          continue;
        uint64_t take = amount - moved < room ? amount - moved : room;
        cur.id = id;
        cur.count += take;
        if (!World_BlockStateSetSlot(&game->world, sources[s].x, sources[s].y,
                                     sources[s].z, sl, cur))
          continue;
        moved += take;
      }
    }
  }
  free(sources);
  return moved;
}
