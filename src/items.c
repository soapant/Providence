#include "items.h"
#include "block.h"
#include "world.h"
#include "energy_tier.h"
#include "json.h"
#include "material_data.h"
#include "platform.h"
#include "atlas_bake.h"
#include "deps/stb_ds.h"
#include <string.h>
#include <strings.h>
#include <stdio.h>
#include <dirent.h>
#include <ctype.h>

#define MIN_TILES_PER_ROW (ITEM_ATLAS_SIZE / ITEM_ICON_SIZE)

#include <stdlib.h>
#include <math.h>

static Item *registry;
static Texture2D atlasTexture;
static Image pendingAtlasImage;
static bool hasPendingAtlas;
static int atlasTilesPerRow = MIN_TILES_PER_ROW;
static int atlasPixelSize = ITEM_ATLAS_SIZE;
static ItemId itemCount = 0;
static ItemDef *pendingItemDefs;
static int pendingItemCount = 0;
static char **itemOwnedStrings;

static char *ItemOwnStr(const char *s) {
  if (!s)
    return NULL;
  char *d = strdup(s);
  if (d)
    arrpush(itemOwnedStrings, d);
  return d;
}

/* Guards itemNameHashSlots/ItemHashSync and the itemByBlock lazy table:
   Initialised in Item_InitRegistry (before workers exist); lookups before
   that run single-threaded during registration and skip locking. */
static PlatformMutex itemHashMutex;
static volatile bool itemHashMutexReady = false;

static void ItemHashLock(void) {
  if (itemHashMutexReady)
    PlatformMutexLock(&itemHashMutex);
}

static void ItemHashUnlock(void) {
  if (itemHashMutexReady)
    PlatformMutexUnlock(&itemHashMutex);
}

static uint32_t *itemNameHashSlots;
static int itemNameHashCap = 0;
static ItemId itemHashIndexed = 0;

static uint64_t ItemHashStr(const char *s) {
  uint64_t h = 1469598103934665603ULL;
  for (; *s; s++) {
    h ^= (unsigned char)*s;
    h *= 1099511628211ULL;
  }
  return h;
}

static void ItemHashInsert(ItemId id) {
  const char *name = registry[id].name;
  if (name == NULL)
    return;
  int mask = itemNameHashCap - 1;
  int idx = (int)(ItemHashStr(name) & (uint64_t)mask);
  for (;;) {
    uint32_t slot = itemNameHashSlots[idx];
    if (slot == 0) {
      itemNameHashSlots[idx] = (uint32_t)id + 1;
      return;
    }
    if (strcmp(registry[slot - 1].name, name) == 0)
      return;
    idx = (idx + 1) & mask;
  }
}

static void ItemHashSync(void) {
  if (itemNameHashSlots != NULL && itemHashIndexed == itemCount)
    return;
  if (itemNameHashSlots == NULL || itemHashIndexed > itemCount ||
      itemNameHashCap < (int)itemCount * 2 + 16) {
    int need = 16;
    while (need < (int)itemCount * 2 + 16)
      need <<= 1;
    free(itemNameHashSlots);
    itemNameHashSlots = calloc((size_t)need, sizeof(uint32_t));
    itemNameHashCap = need;
    itemHashIndexed = 0;
  }
  for (ItemId i = itemHashIndexed; i < itemCount; i++)
    ItemHashInsert(i);
  itemHashIndexed = itemCount;
}

static ItemId *itemByBlock;
static int itemByBlockCap = 0;
static ItemId itemByBlockForCount = 0;
static int itemByBlockForBlocks = 0;

static void ItemRebuildBlockTable(void) {
  int bc = (int)Block_Count();
  free(itemByBlock);
  itemByBlock = malloc(sizeof(ItemId) * (size_t)(bc > 0 ? bc : 1));
  for (int i = 0; i < bc; i++)
    itemByBlock[i] = ITEM_NONE;
  itemByBlockCap = bc;
  itemByBlockForCount = itemCount;
  itemByBlockForBlocks = bc;
  for (ItemId i = 1; i < itemCount; i++) {
    if (registry[i].type == ITEM_TYPE_BLOCK && (int)registry[i].blockId < bc &&
        itemByBlock[registry[i].blockId] == ITEM_NONE)
      itemByBlock[registry[i].blockId] = i;
  }
}

ItemId Item_Register(ItemDef def) {
  ItemDef copy = def;
  copy.name = ItemOwnStr(def.name);
  copy.displayName = def.displayName ? ItemOwnStr(def.displayName) : copy.name;
  copy.icon = ItemOwnStr(def.icon);
  copy.overlayIcon = ItemOwnStr(def.overlayIcon);
  copy.slotIcon = ItemOwnStr(def.slotIcon);
  copy.tags = ItemOwnStr(def.tags);
  copy.tooltip = ItemOwnStr(def.tooltip);
  arrpush(pendingItemDefs, copy);
  pendingItemCount = (int)arrlen(pendingItemDefs);
  return ITEM_NONE;
}

typedef struct {
  const char *name;
  const char *icon;
  uint32_t maxStack;
  ItemType type;
  const char *blockName;
  float hardnessMulti;
  const char *tags;
} ItemSeed;

static int FindTile(const char **paths, int *npaths, uint32_t *slots, int mask,
                    const char *p) {
  if (p == NULL)
    return 0;
  int idx = (int)(ItemHashStr(p) & (uint64_t)mask);
  for (;;) {
    uint32_t slot = slots[idx];
    if (slot == 0) {
      paths[*npaths] = p;
      slots[idx] = (uint32_t)(*npaths) + 1;
      return (*npaths)++;
    }
    if (strcmp(paths[slot - 1], p) == 0)
      return (int)(slot - 1);
    idx = (idx + 1) & mask;
  }
}

void Item_InitRegistry(void) {
  if (!itemHashMutexReady) {
    PlatformMutexInit(&itemHashMutex);
    itemHashMutexReady = true;
  }
  itemCount = 0;
  itemHashIndexed = 0;
  arrsetlen(registry, pendingItemCount + 1);
  memset(registry, 0, sizeof(Item) * (size_t)(pendingItemCount + 1));
  registry[0].name = "none";
  registry[0].displayName = "None";
  registry[0].maxStack = 0;

  typedef struct {
    ItemDef def;
    const char *blockName;
  } ItemBuild;

  ItemBuild *all = NULL;
  int allCount = 0;
  int mergeCap = 16;
  while (mergeCap < pendingItemCount * 2 + 16)
    mergeCap <<= 1;
  uint32_t *mergeSlots = calloc((size_t)mergeCap, sizeof(uint32_t));
  int mergeMask = mergeCap - 1;
  for (int i = 0; i < pendingItemCount; i++) {
    ItemDef d = pendingItemDefs[i];
    int found = -1;
    if (d.name != NULL) {
      int idx = (int)(ItemHashStr(d.name) & (uint64_t)mergeMask);
      for (;;) {
        uint32_t slot = mergeSlots[idx];
        if (slot == 0)
          break;
        if (all[slot - 1].def.name != NULL &&
            strcmp(all[slot - 1].def.name, d.name) == 0) {
          found = (int)(slot - 1);
          break;
        }
        idx = (idx + 1) & mergeMask;
      }
    }
    if (found >= 0) {
      ItemUseFn prevUse = all[found].def.onUse;
      uint32_t prevCap = all[found].def.fluidCapacity;
      uint16_t prevDurability = all[found].def.durability;
      const char *prevOverlay = all[found].def.overlayIcon;
      const char *prevSlotIcon = all[found].def.slotIcon;
      all[found].def = d;
      if (all[found].def.onUse == NULL)
        all[found].def.onUse = prevUse;
      if (all[found].def.fluidCapacity == 0)
        all[found].def.fluidCapacity = prevCap;
      if (all[found].def.durability == 0)
        all[found].def.durability = prevDurability;
      if (all[found].def.overlayIcon == NULL)
        all[found].def.overlayIcon = prevOverlay;
      if (all[found].def.slotIcon == NULL)
        all[found].def.slotIcon = prevSlotIcon;
      all[found].blockName = NULL;
    } else {
      ItemBuild entry = {d, NULL};
      arrpush(all, entry);
      if (d.name != NULL) {
        int idx = (int)(ItemHashStr(d.name) & (uint64_t)mergeMask);
        while (mergeSlots[idx] != 0)
          idx = (idx + 1) & mergeMask;
        mergeSlots[idx] = (uint32_t)allCount + 1;
      }
      allCount++;
    }
  }
  free(mergeSlots);

  size_t allocCount = (size_t)(allCount > 0 ? allCount : 1);
  const char **paths = malloc(sizeof(char *) * (allocCount * 3 + 16));
  int tileCap = 16;
  while (tileCap < (int)allocCount * 6 + 32)
    tileCap <<= 1;
  uint32_t *tileSlots = calloc((size_t)tileCap, sizeof(uint32_t));
  int tileMask = tileCap - 1;
  uint16_t *tileIndex = malloc(sizeof(uint16_t) * allocCount);
  uint16_t *overlayIndex = malloc(sizeof(uint16_t) * allocCount);
  uint16_t *slotIndex = malloc(sizeof(uint16_t) * allocCount);
  int npaths = 0;
  for (int i = 0; i < allCount; i++) {
    tileIndex[i] = (uint16_t)FindTile(paths, &npaths, tileSlots, tileMask,
                                      all[i].def.icon);
    overlayIndex[i] = all[i].def.overlayIcon
                          ? (uint16_t)FindTile(paths, &npaths, tileSlots,
                                               tileMask, all[i].def.overlayIcon)
                          : 0;
    slotIndex[i] = all[i].def.slotIcon
                       ? (uint16_t)FindTile(paths, &npaths, tileSlots, tileMask,
                                            all[i].def.slotIcon)
                       : 0;
  }

  int tilesPerRow = (int)ceilf(sqrtf((float)npaths));
  if (tilesPerRow < 16)
    tilesPerRow = 16;
  atlasTilesPerRow = tilesPerRow;
  atlasPixelSize = tilesPerRow * ITEM_ICON_SIZE;

  uint64_t atlasSig = 1469598103934665603ULL;
  atlasSig = AtlasBakeSigAdd(atlasSig, "items");
  {
    char sigBuf[64];
    snprintf(sigBuf, sizeof(sigBuf), "%d:%d:%d", npaths, tilesPerRow,
             ITEM_ICON_SIZE);
    atlasSig = AtlasBakeSigAdd(atlasSig, sigBuf);
  }
  for (int i = 0; i < npaths; i++)
    atlasSig = AtlasBakeSigAdd(atlasSig, paths[i]);

  Image atlasImage = {0};
  bool bakedLoaded = false;
  if (!g_bakeAtlasMode && providence_items_atlas_raw != NULL &&
      providence_items_atlas_sig == atlasSig &&
      providence_items_atlas_npaths == npaths &&
      providence_items_atlas_tilesPerRow == tilesPerRow &&
      providence_items_atlas_pixelSize == atlasPixelSize) {
    size_t need = (size_t)atlasPixelSize * (size_t)atlasPixelSize * 4;
    if ((size_t)providence_items_atlas_raw_len >= need &&
        atlasImage.data == NULL) {
      atlasImage.data = malloc(need);
      memcpy(atlasImage.data, providence_items_atlas_raw, need);
      atlasImage.width = atlasPixelSize;
      atlasImage.height = atlasPixelSize;
      atlasImage.mipmaps = 1;
      atlasImage.format = PIXELFORMAT_UNCOMPRESSED_R8G8B8A8;
      bakedLoaded = true;
    }
  }
  if (!bakedLoaded && !g_bakeAtlasMode && providence_items_atlas_png != NULL &&
      providence_items_atlas_sig == atlasSig &&
      providence_items_atlas_npaths == npaths &&
      providence_items_atlas_tilesPerRow == tilesPerRow &&
      providence_items_atlas_pixelSize == atlasPixelSize) {
    atlasImage = LoadImageFromMemory(".png", providence_items_atlas_png,
                                     (int)providence_items_atlas_png_len);
    if (atlasImage.width == atlasPixelSize &&
        atlasImage.height == atlasPixelSize)
      bakedLoaded = true;
    else if (atlasImage.data != NULL)
      UnloadImage(atlasImage);
  }
  if (!bakedLoaded) {
    atlasImage =
        GenImageColor(atlasPixelSize, atlasPixelSize, (Color){0, 0, 0, 0});
    for (int i = 0; i < npaths; i++) {
      if (paths[i] == NULL)
        continue;
      Image tile = LoadImage(paths[i]);
      if (tile.width > ITEM_ICON_SIZE || tile.height > ITEM_ICON_SIZE) {
        Rectangle crop = {
            0, 0,
            (float)(tile.width < ITEM_ICON_SIZE ? tile.width : ITEM_ICON_SIZE),
            (float)(tile.height < ITEM_ICON_SIZE ? tile.height
                                                 : ITEM_ICON_SIZE)};
        ImageCrop(&tile, crop);
      }
      int tileX = (i % tilesPerRow) * ITEM_ICON_SIZE;
      int tileY = (i / tilesPerRow) * ITEM_ICON_SIZE;
      int offX = (ITEM_ICON_SIZE - tile.width) / 2;
      int offY = (ITEM_ICON_SIZE - tile.height) / 2;
      if (offX < 0)
        offX = 0;
      if (offY < 0)
        offY = 0;
      ImageDrawImage(&atlasImage, tile, tileX + offX, tileY + offY, WHITE);
      UnloadImage(tile);
    }
    if (g_bakeAtlasMode) {
      AtlasBakeEnsureDir();
      ExportImage(atlasImage, "build/atlas/items.png");
      if (atlasImage.format == PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 &&
          atlasImage.data != NULL) {
        FILE *rf = fopen("build/atlas/items.raw", "wb");
        if (rf != NULL) {
          fwrite(atlasImage.data, 1,
                 (size_t)atlasImage.width * (size_t)atlasImage.height * 4, rf);
          fclose(rf);
        }
      }
      AtlasBakeWriteMeta("build/atlas/items.meta", atlasSig, npaths,
                         tilesPerRow, atlasPixelSize);
    }
  }
  if (g_deferTextureUploads) {
    pendingAtlasImage = atlasImage;
    hasPendingAtlas = true;
  } else {
    atlasTexture = LoadTextureFromImage(atlasImage);
    UnloadImage(atlasImage);
  }

  for (int i = 0; i < allCount; i++) {
    int ri = i + 1;
    registry[ri].name = all[i].def.name;
    registry[ri].displayName =
        all[i].def.displayName ? all[i].def.displayName : all[i].def.name;
    registry[ri].iconTile = tileIndex[i];
    registry[ri].overlayTile = overlayIndex[i];
    registry[ri].hasOverlay = all[i].def.overlayIcon != NULL;
    registry[ri].slotIconTile = slotIndex[i];
    registry[ri].hasSlotIcon = all[i].def.slotIcon != NULL;
    registry[ri].maxStack = all[i].def.maxStack;
    registry[ri].type = all[i].def.type;
    registry[ri].blockId = all[i].blockName ? Block_FromName(all[i].blockName)
                                            : all[i].def.blockId;
    registry[ri].hardnessMulti = all[i].def.hardnessMulti;
    registry[ri].breakRadius = all[i].def.breakRadius;
    registry[ri].onUse = all[i].def.onUse;
    registry[ri].tags = all[i].def.tags;
    registry[ri].tooltip = all[i].def.tooltip;
    registry[ri].fluidCapacity = all[i].def.fluidCapacity;
    registry[ri].durability = all[i].def.durability;
    registry[ri].scienceTier = all[i].def.scienceTier;
    registry[ri].instanceKind = all[i].def.instanceKind;
    registry[ri].fuelValue = all[i].def.fuelValue;
  }
  {
    int blockCount = Block_Count();
    unsigned char *blockHasItem =
        calloc((size_t)(blockCount > 0 ? blockCount : 1), 1);
    int nameCap = 16;
    while (nameCap < (int)arrlen(registry) * 2 + 16)
      nameCap <<= 1;
    uint32_t *nameSlots = calloc((size_t)nameCap, sizeof(uint32_t));
    int nameMask = nameCap - 1;
    for (ItemId i = 1; i < (ItemId)arrlen(registry); i++) {
      if (registry[i].type == ITEM_TYPE_BLOCK && registry[i].blockId != 0 &&
          registry[i].blockId < blockCount)
        blockHasItem[registry[i].blockId] = 1;
      if (registry[i].name != NULL) {
        int idx = (int)(ItemHashStr(registry[i].name) & (uint64_t)nameMask);
        while (nameSlots[idx] != 0)
          idx = (idx + 1) & nameMask;
        nameSlots[idx] = (uint32_t)i;
      }
    }
    for (BlockId b = 1; b < blockCount; b++) {
      BlockType *bt = Block_GetType(b);
      if (bt == NULL || bt->name == NULL)
        continue;
      bool hasItem = blockHasItem[b] != 0;
      if (!hasItem) {
        int idx = (int)(ItemHashStr(bt->name) & (uint64_t)nameMask);
        while (nameSlots[idx] != 0) {
          if (strcmp(registry[nameSlots[idx]].name, bt->name) == 0) {
            hasItem = true;
            break;
          }
          idx = (idx + 1) & nameMask;
        }
      }
      if (hasItem)
        continue;
      Item autoItem = {0};
      autoItem.name = ItemOwnStr(bt->name);
      autoItem.displayName = autoItem.name;
      autoItem.maxStack = 64;
      autoItem.type = ITEM_TYPE_BLOCK;
      autoItem.blockId = b;
      if (bt->tags != NULL)
        autoItem.tags = ItemOwnStr(bt->tags);
      if (bt->tooltip != NULL)
        autoItem.tooltip = ItemOwnStr(bt->tooltip);
      arrpush(registry, autoItem);
    }
    free(blockHasItem);
    free(nameSlots);
  }
  free(paths);
  free(tileSlots);
  free(tileIndex);
  free(overlayIndex);
  free(slotIndex);
  arrfree(all);
  itemCount = (ItemId)arrlen(registry);
}

Item *Item_Get(ItemId id) {
  if (registry == NULL)
    arrsetlen(registry, 1);
  if (id >= itemCount)
    return &registry[0];
  return &registry[id];
}

ItemUV Item_GetSlotIconUV(ItemId id) {
  if (id >= itemCount)
    id = 0;
  int tile = registry[id].slotIconTile;
  int col = tile % atlasTilesPerRow;
  int row = tile / atlasTilesPerRow;
  float size = (float)ITEM_ICON_SIZE / (float)atlasPixelSize;
  return (ItemUV){col * size, row * size, (col + 1) * size, (row + 1) * size};
}

ItemUV Item_GetIconUV(ItemId id) {
  if (id >= itemCount)
    id = 0;
  int tile = registry[id].iconTile;
  int col = tile % atlasTilesPerRow;
  int row = tile / atlasTilesPerRow;
  float size = (float)ITEM_ICON_SIZE / (float)atlasPixelSize;
  return (ItemUV){col * size, row * size, (col + 1) * size, (row + 1) * size};
}

ItemId Item_Count(void) { return itemCount; }

Texture2D Item_GetAtlasTexture(void) { return atlasTexture; }

void Item_LoadDusts(const char *path) {
  Json *root = Json_ParseFile(path);
  if (!root) {
    fprintf(stderr, "WARN: could not load dust data: %s\n", path);
    return;
  }
  const Json *arr =
      Json_Type(root) == JSON_ARRAY ? root : Json_Get(root, "dusts");
  if (arr == NULL)
    arr = Json_Get(root, "items");
  if (arr != NULL && Json_Type(arr) == JSON_ARRAY) {
    int n = Json_Len(arr);
    for (int i = 0; i < n; i++) {
      const Json *j = Json_At(arr, i);
      if (!j || Json_Type(j) != JSON_OBJECT)
        continue;
      const char *name = Json_Str(Json_Get(j, "name"));
      if (!name || !name[0])
        continue;
      char color[96], display[160], icon[384];
      Material_ColorDisplay(name, color, sizeof(color));
      snprintf(display, sizeof(display), "%s Dust", color);
      snprintf(icon, sizeof(icon), "assets/item/dusts/%s_dust.png", name);
      ItemDef def = {0};
      def.name = display;
      def.displayName = display;
      def.icon = icon;
      def.maxStack = 64;
      def.type = ITEM_TYPE_MATERIAL;
      def.fuelValue = (uint32_t)Json_Num(Json_Get(j, "fuelValue"), 0);
      def.tags = def.fuelValue > 0 ? "dust,fuel" : "dust";
      Item_Register(def);
    }
  }
  Json_Free(root);
}

static double ToolDurabilityFactor(const char *toolFile) {
  if (strcmp(toolFile, "hammer") == 0)
    return 1.5;
  if (strcmp(toolFile, "wrench") == 0)
    return 1.3;
  if (strcmp(toolFile, "saw") == 0)
    return 1.25;
  if (strcmp(toolFile, "mortar") == 0)
    return 1.25;
  if (strcmp(toolFile, "knife") == 0)
    return 1.1;
  if (strcmp(toolFile, "file") == 0)
    return 0.8;
  if (strcmp(toolFile, "wire_cutter") == 0)
    return 0.65;
  return 1.0;
}

void Item_LoadTools(const char *toolsPath) {
  VoltageTier_LoadData("core/voltage_data.json");
  MaterialData_Load("core/material_data.json");
  Json *root = Json_ParseFile(toolsPath);
  if (!root) {
    fprintf(stderr, "WARN: could not load tool data: %s\n", toolsPath);
    return;
  }
  const Json *tools = Json_Get(root, "tools");
  if (tools == NULL || Json_Type(tools) != JSON_ARRAY) {
    Json_Free(root);
    return;
  }
  int toolCount = Json_Len(tools);
  int matCount = MaterialData_Count();
  for (int mi = 0; mi < matCount; mi++) {
    const MaterialData *mat = MaterialData_Get(mi);
    if (mat == NULL || mat->name[0] == '\0')
      continue;
    const char *display =
        mat->displayName[0] != '\0' ? mat->displayName : mat->name;
    const VoltageTierDef *td = VoltageTier_Find(mat->maxTier);
    int tier = td != NULL ? (int)td->tier : 0;
    for (int ti = 0; ti < toolCount; ti++) {
      const Json *tj = Json_At(tools, ti);
      if (tj == NULL || Json_Type(tj) != JSON_OBJECT)
        continue;
      const char *toolName = Json_Str(Json_Get(tj, "name"));
      const char *toolFile = Json_Str(Json_Get(tj, "file"));
      if (toolName == NULL || toolName[0] == '\0' || toolFile == NULL ||
          toolFile[0] == '\0')
        continue;
      double base = 80.0 + 60.0 * tier + 75.0 * mat->timeValue;
      if (!mat->hasOre)
        base *= 1.6;
      base *= ToolDurabilityFactor(toolFile);
      long durability = llrint(base);
      if (durability < 50)
        durability = 50;
      if (durability > 9999)
        durability = 9999;
      char name[192], icon[384], tags[128];
      snprintf(name, sizeof(name), "%s %s", display, toolName);
      snprintf(icon, sizeof(icon), "assets/item/tools/%s_%s.png", mat->name,
               toolFile);
      snprintf(tags, sizeof(tags), "tool:%s", toolFile);
      ItemDef def = {0};
      def.name = name;
      def.displayName = name;
      def.icon = icon;
      def.maxStack = 1;
      def.durability = (uint16_t)durability;
      def.hardnessMulti = 1.0f + 0.5f * (float)tier;
      def.breakRadius = (uint8_t)Json_Num(Json_Get(tj, "breakRadius"), 0);
      def.type = ITEM_TYPE_TOOL;
      def.tags = tags;
      Item_Register(def);
    }
  }
  Json_Free(root);
}

typedef struct {
  char name[192];
  int tierIndex;
  char tierName[32];
  char form[96];
} VoltagePartEntry;

static int VoltagePartEntryCmp(const void *a, const void *b) {
  return strcmp(((const VoltagePartEntry *)a)->name,
                ((const VoltagePartEntry *)b)->name);
}

static const char *VoltagePartKey(const char *form) {
  if (strcmp(form, "electric_motor") == 0)
    return "motor";
  if (strcmp(form, "electric_piston") == 0)
    return "piston";
  if (strcmp(form, "electric_pump") == 0)
    return "pump";
  if (strcmp(form, "conveyor_module") == 0)
    return "conveyor";
  return form;
}

static bool ItemFileExists(const char *path) {
  FILE *f = fopen(path, "rb");
  if (f == NULL)
    return false;
  fclose(f);
  return true;
}

void Item_LoadVoltageParts(const char *voltagePath) {
  VoltageTier_LoadData(voltagePath);
  Json *root = Json_ParseFile(voltagePath);
  if (!root) {
    fprintf(stderr, "WARN: could not load voltage data: %s\n", voltagePath);
    return;
  }
  const Json *rows =
      Json_Type(root) == JSON_ARRAY ? root : Json_Get(root, "tiers");
  if (rows == NULL || Json_Type(rows) != JSON_ARRAY) {
    Json_Free(root);
    return;
  }
  char tiers[VOLT_COUNT][32];
  int tierCount = 0;
  int rowCount = Json_Len(rows);
  for (int i = 0; i < rowCount && tierCount < VOLT_COUNT; i++) {
    const Json *el = Json_At(rows, i);
    if (el == NULL || Json_Type(el) != JSON_OBJECT)
      continue;
    const char *name = Json_Str(Json_Get(el, "name"));
    if (name == NULL || name[0] == '\0')
      continue;
    snprintf(tiers[tierCount], sizeof(tiers[tierCount]), "%s", name);
    tierCount++;
  }
  Json_Free(root);

  const char *itemDir = "assets/item/voltages";
  char (*forms)[96] = NULL;
  int formCount = 0, formCap = 0;
  DIR *dir = opendir(itemDir);
  if (dir == NULL)
    return;
  struct dirent *ent;
  while ((ent = readdir(dir)) != NULL) {
    size_t len = strlen(ent->d_name);
    const char *suffix = "_base.png";
    size_t slen = strlen(suffix);
    if (len <= slen || strcmp(ent->d_name + len - slen, suffix) != 0)
      continue;
    if (formCount >= formCap) {
      formCap = formCap > 0 ? formCap * 2 : 16;
      forms = realloc(forms, (size_t)formCap * sizeof(*forms));
      if (forms == NULL)
        break;
    }
    size_t stem = len - slen;
    if (stem >= sizeof(forms[formCount]))
      stem = sizeof(forms[formCount]) - 1;
    memcpy(forms[formCount], ent->d_name, stem);
    forms[formCount][stem] = '\0';
    formCount++;
  }
  closedir(dir);
  if (forms == NULL)
    return;
  for (int i = 0; i < formCount; i++)
    for (int j = i + 1; j < formCount; j++)
      if (strcmp(forms[j], forms[i]) < 0) {
        char tmp[96];
        memcpy(tmp, forms[i], sizeof(tmp));
        memcpy(forms[i], forms[j], sizeof(tmp));
        memcpy(forms[j], tmp, sizeof(tmp));
      }

  VoltagePartEntry *entries = NULL;
  int entryCount = 0, entryCap = 0;
  for (int ti = 0; ti < tierCount; ti++) {
    const char *tier = tiers[ti];
    char low[32];
    size_t tl = strlen(tier);
    if (tl >= sizeof(low))
      tl = sizeof(low) - 1;
    for (size_t k = 0; k < tl; k++)
      low[k] = (char)tolower((unsigned char)tier[k]);
    low[tl] = '\0';
    const VoltageTierDef *td = VoltageTier_Find(tier);
    int tierIndex = td != NULL ? (int)td->tier : ti;
    for (int fi = 0; fi < formCount; fi++) {
      const char *form = forms[fi];
      char texPath[512];
      snprintf(texPath, sizeof(texPath), "%s/%s_%s.png", itemDir, low, form);
      if (!ItemFileExists(texPath))
        continue;
      if (entryCount >= entryCap) {
        entryCap = entryCap > 0 ? entryCap * 2 : 64;
        entries = realloc(entries, (size_t)entryCap * sizeof(*entries));
        if (entries == NULL)
          break;
      }
      VoltagePartEntry *e = &entries[entryCount++];
      char title[96];
      Material_ColorDisplay(form, title, sizeof(title));
      snprintf(e->name, sizeof(e->name), "%s %s", tier, title);
      e->tierIndex = tierIndex;
      snprintf(e->tierName, sizeof(e->tierName), "%s", tier);
      snprintf(e->form, sizeof(e->form), "%s", form);
    }
  }
  free(forms);
  if (entries == NULL)
    return;
  qsort(entries, (size_t)entryCount, sizeof(*entries), VoltagePartEntryCmp);
  for (int i = 0; i < entryCount; i++) {
    VoltagePartEntry *e = &entries[i];
    char low[32];
    size_t tl = strlen(e->tierName);
    if (tl >= sizeof(low))
      tl = sizeof(low) - 1;
    for (size_t k = 0; k < tl; k++)
      low[k] = (char)tolower((unsigned char)e->tierName[k]);
    low[tl] = '\0';
    char icon[512], tags[160];
    snprintf(icon, sizeof(icon), "%s/%s_%s.png", itemDir, low, e->form);
    snprintf(tags, sizeof(tags), "voltage,voltage_part:%s",
             VoltagePartKey(e->form));
    ItemDef def = {0};
    def.name = e->name;
    def.displayName = e->name;
    def.icon = icon;
    def.maxStack = 64;
    def.type = ITEM_TYPE_MATERIAL;
    def.tags = tags;
    def.scienceTier = (uint8_t)e->tierIndex;
    Item_Register(def);
  }
  free(entries);
}

static uint8_t ItemTierOf(const MaterialData *mat) {
  int vt = Material_VoltageTierIndex(mat);
  if (vt >= 0)
    return (uint8_t)vt;
  if (mat->maxTier[0] == '\0')
    return 0;
  const VoltageTierDef *td = VoltageTier_Find(mat->maxTier);
  return td != NULL ? (uint8_t)td->tier : 0;
}

static void Item_LoadFormDir(const char *dirPath, bool onlyTierMaterials,
                             bool includeBlockItems) {
  VoltageTier_LoadData("core/voltage_data.json");
  MaterialData_Load("core/material_data.json");
  Json *partRoot = Json_ParseFile("core/part_materials.json");

  char (*formFiles)[128] = NULL;
  int formCount = 0, formCap = 0;
  DIR *dir = opendir(dirPath);
  if (dir == NULL) {
    if (partRoot)
      Json_Free(partRoot);
    return;
  }
  struct dirent *ent;
  while ((ent = readdir(dir)) != NULL) {
    size_t len = strlen(ent->d_name);
    const char *suffix = "_base.png";
    size_t slen = strlen(suffix);
    if (len <= slen || strcmp(ent->d_name + len - slen, suffix) != 0)
      continue;
    if (formCount >= formCap) {
      formCap = formCap > 0 ? formCap * 2 : 32;
      formFiles = realloc(formFiles, (size_t)formCap * sizeof(*formFiles));
      if (formFiles == NULL)
        break;
    }
    snprintf(formFiles[formCount], sizeof(formFiles[formCount]), "%s",
             ent->d_name);
    formCount++;
  }
  closedir(dir);
  for (int i = 0; i < formCount; i++)
    for (int j = i + 1; j < formCount; j++)
      if (strcmp(formFiles[j], formFiles[i]) < 0) {
        char tmp[128];
        memcpy(tmp, formFiles[i], sizeof(tmp));
        memcpy(formFiles[i], formFiles[j], sizeof(tmp));
        memcpy(formFiles[j], tmp, sizeof(tmp));
      }

  int matCount = MaterialData_Count();
  char (*formNames)[96] = NULL;
  unsigned char *formInNoOre = NULL, *formIsConc = NULL, *formIsCrystal = NULL;
  unsigned char *formAllowed = NULL;
  if (formCount > 0) {
    static const char *const noOreForms[] = {
        "concentrated", "crushed",   "crushed_purified", "crushed_refined",
        "dust_impure",  "dust_pure", "powder",           "raw_ore",
        "shard",        "sludge",
    };
    formNames = calloc((size_t)formCount, sizeof(*formNames));
    formInNoOre = calloc((size_t)formCount, 1);
    formIsConc = calloc((size_t)formCount, 1);
    formIsCrystal = calloc((size_t)formCount, 1);
    int matCap = 16;
    while (matCap < matCount * 4 + 16)
      matCap <<= 1;
    uint32_t *matSlots = calloc((size_t)matCap, sizeof(uint32_t));
    int matMask = matCap - 1;
    for (int mi2 = 0; mi2 < matCount; mi2++) {
      const MaterialData *m = MaterialData_Get(mi2);
      if (m == NULL || m->name[0] == '\0')
        continue;
      int idx = (int)(ItemHashStr(m->name) & (uint64_t)matMask);
      while (matSlots[idx] != 0)
        idx = (idx + 1) & matMask;
      matSlots[idx] = (uint32_t)mi2 + 1;
    }
    if (partRoot != NULL && matCount > 0)
      formAllowed = calloc((size_t)formCount * (size_t)matCount, 1);
    for (int fi = 0; fi < formCount; fi++) {
      char *fb = formNames[fi];
      snprintf(fb, sizeof(formNames[fi]), "%s", formFiles[fi]);
      size_t fl = strlen(fb);
      if (fl > 9)
        fb[fl - 9] = '\0';
      for (size_t k = 0; k < sizeof(noOreForms) / sizeof(noOreForms[0]); k++)
        if (strcmp(fb, noOreForms[k]) == 0)
          formInNoOre[fi] = 1;
      formIsConc[fi] = strcmp(fb, "concentrated") == 0;
      formIsCrystal[fi] = strcmp(fb, "crystal") == 0;
      if (formAllowed != NULL) {
        const Json *allowed = Json_Get(partRoot, fb);
        if (allowed != NULL && Json_Type(allowed) == JSON_ARRAY) {
          int an = Json_Len(allowed);
          for (int ai = 0; ai < an; ai++) {
            const char *nm = Json_Str(Json_At(allowed, ai));
            if (nm == NULL)
              continue;
            int idx = (int)(ItemHashStr(nm) & (uint64_t)matMask);
            while (matSlots[idx] != 0) {
              const MaterialData *m = MaterialData_Get((int)matSlots[idx] - 1);
              if (m != NULL && strcmp(m->name, nm) == 0) {
                formAllowed[(size_t)fi * matCount + (matSlots[idx] - 1)] = 1;
                break;
              }
              idx = (idx + 1) & matMask;
            }
          }
        } else {
          memset(&formAllowed[(size_t)fi * matCount], 1, (size_t)matCount);
        }
      }
    }
    free(matSlots);
  }
  for (int mi = 0; mi < matCount; mi++) {
    const MaterialData *mat = MaterialData_Get(mi);
    if (mat == NULL || mat->name[0] == '\0')
      continue;
    if (onlyTierMaterials) {
      bool allowed = false;
      for (int t = 0; t < VOLT_COUNT && !allowed; t++) {
        const VoltageTierDef *td = VoltageTier_Get((VoltageTier)t);
        allowed = td != NULL && td->ingotMaterial != NULL &&
                  strcmp(td->ingotMaterial, mat->name) == 0;
      }
      if (!allowed)
        continue;
    }
    uint8_t tier = ItemTierOf(mat);
    for (int fi = 0; fi < formCount; fi++) {
      const char *form = formNames[fi];
      bool excluded =
          (!mat->hasOre && formInNoOre[fi]) ||
          (formIsConc[fi] && strcasecmp(mat->concentration, "leach") == 0) ||
          (formIsCrystal[fi] && !mat->hasCrystal) ||
          (formAllowed != NULL && !formAllowed[(size_t)fi * matCount + mi]);
      if (excluded)
        continue;
      char display[192], icon[512], tags[192];
      Material_FormName(display, sizeof(display), form, mat->name);
      snprintf(icon, sizeof(icon), "%s/%s_%s.png", dirPath, mat->name, form);
      bool isFuelForm = mat->fuelValue > 0 && (strcmp(form, "dust") == 0 ||
                                               strcmp(form, "dust_pure") == 0 ||
                                               strcmp(form, "powder") == 0);
      snprintf(tags, sizeof(tags), "%s,voltage_form:%s%s", form, form,
               isFuelForm ? ",fuel" : "");
      ItemDef def = {0};
      def.fuelValue = isFuelForm ? mat->fuelValue : 0;
      def.name = display;
      def.displayName = display;
      def.icon = icon;
      def.maxStack = 64;
      def.type = ITEM_TYPE_MATERIAL;
      def.tags = tags;
      def.scienceTier = tier;
      Item_Register(def);
    }
  }

  if (includeBlockItems) {
    for (int pass = 0; pass < 2; pass++) {
      for (int mi = 0; mi < matCount; mi++) {
        const MaterialData *mat = MaterialData_Get(mi);
        if (mat == NULL || mat->name[0] == '\0')
          continue;
        if (pass == 0 && !mat->hasOre)
          continue;
        const char *suffix = pass == 0 ? "_ore.png" : "_block.png";
        const char *word = pass == 0 ? "Ore" : "Block";
        char tex[512];
        snprintf(tex, sizeof(tex), "assets/block/ores/%s%s", mat->name, suffix);
        if (!ItemFileExists(tex))
          continue;
        char color[96], name[192];
        Material_ColorDisplay(mat->name, color, sizeof(color));
        snprintf(name, sizeof(name), "%s %s", color, word);
        ItemDef def = {0};
        def.name = name;
        def.displayName = name;
        def.icon = tex;
        def.maxStack = 64;
        def.type = ITEM_TYPE_BLOCK;
        def.blockId = Block_FromName(name);
        def.scienceTier = ItemTierOf(mat);
        Item_Register(def);
      }
    }
  }

  free(formFiles);
  free(formNames);
  free(formInNoOre);
  free(formIsConc);
  free(formIsCrystal);
  free(formAllowed);
  if (partRoot)
    Json_Free(partRoot);
}

void Item_LoadOres(const char *dirPath) {
  Item_LoadFormDir(dirPath, false, true);
}

void Item_LoadMisc(const char *dirPath) {
  Item_LoadFormDir(dirPath, false, false);
}

void Item_LoadVoltageMaterials(const char *dirPath) {
  Item_LoadFormDir(dirPath, true, false);
}

static const struct {
  const char *form;
  const char *disp;
} providenceForms[] = {
    {"ingot", "Ingot"},
    {"bolt", "Bolt"},
    {"dust_small", "Small Dust"},
    {"dust_tiny", "Tiny Dust"},
    {"foil", "Foil"},
    {"gear", "Gear"},
    {"gear_small", "Small Gear"},
    {"lens", "Lens"},
    {"nugget", "Nugget"},
    {"plate", "Plate"},
    {"plate_dense", "Dense Plate"},
    {"plate_double", "Double Plate"},
    {"ring", "Ring"},
    {"rod", "Rod"},
    {"rod_long", "Long Rod"},
    {"rotor", "Rotor"},
    {"round", "Round"},
    {"screw", "Screw"},
    {"small_parts", "Small Parts"},
    {"spring", "Spring"},
    {"spring_small", "Small Spring"},
    {"wire_fine", "Fine Wire"},
};

void Item_LoadProvidence(void) {
  const char *ingotDir = "assets/item/providence";
  bool hasBlockBase = ItemFileExists("assets/block/ores/block_base.png");
  bool hasCoreBase = ItemFileExists("assets/item/providence/core_base.png");
  for (int level = 1; level <= 12; level++) {
    char ingotPath[256];
    snprintf(ingotPath, sizeof(ingotPath), "%s/providence_%d.png", ingotDir,
             level);
    if (!ItemFileExists(ingotPath))
      continue;
    for (size_t fi = 0;
         fi < sizeof(providenceForms) / sizeof(providenceForms[0]); fi++) {
      const char *form = providenceForms[fi].form;
      char basePath[384];
      snprintf(basePath, sizeof(basePath), "assets/item/misc/%s_base.png",
               form);
      if (strcmp(form, "ingot") == 0 && !ItemFileExists(basePath))
        snprintf(basePath, sizeof(basePath), "assets/item/ores/ingot_base.png");
      if (!ItemFileExists(basePath))
        continue;
      char name[192], icon[512];
      snprintf(name, sizeof(name), "Providence %d %s", level,
               providenceForms[fi].disp);
      snprintf(icon, sizeof(icon), "%s/providence_%s_%d.png", ingotDir, form,
               level);
      ItemDef def = {0};
      def.name = name;
      def.displayName = name;
      def.icon = icon;
      def.maxStack = 64;
      def.type = ITEM_TYPE_MATERIAL;
      Item_Register(def);
    }
  }
  if (hasCoreBase) {
    for (int level = 1; level <= 12; level++) {
      char ingotPath[256];
      snprintf(ingotPath, sizeof(ingotPath), "%s/providence_%d.png", ingotDir,
               level);
      if (!ItemFileExists(ingotPath))
        continue;
      char name[192], icon[512];
      snprintf(name, sizeof(name), "Providence %d Core", level);
      snprintf(icon, sizeof(icon), "%s/providence_core_%d.png", ingotDir,
               level);
      ItemDef def = {0};
      def.name = name;
      def.displayName = name;
      def.icon = icon;
      def.maxStack = 64;
      def.type = ITEM_TYPE_MATERIAL;
      def.tags = "providence_core";
      Item_Register(def);
    }
  }
  if (hasBlockBase) {
    for (int level = 1; level <= 12; level++) {
      char ingotPath[256];
      snprintf(ingotPath, sizeof(ingotPath), "%s/providence_%d.png", ingotDir,
               level);
      if (!ItemFileExists(ingotPath))
        continue;
      char name[192], icon[512];
      snprintf(name, sizeof(name), "Providence %d Block", level);
      snprintf(icon, sizeof(icon),
               "assets/block/providence/providence_block_%d.png", level);
      ItemDef def = {0};
      def.name = name;
      def.displayName = name;
      def.icon = icon;
      def.maxStack = 64;
      def.type = ITEM_TYPE_BLOCK;
      def.blockId = Block_FromName(name);
      Item_Register(def);
    }
  }
}

void Item_LoadManifest(const char *path) {
  Json *root = Json_ParseFile(path);
  if (!root) {
    fprintf(stderr, "WARN: could not load item manifest: %s\n", path);
    return;
  }
  const Json *arr =
      Json_Type(root) == JSON_ARRAY ? root : Json_Get(root, "items");
  if (arr && Json_Type(arr) == JSON_ARRAY) {
    int n = Json_Len(arr);
    for (int i = 0; i < n; i++) {
      const Json *j = Json_At(arr, i);
      if (!j || Json_Type(j) != JSON_OBJECT)
        continue;
      const char *name = Json_Str(Json_Get(j, "name"));
      if (!name || !name[0])
        continue;
      ItemDef def = {0};
      def.name = name;
      def.displayName = Json_Str(Json_Get(j, "displayName"));
      def.icon = Json_Str(Json_Get(j, "icon"));
      def.overlayIcon = Json_Str(Json_Get(j, "overlayIcon"));
      def.slotIcon = Json_Str(Json_Get(j, "slotIcon"));
      if (def.slotIcon == NULL)
        def.slotIcon = Json_Str(Json_Get(j, "slotTex"));
      def.maxStack = (uint32_t)Json_Num(Json_Get(j, "maxStack"), 64);
      def.tooltip = Json_Str(Json_Get(j, "tooltip"));
      def.fluidCapacity = (uint32_t)Json_Num(Json_Get(j, "fluidCapacity"), 0);
      def.durability = (uint16_t)Json_Num(Json_Get(j, "durability"), 0);
      def.fuelValue = (uint32_t)Json_Num(Json_Get(j, "fuelValue"), 0);
      const Json *tierJson = Json_Get(j, "tier");
      if (tierJson != NULL) {
        if (Json_Type(tierJson) == JSON_STRING) {
          const VoltageTierDef *td = VoltageTier_Find(Json_Str(tierJson));
          if (td != NULL)
            def.scienceTier = (uint8_t)td->tier;
        } else {
          int t = (int)Json_Num(tierJson, 0);
          if (t >= 0 && t < VOLT_COUNT)
            def.scienceTier = (uint8_t)t;
        }
      }
      const char *bn = Json_Str(Json_Get(j, "block"));
      const char *type = Json_Str(Json_Get(j, "type"));
      def.type = ITEM_TYPE_MATERIAL;
      if (type) {
        if (strcasecmp(type, "block") == 0)
          def.type = ITEM_TYPE_BLOCK;
        else if (strcasecmp(type, "tool") == 0)
          def.type = ITEM_TYPE_TOOL;
        else if (strcasecmp(type, "consumable") == 0)
          def.type = ITEM_TYPE_CONSUMABLE;
      } else if (bn) {
        def.type = ITEM_TYPE_BLOCK;
      }
      if (def.type == ITEM_TYPE_BLOCK && bn)
        def.blockId = Block_FromName(bn);
      else
        def.blockId = (uint16_t)Json_Num(Json_Get(j, "blockId"), 0);
      def.hardnessMulti = (float)Json_Num(Json_Get(j, "hardnessMulti"), 0.0);
      def.breakRadius = (uint8_t)Json_Num(Json_Get(j, "breakRadius"), 0);
      def.tags = Json_Str(Json_Get(j, "tags"));
      Item_Register(def);
    }
  }
  Json_Free(root);
}

ItemId Item_FromName(const char *name) {
  if (name == NULL)
    return ITEM_NONE;
  ItemHashLock();
  ItemId result = ITEM_NONE;
  ItemHashSync();
  if (itemNameHashSlots != NULL) {
    int mask = itemNameHashCap - 1;
    int idx = (int)(ItemHashStr(name) & (uint64_t)mask);
    for (;;) {
      uint32_t slot = itemNameHashSlots[idx];
      if (slot == 0)
        break;
      if (strcmp(registry[slot - 1].name, name) == 0) {
        result = (ItemId)(slot - 1);
        goto done;
      }
      idx = (idx + 1) & mask;
    }
  }
  for (ItemId i = 0; i < itemCount; i++) {
    if (registry[i].name != NULL && strcmp(registry[i].name, name) == 0) {
      result = i;
      goto done;
    }
  }
done:
  ItemHashUnlock();
  return result;
}

ItemId Item_ForBlock(uint16_t blockId) {
  ItemHashLock();
  ItemId result = ITEM_NONE;
  if (itemByBlock != NULL && itemByBlockForCount == itemCount &&
      itemByBlockForBlocks == (int)Block_Count() &&
      (int)blockId < itemByBlockCap) {
    result = itemByBlock[blockId];
    goto done;
  }
  if (itemCount > 0) {
    ItemRebuildBlockTable();
    if ((int)blockId < itemByBlockCap) {
      result = itemByBlock[blockId];
      goto done;
    }
  }
  for (ItemId i = 0; i < itemCount; i++) {
    if (registry[i].type == ITEM_TYPE_BLOCK && registry[i].blockId == blockId) {
      result = i;
      goto done;
    }
  }
done:
  ItemHashUnlock();
  return result;
}

bool Item_Use(Item *item, ItemStack *stack, struct GameState *game, int button,
              bool holding) {
  if (item == NULL || item->onUse == NULL)
    return false;
  return item->onUse(item, stack, game, button, holding);
}

static void ItemParseTags(Item *it) {
  if (it->tagsParsed)
    return;
  it->tagsParsed = true;
  if (it->tags == NULL)
    return;
  const char *p = it->tags;
  while (*p) {
    while (*p == ',' || *p == ' ')
      p++;
    if (*p == '\0')
      break;
    const char *start = p;
    while (*p && *p != ',' && *p != ' ')
      p++;
    size_t len = (size_t)(p - start);
    if (len == 0)
      continue;
    char *tok = malloc(len + 1);
    if (tok == NULL)
      break;
    memcpy(tok, start, len);
    tok[len] = '\0';
    arrpush(it->parsedTags, tok);
  }
  it->parsedTagCount = (int)arrlen(it->parsedTags);
}

bool Item_HasTag(ItemId id, const char *tag) {
  if (tag == NULL || tag[0] == 0)
    return false;
  Item *it = Item_Get(id);
  ItemParseTags(it);
  for (int i = 0; i < it->parsedTagCount; i++) {
    if (strcmp(it->parsedTags[i], tag) == 0)
      return true;
  }
  return false;
}

bool ItemStack_IsEmpty(const ItemStack *s) {
  return s == NULL || s->id == ITEM_NONE || s->count == 0;
}

void ItemStack_Clear(ItemStack *s) {
  if (s == NULL)
    return;
  *s = (ItemStack){0};
}

void ItemStack_SaveToBuf(SaveBuf *buf, const ItemStack *stack) {
  static const ItemStack empty = {0};
  const ItemStack *st = stack != NULL ? stack : &empty;
  SaveBuf_U32(buf, (uint32_t)st->id);
  SaveBuf_U64(buf, st->count);
  SaveBuf_U32(buf, (uint32_t)st->fluid.id);
  SaveBuf_U32(buf, st->fluid.amount);
  SaveBuf_U32(buf, (uint32_t)st->durability);
  if (World_SaveWriteVersion() >= 18)
    SaveBuf_U32(buf, st->instanceId);
}

bool ItemStack_LoadFromBuf(SaveCursor *cursor, ItemStack *stack) {
  uint32_t v32 = 0;
  uint64_t v64 = 0;
  if (stack == NULL || !SaveCursor_U32(cursor, &v32))
    return false;
  stack->id = (ItemId)v32;
  if (!SaveCursor_U64(cursor, &v64))
    return false;
  stack->count = v64;
  if (!SaveCursor_U32(cursor, &v32))
    return false;
  stack->fluid.id = (FluidId)v32;
  if (!SaveCursor_U32(cursor, &v32))
    return false;
  stack->fluid.amount = v32;
  if (!SaveCursor_U32(cursor, &v32))
    return false;
  stack->durability = (uint16_t)v32;
  stack->instanceId = 0;
  if (World_SaveLoadVersion() >= 18) {
    if (!SaveCursor_U32(cursor, &stack->instanceId))
      return false;
  } else if (stack->id != ITEM_NONE && stack->durability != 0) {
    Item *it = Item_Get(stack->id);
    if (it != NULL && it->instanceKind != NULL && it->durability == 0) {
      stack->instanceId = stack->durability;
      stack->durability = 0;
    }
  }
  return true;
}

int ItemStack_Max(ItemId id) {
  if (id == ITEM_NONE)
    return 0;
  Item *it = Item_Get(id);
  if (it == NULL)
    return 1;
  if (it->durability > 0 || it->instanceKind != NULL)
    return 1;
  uint32_t m = it->maxStack;
  if (m == 0)
    return 1;
  return m > 0x7fffffffU ? 0x7fffffff : (int)m;
}

static uint32_t *defaultMaxStacks = NULL;
static int defaultMaxStacksCap = 0;

void Item_ApplyStackSize(uint32_t size) {
  int n = Item_Count();
  if (n > defaultMaxStacksCap) {
    uint32_t *grown = realloc(defaultMaxStacks, sizeof(uint32_t) * (size_t)n);
    if (grown == NULL)
      return;
    for (int i = defaultMaxStacksCap; i < n; i++) {
      Item *it = Item_Get((ItemId)i);
      grown[i] = it != NULL ? it->maxStack : 0;
    }
    defaultMaxStacks = grown;
    defaultMaxStacksCap = n;
  }
  if (size > 0x7fffffffU)
    size = 0x7fffffffU;
  for (int i = 1; i < n; i++) {
    Item *it = Item_Get((ItemId)i);
    if (it == NULL || it->durability > 0 || it->instanceKind != NULL)
      continue;
    it->maxStack = size != 0 ? size : defaultMaxStacks[i];
  }
}

bool ItemStack_CanMerge(const ItemStack *dst, ItemId id, uint64_t count) {
  if (dst == NULL || id == ITEM_NONE || count == 0)
    return false;
  uint64_t max = (uint64_t)ItemStack_Max(id);
  if (ItemStack_IsEmpty(dst))
    return count <= max;
  if (dst->id != id)
    return false;
  Item *it = Item_Get(id);
  if (it && it->fluidCapacity > 0)
    return false;
  if (it && it->durability > 0)
    return false;
  if (dst->fluid.id != 0 || dst->fluid.amount != 0)
    return false;
  if (dst->count >= max)
    return false;
  return count <= max - dst->count;
}

bool ItemStack_Merge(ItemStack *dst, ItemId id, uint64_t count) {
  if (!ItemStack_CanMerge(dst, id, count))
    return false;
  if (ItemStack_IsEmpty(dst)) {
    dst->id = id;
    dst->fluid.id = 0;
    dst->fluid.amount = 0;
    Item *it = Item_Get(id);
    dst->durability = it != NULL ? it->durability : 0;
  }
  dst->count += count;
  return true;
}

bool ItemStack_Wear(ItemStack *stack) {
  if (stack == NULL || stack->id == ITEM_NONE)
    return false;
  Item *it = Item_Get(stack->id);
  if (it == NULL || it->durability == 0)
    return false;
  uint16_t cur = stack->durability != 0 ? stack->durability : it->durability;
  if (cur <= 1)
    *stack = (ItemStack){0};
  else
    stack->durability = (uint16_t)(cur - 1);
  return true;
}

void Item_FlushPendingAtlas(void) {
  if (!hasPendingAtlas)
    return;
  atlasTexture = LoadTextureFromImage(pendingAtlasImage);
  UnloadImage(pendingAtlasImage);
  pendingAtlasImage = (Image){0};
  hasPendingAtlas = false;
}

void Item_UnloadRegistry(void) {
  if (registry != NULL) {
    for (int i = 0; i < itemCount; i++) {
      for (int t = 0; t < registry[i].parsedTagCount; t++)
        free(registry[i].parsedTags[t]);
      arrfree(registry[i].parsedTags);
      registry[i].parsedTags = NULL;
      registry[i].parsedTagCount = 0;
      registry[i].tagsParsed = false;
    }
  }
  if (hasPendingAtlas) {
    UnloadImage(pendingAtlasImage);
    pendingAtlasImage = (Image){0};
    hasPendingAtlas = false;
  }
  UnloadTexture(atlasTexture);
  free(defaultMaxStacks);
  defaultMaxStacks = NULL;
  defaultMaxStacksCap = 0;
}

typedef struct ItemInstanceEntry {
  const ItemInstanceKind *kind;
  uint32_t id;
  void *payload;
} ItemInstanceEntry;

static const ItemInstanceKind **instanceKinds = NULL;
static int instanceKindCount = 0, instanceKindCap = 0;
static ItemInstanceEntry *instanceEntries = NULL;
static int instanceEntryCount = 0, instanceEntryCap = 0;
static uint32_t instanceNextId = 0;

const ItemInstanceKind *ItemInstance_FindKind(const char *name) {
  if (name == NULL)
    return NULL;
  for (int i = 0; i < instanceKindCount; i++)
    if (strcmp(instanceKinds[i]->name, name) == 0)
      return instanceKinds[i];
  return NULL;
}

bool ItemInstance_RegisterKind(const ItemInstanceKind *kind) {
  if (kind == NULL || kind->name == NULL || kind->payloadSize == 0)
    return false;
  if (kind->serialize == NULL && kind->deserialize == NULL &&
      kind->stackCount > 0 &&
      kind->payloadSize != (size_t)kind->stackCount * sizeof(ItemStack))
    return false;
  if (ItemInstance_FindKind(kind->name) != NULL)
    return false;
  if (instanceKindCount >= instanceKindCap) {
    int newCap = instanceKindCap > 0 ? instanceKindCap * 2 : 8;
    const ItemInstanceKind **grown =
        realloc(instanceKinds, sizeof(*grown) * (size_t)newCap);
    if (grown == NULL)
      return false;
    instanceKinds = grown;
    instanceKindCap = newCap;
  }
  instanceKinds[instanceKindCount++] = kind;
  return true;
}

static ItemInstanceEntry *ItemInstance_FindEntry(const ItemInstanceKind *kind,
                                                 uint32_t id) {
  if (kind == NULL || id == 0)
    return NULL;
  for (int i = 0; i < instanceEntryCount; i++)
    if (instanceEntries[i].kind == kind && instanceEntries[i].id == id)
      return &instanceEntries[i];
  return NULL;
}

bool ItemInstance_Add(const char *kindName, uint32_t id, void **payloadOut) {
  const ItemInstanceKind *kind = ItemInstance_FindKind(kindName);
  if (kind == NULL || id == 0 || payloadOut == NULL)
    return false;
  ItemInstanceEntry *entry = ItemInstance_FindEntry(kind, id);
  if (entry != NULL) {
    *payloadOut = entry->payload;
    return true;
  }
  void *payload = calloc(1, kind->payloadSize);
  if (payload == NULL)
    return false;
  if (instanceEntryCount >= instanceEntryCap) {
    int newCap = instanceEntryCap > 0 ? instanceEntryCap * 2 : 16;
    ItemInstanceEntry *grown =
        realloc(instanceEntries, sizeof(*grown) * (size_t)newCap);
    if (grown == NULL) {
      free(payload);
      return false;
    }
    instanceEntries = grown;
    instanceEntryCap = newCap;
  }
  entry = &instanceEntries[instanceEntryCount++];
  entry->kind = kind;
  entry->id = id;
  entry->payload = payload;
  *payloadOut = payload;
  return true;
}

void *ItemInstance_Get(const char *kindName, ItemStack *stack) {
  if (stack == NULL)
    return NULL;
  const ItemInstanceKind *kind = ItemInstance_FindKind(kindName);
  if (kind == NULL)
    return NULL;
  if (stack->instanceId == 0) {
    uint32_t id = instanceNextId;
    for (;;) {
      id++;
      if (id == 0)
        id = 1;
      if (ItemInstance_FindEntry(kind, id) == NULL)
        break;
    }
    instanceNextId = id;
    stack->instanceId = id;
  }
  void *payload = NULL;
  return ItemInstance_Add(kindName, stack->instanceId, &payload) ? payload
                                                                 : NULL;
}

void ItemInstance_ClearAll(void) {
  for (int i = 0; i < instanceEntryCount; i++)
    free(instanceEntries[i].payload);
  free(instanceEntries);
  instanceEntries = NULL;
  instanceEntryCount = 0;
  instanceEntryCap = 0;
}

int ItemInstance_Count(void) { return instanceEntryCount; }

const ItemInstanceKind *ItemInstance_KindAt(int index) {
  return (index >= 0 && index < instanceEntryCount)
             ? instanceEntries[index].kind
             : NULL;
}

uint32_t ItemInstance_IdAt(int index) {
  return (index >= 0 && index < instanceEntryCount) ? instanceEntries[index].id
                                                    : 0;
}

void *ItemInstance_PayloadAt(int index) {
  return (index >= 0 && index < instanceEntryCount)
             ? instanceEntries[index].payload
             : NULL;
}
