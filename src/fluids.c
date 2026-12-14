#include "fluids.h"
#include "atlas_bake.h"
#include "json.h"
#include "energy_tier.h"
#include "material_data.h"
#include "deps/stb_ds.h"
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <stdio.h>
#include <ctype.h>

static Fluid *registry;
static FluidDef *pendingDefs;
static FluidId *pendingIds;
static FluidId fluidCount = FLUID_COUNT;
static char **ownedStrings;

static void FluidEnsureId(FluidId id) {
  if ((int)arrlen(registry) <= (int)id) {
    int old = (int)arrlen(registry);
    arrsetlen(registry, (int)id + 1);
    for (int i = old; i <= (int)id; i++)
      registry[i] = (Fluid){0};
  }
}

static uint32_t *fluidNameHashSlots;
static int fluidNameHashCap = 0;
static FluidId fluidHashIndexed = 1;

static uint64_t FluidHashStr(const char *s) {
  uint64_t h = 1469598103934665603ULL;
  for (; *s; s++) {
    h ^= (unsigned char)tolower((unsigned char)*s);
    h *= 1099511628211ULL;
  }
  return h;
}

static void FluidHashInsert(FluidId id) {
  const char *name = registry[id].name;
  if (name == NULL)
    return;
  int mask = fluidNameHashCap - 1;
  int idx = (int)(FluidHashStr(name) & (uint64_t)mask);
  for (;;) {
    uint32_t slot = fluidNameHashSlots[idx];
    if (slot == 0) {
      fluidNameHashSlots[idx] = id;
      return;
    }
    if (registry[slot].name != NULL &&
        strcasecmp(registry[slot].name, name) == 0)
      return;
    idx = (idx + 1) & mask;
  }
}

static void FluidHashSync(void) {
  if (fluidNameHashSlots != NULL && fluidHashIndexed == fluidCount)
    return;
  if (fluidNameHashSlots == NULL || fluidHashIndexed > fluidCount ||
      fluidNameHashCap < (int)fluidCount * 2 + 16) {
    int need = 16;
    while (need < (int)fluidCount * 2 + 16)
      need <<= 1;
    free(fluidNameHashSlots);
    fluidNameHashSlots = calloc((size_t)need, sizeof(uint32_t));
    fluidNameHashCap = need;
    fluidHashIndexed = 1;
  }
  for (FluidId i = fluidHashIndexed; i < fluidCount; i++)
    FluidHashInsert(i);
  fluidHashIndexed = fluidCount;
}

static void FluidHashReset(void) {
  if (fluidNameHashSlots != NULL)
    memset(fluidNameHashSlots, 0, sizeof(uint32_t) * (size_t)fluidNameHashCap);
  fluidHashIndexed = 1;
}

static char *OwnStr(const char *s) {
  if (s == NULL)
    return NULL;
  char *d = strdup(s);
  if (d != NULL)
    arrpush(ownedStrings, d);
  return d;
}

static void Fluid_UnloadTextures(void) {
  for (FluidId i = 0; i < fluidCount && i < (FluidId)arrlen(registry); i++) {
    if (registry[i].hasTexture) {
      UnloadTexture(registry[i].texture);
      registry[i].hasTexture = false;
    }
    registry[i].texturePending = false;
  }
}

void Fluid_FlushPendingTextures(void) {
  for (FluidId i = 1; i < fluidCount && i < (FluidId)arrlen(registry); i++) {
    if (!registry[i].texturePending)
      continue;
    registry[i].texturePending = false;
    if (registry[i].texturePath != NULL) {
      registry[i].texture = LoadTexture(registry[i].texturePath);
      registry[i].hasTexture = registry[i].texture.id != 0;
    }
  }
}

void Fluid_UnloadRegistry(void) {
  Fluid_UnloadTextures();
  for (int i = 0; i < (int)arrlen(ownedStrings); i++)
    free(ownedStrings[i]);
  arrsetlen(ownedStrings, 0);
  arrsetlen(registry, 0);
  arrsetlen(pendingDefs, 0);
  arrsetlen(pendingIds, 0);
  fluidCount = FLUID_COUNT;
  FluidHashReset();
}

static Color FluidColorFromTexture(const char *path) {
  if (!path)
    return (Color){255, 255, 255, 255};
  Image img = LoadImage(path);
  if (img.data == NULL)
    return (Color){255, 255, 255, 255};
  ImageFormat(&img, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
  unsigned char *px = (unsigned char *)img.data;
  int n = img.width * img.height;
  double bestScore = -1.0;
  int br = 255, bg = 255, bb = 255;
  long ar = 0, ag = 0, ab = 0, ac = 0;
  for (int i = 0; i < n; i++) {
    unsigned char r = px[i * 4], g = px[i * 4 + 1], b = px[i * 4 + 2],
                  a = px[i * 4 + 3];
    if (a < 16)
      continue;
    ar += r;
    ag += g;
    ab += b;
    ac++;
    int mx = r > g ? (r > b ? r : b) : (g > b ? g : b);
    int mn = r < g ? (r < b ? r : b) : (g < b ? g : b);
    double sat = mx == 0 ? 0.0 : (double)(mx - mn) / (double)mx;
    double lum = (0.2126 * r + 0.7152 * g + 0.0722 * b) / 255.0;
    double score = sat * 0.75 + lum * 0.25;
    if (score > bestScore) {
      bestScore = score;
      br = r;
      bg = g;
      bb = b;
    }
  }
  UnloadImage(img);
  if (ac > 0 && bestScore < 0.05) {
    br = (int)(ar / ac);
    bg = (int)(ag / ac);
    bb = (int)(ab / ac);
  }
  if (br < 30 && bg < 30 && bb < 30 && ac > 0) {
    br = (int)(ar / ac);
    bg = (int)(ag / ac);
    bb = (int)(ab / ac);
  }
  return (Color){(unsigned char)br, (unsigned char)bg, (unsigned char)bb, 255};
}

static void ApplyDefToRegistry(FluidId id, FluidDef def) {
  FluidEnsureId(id);
  registry[id].name = def.name;
  registry[id].displayName = def.displayName ? def.displayName : def.name;
  registry[id].tooltip = def.tooltip;
  registry[id].color = (Color){255, 255, 255, 255};
  if (def.texture != NULL) {
    registry[id].color = FluidColorFromTexture(def.texture);
    registry[id].texturePath = def.texture;
    if (g_deferTextureUploads) {
      registry[id].texturePending = true;
    } else {
      registry[id].texture = LoadTexture(def.texture);
      registry[id].hasTexture = registry[id].texture.id != 0;
    }
  }
}

void Fluid_InitRegistry(void) {
  Fluid_UnloadTextures();
  FluidEnsureId(FLUID_NONE);
  for (int i = 0; i < fluidCount && i < (int)arrlen(registry); i++) {
    registry[i].texture = (Texture2D){0};
    registry[i].texturePath = NULL;
    registry[i].hasTexture = false;
    registry[i].texturePending = false;
  }
  registry[FLUID_NONE].name = "none";
  registry[FLUID_NONE].displayName = "None";
  registry[FLUID_NONE].tooltip = NULL;
  registry[FLUID_NONE].color = (Color){255, 255, 255, 255};
  fluidCount = FLUID_COUNT;
  FluidHashReset();
  for (int i = 0; i < (int)arrlen(pendingIds); i++) {
    FluidId id = pendingIds[i];
    if (id == FLUID_NONE)
      continue;
    ApplyDefToRegistry(id, pendingDefs[i]);
    if (id + 1 > fluidCount)
      fluidCount = id + 1;
  }
}

FluidId Fluid_Register(FluidDef def) {
  if (def.name == NULL)
    return FLUID_NONE;
  FluidId existing = Fluid_FromName(def.name);
  if (existing != FLUID_NONE)
    return existing;
  for (int i = 0; i < (int)arrlen(pendingIds); i++) {
    if (pendingDefs[i].name != NULL &&
        strcasecmp(pendingDefs[i].name, def.name) == 0)
      return pendingIds[i];
  }
  FluidId id = fluidCount;
  FluidDef owned = def;
  owned.name = OwnStr(def.name);
  owned.displayName = def.displayName ? OwnStr(def.displayName) : owned.name;
  owned.texture = def.texture ? OwnStr(def.texture) : NULL;
  owned.tooltip = def.tooltip ? OwnStr(def.tooltip) : NULL;
  arrpush(pendingIds, id);
  arrpush(pendingDefs, owned);
  FluidEnsureId(id);
  registry[id].name = owned.name;
  registry[id].displayName = owned.displayName;
  registry[id].tooltip = owned.tooltip;
  registry[id].scienceTier = owned.scienceTier;
  registry[id].color = (Color){255, 255, 255, 255};
  if (owned.texture != NULL) {
    registry[id].color = FluidColorFromTexture(owned.texture);
    registry[id].texturePath = owned.texture;
    if (g_deferTextureUploads) {
      registry[id].texturePending = true;
    } else {
      registry[id].texture = LoadTexture(owned.texture);
      registry[id].hasTexture = registry[id].texture.id != 0;
    }
  }
  fluidCount = id + 1;
  return id;
}

Fluid *Fluid_Get(FluidId id) {
  if (arrlen(registry) == 0) {
    arrsetlen(registry, 1);
    registry[FLUID_NONE] = (Fluid){0};
    registry[FLUID_NONE].name = "none";
    registry[FLUID_NONE].displayName = "None";
    registry[FLUID_NONE].color = (Color){255, 255, 255, 255};
  }
  if ((int)id >= (int)arrlen(registry))
    return &registry[FLUID_NONE];
  if (registry[id].name == NULL)
    return &registry[FLUID_NONE];
  return &registry[id];
}

FluidId Fluid_FromName(const char *name) {
  if (name == NULL)
    return FLUID_NONE;
  FluidHashSync();
  if (fluidNameHashSlots != NULL) {
    int mask = fluidNameHashCap - 1;
    int idx = (int)(FluidHashStr(name) & (uint64_t)mask);
    for (;;) {
      uint32_t slot = fluidNameHashSlots[idx];
      if (slot == 0)
        break;
      if (registry[slot].name != NULL &&
          strcasecmp(registry[slot].name, name) == 0)
        return (FluidId)slot;
      idx = (idx + 1) & mask;
    }
  }
  for (FluidId i = 1; i < fluidCount; i++) {
    if (registry[i].name != NULL && strcasecmp(registry[i].name, name) == 0)
      return i;
  }
  for (FluidId i = 1; i < fluidCount; i++) {
    if (registry[i].displayName != NULL &&
        strcasecmp(registry[i].displayName, name) == 0)
      return i;
  }
  return FLUID_NONE;
}

FluidId Fluid_Count(void) { return fluidCount; }

static void FluidCopyTrimmed(char *out, size_t cap, const char *s) {
  if (out == NULL || cap == 0)
    return;
  out[0] = '\0';
  if (s == NULL)
    return;
  while (*s != '\0' && isspace((unsigned char)*s))
    s++;
  size_t len = strlen(s);
  while (len > 0 && isspace((unsigned char)s[len - 1]))
    len--;
  if (len >= cap)
    len = cap - 1;
  memcpy(out, s, len);
  out[len] = '\0';
}

static void FluidTitleize(const char *name, char *out, size_t cap) {
  if (out == NULL || cap == 0)
    return;
  out[0] = '\0';
  if (name == NULL)
    return;
  size_t pos = 0;
  bool startOfPart = true;
  bool wrotePart = false;
  for (const char *p = name; *p != '\0'; p++) {
    if (*p == '_') {
      startOfPart = true;
      continue;
    }
    if (startOfPart && wrotePart && pos + 1 < cap)
      out[pos++] = ' ';
    if (pos + 1 >= cap)
      break;
    out[pos++] = (char)(startOfPart ? toupper((unsigned char)*p)
                                    : tolower((unsigned char)*p));
    startOfPart = false;
    wrotePart = true;
  }
  out[pos] = '\0';
}

static uint8_t FluidTierFromName(const char *s) {
  if (s == NULL || s[0] == '\0')
    return 0;
  const VoltageTierDef *td = VoltageTier_Find(s);
  return td != NULL ? (uint8_t)td->tier : 0;
}

void Fluid_LoadCoreData(const char *fluidPath, const char *materialPath) {
  Fluid_Register(
      (FluidDef){"lava", "Lava", "assets/block/lava_still.png", "", 0});
  Json *root = Json_ParseFile(fluidPath);
  if (root == NULL) {
    fprintf(stderr, "WARN: could not load fluid data: %s\n", fluidPath);
  } else {
    const Json *arr =
        Json_Type(root) == JSON_ARRAY ? root : Json_Get(root, "fluids");
    if (arr != NULL && Json_Type(arr) == JSON_ARRAY) {
      int n = Json_Len(arr);
      for (int i = 0; i < n; i++) {
        const Json *j = Json_At(arr, i);
        if (j == NULL || Json_Type(j) != JSON_OBJECT)
          continue;
        char name[256], display[256], tooltip[256], tierName[64];
        FluidCopyTrimmed(name, sizeof(name), Json_Str(Json_Get(j, "name")));
        if (name[0] == '\0')
          continue;
        FluidCopyTrimmed(display, sizeof(display),
                         Json_Str(Json_Get(j, "displayName")));
        if (display[0] == '\0')
          FluidTitleize(name, display, sizeof(display));
        FluidCopyTrimmed(tooltip, sizeof(tooltip),
                         Json_Str(Json_Get(j, "tooltip")));
        FluidCopyTrimmed(tierName, sizeof(tierName),
                         Json_Str(Json_Get(j, "voltageTier")));
        char tex[512];
        snprintf(tex, sizeof(tex), "assets/fluid/%s.png", name);
        Fluid_Register((FluidDef){name, display, tex, tooltip,
                                  FluidTierFromName(tierName)});
      }
    }
    Json_Free(root);
  }

  if (materialPath != NULL)
    MaterialData_Load(materialPath);
  int matCount = MaterialData_Count();
  for (int i = 0; i < matCount; i++) {
    const MaterialData *mat = MaterialData_Get(i);
    if (mat == NULL || mat->name[0] == '\0')
      continue;
    char matDisplay[128];
    if (mat->displayName[0] != '\0')
      snprintf(matDisplay, sizeof(matDisplay), "%s", mat->displayName);
    else
      FluidTitleize(mat->name, matDisplay, sizeof(matDisplay));
    uint8_t tier = FluidTierFromName(mat->maxTier);
    int vt = Material_VoltageTierIndex(mat);
    if (vt >= 0)
      tier = (uint8_t)vt;
    char moltenName[192], moltenDisplay[256], tex[512];
    snprintf(moltenName, sizeof(moltenName), "molten_%s", mat->name);
    snprintf(moltenDisplay, sizeof(moltenDisplay), "Molten %s", matDisplay);
    snprintf(tex, sizeof(tex), "assets/fluid/%s.png", moltenName);
    Fluid_Register(
        (FluidDef){moltenName, moltenDisplay, tex, mat->tooltip, tier});
    if (mat->hasPLS) {
      char plsName[256], plsDisplay[256], plsTex[512];
      snprintf(plsName, sizeof(plsName), "%s_pregnant_leach_solution",
               mat->name);
      if (Fluid_FromName(plsName) == FLUID_NONE) {
        snprintf(plsDisplay, sizeof(plsDisplay), "%s Pregnant Leach Solution",
                 matDisplay);
        snprintf(plsTex, sizeof(plsTex), "assets/fluid/%s.png", plsName);
        Fluid_Register((FluidDef){plsName, plsDisplay, plsTex,
                                  "Metal-bearing solution", tier});
      }
    }
  }
}
