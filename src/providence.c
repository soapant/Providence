#include "providence.h"
#include "csv.h"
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

bool Providence_LoadData(const char *csvPath) {
  if (providenceLoaded)
    return true;
  if (csvPath == NULL)
    return false;
  FILE *f = fopen(csvPath, "r");
  if (f == NULL) {
    fprintf(stderr, "WARN: could not load providence data: %s\n", csvPath);
    return false;
  }
  char *line = NULL;
  size_t lineCap = 0;
  if (!Csv_ReadLine(f, &line, &lineCap)) {
    free(line);
    fclose(f);
    return false;
  }
  char *hdr[8] = {0};
  int nh = Csv_Split(line, hdr, 8);
  int iTier = Csv_FindColumn(hdr, nh, "tier");
  int iEu = Csv_FindColumn(hdr, nh, "eu_mult");
  int iIn = Csv_FindColumn(hdr, nh, "input_mult");
  int iOut = Csv_FindColumn(hdr, nh, "output_mult");
  int iTime = Csv_FindColumn(hdr, nh, "time_mult");  int iColor = Csv_FindColumn(hdr, nh, "color");

  if (iTier < 0) {
    fprintf(stderr, "WARN: providence data missing 'tier' column: %s\n",
            csvPath);
    free(line);
    fclose(f);
    return false;
  }
  while (Csv_ReadLine(f, &line, &lineCap)) {
    char *fields[8] = {0};
    int nf = Csv_Split(line, fields, 8);
    if (nf <= iTier)
      continue;
    for (int i = 0; i < nf; i++)
      fields[i] = Csv_Trim(fields[i]);
    if (fields[iTier][0] == '\0')
      continue;
    int tier = atoi(fields[iTier]);
    if (tier <= 0 || tier >= PROVIDENCE_MAX_TIERS)
      continue;
    ProvidenceTier *t = &providenceTiers[tier];
    t->tier = tier;
    t->euMult = (iEu >= 0 && iEu < nf)
                    ? ProvidenceParseMult(fields[iEu])
                    : PROVIDENCE_MULT_SCALE;
    t->inputMult = (iIn >= 0 && iIn < nf)
                       ? ProvidenceParseMult(fields[iIn])
                       : PROVIDENCE_MULT_SCALE;
    t->outputMult = (iOut >= 0 && iOut < nf)
                        ? ProvidenceParseMult(fields[iOut])
                        : PROVIDENCE_MULT_SCALE;
    t->timeMult = (iTime >= 0 && iTime < nf)
                      ? ProvidenceParseMult(fields[iTime])
                      : PROVIDENCE_MULT_SCALE;
    providenceColorCount[tier] = 0;
    if (iColor >= 0 && iColor < nf && fields[iColor][0] != '\0') {
      char *cursor = fields[iColor];
      while (*cursor != '\0' &&
             providenceColorCount[tier] < PROVIDENCE_MAX_COLORS) {
        char *sep = strchr(cursor, ';');
        if (sep != NULL)
          *sep = '\0';
        Csv_Trim(cursor);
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
  free(line);
  fclose(f);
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
  Providence_LoadData("core/providence_data.csv");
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
