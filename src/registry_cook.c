#include "registry_cook.h"
#include "items.h"
#include "recipes.h"
#include <stdlib.h>
#include <string.h>

#define REGISTRY_COOK_MAGIC "PVCOOK1"
#define REGISTRY_COOK_VERSION 4

extern const unsigned char *providence_registry_cook_blob;
extern const unsigned int providence_registry_cook_blob_len;
extern const unsigned long long providence_registry_cook_hash;
extern const unsigned long long providence_items_atlas_sig;
extern const int providence_items_atlas_npaths;
extern const int providence_items_atlas_tilesPerRow;
extern const int providence_items_atlas_pixelSize;

static bool cookActive = false;
static bool cookDisabled = false;
static const unsigned char *cookBlob = NULL;
static size_t cookBlobLen = 0;
static size_t cookPayloadPos = 0;
static unsigned char *cookArena = NULL;

bool RegistryCook_IsActive(void) { return cookActive; }

void RegistryCook_Disable(void) {
  cookDisabled = true;
  cookActive = false;
  cookBlob = NULL;
  cookBlobLen = 0;
  cookPayloadPos = 0;
}

static bool RegistryCook_Validate(const unsigned char *blob, size_t len,
                                  uint64_t expectedHash, size_t *payloadPos) {
  if (blob == NULL || len < 24)
    return false;
  CookReader c = {(unsigned char *)blob, len, 0};
  char magic[8] = {0};
  uint32_t version = 0;
  uint64_t hash = 0;
  if (!CookReader_Read(&c, magic, 8))
    return false;
  if (memcmp(magic, REGISTRY_COOK_MAGIC, 7) != 0)
    return false;
  if (!CookReader_Read(&c, &version, 4))
    return false;
  if (version != REGISTRY_COOK_VERSION)
    return false;
  if (!CookReader_Read(&c, &hash, 8))
    return false;
  if (expectedHash != 0 && hash != expectedHash)
    return false;
  if (payloadPos)
    *payloadPos = c.pos;
  return true;
}

bool RegistryCook_TryLoadEmbedded(void) {
  if (cookDisabled)
    return false;
  if (providence_registry_cook_blob == NULL ||
      providence_registry_cook_blob_len == 0)
    return false;
  size_t payloadPos = 0;
  if (!RegistryCook_Validate(
          providence_registry_cook_blob, providence_registry_cook_blob_len,
          (uint64_t)providence_registry_cook_hash, &payloadPos))
    return false;
  CookReader c = {(unsigned char *)providence_registry_cook_blob,
                  providence_registry_cook_blob_len, payloadPos};
  uint32_t itemCount = 0, tpr = 0, px = 0;
  uint64_t sig = 0;
  int32_t npaths = 0;
  if (!CookReader_Read(&c, &itemCount, 4) || !CookReader_Read(&c, &tpr, 4) ||
      !CookReader_Read(&c, &px, 4) || !CookReader_Read(&c, &sig, 8) ||
      !CookReader_Read(&c, &npaths, 4))
    return false;
  if (tpr != (uint32_t)providence_items_atlas_tilesPerRow ||
      px != (uint32_t)providence_items_atlas_pixelSize ||
      sig != (uint64_t)providence_items_atlas_sig ||
      npaths != providence_items_atlas_npaths)
    return false;
  cookBlob = providence_registry_cook_blob;
  cookBlobLen = providence_registry_cook_blob_len;
  cookPayloadPos = payloadPos;
  cookActive = true;
  return true;
}

bool RegistryCook_LoadActive(void) {
  if (!cookActive || cookBlob == NULL)
    return false;
  size_t rest = cookBlobLen - cookPayloadPos;
  unsigned char *arena = (unsigned char *)malloc(rest > 0 ? rest : 1);
  if (arena == NULL) {
    cookActive = false;
    return false;
  }
  if (rest > 0)
    memcpy(arena, cookBlob + cookPayloadPos, rest);
  CookReader r = {arena, rest, 0};
  bool ok = Item_LoadCook(&r) && Recipes_LoadCook(&r);
  if (ok) {
    cookArena = arena;
  } else {
    free(arena);
    cookActive = false;
  }
  return ok;
}

bool RegistryCook_Write(const char *path, uint64_t dataHash) {
  if (path == NULL)
    return false;
  FILE *f = fopen(path, "wb");
  if (f == NULL)
    return false;
  char magic[8] = {0};
  memcpy(magic, REGISTRY_COOK_MAGIC, 7);
  uint32_t version = REGISTRY_COOK_VERSION;
  bool ok = fwrite(magic, 1, 8, f) == 8 && fwrite(&version, 4, 1, f) == 1 &&
            fwrite(&dataHash, 8, 1, f) == 1;
  if (ok)
    ok = Item_WriteCook(f);
  if (ok)
    ok = Recipes_WriteCook(f);
  if (fclose(f) != 0)
    ok = false;
  return ok;
}
