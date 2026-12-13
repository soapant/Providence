#include "item_history.h"
#include "module_init.h"
#include "world.h"
#include <stdlib.h>
#include <string.h>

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

#define SAVE_SECTION_ITEM_HISTORY 5

static bool SaveWriteItemHistory(World *world, uint32_t *type, uint32_t *len,
                                 unsigned char **data, void *ud) {
  (void)ud;
  *type = SAVE_SECTION_ITEM_HISTORY;
  *len = 0;
  *data = NULL;
  int count = world->itemHistoryCount;
  if (count <= 0)
    return true;
  if (count > ITEM_HISTORY_SLOTS)
    count = ITEM_HISTORY_SLOTS;
  const char *names[ITEM_HISTORY_SLOTS];
  size_t size = sizeof(uint32_t);
  for (int i = 0; i < count; i++) {
    Item *it = world->itemHistory[i] != ITEM_NONE
                   ? Item_Get(world->itemHistory[i])
                   : NULL;
    names[i] = (it != NULL && it->name != NULL) ? it->name : "";
    size += sizeof(uint16_t) + strlen(names[i]);
  }
  unsigned char *buf = malloc(size);
  if (buf == NULL)
    return false;
  unsigned char *p = buf;
  uint32_t n32 = (uint32_t)count;
  memcpy(p, &n32, sizeof(n32));
  p += sizeof(n32);
  for (int i = 0; i < count; i++) {
    uint16_t n16 = (uint16_t)strlen(names[i]);
    memcpy(p, &n16, sizeof(n16));
    p += sizeof(n16);
    memcpy(p, names[i], n16);
    p += n16;
  }
  *data = buf;
  *len = (uint32_t)size;
  return true;
}

static bool SaveReadItemHistory(World *world, const unsigned char *data,
                                uint32_t len, void *ud) {
  (void)ud;
  if (len < sizeof(uint32_t))
    return false;
  uint32_t count = 0;
  memcpy(&count, data, sizeof(count));
  if (count > ITEM_HISTORY_SLOTS)
    count = ITEM_HISTORY_SLOTS;
  const unsigned char *p = data + sizeof(count);
  const unsigned char *end = data + len;
  world->itemHistoryCount = 0;
  for (uint32_t i = 0; i < count; i++) {
    if ((size_t)(end - p) < sizeof(uint16_t))
      return false;
    uint16_t n16 = 0;
    memcpy(&n16, p, sizeof(n16));
    p += sizeof(n16);
    if ((size_t)(end - p) < n16)
      return false;
    char name[128];
    size_t copy = n16 < sizeof(name) - 1 ? n16 : sizeof(name) - 1;
    memcpy(name, p, copy);
    name[copy] = '\0';
    p += n16;
    ItemId id = name[0] != '\0' ? Item_FromName(name) : ITEM_NONE;
    if (id == ITEM_NONE)
      continue;
    world->itemHistory[world->itemHistoryCount++] = id;
  }
  return true;
}

static void ItemHistoryModule(void) {
  World_RegisterSaveSection(SAVE_SECTION_ITEM_HISTORY, SaveWriteItemHistory,
                            SaveReadItemHistory, NULL);
}

REGISTER_MODULE(MODULE_PRIO_ITEM_HISTORY, ItemHistoryModule);
