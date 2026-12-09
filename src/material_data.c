#include "material_data.h"
#include "csv.h"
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
  char *line = NULL;
  size_t lineCap = 0;
  if (!Csv_ReadLine(f, &line, &lineCap)) {
    free(line);
    fclose(f);
    return false;
  }
  char *hdr[16] = {0};
  int nh = Csv_Split(line, hdr, 16);
  int iName = Csv_FindColumn(hdr, nh, "name");
  int iHex = Csv_FindColumn(hdr, nh, "hex");
  int iDisp = Csv_FindColumn(hdr, nh, "displayName");
  int iTier = Csv_FindColumn(hdr, nh, "maxTier");
  int iLoss = Csv_FindColumn(hdr, nh, "euLossPerBlock");
  int iHas = Csv_FindColumn(hdr, nh, "hasOre");
  int iWeight = Csv_FindColumn(hdr, nh, "veinWeight");
  int iComp = Csv_FindColumn(hdr, nh, "companions");
  if (iName < 0) {
    fprintf(stderr, "WARN: material data missing 'name' column: %s\n", csvPath);
    fclose(f);
    return false;
  }
  while (materialCount < MATERIAL_MAX &&
         Csv_ReadLine(f, &line, &lineCap)) {
    char *fields[16] = {0};
    int nf = Csv_Split(line, fields, 16);
    if (nf <= iName)
      continue;
    for (int i = 0; i < nf; i++)
      fields[i] = Csv_Trim(fields[i]);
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
  free(line);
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
REGISTER_MODULE(MODULE_PRIO_MATERIAL_DATA, MaterialDataModule);
