#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "world.h"
#include "module_init.h"
#include "items.h"
#include "block.h"
#include "recipes.h"

static void w16(FILE *f, uint16_t v) { fwrite(&v, 2, 1, f); }

static void w32(FILE *f, uint32_t v) { fwrite(&v, 4, 1, f); }

static void wi32(FILE *f, int32_t v) { fwrite(&v, 4, 1, f); }

static void wf(FILE *f, float v) { fwrite(&v, 4, 1, f); }

int main(void) {
  SetTraceLogLevel(LOG_WARNING);
  SetConfigFlags(FLAG_WINDOW_HIDDEN);
  InitWindow(1, 1, "t");

  Block_LoadManifest("assets/blocks.json");
  Module_InitPriority(MODULE_PRIO_MACHINE_CONTENT);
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
  World w2;
  World_Init(&w2, 4242);
  w2.render_distance = 2;
  for (int i = 0; i < 300; i++) {
    World_Update(&w2, (Vector3){0, 0, 0});
    WaitTime(0.002);
  }
  World_SetBlock(&w2, 5, -30, 7, Block_FromName("Stone"));
  assert(World_Save(&w2, (Vector3){1, 2, 3}, 0.25f, 0.5f, "/tmp/pv12.save",
                    NULL, 0, NULL, 0, NULL, 0));
  World_Unload(&w2);

  FILE *in = fopen("/tmp/pv12.save", "rb");
  assert(in != NULL);
  assert(fseek(in, 0, SEEK_END) == 0);
  long size = ftell(in);
  assert(size > 20);
  assert(fseek(in, 0, SEEK_SET) == 0);
  unsigned char *bytes = malloc((size_t)size);
  assert(bytes != NULL);
  assert(fread(bytes, 1, (size_t)size, in) == (size_t)size);
  fclose(in);
  assert(memcmp(bytes, "RVGWSAVE", 8) == 0);
  uint32_t ver12;
  memcpy(&ver12, bytes + 8, 4);
  assert(ver12 == 14);
  FILE *out = fopen("/tmp/pv11.save", "wb");
  assert(out != NULL);
  assert(fwrite(bytes, 1, 8, out) == 8);
  uint32_t ver11 = 11;
  assert(fwrite(&ver11, 4, 1, out) == 1);
  assert(fwrite(bytes + 20, 1, (size_t)size - 20, out) == (size_t)size - 20);
  fclose(out);
  free(bytes);

  World wProbe;
  World_Init(&wProbe, 1);
  assert(World_Load(&wProbe, NULL, NULL, NULL, "/tmp/pv12.save", NULL, 0,
                    NULL, 0, NULL, NULL));
  World_Unload(&wProbe);

  World w3;
  World_Init(&w3, 777);
  w3.render_distance = 2;
  Vector3 pos3;
  float yaw3, pitch3;
  int hs3 = 0;
  assert(World_Load(&w3, &pos3, &yaw3, &pitch3, "/tmp/pv11.save", NULL, 0,
                    NULL, 0, NULL, &hs3));
  assert(w3.seed == 777);
  assert(pos3.x == 1 && pos3.y == 2 && pos3.z == 3);
  assert(yaw3 == 0.25f && pitch3 == 0.5f);
  BlockId stoneId = Block_FromName("Stone");
  for (int i = 0;
       i < 600 && World_GetBlock(&w3, 5, -30, 7) != (int)stoneId; i++) {
    World_Update(&w3, (Vector3){0, 0, 0});
    WaitTime(0.002);
  }
  assert(World_GetBlock(&w3, 5, -30, 7) == (int)stoneId);
  unlink("/tmp/pv12.save");
  unlink("/tmp/pv11.save");
  World_Unload(&w3);

  unlink("/tmp/pv4.save");
  World_Unload(&w);
  CloseWindow();
  printf("ok\n");
  return 0;
}
