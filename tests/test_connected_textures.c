#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "world.h"
#include "module_init.h"
#include "items.h"
#include "block.h"

static void RegisterDecorBlock(const char *name, const char *tags) {
  BlockDef def = {0};
  def.name = name;
  for (int f = 0; f < 6; f++)
    def.tex[f] = "assets/block/stone.png";
  def.solid = true;
  def.hardness = 1.0f;
  def.tags = tags;
  assert(Block_Register(def) != BLOCK_AIR);
}

int main(void) {
  SetTraceLogLevel(LOG_NONE);
  SetConfigFlags(FLAG_WINDOW_HIDDEN);
  InitWindow(1, 1, "t");
  Block_LoadCoreData("core/blocks_data.json");
  {
    FILE *f = fopen("/tmp/pvctm_blocks.json", "w");
    assert(f != NULL);
    fputs("{\"blocks\": [{\"name\": \"CTM Test Json\", \"tex\": "
          "\"assets/block/stone.png\", \"solid\": true, \"tags\": "
          "\"decor\"}]}",
          f);
    fclose(f);
    Block_LoadCoreData("/tmp/pvctm_blocks.json");
  }
  RegisterDecorBlock("CTM Test A", "decor");
  RegisterDecorBlock("CTM Test B", "decor");
  RegisterDecorBlock("CTM Test Plain", NULL);
  Block_InitRegistry();

  BlockId a = Block_FromName("CTM Test A");
  BlockId b = Block_FromName("CTM Test B");
  BlockId plain = Block_FromName("CTM Test Plain");
  BlockId stone = Block_FromName("Stone");
  assert(a != BLOCK_AIR && b != BLOCK_AIR && plain != BLOCK_AIR &&
         stone != BLOCK_AIR);
  BlockId json = Block_FromName("CTM Test Json");
  assert(json != BLOCK_AIR);
  assert(Block_IsDecor(Block_GetType(json)));
  BlockType *ta = Block_GetType(a);
  BlockType *tb = Block_GetType(b);
  BlockType *tp = Block_GetType(plain);
  BlockType *ts = Block_GetType(stone);
  assert(Block_IsDecor(ta) && Block_IsDecor(tb));
  assert(!Block_IsDecor(tp) && !Block_IsDecor(ts));
  assert(Block_DecorConnects(ta, a));
  assert(!Block_DecorConnects(ta, b));
  assert(!Block_DecorConnects(ta, stone));
  assert(!Block_DecorConnects(tp, plain));
  assert(!Block_DecorConnects(ta, BLOCK_AIR));

  FaceUV base = Block_GetFaceUV(a, 2);
  assert(base.u1 > base.u0 && base.v1 > base.v0);
  float du = (base.u1 - base.u0) / (float)TEXTURE_SIZE;
  float dv = (base.v1 - base.v0) / (float)TEXTURE_SIZE;

  FaceUV same = Block_InsetFaceUV(base, 0, 1);
  assert(same.u0 == base.u0 && same.v0 == base.v0 && same.u1 == base.u1 &&
         same.v1 == base.v1);

  FaceUV all = Block_InsetFaceUV(base, 15, 1);
  assert(all.u0 == base.u0 + du && all.u1 == base.u1 - du);
  assert(all.v0 == base.v0 + dv && all.v1 == base.v1 - dv);
  assert(all.u1 > all.u0 && all.v1 > all.v0);

  FaceUV pu = Block_InsetFaceUV(base, 1, 1);
  assert(pu.u1 == base.u1 - du && pu.u0 == base.u0 && pu.v0 == base.v0 &&
         pu.v1 == base.v1);
  FaceUV mu = Block_InsetFaceUV(base, 2, 1);
  assert(mu.u0 == base.u0 + du && mu.u1 == base.u1 && mu.v0 == base.v0 &&
         mu.v1 == base.v1);
  FaceUV pv = Block_InsetFaceUV(base, 4, 1);
  assert(pv.v1 == base.v1 - dv && pv.v0 == base.v0 && pv.u0 == base.u0 &&
         pv.u1 == base.u1);
  FaceUV mv = Block_InsetFaceUV(base, 8, 1);
  assert(mv.v0 == base.v0 + dv && mv.v1 == base.v1 && mv.u0 == base.u0 &&
         mv.u1 == base.u1);
  FaceUV two = Block_InsetFaceUV(base, 1, 2);
  assert(two.u1 == base.u1 - 2.0f * du && two.u0 == base.u0 &&
         two.v0 == base.v0 && two.v1 == base.v1);
  FaceUV zero = Block_InsetFaceUV(base, 15, 0);
  assert(zero.u0 == base.u0 + du && zero.v0 == base.v0 + dv);

  remove("/tmp/pvctm_blocks.json");
  CloseWindow();
  printf("ok\n");
  return 0;
}
