#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

bool Csv_ReadLine(FILE *f, char **buf, size_t *cap);
int Csv_Split(char *line, char **fields, int maxFields);
char *Csv_Trim(char *s);
int Csv_FindColumn(char **header, int count, const char *name);
