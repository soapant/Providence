#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef struct {
  unsigned char *p;
  size_t len;
  size_t pos;
} CookReader;

static inline bool CookReader_Read(CookReader *r, void *out, size_t n) {
  if (r == NULL || out == NULL || r->pos + n > r->len)
    return false;
  memcpy(out, r->p + r->pos, n);
  r->pos += n;
  return true;
}

bool RegistryCook_IsActive(void);
void RegistryCook_Disable(void);
bool RegistryCook_TryLoadEmbedded(void);
bool RegistryCook_LoadActive(void);
bool RegistryCook_Write(const char *path, uint64_t dataHash);
bool Item_WriteCook(FILE *f);
bool Item_LoadCook(CookReader *r);
bool Recipes_WriteCook(FILE *f);
bool Recipes_LoadCook(CookReader *r);
