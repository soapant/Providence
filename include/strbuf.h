#pragma once
#include <stdbool.h>
#include <stddef.h>

typedef struct {
  char *data;
  size_t len;
  size_t cap;
} StrBuf;

bool ContainsCaseInsensitive(const char *haystack, const char *needle);
bool ItemHasVoltageTierName(const char *itemName);
void SB_Init(StrBuf *sb);
void SB_Free(StrBuf *sb);
void SB_Clear(StrBuf *sb);
void SB_Append(StrBuf *sb, const char *text);
void SB_AppendN(StrBuf *sb, const char *text, size_t n);
void SB_Printf(StrBuf *sb, const char *fmt, ...);
bool SB_Replace(StrBuf *sb, const char *fmt, const char *const *keys,
                const char *const *vals, int count);
void Str_ToLower(char *dst, size_t cap, const char *src);
