#pragma once
#include <stdbool.h>
#include <stdint.h>

#define NAME_MAP_NONE UINT32_MAX

typedef struct {
  uint32_t *slots;
  const char **keys;
  int cap;
  int count;
  bool caseInsensitive;
} NameMap;

uint64_t NameMap_Hash(const char *s);
void NameMap_Init(NameMap *map, bool caseInsensitive);
void NameMap_Free(NameMap *map);
void NameMap_Insert(NameMap *map, const char *name, uint32_t value);
uint32_t NameMap_Find(const NameMap *map, const char *name);
