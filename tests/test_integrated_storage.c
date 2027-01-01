#include "game.h"
#include "block.h"
#include "fluids.h"
#include "items.h"
#include "registry_cook.h"
#include "world.h"
#include "capability.h"
#include "machines.h"
#include "gui.h"
#include "input.h"
#include "save_io.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

bool IS_Open(void *ctx, World *w, int x, int y, int z);
void IS_Close(void *ctx);
U128 IS_AddItem(void *ctx, ItemId id, uint32_t instanceId, U128 amount);
U128 IS_RemoveItem(void *ctx, ItemId id, uint32_t instanceId, U128 max);
U128 IS_AddFluid(void *ctx, FluidId id, U128 amount);
U128 IS_RemoveFluid(void *ctx, FluidId id, U128 max);
bool IS_MakeEncodedShapedItemPattern(const ItemId inIds[9],
                                     const uint32_t inAmts[9], ItemId outId,
                                     uint32_t outAmt, ItemStack *out);
bool IS_RequestCraft(World *w, int x, int y, int z, int targetKind, ItemId item,
                     FluidId fluid, U128 amount);
int IS_ActiveJobCount(World *w, int x, int y, int z);
U128 IS_StoreItem(void *ctx, ItemId id);

static World w;

static BlockId Place(int x, int y, int z, const char *name) {
  BlockId id = Block_FromName(name);
  assert(id != BLOCK_AIR);
  World_SetBlock(&w, x, y, z, id);
  World_EnsureBlockRuntimeState(&w, x, y, z, id);
  return id;
}

static void InitWorld(void) {
  World_Init(&w, 0);
  w.render_distance = 2;
  for (int i = 0; i < 300; i++)
    World_Update(&w, (Vector3){0, 0, 0});
}

static GuiSlot *FindSlot(GuiScreen *scr, unsigned mustHave, unsigned mustNot,
                         int index) {
  for (int i = 0; i < scr->slotCount; i++) {
    GuiSlot *s = &scr->slots[i];
    if ((s->flags & mustHave) == mustHave && (s->flags & mustNot) == 0 &&
        s->index == index)
      return s;
  }
  return NULL;
}

int main(void) {
  SetTraceLogLevel(LOG_NONE);
  SetConfigFlags(FLAG_WINDOW_HIDDEN);
  GameState game = {0};
  RegistryCook_Disable();
  Game_Init(&game);
  InitWorld();

  ItemId iron = Item_FromName("Iron Ingot");
  ItemId copper = Item_FromName("Copper Ingot");
  FluidId water = Fluid_FromName("water");
  assert(iron != ITEM_NONE && copper != ITEM_NONE && water != FLUID_NONE);

  {
    char buf[48];
    FormatCount(buf, sizeof(buf), 999);
    assert(strcmp(buf, "999") == 0);
    FormatCount(buf, sizeof(buf), 1000);
    assert(strcmp(buf, "1.00K") == 0);
    FormatCount(buf, sizeof(buf), 1500);
    assert(strcmp(buf, "1.50K") == 0);
    FormatCount(buf, sizeof(buf), 1234567);
    assert(strcmp(buf, "1.23M") == 0);
    U128 e18 = (U128)1000 * 1000 * 1000 * 1000 * 1000 * 1000;
    FormatCount(buf, sizeof(buf), e18);
    assert(strcmp(buf, "1.00Qi") == 0);
    U128 e33 = e18 * 1000 * 1000 * 1000 * 1000 * 1000;
    FormatCount(buf, sizeof(buf), e33);
    assert(strcmp(buf, "1.00Dc") == 0);
    FormatCount(buf, sizeof(buf), e33 * 1000);
    assert(strcmp(buf, "1.0e+36") == 0);
    FormatCount(buf, sizeof(buf), (U128)1 << 122);
    assert(strcmp(buf, "5.3e+36") == 0);
  }

  Place(0, -20, 0, "Integrated Storage Controller");
  Place(1, -20, 0, "Integrated Storage Cable");
  Place(2, -20, 0, "Integrated Storage Terminal");

  EnergyCapability ecap = {0};
  assert(World_GetEnergyCapability(&w, 0, -20, 0, &ecap));
  assert(EnergyCap_Add(&ecap, 0, 1000) > 0);

  struct {
    unsigned char pad[256];
  } ctx;

  memset(&ctx, 0, sizeof(ctx));
  assert(IS_Open(&ctx, &w, 2, -20, 0));
  assert(IS_AddItem(&ctx, iron, 0, 1000) == 1000);
  assert(IS_RemoveItem(&ctx, iron, 0, 250) == 250);
  assert(IS_AddFluid(&ctx, water, 5000) == 5000);
  assert(IS_RemoveFluid(&ctx, water, 1000) == 1000);
  assert(IS_AddItem(&ctx, copper, 0, 10) == 10);
  IS_Close(&ctx);

  World_SetBlock(&w, 1, -20, 0, BLOCK_AIR);
  assert(!IS_Open(&ctx, &w, 2, -20, 0));

  Place(10, -20, 10, "Integrated Storage Controller");
  Place(11, -20, 10, "Integrated Storage Cable");
  Place(12, -20, 10, "Integrated Storage Terminal");
  Place(11, -20, 11, "Integrated Storage Pattern Provider");
  {
    EnergyCapability ecap2 = {0};
    assert(World_GetEnergyCapability(&w, 10, -20, 10, &ecap2));
    assert(EnergyCap_Add(&ecap2, 0, 1000) > 0);

    ItemId inA = Item_FromName("Oak Planks");
    ItemId inB = Item_FromName("Stick");
    ItemId out = Item_FromName("Iron Ingot");
    assert(inA != ITEM_NONE && inB != ITEM_NONE && out != ITEM_NONE);

    ItemId inIds[9] = {0};
    uint32_t inAmts[9] = {0};
    inIds[0] = inA;
    inAmts[0] = 1;
    inIds[1] = inA;
    inAmts[1] = 1;
    inIds[2] = inA;
    inAmts[2] = 1;
    inIds[4] = inB;
    inAmts[4] = 1;
    inIds[7] = inB;
    inAmts[7] = 1;

    ItemStack enc = {0};
    assert(IS_MakeEncodedShapedItemPattern(inIds, inAmts, out, 1, &enc));
    assert(enc.id != ITEM_NONE);
    assert(enc.instanceId != 0);
    assert(World_BlockStateSetSlot(&w, 11, -20, 11, 0, enc));

    memset(&ctx, 0, sizeof(ctx));
    assert(IS_Open(&ctx, &w, 12, -20, 10));
    assert(IS_AddItem(&ctx, inA, 0, 3) == 3);
    assert(IS_AddItem(&ctx, inB, 0, 2) == 2);
    IS_Close(&ctx);

    assert(IS_RequestCraft(&w, 12, -20, 10, 1, out, FLUID_NONE, 1));
    BlockType *provBt =
        Block_GetType(Block_FromName("Integrated Storage Pattern Provider"));
    BlockId provId = Block_FromName("Integrated Storage Pattern Provider");
    assert(provBt && provBt->tick);
    for (int i = 0; i < 40; i++) {
      provBt->tick(&w, 11, -20, 11, provId, (uint64_t)i);
    }

    memset(&ctx, 0, sizeof(ctx));
    assert(IS_Open(&ctx, &w, 12, -20, 10));
    assert(IS_StoreItem(&ctx, out) == 1);
    assert(IS_StoreItem(&ctx, inA) == 0);
    assert(IS_StoreItem(&ctx, inB) == 0);
    IS_Close(&ctx);
    assert(IS_ActiveJobCount(&w, 12, -20, 10) == 0);
  }

  World_SetBlock(&w, 1, -20, 0, Block_FromName("Integrated Storage Cable"));
  World_EnsureBlockRuntimeState(&w, 1, -20, 0,
                                (BlockId)World_GetBlock(&w, 1, -20, 0));

  const char *path = "/tmp/opencode/is_save_test";
  Vector3 ppos = {0};
  float yaw = 0, pitch = 0;
  ItemStack main[INV_SLOTS] = {0};
  ItemStack craft[9] = {0};
  ItemStack cursor = {0};
  int hotbar = 0;
  assert(World_Save(&w, ppos, yaw, pitch, path, main, INV_SLOTS, craft, 9,
                    &cursor, hotbar));
  World_Unload(&w);
  InitWorld();
  assert(World_Load(&w, &ppos, &yaw, &pitch, path, main, INV_SLOTS, craft, 9,
                    &cursor, &hotbar));

  Place(1, -20, 0, "Integrated Storage Cable");
  EnergyCapability e2 = {0};
  if (World_GetEnergyCapability(&w, 0, -20, 0, &e2))
    EnergyCap_Add(&e2, 0, 1000);
  assert(IS_Open(&ctx, &w, 2, -20, 0));
  assert(IS_RemoveItem(&ctx, copper, 0, 100) == 10);
  IS_Close(&ctx);

  BlockId iface = Place(3, -20, 0, "Integrated Storage Interface");
  const struct MachineDef *idef = Block_GetMachineDef(iface);
  assert(idef != NULL && idef->slotCount == 9 && idef->fluidTankCount == 9);
  assert(World_BlockStateEnsureSlots(&w, 3, -20, 0, 9));
  assert(World_BlockStateEnsureFluids(&w, 3, -20, 0, 9));
  {
    GuiLayout l = Gui_MakeLayout(1920, 1080);
    GuiScreen scr;
    GuiScreen_Init(&scr, l.panelX, l.panelY, l.panelW, l.panelH, "iface");
    scr.boundWorld = &w;
    scr.boundX = 3;
    scr.boundY = -20;
    scr.boundZ = 0;
    scr.bound = true;
    scr.contentY = l.contentY;
    scr.mainY = l.mainY;
    idef->buildGuiSlots(&scr, &l, &game, idef, NULL, true);
    GuiSlot *cfgItem =
        FindSlot(&scr, GUI_SLOT_FLAG_GHOST, GUI_SLOT_FLAG_FLUID_TANK, 0);
    GuiSlot *cfgFluid =
        FindSlot(&scr, GUI_SLOT_FLAG_GHOST | GUI_SLOT_FLAG_FLUID_TANK, 0, 0);
    assert(cfgItem != NULL && cfgFluid != NULL);
    ItemStack cursor = {iron, 37, {FLUID_NONE, 0}};
    GuiSlot_Click(cfgItem, &cursor, GUI_MOUSE_LEFT, &scr);
    BlockState *st = World_GetBlockState(&w, 3, -20, 0);
    assert(st != NULL);
    assert(BlockState_GetItem(st, "is_if_i0", ITEM_NONE) == iron);
    assert(BlockState_GetInt(st, "is_if_n0", 0) == 37);
    ItemStack fcursor = {copper, 1, {water, 2500}};
    GuiSlot_Click(cfgFluid, &fcursor, GUI_MOUSE_LEFT, &scr);
    assert(BlockState_GetFluid(st, "is_if_f0", FLUID_NONE) == water);
    assert(BlockState_GetInt(st, "is_if_m0", 0) == 2500);
    cursor = (ItemStack){0};
    GuiSlot_Click(cfgItem, &cursor, GUI_MOUSE_LEFT, &scr);
    assert(BlockState_GetItem(st, "is_if_i0", ITEM_NONE) == ITEM_NONE);
    cursor = (ItemStack){iron, 37, {FLUID_NONE, 0}};
    GuiSlot_Click(cfgItem, &cursor, GUI_MOUSE_LEFT, &scr);
    assert(BlockState_GetItem(st, "is_if_i0", ITEM_NONE) == iron);
    assert(cfgItem->onWheel != NULL && cfgFluid->onWheel != NULL);
    assert(cfgItem->onWheel(cfgItem, 1, &scr));
    assert(BlockState_GetInt(st, "is_if_n0", 0) == 38);
    assert(cfgItem->onWheel(cfgItem, -1, &scr));
    assert(BlockState_GetInt(st, "is_if_n0", 0) == 37);
    for (int i = 0; i < 50; i++)
      assert(cfgItem->onWheel(cfgItem, -1, &scr));
    assert(BlockState_GetInt(st, "is_if_n0", 0) == 1);
    for (int i = 0; i < 36; i++)
      assert(cfgItem->onWheel(cfgItem, 1, &scr));
    assert(BlockState_GetInt(st, "is_if_n0", 0) == 37);
    assert(cfgFluid->onWheel(cfgFluid, 1, &scr));
    assert(BlockState_GetInt(st, "is_if_m0", 0) == 2501);
    for (int i = 0; i < 2000; i++)
      assert(cfgFluid->onWheel(cfgFluid, 1, &scr));
    assert(BlockState_GetInt(st, "is_if_m0", 0) == 4000);
    for (int i = 0; i < 1500; i++)
      assert(cfgFluid->onWheel(cfgFluid, -1, &scr));
    assert(BlockState_GetInt(st, "is_if_m0", 0) == 2500);
    GuiSlot *cfgItem1 =
        FindSlot(&scr, GUI_SLOT_FLAG_GHOST, GUI_SLOT_FLAG_FLUID_TANK, 1);
    assert(cfgItem1 != NULL && cfgItem1->onWheel != NULL);
    assert(!cfgItem1->onWheel(cfgItem1, 1, &scr));
    GuiScreen_Free(&scr);
  }
  {
    BlockState *st = World_EnsureBlockState(&w, 3, -20, 0);
    assert(st != NULL);
    assert(BlockState_SetItem(st, "is_if_i2", iron));
    assert(BlockState_SetInt(st, "is_if_n2", 5));
  }
  assert(World_BlockStateSetSlot(&w, 3, -20, 0, 1,
                                 (ItemStack){copper, 10, {FLUID_NONE, 0}}));
  assert(World_BlockStateSetSlot(&w, 3, -20, 0, 2,
                                 (ItemStack){copper, 7, {FLUID_NONE, 0}}));
  assert(World_BlockStateSetFluid(&w, 3, -20, 0, 1, water, 500, 4000));
  for (int i = 0; i < 3; i++)
    World_Tick(&w);
  {
    ItemStack s0 = {0}, s1 = {0}, s2 = {0};
    assert(World_BlockStateGetSlot(&w, 3, -20, 0, 0, &s0));
    assert(World_BlockStateGetSlot(&w, 3, -20, 0, 1, &s1));
    assert(World_BlockStateGetSlot(&w, 3, -20, 0, 2, &s2));
    assert(s0.id == iron && s0.count == 37);
    assert(s1.count == 0);
    assert(s2.id == iron && s2.count == 5);
    FluidStack f0 = {0}, f1 = {0};
    U128 cap = 0;
    assert(World_BlockStateGetFluid(&w, 3, -20, 0, 0, &f0, &cap));
    assert(World_BlockStateGetFluid(&w, 3, -20, 0, 1, &f1, &cap));
    assert(f0.id == water && f0.amount == 2500);
    assert(f1.amount == 0);
  }
  assert(IS_Open(&ctx, &w, 2, -20, 0));
  assert(IS_RemoveItem(&ctx, iron, 0, 1000) == 708);
  assert(IS_RemoveItem(&ctx, copper, 0, 100) == 17);
  assert(IS_RemoveFluid(&ctx, water, 3000) == 2000);
  IS_Close(&ctx);

  BlockId bus = Place(4, -20, 0, "Integrated Storage Output Bus");
  const struct MachineDef *bdef = Block_GetMachineDef(bus);
  assert(bdef != NULL && bdef->slotCount == 54 && bdef->fluidTankCount == 18);
  assert(World_BlockStateEnsureSlots(&w, 4, -20, 0, 54));
  assert(World_BlockStateEnsureFluids(&w, 4, -20, 0, 18));
  assert(World_BlockStateSetSlot(&w, 4, -20, 0, 0,
                                 (ItemStack){iron, 64, {FLUID_NONE, 0}}));
  assert(World_BlockStateSetSlot(&w, 4, -20, 0, 53,
                                 (ItemStack){copper, 5, {FLUID_NONE, 0}}));
  assert(World_BlockStateSetFluid(&w, 4, -20, 0, 0, water, 3000, 64000));
  assert(World_BlockStateSetFluid(&w, 4, -20, 0, 17, water, 1000, 64000));
  for (int i = 0; i < 3; i++)
    World_Tick(&w);
  {
    ItemStack s0 = {0}, s53 = {1};
    FluidStack f0 = {0}, f17 = {0};
    U128 cap = 0;
    assert(World_BlockStateGetSlot(&w, 4, -20, 0, 0, &s0));
    assert(World_BlockStateGetSlot(&w, 4, -20, 0, 53, &s53));
    assert(World_BlockStateGetFluid(&w, 4, -20, 0, 0, &f0, &cap));
    assert(World_BlockStateGetFluid(&w, 4, -20, 0, 17, &f17, &cap));
    assert(s0.count == 0 && s53.count == 0);
    assert(f0.amount == 0 && f17.amount == 0);
  }
  assert(IS_Open(&ctx, &w, 2, -20, 0));
  assert(IS_RemoveItem(&ctx, iron, 0, 1000) == 64);
  assert(IS_RemoveItem(&ctx, copper, 0, 100) == 5);
  assert(IS_RemoveFluid(&ctx, water, 5000) == 4000);
  IS_Close(&ctx);

  unlink(path);
  unlink("/tmp/opencode/is_save_test.meta");

  World_Unload(&w);
  printf("ok\n");
  return 0;
}
