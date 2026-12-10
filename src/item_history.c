#include "item_history.h"
#include "module_init.h"
#include "world.h"
#include <stdlib.h>
#include <string.h>

#define SAVE_SECTION_ITEM_HISTORY 4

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
  uint32_t *ids = malloc((size_t)(count + 1) * sizeof(uint32_t));
  if (ids == NULL)
    return false;
  ids[0] = (uint32_t)count;
  for (int i = 0; i < count; i++)
    ids[i + 1] = (uint32_t)world->itemHistory[i];
  *data = (unsigned char *)ids;
  *len = (uint32_t)((count + 1) * (int)sizeof(uint32_t));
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
  if ((uint64_t)len < (uint64_t)(count + 1) * sizeof(uint32_t))
    return false;
  world->itemHistoryCount = 0;
  for (uint32_t i = 0; i < count; i++) {
    uint32_t id = 0;
    memcpy(&id, data + (i + 1) * sizeof(uint32_t), sizeof(id));
    world->itemHistory[i] = (ItemId)id;
    world->itemHistoryCount = (int)i + 1;
  }
  return true;
}

static void ItemHistoryModule(void) {
  World_RegisterSaveSection(SAVE_SECTION_ITEM_HISTORY, SaveWriteItemHistory,
                            SaveReadItemHistory, NULL);
}
REGISTER_MODULE(MODULE_PRIO_ITEM_HISTORY, ItemHistoryModule);
