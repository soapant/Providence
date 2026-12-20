#pragma once
#include "energy_tier.h"
#include "items.h"

#define COLORFUL_ID_MAX 32
#define COLORFUL_NAME_MAX 48
#define COLORFUL_HEX_MAX 8

typedef struct ColorfulColor {
  char id[COLORFUL_ID_MAX];
  char name[COLORFUL_NAME_MAX];
  char hex[COLORFUL_HEX_MAX];
} ColorfulColor;

int Colorful_ColorCount(void);
int Colorful_ColorIndex(const char *id);
const char *Colorful_ColorId(int index);
const ColorfulColor *Colorful_ColorAt(int index);
ItemId Colorful_CycleVariant(ItemId id, int dir);

typedef void (*ColorfulColorFn)(const ColorfulColor *color, void *user);

void Colorful_ForEachColorDo(ColorfulColorFn fn, void *user);
void Colorful_ForEachColorAt(const char *file, int line, VoltageTier tier,
                             const char *tmpl);
#define Colorful_ForEachColor(tier, tmpl)                                       \
  Colorful_ForEachColorAt(__FILE__, __LINE__, (tier), (tmpl))
