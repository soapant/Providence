#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef unsigned __int128 U128;

#define U128_MAX (~(U128)0)

static inline U128 U128_FromU64(uint64_t v) { return (U128)v; }

static inline bool U128_IsZero(U128 v) { return v == 0; }

static inline int U128_Cmp(U128 a, U128 b) {
  return a < b ? -1 : a > b ? 1 : 0;
}

static inline U128 U128_Min(U128 a, U128 b) { return a < b ? a : b; }

static inline U128 U128_Add(U128 a, U128 b) {
  return a > U128_MAX - b ? U128_MAX : a + b;
}

static inline U128 U128_Sub(U128 a, U128 b) { return a < b ? 0 : a - b; }

static inline U128 U128_Mul(U128 a, U128 b) {
  if (a == 0 || b == 0)
    return 0;
  return a > U128_MAX / b ? U128_MAX : a * b;
}

static inline uint64_t U128_ToU64(U128 v) {
  return v > (U128)UINT64_MAX ? UINT64_MAX : (uint64_t)v;
}

static inline uint32_t U128_ToU32(U128 v) {
  return v > (U128)UINT32_MAX ? UINT32_MAX : (uint32_t)v;
}

static inline int U128_ToInt(U128 v) {
  return v > (U128)INT32_MAX ? INT32_MAX : (int)v;
}

static inline void U128_Format(char *buf, int cap, U128 v) {
  char tmp[48];
  int n = 0;
  if (v == 0)
    tmp[n++] = '0';
  while (v > 0 && n < (int)sizeof(tmp)) {
    tmp[n++] = (char)('0' + (int)(v % 10));
    v /= 10;
  }
  int out = 0;
  if (cap <= 0)
    return;
  while (n > 0 && out + 1 < cap)
    buf[out++] = tmp[--n];
  buf[out] = '\0';
}
