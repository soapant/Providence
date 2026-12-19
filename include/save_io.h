#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "u128.h"

typedef struct SaveBuf {
  unsigned char *data;
  size_t len;
  size_t cap;
  bool ok;
} SaveBuf;

typedef struct SaveCursor {
  const unsigned char *p;
  const unsigned char *end;
  bool ok;
} SaveCursor;

static inline void SaveBuf_Init(SaveBuf *b) {
  if (b)
    *b = (SaveBuf){0};
  if (b)
    b->ok = true;
}

static inline void SaveBuf_Free(SaveBuf *b) {
  if (!b)
    return;
  free(b->data);
  *b = (SaveBuf){0};
}

static inline bool SaveBuf_Reserve(SaveBuf *b, size_t n) {
  if (!b || !b->ok)
    return false;
  size_t need = b->len + n;
  if (need <= b->cap)
    return true;
  size_t cap = b->cap ? b->cap * 2 : 256;
  while (cap < need)
    cap *= 2;
  unsigned char *nb = (unsigned char *)realloc(b->data, cap);
  if (!nb) {
    b->ok = false;
    return false;
  }
  b->data = nb;
  b->cap = cap;
  return true;
}

static inline bool SaveBuf_Put(SaveBuf *b, const void *src, size_t n) {
  if (!SaveBuf_Reserve(b, n))
    return false;
  memcpy(b->data + b->len, src, n);
  b->len += n;
  return true;
}

static inline bool SaveBuf_U16(SaveBuf *b, uint16_t v) {
  return SaveBuf_Put(b, &v, sizeof(v));
}

static inline bool SaveBuf_Str(SaveBuf *b, const char *s) {
  if (s == NULL)
    s = "";
  uint16_t len = (uint16_t)strlen(s);
  return SaveBuf_U16(b, len) && SaveBuf_Put(b, s, len);
}

static inline bool SaveBuf_U32(SaveBuf *b, uint32_t v) {
  return SaveBuf_Put(b, &v, sizeof(v));
}

static inline bool SaveBuf_I32(SaveBuf *b, int32_t v) {
  return SaveBuf_Put(b, &v, sizeof(v));
}

static inline bool SaveBuf_U64(SaveBuf *b, uint64_t v) {
  return SaveBuf_Put(b, &v, sizeof(v));
}

static inline bool SaveBuf_U128(SaveBuf *b, U128 v) {
  uint64_t lo = (uint64_t)v;
  uint64_t hi = (uint64_t)(v >> 64);
  return SaveBuf_U64(b, lo) && SaveBuf_U64(b, hi);
}

static inline bool SaveBuf_U8(SaveBuf *b, uint8_t v) {
  return SaveBuf_Put(b, &v, sizeof(v));
}

static inline SaveCursor SaveCursor_Init(const unsigned char *data,
                                         uint32_t len) {
  SaveCursor c = {0};
  c.p = data;
  c.end = data ? data + len : NULL;
  c.ok = (data != NULL || len == 0);
  return c;
}

static inline bool SaveCursor_Take(SaveCursor *c, void *dst, size_t n) {
  if (!c || !c->ok || (size_t)(c->end - c->p) < n) {
    if (c)
      c->ok = false;
    return false;
  }
  memcpy(dst, c->p, n);
  c->p += n;
  return true;
}

static inline bool SaveCursor_U16(SaveCursor *c, uint16_t *v) {
  return SaveCursor_Take(c, v, sizeof(*v));
}

static inline bool SaveCursor_Str(SaveCursor *c, char *out, size_t cap) {
  uint16_t len = 0;
  if (!SaveCursor_U16(c, &len))
    return false;
  if ((size_t)(c->end - c->p) < len)
    return false;
  size_t n = len < cap - 1 ? len : cap - 1;
  if (n > 0)
    memcpy(out, c->p, n);
  out[n] = '\0';
  c->p += len;
  return true;
}

static inline bool SaveCursor_U32(SaveCursor *c, uint32_t *v) {
  return SaveCursor_Take(c, v, sizeof(*v));
}

static inline bool SaveCursor_I32(SaveCursor *c, int32_t *v) {
  return SaveCursor_Take(c, v, sizeof(*v));
}

static inline bool SaveCursor_U64(SaveCursor *c, uint64_t *v) {
  return SaveCursor_Take(c, v, sizeof(*v));
}

static inline bool SaveCursor_U128(SaveCursor *c, U128 *v) {
  uint64_t lo = 0, hi = 0;
  if (!SaveCursor_U64(c, &lo) || !SaveCursor_U64(c, &hi))
    return false;
  *v = ((U128)hi << 64) | (U128)lo;
  return true;
}

static inline bool SaveCursor_U8(SaveCursor *c, uint8_t *v) {
  return SaveCursor_Take(c, v, sizeof(*v));
}
