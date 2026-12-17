#include "json.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <ctype.h>

struct Json {
  JsonType type;
  double num;
  bool boolean;
  char *str;
  Json **items;
  int count;
  int cap;
  char **keys;
  Json **values;
  int kvCount;
  int kvCap;
};

typedef struct {
  const char *p;
  const char *start;
  bool ok;
} Parser;

static JsonError lastError;

static void SetError(Parser *ps, const char *message) {
  ps->ok = false;
  int line = 1, column = 1;
  for (const char *q = ps->start; q < ps->p && *q; q++) {
    if (*q == '\n') {
      line++;
      column = 1;
    } else {
      column++;
    }
  }
  lastError.line = line;
  lastError.column = column;
  snprintf(lastError.message, sizeof(lastError.message), "%s", message);
}

const JsonError *Json_LastError(void) { return &lastError; }

static Json *parseValue(Parser *ps);

static Json *Json_New(JsonType t) {
  Json *j = calloc(1, sizeof(Json));
  if (j != NULL)
    j->type = t;
  return j;
}

void Json_Free(Json *j) {
  if (j == NULL)
    return;
  free(j->str);
  for (int i = 0; i < j->count; i++)
    Json_Free(j->items[i]);
  free(j->items);
  for (int i = 0; i < j->kvCount; i++) {
    free(j->keys[i]);
    Json_Free(j->values[i]);
  }
  free(j->keys);
  free(j->values);
  free(j);
}

static void SkipWs(Parser *ps) {
  while (*ps->p && isspace((unsigned char)*ps->p))
    ps->p++;
}

static bool Expect(Parser *ps, char c) {
  SkipWs(ps);
  if (*ps->p != c) {
    char msg[64];
    snprintf(msg, sizeof(msg), "expected '%c'", c);
    SetError(ps, msg);
    return false;
  }
  ps->p++;
  return true;
}

static char *parseStringRaw(Parser *ps) {
  SkipWs(ps);
  if (*ps->p != '"') {
    SetError(ps, "unexpected input");
    return NULL;
  }
  ps->p++;
  size_t cap = 16, len = 0;
  char *buf = malloc(cap);
  if (buf == NULL) {
    SetError(ps, "unexpected input");
    return NULL;
  }
  while (*ps->p && *ps->p != '"') {
    char c = *ps->p++;
    if (c == '\\' && *ps->p) {
      char e = *ps->p++;
      switch (e) {
      case 'n':
        c = '\n';
        break;
      case 't':
        c = '\t';
        break;
      case 'r':
        c = '\r';
        break;
      case 'b':
        c = '\b';
        break;
      case 'f':
        c = '\f';
        break;
      case '/':
        c = '/';
        break;
      case '\\':
        c = '\\';
        break;
      case '"':
        c = '"';
        break;
      case 'u':
        for (int k = 0; k < 4 && isxdigit((unsigned char)*ps->p); k++)
          ps->p++;
        c = '?';
        break;
      default:
        c = e;
        break;
      }
    }
    if (len + 1 >= cap) {
      cap *= 2;
      char *nb = realloc(buf, cap);
      if (nb == NULL) {
        free(buf);
        SetError(ps, "unexpected input");
        return NULL;
      }
      buf = nb;
    }
    buf[len++] = c;
  }
  if (*ps->p != '"') {
    free(buf);
    SetError(ps, "unexpected input");
    return NULL;
  }
  ps->p++;
  buf[len] = '\0';
  return buf;
}

static Json *parseString(Parser *ps) {
  char *s = parseStringRaw(ps);
  if (!ps->ok) {
    free(s);
    return NULL;
  }
  Json *j = Json_New(JSON_STRING);
  if (j == NULL) {
    free(s);
    return NULL;
  }
  j->str = s;
  return j;
}

static Json *parseNumber(Parser *ps) {
  SkipWs(ps);
  const char *start = ps->p;
  if (*ps->p == '-' || *ps->p == '+')
    ps->p++;
  while (isdigit((unsigned char)*ps->p))
    ps->p++;
  if (*ps->p == '.') {
    ps->p++;
    while (isdigit((unsigned char)*ps->p))
      ps->p++;
  }
  if (*ps->p == 'e' || *ps->p == 'E') {
    ps->p++;
    if (*ps->p == '-' || *ps->p == '+')
      ps->p++;
    while (isdigit((unsigned char)*ps->p))
      ps->p++;
  }
  if (ps->p == start) {
    SetError(ps, "unexpected input");
    return NULL;
  }
  Json *j = Json_New(JSON_NUM);
  if (j == NULL)
    return NULL;
  j->num = strtod(start, NULL);
  return j;
}

static void ArrayPush(Json *arr, Json *item) {
  if (arr->count >= arr->cap) {
    int ncap = arr->cap ? arr->cap * 2 : 8;
    Json **ni = realloc(arr->items, sizeof(Json *) * ncap);
    if (ni == NULL) {
      Json_Free(item);
      return;
    }
    arr->items = ni;
    arr->cap = ncap;
  }
  arr->items[arr->count++] = item;
}

static void ObjectPut(Json *obj, char *key, Json *value) {
  if (obj->kvCount >= obj->kvCap) {
    int ncap = obj->kvCap ? obj->kvCap * 2 : 8;
    char **nk = realloc(obj->keys, sizeof(char *) * ncap);
    Json **nv = realloc(obj->values, sizeof(Json *) * ncap);
    if (nk == NULL || nv == NULL) {
      free(key);
      Json_Free(value);
      return;
    }
    obj->keys = nk;
    obj->values = nv;
    obj->kvCap = ncap;
  }
  obj->keys[obj->kvCount] = key;
  obj->values[obj->kvCount] = value;
  obj->kvCount++;
}

static Json *parseArray(Parser *ps) {
  Json *arr = Json_New(JSON_ARRAY);
  if (arr == NULL) {
    SetError(ps, "unexpected input");
    return NULL;
  }
  ps->p++;
  SkipWs(ps);
  if (*ps->p == ']') {
    ps->p++;
    return arr;
  }
  while (ps->ok) {
    Json *item = parseValue(ps);
    if (!ps->ok) {
      Json_Free(item);
      Json_Free(arr);
      return NULL;
    }
    ArrayPush(arr, item);
    SkipWs(ps);
    if (*ps->p == ',') {
      ps->p++;
      continue;
    }
    if (*ps->p == ']') {
      ps->p++;
      return arr;
    }
    SetError(ps, "unexpected input");
    Json_Free(arr);
    return NULL;
  }
  Json_Free(arr);
  return NULL;
}

static Json *parseObject(Parser *ps) {
  Json *obj = Json_New(JSON_OBJECT);
  if (obj == NULL) {
    SetError(ps, "unexpected input");
    return NULL;
  }
  ps->p++;
  SkipWs(ps);
  if (*ps->p == '}') {
    ps->p++;
    return obj;
  }
  while (ps->ok) {
    char *key = parseStringRaw(ps);
    if (!ps->ok) {
      free(key);
      Json_Free(obj);
      return NULL;
    }
    if (!Expect(ps, ':')) {
      free(key);
      Json_Free(obj);
      return NULL;
    }
    Json *value = parseValue(ps);
    if (!ps->ok) {
      free(key);
      Json_Free(value);
      Json_Free(obj);
      return NULL;
    }
    ObjectPut(obj, key, value);
    SkipWs(ps);
    if (*ps->p == ',') {
      ps->p++;
      continue;
    }
    if (*ps->p == '}') {
      ps->p++;
      return obj;
    }
    SetError(ps, "unexpected input");
    Json_Free(obj);
    return NULL;
  }
  Json_Free(obj);
  return NULL;
}

static bool MatchLit(Parser *ps, const char *lit) {
  size_t n = strlen(lit);
  if (strncmp(ps->p, lit, n) == 0) {
    ps->p += n;
    return true;
  }
  SetError(ps, "unexpected input");
  return false;
}

static Json *parseValue(Parser *ps) {
  SkipWs(ps);
  char c = *ps->p;
  if (c == '"')
    return parseString(ps);
  if (c == '{')
    return parseObject(ps);
  if (c == '[')
    return parseArray(ps);
  if (c == 't') {
    if (MatchLit(ps, "true")) {
      Json *j = Json_New(JSON_BOOL);
      if (j)
        j->boolean = true;
      return j;
    }
    return NULL;
  }
  if (c == 'f') {
    if (MatchLit(ps, "false")) {
      Json *j = Json_New(JSON_BOOL);
      if (j)
        j->boolean = false;
      return j;
    }
    return NULL;
  }
  if (c == 'n') {
    if (MatchLit(ps, "null"))
      return Json_New(JSON_NULL);
    return NULL;
  }
  if (c == '-' || c == '+' || isdigit((unsigned char)c) || c == '.')
    return parseNumber(ps);
  SetError(ps, "unexpected input");
  return NULL;
}

Json *Json_Parse(const char *text) {
  if (text == NULL)
    return NULL;
  memset(&lastError, 0, sizeof(lastError));
  Parser ps = {text, text, true};
  Json *j = parseValue(&ps);
  SkipWs(&ps);
  if (!ps.ok) {
    Json_Free(j);
    return NULL;
  }
  return j;
}

Json *Json_ParseFile(const char *path) {
  FILE *f = fopen(path, "rb");
  if (f == NULL)
    return NULL;
  fseek(f, 0, SEEK_END);
  long n = ftell(f);
  fseek(f, 0, SEEK_SET);
  if (n < 0) {
    fclose(f);
    return NULL;
  }
  char *buf = malloc((size_t)n + 1);
  if (buf == NULL) {
    fclose(f);
    return NULL;
  }
  size_t rd = fread(buf, 1, (size_t)n, f);
  buf[rd] = '\0';
  fclose(f);
  Json *j = Json_Parse(buf);
  free(buf);
  if (j == NULL)
    snprintf(lastError.file, sizeof(lastError.file), "%s", path);
  return j;
}

JsonType Json_Type(const Json *j) { return j != NULL ? j->type : JSON_NULL; }

const char *Json_Str(const Json *j) {
  return (j != NULL && j->type == JSON_STRING) ? j->str : NULL;
}

double Json_Num(const Json *j, double def) {
  return (j != NULL && j->type == JSON_NUM) ? j->num : def;
}

bool Json_Bool(const Json *j, bool def) {
  return (j != NULL && j->type == JSON_BOOL) ? j->boolean : def;
}

int Json_Len(const Json *j) {
  if (j == NULL)
    return 0;
  if (j->type == JSON_ARRAY)
    return j->count;
  if (j->type == JSON_OBJECT)
    return j->kvCount;
  return 0;
}

const Json *Json_At(const Json *j, int index) {
  if (j == NULL || j->type != JSON_ARRAY || index < 0 || index >= j->count)
    return NULL;
  return j->items[index];
}

const Json *Json_Get(const Json *j, const char *key) {
  if (j == NULL || j->type != JSON_OBJECT || key == NULL)
    return NULL;
  for (int i = 0; i < j->kvCount; i++)
    if (strcmp(j->keys[i], key) == 0)
      return j->values[i];
  return NULL;
}

bool Json_IsNull(const Json *j) { return j == NULL || j->type == JSON_NULL; }

const Json *Json_RootArray(const Json *root, const char *key) {
  return Json_Type(root) == JSON_ARRAY ? root : Json_Get(root, key);
}
