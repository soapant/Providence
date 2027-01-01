#include "strbuf.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <stdbool.h>
#include <string.h>
#include "energy_tier.h"

bool ContainsCaseInsensitive(const char *haystack, const char *needle) {
  if (!haystack || !needle || !needle[0]) {
    return false;
  }

  size_t needleLen = strlen(needle);
  for (const char *p = haystack; *p; p++) {
    size_t i = 0;
    while (i < needleLen && p[i] &&
           tolower((unsigned char)p[i]) == tolower((unsigned char)needle[i])) {
      i++;
    }
    if (i == needleLen) {
      return true;
    }
  }
  return false;
}

bool ItemHasVoltageTierName(const char *itemName) {
  if (!itemName) {
    return false;
  }

  for (int t = 0; t < VOLT_COUNT; t++) {
    const char *tierName = VoltageTier_Name((VoltageTier)t);
    if (tierName && ContainsCaseInsensitive(itemName, tierName)) {
      return true;
    }
  }
  return false;
}

static bool Reserve(StrBuf *sb, size_t extra) {
  size_t need = sb->len + extra + 1;
  if (need <= sb->cap)
    return true;
  size_t cap = sb->cap > 0 ? sb->cap : 128;
  while (cap < need)
    cap *= 2;
  char *data = realloc(sb->data, cap);
  if (data == NULL)
    return false;
  sb->data = data;
  sb->cap = cap;
  return true;
}

void SB_Init(StrBuf *sb) {
  if (sb == NULL)
    return;
  sb->data = NULL;
  sb->len = 0;
  sb->cap = 0;
}

void SB_Free(StrBuf *sb) {
  if (sb == NULL)
    return;
  free(sb->data);
  sb->data = NULL;
  sb->len = 0;
  sb->cap = 0;
}

void SB_Clear(StrBuf *sb) {
  if (sb != NULL)
    sb->len = 0;
  if (sb != NULL && sb->data != NULL)
    sb->data[0] = '\0';
}

void SB_AppendN(StrBuf *sb, const char *text, size_t n) {
  if (sb == NULL || text == NULL || n == 0)
    return;
  if (!Reserve(sb, n))
    return;
  memcpy(sb->data + sb->len, text, n);
  sb->len += n;
  sb->data[sb->len] = '\0';
}

void SB_Append(StrBuf *sb, const char *text) {
  if (text != NULL)
    SB_AppendN(sb, text, strlen(text));
}

void SB_Printf(StrBuf *sb, const char *fmt, ...) {
  if (sb == NULL || fmt == NULL)
    return;
  va_list args;
  va_start(args, fmt);
  va_list copy;
  va_copy(copy, args);
  int n = vsnprintf(NULL, 0, fmt, copy);
  va_end(copy);
  if (n > 0 && Reserve(sb, (size_t)n)) {
    vsnprintf(sb->data + sb->len, (size_t)n + 1, fmt, args);
    sb->len += (size_t)n;
  }
  va_end(args);
}

bool SB_Replace(StrBuf *sb, const char *fmt, const char *const *keys,
                const char *const *vals, int count) {
  if (sb == NULL || fmt == NULL)
    return false;
  for (const char *p = fmt; *p != '\0';) {
    if (*p == '{') {
      const char *end = strchr(p, '}');
      if (end != NULL) {
        size_t n = (size_t)(end - p - 1);
        bool matched = false;
        for (int i = 0; i < count; i++) {
          if (keys[i] != NULL && strlen(keys[i]) == n &&
              strncmp(keys[i], p + 1, n) == 0) {
            SB_Append(sb, vals[i] != NULL ? vals[i] : "");
            matched = true;
            break;
          }
        }
        if (matched) {
          p = end + 1;
          continue;
        }
      }
    }
    SB_AppendN(sb, p, 1);
    p++;
  }
  return sb->data != NULL;
}

void Str_ToLower(char *dst, size_t cap, const char *src) {
  if (dst == NULL || cap == 0)
    return;
  size_t i = 0;
  if (src != NULL) {
    for (; src[i] != '\0' && i + 1 < cap; i++) {
      char c = src[i];
      if (c >= 'A' && c <= 'Z')
        c = (char)(c - 'A' + 'a');
      dst[i] = c;
    }
  }
  dst[i] = '\0';
}
