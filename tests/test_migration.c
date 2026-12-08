#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "world.h"
#include "items.h"
#include "block.h"
#include "recipes.h"

static void w16(FILE *f, uint16_t v) { fwrite(&v, 2, 1, f); }

static void w32(FILE *f, uint32_t v) { fwrite(&v, 4, 1, f); }

static void wi32(FILE *f, int32_t v) { fwrite(&v, 4, 1, f); }

static void wf(FILE *f, float v) { fwrite(&v, 4, 1, f); }

int main(void) {
  SetConfigFlags(FLAG_WINDOW_HIDDEN);
  InitWindow(1, 1, "t");
  SetTraceLogLevel(LOG_NONE);
  Block_LoadManifest("assets/blocks.json");
  Block_InitRegistry();
  Item_LoadManifest("assets/items.json");
  Item_InitRegistry();
  Recipes_Init();
  FILE *f = fopen("/tmp/pv4.save", "wb");
  fwrite("RVGWSAVE", 1, 8, f);
  w32(f, 4);
  w32(f, 1);
  wi32(f, 5);
  wi32(f, -30);
  wi32(f, 7);
  w16(f, (uint16_t)Block_FromName("Stone"));
  wf(f, 1);
  wf(f, 2);
  wf(f, 3);
  wf(f, 0.1f);
  wf(f, 0.2f);
  wi32(f, 1);
  wi32(f, 0);
  w16(f, (uint16_t)Item_FromName("Furnace"));
  fputc(3, f);
  w16(f, 0);
  fputc(0, f);
  wi32(f, 4);
  w32(f, 0);
  fclose(f);

  World w;
  World_Init(&w, 0);
  ItemStack m[36];
  memset(m, 0, sizeof(m));
  ItemStack c[9];
  memset(c, 0, sizeof(c));
  ItemStack cur = {0, 0};
  int hs = 0;
  Vector3 pos;
  float yaw, pitch;
  bool ok = World_Load(&w, &pos, &yaw, &pitch, "/tmp/pv4.save", m, 36, c, 9,
                       &cur, &hs);
  assert(ok);
  assert(World_GetBlock(&w, 5, -30, 7) == Block_FromName("Stone"));
  assert(m[0].id == Item_FromName("Furnace") && m[0].count == 3);
  unlink("/tmp/pv4.save");
  World_Unload(&w);
  CloseWindow();
  printf("ok\n");
  return 0;
}
