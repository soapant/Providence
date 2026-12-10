#include "csv.h"
#include <stdlib.h>
#include <string.h>

bool Csv_ReadLine(FILE *f, char **buf, size_t *cap) {
  if (f == NULL || buf == NULL || cap == NULL)
    return false;
  if (*buf == NULL || *cap == 0) {
    *cap = 256;
    *buf = malloc(*cap);
    if (*buf == NULL) {
      *cap = 0;
      return false;
    }
  }
  size_t len = 0;
  bool any = false;
  (*buf)[0] = '\0';
  for (;;) {
    if (len + 1 >= *cap) {
      size_t newCap = *cap * 2;
      char *grown = realloc(*buf, newCap);
      if (grown == NULL)
        return false;
      *buf = grown;
      *cap = newCap;
    }
    if (fgets(*buf + len, (int)(*cap - len), f) == NULL)
      break;
    any = true;
    len += strlen(*buf + len);
    if (len > 0 && (*buf)[len - 1] == '\n')
      break;
  }
  if (!any)
    return false;
  while (len > 0 && ((*buf)[len - 1] == '\n' || (*buf)[len - 1] == '\r'))
    (*buf)[--len] = '\0';
  return true;
}

int Csv_Split(char *line, char **fields, int maxFields) {
  if (line == NULL || fields == NULL || maxFields <= 0)
    return 0;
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

char *Csv_Trim(char *s) {
  if (s == NULL)
    return NULL;
  while (*s == ' ' || *s == '\t')
    s++;
  size_t len = strlen(s);
  while (len > 0 &&
         (s[len - 1] == ' ' || s[len - 1] == '\t' || s[len - 1] == '\r' ||
          s[len - 1] == '\n'))
    s[--len] = '\0';
  return s;
}

int Csv_FindColumn(char **header, int count, const char *name) {
  if (header == NULL || name == NULL)
    return -1;
  for (int i = 0; i < count; i++) {
    if (header[i] != NULL && strcmp(Csv_Trim(header[i]), name) == 0)
      return i;
  }
  return -1;
}
