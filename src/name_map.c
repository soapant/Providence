#include "name_map.h"
#include <ctype.h>
#include <stdlib.h>
#include <string.h>

uint64_t NameMap_Hash(const char *s) {
  uint64_t h = 1469598103934665603ULL;
  for (; *s; s++) {
    h ^= (unsigned char)*s;
    h *= 1099511628211ULL;
  }
  return h;
}

void NameMap_Init(NameMap *map, bool caseInsensitive) {
  if (map == NULL)
    return;
  *map = (NameMap){0};
  map->caseInsensitive = caseInsensitive;
}

void NameMap_Free(NameMap *map) {
  if (map == NULL)
    return;
  free(map->slots);
  free(map->keys);
  map->slots = NULL;
  map->keys = NULL;
  map->cap = 0;
  map->count = 0;
}

static bool NameMap_KeyEq(const NameMap *map, const char *a, const char *b) {
  if (a == NULL || b == NULL)
    return false;
  return map->caseInsensitive ? strcasecmp(a, b) == 0 : strcmp(a, b) == 0;
}

static uint32_t NameMap_HashKey(const NameMap *map, const char *name) {
  if (!map->caseInsensitive)
    return (uint32_t)NameMap_Hash(name);
  uint64_t h = 1469598103934665603ULL;
  for (const char *p = name; *p; p++) {
    h ^= (unsigned char)tolower((unsigned char)*p);
    h *= 1099511628211ULL;
  }
  return (uint32_t)h;
}

static bool NameMap_Grow(NameMap *map) {
  int newCap = map->cap == 0 ? 64 : map->cap * 2;
  uint32_t *slots = calloc((size_t)newCap, sizeof(uint32_t));
  const char **keys = calloc((size_t)newCap, sizeof(char *));
  if (slots == NULL || keys == NULL) {
    free(slots);
    free(keys);
    return false;
  }
  uint32_t mask = (uint32_t)newCap - 1;
  for (int i = 0; i < map->cap; i++) {
    if (map->slots[i] == 0)
      continue;
    uint32_t idx = NameMap_HashKey(map, map->keys[i]) & mask;
    while (slots[idx] != 0)
      idx = (idx + 1) & mask;
    slots[idx] = map->slots[i];
    keys[idx] = map->keys[i];
  }
  free(map->slots);
  free(map->keys);
  map->slots = slots;
  map->keys = keys;
  map->cap = newCap;
  return true;
}

void NameMap_Insert(NameMap *map, const char *name, uint32_t value) {
  if (map == NULL || name == NULL)
    return;
  if (map->cap == 0 || (map->count + 1) * 10 >= map->cap * 7) {
    if (!NameMap_Grow(map))
      return;
  }
  uint32_t mask = (uint32_t)map->cap - 1;
  uint32_t idx = NameMap_HashKey(map, name) & mask;
  for (;;) {
    if (map->slots[idx] == 0) {
      map->slots[idx] = value + 1;
      map->keys[idx] = name;
      map->count++;
      return;
    }
    if (NameMap_KeyEq(map, map->keys[idx], name))
      return;
    idx = (idx + 1) & mask;
  }
}

uint32_t NameMap_Find(const NameMap *map, const char *name) {
  if (map == NULL || name == NULL || map->cap == 0)
    return NAME_MAP_NONE;
  uint32_t mask = (uint32_t)map->cap - 1;
  uint32_t idx = NameMap_HashKey(map, name) & mask;
  for (;;) {
    if (map->slots[idx] == 0)
      return NAME_MAP_NONE;
    if (NameMap_KeyEq(map, map->keys[idx], name))
      return map->slots[idx] - 1;
    idx = (idx + 1) & mask;
  }
}
