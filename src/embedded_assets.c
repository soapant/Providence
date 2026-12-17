#include "embedded_assets.h"
#include "platform.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern const unsigned char *providence_assets_pack;
extern const unsigned int providence_assets_pack_len;
extern const unsigned long long providence_assets_pack_hash;

#define PACK_STAMP_PATH ".pack_stamp"

static uint16_t ReadU16(const unsigned char *p) {
  return (uint16_t)(p[0] | (p[1] << 8));
}

static uint32_t ReadU32(const unsigned char *p) {
  return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) |
         ((uint32_t)p[3] << 24);
}

static uint64_t ReadU64(const unsigned char *p) {
  return (uint64_t)ReadU32(p) | ((uint64_t)ReadU32(p + 4) << 32);
}

static void MakeParentDirs(char *path) {
  for (char *p = path + 1; *p; p++) {
    if (*p == '/') {
      *p = '\0';
      Platform_MakeDirectory(path);
      *p = '/';
    }
  }
}

static bool PackStampMatches(void) {
  FILE *stamp = fopen(PACK_STAMP_PATH, "rb");
  if (stamp == NULL)
    return false;
  char buf[32] = {0};
  size_t n = fread(buf, 1, sizeof(buf) - 1, stamp);
  fclose(stamp);
  buf[n] = '\0';
  char want[32];
  snprintf(want, sizeof(want), "%llx",
           (unsigned long long)providence_assets_pack_hash);
  return strcmp(buf, want) == 0;
}

static void PackStampWrite(void) {
  FILE *stamp = fopen(PACK_STAMP_PATH, "wb");
  if (stamp == NULL)
    return;
  fprintf(stamp, "%llx", (unsigned long long)providence_assets_pack_hash);
  fclose(stamp);
}

bool EmbeddedAssets_EnsureExtracted(void) {
  FILE *probe = fopen("core/material_data.json", "rb");
  bool probeExists = probe != NULL;
  if (probe != NULL)
    fclose(probe);
  const unsigned char *pack = providence_assets_pack;
  if (pack == NULL || providence_assets_pack_len < 8)
    return probeExists;
  if (memcmp(pack, "PAK1", 4) != 0)
    return probeExists;
  if (probeExists && PackStampMatches())
    return true;
  uint32_t count = ReadU32(pack + 4);
  const unsigned char *entry = pack + 8;
  const unsigned char *end = pack + providence_assets_pack_len;
  char pathBuf[1024];
  for (uint32_t i = 0; i < count; i++) {
    if (entry + 2 > end)
      break;
    uint16_t pathLen = ReadU16(entry);
    entry += 2;
    if (entry + pathLen + 16 > end || pathLen >= sizeof(pathBuf))
      break;
    memcpy(pathBuf, entry, pathLen);
    pathBuf[pathLen] = '\0';
    entry += pathLen;
    uint64_t offset = ReadU64(entry);
    uint64_t length = ReadU64(entry + 8);
    entry += 16;
    if (offset + length > providence_assets_pack_len)
      continue;
    MakeParentDirs(pathBuf);
    FILE *out = fopen(pathBuf, "wb");
    if (out != NULL) {
      fwrite(pack + offset, 1, (size_t)length, out);
      fclose(out);
    }
  }
  PackStampWrite();
  return true;
}
