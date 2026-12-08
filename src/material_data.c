#include "material_data.h"
#include "module_init.h"
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#define MATERIAL_MAX 4096

static MaterialData materials[MATERIAL_MAX];
static int materialCount;
static bool materialLoaded;

static char *MaterialTrim(char *s) {
  while (*s == ' ' || *s == '\t')
    s++;
  size_t len = strlen(s);
  while (len > 0 &&
         (s[len - 1] == ' ' || s[len - 1] == '\t' || s[len - 1] == '\r' ||
          s[len - 1] == '\n'))
    s[--len] = '\0';
  return s;
}

static int MaterialSplitCsv(char *line, char **fields, int maxFields) {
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

static void MaterialCopyField(char *dst, size_t cap, const char *src) {
  if (src == NULL) {
    dst[0] = '\0';
    return;
  }
  snprintf(dst, cap, "%s", src);
}

static bool MaterialFlagTruthy(const char *v) {
  return strcasecmp(v, "yes") == 0 || strcasecmp(v, "true") == 0 ||
         strcmp(v, "1") == 0;
}

bool MaterialData_Load(const char *csvPath) {
  if (materialLoaded)
    return true;
  if (csvPath == NULL)
    return false;
  FILE *f = fopen(csvPath, "r");
  if (f == NULL) {
    fprintf(stderr, "WARN: could not load material data: %s\n", csvPath);
    return false;
  }
  char line[2048];
  if (fgets(line, sizeof(line), f) == NULL) {
    fclose(f);
    return false;
  }
  char *hdr[16] = {0};
  int nh = MaterialSplitCsv(line, hdr, 16);
  int iName = -1, iHex = -1, iDisp = -1, iTier = -1;
  int iLoss = -1, iHas = -1, iWeight = -1, iComp = -1;
  for (int i = 0; i < nh; i++) {
    MaterialTrim(hdr[i]);
    if (strcmp(hdr[i], "name") == 0)
      iName = i;
    else if (strcmp(hdr[i], "hex") == 0)
      iHex = i;
    else if (strcmp(hdr[i], "displayName") == 0)
      iDisp = i;
    else if (strcmp(hdr[i], "maxTier") == 0)
      iTier = i;
    else if (strcmp(hdr[i], "euLossPerBlock") == 0)
      iLoss = i;
    else if (strcmp(hdr[i], "hasOre") == 0)
      iHas = i;
    else if (strcmp(hdr[i], "veinWeight") == 0)
      iWeight = i;
    else if (strcmp(hdr[i], "companions") == 0)
      iComp = i;
  }
  if (iName < 0) {
    fprintf(stderr, "WARN: material data missing 'name' column: %s\n", csvPath);
    fclose(f);
    return false;
  }
  while (materialCount < MATERIAL_MAX && fgets(line, sizeof(line), f) != NULL) {
    char *fields[16] = {0};
    int nf = MaterialSplitCsv(line, fields, 16);
    if (nf <= iName)
      continue;
    for (int i = 0; i < nf; i++)
      fields[i] = MaterialTrim(fields[i]);
    if (fields[iName][0] == '\0')
      continue;
    MaterialData *m = &materials[materialCount];
    memset(m, 0, sizeof(*m));
    MaterialCopyField(m->name, sizeof(m->name), fields[iName]);
    if (iHex >= 0 && iHex < nf)
      MaterialCopyField(m->hex, sizeof(m->hex), fields[iHex]);
    if (iDisp >= 0 && iDisp < nf)
      MaterialCopyField(m->displayName, sizeof(m->displayName), fields[iDisp]);
    if (iTier >= 0 && iTier < nf)
      MaterialCopyField(m->maxTier, sizeof(m->maxTier), fields[iTier]);
    if (iLoss >= 0 && iLoss < nf)
      m->euLossPerBlock = (uint32_t)strtoul(fields[iLoss], NULL, 10);
    if (iHas >= 0 && iHas < nf)
      m->hasOre = MaterialFlagTruthy(fields[iHas]);
    if (iWeight >= 0 && iWeight < nf)
      m->veinWeight = atoi(fields[iWeight]);
    if (iComp >= 0 && iComp < nf)
      MaterialCopyField(m->companions, sizeof(m->companions), fields[iComp]);
    materialCount++;
  }
  fclose(f);
  materialLoaded = true;
  return true;
}

int MaterialData_Count(void) { return materialCount; }

const MaterialData *MaterialData_Get(int index) {
  if (index < 0 || index >= materialCount)
    return NULL;
  return &materials[index];
}

const MaterialData *MaterialData_Find(const char *name) {
  if (name == NULL)
    return NULL;
  for (int i = 0; i < materialCount; i++) {
    if (strcasecmp(materials[i].name, name) == 0)
      return &materials[i];
  }
  return NULL;
}

static void MaterialDataModule(void) {
  MaterialData_Load("core/material_data.csv");
}
REGISTER_MODULE(110, MaterialDataModule);
