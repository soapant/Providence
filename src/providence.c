#include "providence.h"
#include "json.h"
#include "module_init.h"
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PROVIDENCE_MAX_COLORS 8
static ProvidenceTier providenceTiers[PROVIDENCE_MAX_TIERS];
static char providenceColors[PROVIDENCE_MAX_TIERS][PROVIDENCE_MAX_COLORS][8];
static int providenceColorCount[PROVIDENCE_MAX_TIERS];
static bool providenceLoaded;

static uint32_t ProvidenceParseMult(const char *field) {
  if (field == NULL || field[0] == '\0')
    return PROVIDENCE_MULT_SCALE;
  const char *p = field;
  while (*p == ' ' || *p == '\t')
    p++;
  bool negative = *p == '-';
  if (negative)
    p++;
  uint64_t whole = 0;
  while (*p >= '0' && *p <= '9') {
    if (whole < 4294967u)
      whole = whole * 10u + (uint64_t)(*p - '0');
    p++;
  }
  uint64_t milli = 0;
  if (*p == '.') {
    p++;
    int digits = 0;
    while (*p >= '0' && *p <= '9' && digits < 3) {
      milli = milli * 10u + (uint64_t)(*p - '0');
      digits++;
      p++;
    }
    while (digits < 3) {
      milli *= 10u;
      digits++;
    }
  }
  if (negative)
    return 0;
  uint64_t value = whole * PROVIDENCE_MULT_SCALE + milli;
  return value > UINT32_MAX ? UINT32_MAX : (uint32_t)value;
}

bool Providence_LoadData(const char *jsonPath) {
  if (providenceLoaded)
    return true;
  if (jsonPath == NULL)
    return false;
  Json *root = Json_ParseFile(jsonPath);
  if (root == NULL) {
    fprintf(stderr, "WARN: could not load providence data: %s\n", jsonPath);
    return false;
  }
  const Json *rows = Json_Type(root) == JSON_ARRAY ? root
                                                  : Json_Get(root, "tiers");
  int count = Json_Len(rows);
  for (int i = 0; i < count; i++) {
    const Json *el = Json_At(rows, i);
    if (Json_Type(el) != JSON_OBJECT)
      continue;
    const char *tierStr = Json_Str(Json_Get(el, "tier"));
    if (tierStr == NULL || tierStr[0] == '\0')
      continue;
    int tier = atoi(tierStr);
    if (tier <= 0 || tier >= PROVIDENCE_MAX_TIERS)
      continue;
    ProvidenceTier *t = &providenceTiers[tier];
    t->tier = tier;
    t->euMult = ProvidenceParseMult(Json_Str(Json_Get(el, "eu_mult")));
    t->inputMult = ProvidenceParseMult(Json_Str(Json_Get(el, "input_mult")));
    t->outputMult = ProvidenceParseMult(Json_Str(Json_Get(el, "output_mult")));
    t->timeMult = ProvidenceParseMult(Json_Str(Json_Get(el, "time_mult")));
    providenceColorCount[tier] = 0;
    const char *colorField = Json_Str(Json_Get(el, "color"));
    if (colorField != NULL && colorField[0] != '\0') {
      char colors[256];
      snprintf(colors, sizeof(colors), "%s", colorField);
      char *cursor = colors;
      while (*cursor != '\0' &&
             providenceColorCount[tier] < PROVIDENCE_MAX_COLORS) {
        char *sep = strchr(cursor, ';');
        if (sep != NULL)
          *sep = '\0';
        while (*cursor == ' ' || *cursor == '\t')
          cursor++;
        size_t len = strlen(cursor);
        while (len > 0 && (cursor[len - 1] == ' ' || cursor[len - 1] == '\t'))
          cursor[--len] = '\0';
        if (*cursor != '\0')
          snprintf(providenceColors[tier][providenceColorCount[tier]++], 8,
                   "%s", cursor);
        if (sep == NULL)
          break;
        cursor = sep + 1;
      }
    }
    if (providenceColorCount[tier] == 0)
      snprintf(providenceColors[tier][providenceColorCount[tier]++], 8, "%s",
               "FFFFFF");
    t->color = providenceColors[tier][0];
  }
  Json_Free(root);
  providenceLoaded = true;
  return true;
}

const char *Providence_Color(int tier) {
  const ProvidenceTier *t = Providence_Get(tier);
  return (t != NULL && t->color != NULL) ? t->color : "FFFFFF";
}

int Providence_ColorList(int tier, const char **out, int max) {
  if (Providence_Get(tier) == NULL || out == NULL || max <= 0)
    return 0;
  int n = providenceColorCount[tier];
  if (n > max)
    n = max;
  for (int i = 0; i < n; i++)
    out[i] = providenceColors[tier][i];
  return n;
}

const ProvidenceTier *Providence_Get(int tier) {
  if (!providenceLoaded || tier <= 0 || tier >= PROVIDENCE_MAX_TIERS)
    return NULL;
  if (providenceTiers[tier].tier == 0)
    return NULL;
  return &providenceTiers[tier];
}

static void ProvidenceDataModule(void) {
  Providence_LoadData("core/providence_data.json");
}
REGISTER_MODULE(MODULE_PRIO_PROVIDENCE_DATA, ProvidenceDataModule);

int Providence_GradeFromName(const char *name) {
  if (name == NULL)
    return 0;
  const char *prefix = "Providence ";
  size_t prefixLen = strlen(prefix);
  if (strncmp(name, prefix, prefixLen) != 0)
    return 0;
  const char *p = name + prefixLen;
  if (*p < '0' || *p > '9')
    return 0;
  char *end = NULL;
  long grade = strtol(p, &end, 10);
  if (end == NULL || strcmp(end, " Core") != 0)
    return 0;
  if (grade <= 0 || grade >= PROVIDENCE_MAX_TIERS)
    return 0;
  return (int)grade;
}
