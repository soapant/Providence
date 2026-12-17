#pragma once
#include <stdbool.h>

typedef enum {
  JSON_NULL = 0,
  JSON_BOOL,
  JSON_NUM,
  JSON_STRING,
  JSON_ARRAY,
  JSON_OBJECT
} JsonType;

typedef struct Json Json;

Json *Json_Parse(const char *text);
Json *Json_ParseFile(const char *path);
void Json_Free(Json *j);

JsonType Json_Type(const Json *j);
const char *Json_Str(const Json *j);
double Json_Num(const Json *j, double def);
bool Json_Bool(const Json *j, bool def);
int Json_Len(const Json *j);
const Json *Json_At(const Json *j, int index);
const Json *Json_Get(const Json *j, const char *key);
const Json *Json_RootArray(const Json *root, const char *key);
bool Json_IsNull(const Json *j);

typedef struct {
  char file[256];
  int line;
  int column;
  char message[96];
} JsonError;

const JsonError *Json_LastError(void);
