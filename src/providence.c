#include "providence.h"
#include "module_init.h"
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static ProvidenceTier providenceTiers[PROVIDENCE_MAX_TIERS];
static bool providenceLoaded;

static char *ProvidenceTrim(char *s) {
  while (*s == ' ' || *s == '\t')
    s++;
  size_t len = strlen(s);
  while (len > 0 &&
         (s[len - 1] == ' ' || s[len - 1] == '\t' || s[len - 1] == '\r' ||
          s[len - 1] == '\n'))
    s[--len] = '\0';
  return s;
}

static int ProvidenceSplitCsv(char *line, char **fields, int maxFields) {
  int n = 0;
  char *p = line;
  while (n < maxFields) {
    fields[n++] = p;
    char *comma = strchr(p, ',');
    if (comma == NULL)
      break;
    *comma = '\0';
    p = comma + 1;
  }
  return n;
}

static uint32_t ProvidenceParseMult(const char *field) {
  if (field == NULL || field[0] == '\0')
    return PROVIDENCE_MULT_SCALE;
  double v = strtod(field, NULL);
  if (v < 0.0)
    v = 0.0;
  if (v > 4294967.0)
    v = 4294967.0;
  return (uint32_t)(v * (double)PROVIDENCE_MULT_SCALE + 0.5);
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
  char line[512];
  if (fgets(line, sizeof(line), f) == NULL) {
    fclose(f);
    return false;
  }
  char *hdr[8] = {0};
  int nh = ProvidenceSplitCsv(line, hdr, 8);
  int iTier = -1, iEu = -1, iIn = -1, iOut = -1, iTime = -1;
  for (int i = 0; i < nh; i++) {
    ProvidenceTrim(hdr[i]);
    if (strcmp(hdr[i], "tier") == 0)
      iTier = i;
    else if (strcmp(hdr[i], "eu_mult") == 0)
      iEu = i;
    else if (strcmp(hdr[i], "input_mult") == 0)
      iIn = i;
    else if (strcmp(hdr[i], "output_mult") == 0)
      iOut = i;
    else if (strcmp(hdr[i], "time_mult") == 0)
      iTime = i;
  }
  if (iTier < 0) {
    fprintf(stderr, "WARN: providence data missing 'tier' column: %s\n",
            csvPath);
    fclose(f);
    return false;
  }
  while (fgets(line, sizeof(line), f) != NULL) {
    char *fields[8] = {0};
    int nf = ProvidenceSplitCsv(line, fields, 8);
    if (nf <= iTier)
      continue;
    for (int i = 0; i < nf; i++)
      fields[i] = ProvidenceTrim(fields[i]);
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
  }
  fclose(f);
  providenceLoaded = true;
  return true;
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
REGISTER_MODULE(125, ProvidenceDataModule);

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
