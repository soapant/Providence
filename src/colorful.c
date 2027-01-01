#include "colorful.h"
#include "block.h"
#include "json.h"
#include "module_init.h"
#include "recipes.h"
#include <dirent.h>
#include <stdio.h>
#include <string.h>

#define COLORFUL_MAX_COLORS 64
#define COLORFUL_TAG_PREFIX "colorful:"
#define COLORFUL_COLOR_PREFIX "color:"

static ColorfulColor colors[COLORFUL_MAX_COLORS];
static int colorCount;

static void ColorfulStr(char *dst, size_t cap, const char *src) {
  if (cap == 0)
    return;
  if (src == NULL)
    src = "";
  size_t n = strlen(src);
  if (n >= cap)
    n = cap - 1;
  memcpy(dst, src, n);
  dst[n] = '\0';
}

int Colorful_ColorCount(void) { return colorCount; }

int Colorful_ColorIndex(const char *id) {
  if (id == NULL)
    return -1;
  for (int i = 0; i < colorCount; i++)
    if (strcmp(colors[i].id, id) == 0)
      return i;
  return -1;
}

const char *Colorful_ColorId(int index) {
  if (index < 0 || index >= colorCount)
    return NULL;
  return colors[index].id;
}

const ColorfulColor *Colorful_ColorAt(int index) {
  if (index < 0 || index >= colorCount)
    return NULL;
  return &colors[index];
}

static void ColorfulLoadColors(void) {
  Json *root = Json_ParseFile("core/colors_data.json");
  if (root == NULL)
    return;
  const Json *arr = Json_Get(root, "colors");
  int n = arr != NULL ? Json_Len(arr) : 0;
  for (int i = 0; i < n && colorCount < COLORFUL_MAX_COLORS; i++) {
    const Json *j = Json_At(arr, i);
    const char *id = Json_Str(Json_Get(j, "id"));
    const char *name = Json_Str(Json_Get(j, "name"));
    const char *hex = Json_Str(Json_Get(j, "hex"));
    if (id == NULL || id[0] == '\0')
      continue;
    ColorfulStr(colors[colorCount].id, sizeof(colors[colorCount].id), id);
    ColorfulStr(colors[colorCount].name, sizeof(colors[colorCount].name),
                name != NULL && name[0] != '\0' ? name : id);
    ColorfulStr(colors[colorCount].hex, sizeof(colors[colorCount].hex), hex);
    const char *pigment = Json_Str(Json_Get(j, "pigment"));
    if (pigment == NULL)
      pigment = Json_Str(Json_Get(j, "dust"));
    ColorfulStr(colors[colorCount].pigment, sizeof(colors[colorCount].pigment),
                pigment != NULL ? pigment : "");
    colorCount++;
  }
  Json_Free(root);
}

static void ColorfulBlockTex(char *out, size_t cap, const char *color,
                             const char *family, const char *suffix) {
  char col[32], fam[64], suf[16];
  ColorfulStr(col, sizeof(col), color);
  ColorfulStr(fam, sizeof(fam), family);
  ColorfulStr(suf, sizeof(suf), suffix);
  snprintf(out, cap, "assets/block/colorful/%s_%s%s.png", col, fam, suf);
}

#define COLORFUL_MAX_FAMILIES 128

static char registeredFamilies[COLORFUL_MAX_FAMILIES][64];
static char familyDisplays[COLORFUL_MAX_FAMILIES][96];
static char familyBases[COLORFUL_MAX_FAMILIES][96];
static char familyCenters[COLORFUL_MAX_FAMILIES][96];
static char familyFroms[COLORFUL_MAX_FAMILIES][96];
static int familyCenterSlots[COLORFUL_MAX_FAMILIES];
static int registeredFamilyCount;

int Colorful_FamilyCount(void) { return registeredFamilyCount; }

const char *Colorful_FamilyName(int index) {
  if (index < 0 || index >= registeredFamilyCount)
    return NULL;
  return registeredFamilies[index];
}

const char *Colorful_FamilyDisplay(int index) {
  if (index < 0 || index >= registeredFamilyCount)
    return NULL;
  return familyDisplays[index];
}

const char *Colorful_FamilyBase(int index) {
  if (index < 0 || index >= registeredFamilyCount)
    return NULL;
  return familyBases[index];
}

const char *Colorful_FamilyCenter(int index) {
  if (index < 0 || index >= registeredFamilyCount)
    return NULL;
  return familyCenters[index];
}

int Colorful_FamilyCenterSlot(int index) {
  if (index < 0 || index >= registeredFamilyCount)
    return -1;
  return familyCenterSlots[index];
}

const char *Colorful_FamilyFrom(int index) {
  if (index < 0 || index >= registeredFamilyCount)
    return NULL;
  return familyFroms[index];
}

typedef struct {
  char name[64];
  char base[96];
  char center[96];
  char from[96];
  uint8_t centerSlot;
  uint8_t ctmInset;
} ColorfulFamilyMeta;

static ColorfulFamilyMeta familyMeta[COLORFUL_MAX_FAMILIES];
static int familyMetaCount;

static const ColorfulFamilyMeta *ColorfulFamilyMetaFind(const char *family) {
  for (int i = 0; i < familyMetaCount; i++)
    if (strcmp(familyMeta[i].name, family) == 0)
      return &familyMeta[i];
  return NULL;
}

static uint8_t ColorfulFamilyInset(const char *family) {
  const ColorfulFamilyMeta *meta = ColorfulFamilyMetaFind(family);
  return meta != NULL ? meta->ctmInset : 0;
}

static bool ColorfulFamilyRegistered(const char *family) {
  for (int i = 0; i < registeredFamilyCount; i++)
    if (strcmp(registeredFamilies[i], family) == 0)
      return true;
  return false;
}

static void ColorfulRegisterBaseBlock(const char *family, const char *display,
                                      float hardness, uint8_t ctmInset) {
  char tex[160];
  snprintf(tex, sizeof(tex), "assets/block/colorful/%s_base.png", family);
  if (!FileExists(tex))
    return;
  char name[160];
  snprintf(name, sizeof(name), "%.*s", 95, display);
  char tags[160];
  snprintf(tags, sizeof(tags), "%s%s,colorful_base,decor", COLORFUL_TAG_PREFIX,
           family);
  BlockDef def = {0};
  for (int f = 0; f < 6; f++)
    def.tex[f] = tex;
  def.name = name;
  def.solid = true;
  def.hardness = hardness;
  def.ctmInset = ctmInset;
  def.drop = name;
  def.tags = tags;
  Block_Register(def);
}

static void ColorfulRegisterFamilyBlocks(const char *family,
                                         const char *display, float hardness,
                                         bool usePlain, bool useTop,
                                         bool useSide, bool useBottom,
                                         uint8_t ctmInset) {
  if (family[0] == '\0' || registeredFamilyCount >= COLORFUL_MAX_FAMILIES)
    return;
  if (ColorfulFamilyRegistered(family))
    return;
  ColorfulStr(registeredFamilies[registeredFamilyCount],
              sizeof(registeredFamilies[0]), family);
  ColorfulStr(familyDisplays[registeredFamilyCount], sizeof(familyDisplays[0]),
              display);
  familyBases[registeredFamilyCount][0] = '\0';
  familyCenters[registeredFamilyCount][0] = '\0';
  familyFroms[registeredFamilyCount][0] = '\0';
  familyCenterSlots[registeredFamilyCount] = 4;
  const ColorfulFamilyMeta *meta = ColorfulFamilyMetaFind(family);
  if (meta != NULL && meta->center[0] != '\0') {
    ColorfulStr(familyCenters[registeredFamilyCount], sizeof(familyCenters[0]),
                meta->center);
    familyCenterSlots[registeredFamilyCount] = meta->centerSlot % 9;
  }
  if (meta != NULL && meta->from[0] != '\0')
    ColorfulStr(familyFroms[registeredFamilyCount], sizeof(familyFroms[0]),
                meta->from);
  if (meta != NULL && meta->base[0] != '\0') {
    char baseTex[160];
    snprintf(baseTex, sizeof(baseTex), "assets/block/colorful/%s_base.png",
             family);
    if (FileExists(baseTex)) {
      BlockDef baseDef = {0};
      baseDef.name = meta->base;
      for (int f = 0; f < 6; f++)
        baseDef.tex[f] = baseTex;
      baseDef.solid = true;
      baseDef.hardness = hardness;
      baseDef.drop = meta->base;
      char baseTags[128];
      snprintf(baseTags, sizeof(baseTags), "colorful:%s,decor", family);
      baseDef.tags = baseTags;
      Block_Register(baseDef);
      ColorfulStr(familyBases[registeredFamilyCount], sizeof(familyBases[0]),
                  meta->base);
    }
  }
  registeredFamilyCount++;
  ColorfulRegisterBaseBlock(family, display, hardness,
                            ColorfulFamilyInset(family));
  for (int c = 0; c < colorCount; c++) {
    char tex[6][160];
    char plain[160] = {0};
    char top[160] = {0};
    char side[160] = {0};
    char bottom[160] = {0};
    if (usePlain)
      ColorfulBlockTex(plain, sizeof(plain), colors[c].id, family, "");
    if (useTop)
      ColorfulBlockTex(top, sizeof(top), colors[c].id, family, "_top");
    if (useSide)
      ColorfulBlockTex(side, sizeof(side), colors[c].id, family, "_side");
    if (useBottom)
      ColorfulBlockTex(bottom, sizeof(bottom), colors[c].id, family, "_bottom");
    const char *topPath = useTop ? top : plain;
    const char *sidePath = useSide ? side : plain;
    const char *bottomPath = useBottom ? bottom : topPath;
    if (topPath[0] == '\0' || sidePath[0] == '\0' || bottomPath[0] == '\0')
      continue;
    BlockDef def = {0};
    char name[160];
    snprintf(name, sizeof(name), "%.*s %.*s", (int)sizeof(colors[c].name) - 1,
             colors[c].name, 95, display);
    char tags[128];
    char familyTag[64];
    ColorfulStr(familyTag, sizeof(familyTag), family);
    snprintf(tags, sizeof(tags), "%s%s,%s%.*s,decor", COLORFUL_TAG_PREFIX,
             familyTag, COLORFUL_COLOR_PREFIX, (int)sizeof(colors[c].id) - 1,
             colors[c].id);
    def.name = name;
    snprintf(tex[0], sizeof(tex[0]), "%s", bottomPath);
    snprintf(tex[1], sizeof(tex[1]), "%s", topPath);
    snprintf(tex[2], sizeof(tex[2]), "%s", sidePath);
    snprintf(tex[3], sizeof(tex[3]), "%s", sidePath);
    snprintf(tex[4], sizeof(tex[4]), "%s", sidePath);
    snprintf(tex[5], sizeof(tex[5]), "%s", sidePath);
    for (int f = 0; f < 6; f++)
      def.tex[f] = tex[f];
    def.solid = true;
    def.hardness = hardness;
    def.ctmInset = ctmInset;
    def.drop = name;
    def.tags = tags;
    Block_Register(def);
  }
}

static void ColorfulRegisterJsonFamilies(void) {
  Json *root = Json_ParseFile("core/colorful_blocks.json");
  if (root == NULL)
    return;
  const Json *arr = Json_Get(root, "families");
  int n = arr != NULL ? Json_Len(arr) : 0;
  for (int i = 0; i < n; i++) {
    const Json *j = Json_At(arr, i);
    char family[64], display[96];
    ColorfulStr(family, sizeof(family), Json_Str(Json_Get(j, "name")));
    ColorfulStr(display, sizeof(display), Json_Str(Json_Get(j, "display")));
    if (display[0] == '\0')
      ColorfulStr(display, sizeof(display), family);
    bool hasTop = Json_Get(j, "texTop") != NULL;
    bool hasSide = Json_Get(j, "texSide") != NULL;
    bool hasBottom = Json_Get(j, "texBottom") != NULL;
    bool hasTex = Json_Get(j, "tex") != NULL;
    float hardness = (float)Json_Num(Json_Get(j, "hardness"), 1.0);
    if (familyMetaCount < COLORFUL_MAX_FAMILIES) {
      ColorfulStr(familyMeta[familyMetaCount].name,
                  sizeof(familyMeta[familyMetaCount].name), family);
      ColorfulStr(familyMeta[familyMetaCount].base,
                  sizeof(familyMeta[familyMetaCount].base),
                  Json_Str(Json_Get(j, "base")));
      ColorfulStr(familyMeta[familyMetaCount].center,
                  sizeof(familyMeta[familyMetaCount].center),
                  Json_Str(Json_Get(j, "center")));
      ColorfulStr(familyMeta[familyMetaCount].from,
                  sizeof(familyMeta[familyMetaCount].from),
                  Json_Str(Json_Get(j, "from")));
      familyMeta[familyMetaCount].centerSlot =
          (uint8_t)Json_Num(Json_Get(j, "centerSlot"), 4);
      familyMeta[familyMetaCount].ctmInset =
          (uint8_t)Json_Num(Json_Get(j, "ctmInset"), 0);
      familyMetaCount++;
    }
    if (!hasTex && !hasTop && !hasSide && !hasBottom)
      continue;
    ColorfulRegisterFamilyBlocks(family, display, hardness, hasTex, hasTop,
                                 hasSide, hasBottom,
                                 ColorfulFamilyInset(family));
  }
  Json_Free(root);
}

static void ColorfulDisplayName(const char *family, char *out, size_t cap) {
  size_t o = 0;
  bool start = true;
  for (const char *p = family; *p != '\0' && o + 1 < cap; p++) {
    char ch = *p;
    if (ch == '_') {
      out[o++] = ' ';
      start = true;
      continue;
    }
    if (start && ch >= 'a' && ch <= 'z')
      ch = (char)(ch - 'a' + 'A');
    out[o++] = ch;
    start = false;
  }
  out[o] = '\0';
}

static void ColorfulRegisterDiscoveredFamilies(void) {
  DIR *dir = opendir("assets/block/colorful");
  if (dir == NULL)
    return;
  char (*names)[64] = NULL;
  int count = 0, cap = 0;
  struct dirent *ent;
  while ((ent = readdir(dir)) != NULL) {
    const char *suffix = "_base.png";
    size_t len = strlen(ent->d_name);
    size_t slen = strlen(suffix);
    if (len <= slen || strcmp(ent->d_name + len - slen, suffix) != 0)
      continue;
    if (count >= cap) {
      int nc = cap > 0 ? cap * 2 : 16;
      char (*grown)[64] = realloc(names, (size_t)nc * sizeof(*names));
      if (grown == NULL)
        break;
      names = grown;
      cap = nc;
    }
    ColorfulStr(names[count], sizeof(names[count]), ent->d_name);
    names[count][len - slen] = '\0';
    count++;
  }
  closedir(dir);
  for (int i = 0; i < count; i++)
    for (int j = i + 1; j < count; j++)
      if (strcmp(names[j], names[i]) < 0) {
        char tmp[64];
        memcpy(tmp, names[i], sizeof(tmp));
        memcpy(names[i], names[j], sizeof(tmp));
        memcpy(names[j], tmp, sizeof(tmp));
      }
  for (int i = 0; i < count; i++) {
    char display[96];
    ColorfulDisplayName(names[i], display, sizeof(display));
    ColorfulRegisterFamilyBlocks(names[i], display, 1.5f, true, false, false,
                                 false, ColorfulFamilyInset(names[i]));
  }
  free(names);
}

static void ColorfulRegisterBlocks(void) {
  ColorfulRegisterJsonFamilies();
  ColorfulRegisterDiscoveredFamilies();
}

static void ColorfulRegisterDyes(void) {
  for (int c = 0; c < colorCount; c++) {
    ItemDef def = {0};
    char name[64];
    char tags[64];
    char icon[96];
    snprintf(name, sizeof(name), "%s Dye", colors[c].name);
    snprintf(tags, sizeof(tags), "dye," COLORFUL_COLOR_PREFIX "%s",
             colors[c].id);
    snprintf(icon, sizeof(icon), "assets/item/dyes/%s_dye.png", colors[c].id);
    def.name = name;
    def.displayName = name;
    def.icon = icon;
    def.maxStack = 64;
    def.type = ITEM_TYPE_MATERIAL;
    def.tags = tags;
    Item_Register(def);
  }
}

ItemId Colorful_CycleVariant(ItemId id, int dir) {
  if (id == ITEM_NONE || dir == 0 || colorCount == 0)
    return ITEM_NONE;
  const char *familyTag = Item_FindTagPrefix(id, COLORFUL_TAG_PREFIX);
  const char *colorTag = Item_FindTagPrefix(id, COLORFUL_COLOR_PREFIX);
  if (familyTag == NULL || colorTag == NULL)
    return ITEM_NONE;
  int ci = Colorful_ColorIndex(colorTag + strlen(COLORFUL_COLOR_PREFIX));
  if (ci < 0)
    return ITEM_NONE;
  int n = 0;
  const ItemId *ids = Item_TagItems(familyTag, &n);
  if (ids == NULL || n <= 1)
    return ITEM_NONE;
  for (int step = 1; step <= colorCount; step++) {
    int ni = (ci + dir * step) % colorCount;
    if (ni < 0)
      ni += colorCount;
    char want[64];
    snprintf(want, sizeof(want), COLORFUL_COLOR_PREFIX "%s", colors[ni].id);
    for (int k = 0; k < n; k++) {
      if (ids[k] == id)
        continue;
      if (Item_HasTag(ids[k], want))
        return ids[k];
    }
  }
  return ITEM_NONE;
}

static void ColorfulExpandTemplate(const ColorfulColor *color, const char *tmpl,
                                   char *out, size_t cap) {
  size_t o = 0;
  for (const char *p = tmpl; *p != '\0' && o + 1 < cap;) {
    if (p[0] == '%' && p[1] == '{') {
      const char *close = strchr(p + 2, '}');
      if (close != NULL) {
        char token[32];
        size_t tlen = (size_t)(close - (p + 2));
        if (tlen >= sizeof(token))
          tlen = sizeof(token) - 1;
        memcpy(token, p + 2, tlen);
        token[tlen] = '\0';
        const char *expanded = NULL;
        if (strcmp(token, "color") == 0)
          expanded = color->id;
        else if (strcmp(token, "color_name") == 0)
          expanded = color->name;
        else if (strcmp(token, "color_hex") == 0)
          expanded = color->hex;
        if (expanded != NULL) {
          int n = snprintf(out + o, cap - o, "%s", expanded);
          if (n > 0)
            o += (size_t)n;
          p = close + 1;
          continue;
        }
      }
    }
    out[o++] = *p++;
  }
  out[o] = '\0';
}

void Colorful_ForEachColorAt(const char *file, int line, VoltageTier tier,
                             const char *tmpl) {
  if (tmpl == NULL)
    return;
  for (int i = 0; i < colorCount; i++) {
    char expanded[1024];
    ColorfulExpandTemplate(&colors[i], tmpl, expanded, sizeof(expanded));
    Recipe_AddTieredImpl(file, line, (int)tier, "%s", expanded);
  }
}

void Colorful_ForEachColorDo(ColorfulColorFn fn, void *user) {
  if (fn == NULL)
    return;
  for (int i = 0; i < colorCount; i++)
    fn(&colors[i], user);
}

static void ColorfulContentModule(void) {
  ColorfulLoadColors();
  ColorfulRegisterBlocks();
  ColorfulRegisterDyes();
}

REGISTER_MODULE(MODULE_PRIO_COLOR_CONTENT, ColorfulContentModule);
