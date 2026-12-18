#include "item_history.h"
#include "module_init.h"
#include "save_io.h"
#include "world.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

bool ItemHistory_IsFluid(ItemId stored) { return stored >= 0x8000; }

FluidId ItemHistory_FluidOf(ItemId stored) {
  return (FluidId)(stored & 0x7FFF);
}

void ItemHistory_PushFluid(struct World *world, FluidId id) {
  if (id == FLUID_NONE || id >= 0x8000)
    return;
  ItemHistory_Push(world, (ItemId)(0x8000u | (uint16_t)id));
}

void ItemHistory_Push(struct World *world, ItemId id) {
  if (world == NULL || id == ITEM_NONE)
    return;
  int count = world->itemHistoryCount;
  if (count > ITEM_HISTORY_SLOTS)
    count = ITEM_HISTORY_SLOTS;
  int existing = -1;
  for (int i = 0; i < count; i++)
    if (world->itemHistory[i] == id) {
      existing = i;
      break;
    }
  int moveCount = existing >= 0 ? existing : count;
  if (moveCount > ITEM_HISTORY_SLOTS - 1)
    moveCount = ITEM_HISTORY_SLOTS - 1;
  if (moveCount > 0)
    memmove(&world->itemHistory[1], &world->itemHistory[0],
            (size_t)moveCount * sizeof(ItemId));
  world->itemHistory[0] = id;
  if (existing < 0 && world->itemHistoryCount < ITEM_HISTORY_SLOTS)
    world->itemHistoryCount++;
}

void ItemHistory_Clear(struct World *world) {
  if (world == NULL)
    return;
  memset(world->itemHistory, 0, sizeof(world->itemHistory));
  world->itemHistoryCount = 0;
}

static bool SaveWriteItemHistory(World *world, uint32_t *len,
                                 unsigned char **data, void *ud) {
  (void)ud;
  *len = 0;
  *data = NULL;
  int count = world->itemHistoryCount;
  if (count <= 0)
    return true;
  if (count > ITEM_HISTORY_SLOTS)
    count = ITEM_HISTORY_SLOTS;
  const char *names[ITEM_HISTORY_SLOTS];
  char fluidNames[ITEM_HISTORY_SLOTS][64];
  for (int i = 0; i < count; i++) {
    if (ItemHistory_IsFluid(world->itemHistory[i])) {
      Fluid *fl = Fluid_Get(ItemHistory_FluidOf(world->itemHistory[i]));
      snprintf(fluidNames[i], sizeof(fluidNames[i]), "!%s",
               fl != NULL && fl->name != NULL ? fl->name : "");
      names[i] = fluidNames[i];
    } else {
      Item *it = world->itemHistory[i] != ITEM_NONE
                     ? Item_Get(world->itemHistory[i])
                     : NULL;
      names[i] = (it != NULL && it->name != NULL) ? it->name : "";
    }
  }
  SaveBuf b;
  SaveBuf_Init(&b);
  SaveBuf_U32(&b, (uint32_t)count);
  for (int i = 0; i < count; i++)
    SaveBuf_Str(&b, names[i]);
  if (!b.ok) {
    SaveBuf_Free(&b);
    return false;
  }
  *data = b.data;
  *len = (uint32_t)b.len;
  return true;
}

static bool SaveReadItemHistory(World *world, const unsigned char *data,
                                uint32_t len, void *ud) {
  (void)ud;
  if (len < sizeof(uint32_t))
    return false;
  SaveCursor c = SaveCursor_Init(data, len);
  uint32_t count = 0;
  if (!SaveCursor_U32(&c, &count))
    return false;
  if (count > ITEM_HISTORY_SLOTS)
    count = ITEM_HISTORY_SLOTS;
  world->itemHistoryCount = 0;
  for (uint32_t i = 0; i < count; i++) {
    char name[128];
    if (!SaveCursor_Str(&c, name, sizeof(name)))
      return false;
    ItemId id = ITEM_NONE;
    if (name[0] == '!') {
      FluidId fid = Fluid_FromName(name + 1);
      if (fid != FLUID_NONE && fid < 0x8000)
        id = (ItemId)(0x8000u | (uint16_t)fid);
    } else if (name[0] != '\0') {
      id = Item_FromName(name);
    }
    if (id == ITEM_NONE)
      continue;
    world->itemHistory[world->itemHistoryCount++] = id;
  }
  return true;
}

bool ItemBookmark_Contains(struct World *world, uint8_t kind, uint16_t id) {
  if (world == NULL || id == 0)
    return false;
  int count = world->itemBookmarkCount;
  if (count > ITEM_BOOKMARK_SLOTS)
    count = ITEM_BOOKMARK_SLOTS;
  for (int i = 0; i < count; i++)
    if (world->itemBookmarks[i].kind == kind &&
        world->itemBookmarks[i].id == id)
      return true;
  return false;
}

bool ItemBookmark_Toggle(struct World *world, uint8_t kind, uint16_t id) {
  if (world == NULL || id == 0)
    return false;
  int count = world->itemBookmarkCount;
  if (count > ITEM_BOOKMARK_SLOTS)
    count = ITEM_BOOKMARK_SLOTS;
  for (int i = 0; i < count; i++) {
    if (world->itemBookmarks[i].kind == kind &&
        world->itemBookmarks[i].id == id) {
      memmove(&world->itemBookmarks[i], &world->itemBookmarks[i + 1],
              (size_t)(count - i - 1) * sizeof(ItemBookmarkEntry));
      world->itemBookmarkCount = count - 1;
      world->itemBookmarkVersion++;
      return false;
    }
  }
  if (kind == ITEM_BOOKMARK_ENTRY_ITEM) {
    if (Item_Get((ItemId)id) == NULL)
      return false;
  } else if (kind == ITEM_BOOKMARK_ENTRY_FLUID) {
    if (Fluid_Get((FluidId)id) == NULL)
      return false;
  } else {
    return false;
  }
  if (count >= ITEM_BOOKMARK_SLOTS)
    return false;
  world->itemBookmarks[count].kind = kind;
  world->itemBookmarks[count].id = id;
  world->itemBookmarks[count].count = 1;
  world->itemBookmarkCount = count + 1;
  world->itemBookmarkVersion++;
  return true;
}

void ItemBookmark_Clear(struct World *world) {
  if (world == NULL)
    return;
  memset(world->itemBookmarks, 0, sizeof(world->itemBookmarks));
  world->itemBookmarkCount = 0;
  world->itemBookmarkVersion++;
}

static bool SaveWriteItemBookmarks(World *world, uint32_t *len,
                                   unsigned char **data, void *ud) {
  (void)ud;
  *len = 0;
  *data = NULL;
  int count = world->itemBookmarkCount;
  if (count <= 0)
    return true;
  if (count > ITEM_BOOKMARK_SLOTS)
    count = ITEM_BOOKMARK_SLOTS;
  SaveBuf b;
  SaveBuf_Init(&b);
  SaveBuf_U32(&b, (uint32_t)count);
  for (int i = 0; i < count; i++) {
    const char *name = "";
    if (world->itemBookmarks[i].kind == ITEM_BOOKMARK_ENTRY_FLUID) {
      Fluid *fl = Fluid_Get((FluidId)world->itemBookmarks[i].id);
      if (fl != NULL && fl->name != NULL)
        name = fl->name;
    } else {
      Item *it = Item_Get((ItemId)world->itemBookmarks[i].id);
      if (it != NULL && it->name != NULL)
        name = it->name;
    }
    SaveBuf_U8(&b, world->itemBookmarks[i].kind);
    SaveBuf_Str(&b, name);
  }
  if (!b.ok) {
    SaveBuf_Free(&b);
    return false;
  }
  *data = b.data;
  *len = (uint32_t)b.len;
  return true;
}

static bool SaveReadItemBookmarks(World *world, const unsigned char *data,
                                  uint32_t len, void *ud) {
  (void)ud;
  if (len < sizeof(uint32_t))
    return false;
  SaveCursor c = SaveCursor_Init(data, len);
  uint32_t count = 0;
  if (!SaveCursor_U32(&c, &count))
    return false;
  if (count > ITEM_BOOKMARK_SLOTS)
    count = ITEM_BOOKMARK_SLOTS;
  ItemBookmark_Clear(world);
  for (uint32_t i = 0; i < count; i++) {
    uint8_t kind = 0;
    if (!SaveCursor_U8(&c, &kind))
      return false;
    char name[128];
    if (!SaveCursor_Str(&c, name, sizeof(name)))
      return false;
    if (name[0] == '\0' || kind > ITEM_BOOKMARK_ENTRY_FLUID)
      continue;
    uint16_t id = kind == ITEM_BOOKMARK_ENTRY_FLUID
                      ? (uint16_t)Fluid_FromName(name)
                      : (uint16_t)Item_FromName(name);
    if (id == 0 || ItemBookmark_Contains(world, kind, id))
      continue;
    int n = world->itemBookmarkCount;
    if (n >= ITEM_BOOKMARK_SLOTS)
      break;
    world->itemBookmarks[n].kind = kind;
    world->itemBookmarks[n].id = id;
    world->itemBookmarkCount = n + 1;
  }
  world->itemBookmarkVersion++;
  return true;
}

static void ItemHistoryModule(void) {
  World_RegisterSaveSection("item_history", SaveWriteItemHistory,
                            SaveReadItemHistory, NULL);
  World_RegisterSaveSection("item_bookmarks", SaveWriteItemBookmarks,
                            SaveReadItemBookmarks, NULL);
}

REGISTER_MODULE(MODULE_PRIO_ITEM_HISTORY, ItemHistoryModule);
