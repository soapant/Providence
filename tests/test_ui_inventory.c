#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game.h"
#include "minimap.h"
#include "gui.h"
#include "items.h"
#include "recipes.h"
#include "world.h"
#include "block.h"
#include "connectable_mesh.h"
#include "recipe_info.h"
#include "registry_cook.h"
#include "deps/stb_ds.h"
#include "../src/ui/inv_internal.h"

static GameState game;
static ItemId testInfoItem = ITEM_NONE;
static int testInfoMarker = 0;
static ItemStack testInfoStack = {0};
static void *testInfoBuildUser = NULL;
static void *testInfoDrawUser = NULL;

static void TestInfoBuildContent(GuiScreen *scr, GuiLayout *l, GameState *g,
                                 void *user) {
  (void)l;
  (void)g;
  testInfoBuildUser = user;
  Gui_AddSlotEx(scr, (Rectangle){0, 0, 32, 32}, &testInfoStack, 0, 0, NULL);
}

static void TestInfoDraw(GuiScreen *scr, GameState *g, void *user) {
  (void)scr;
  (void)g;
  testInfoDrawUser = user;
}

static bool TestInfoProvider(GameState *g, ItemId item, FluidId fluid, int mode,
                             RecipeInfoPage *out) {
  (void)g;
  (void)fluid;
  if (item != testInfoItem)
    return false;
  snprintf(out->header, sizeof(out->header), "%s",
           mode == 0 ? "Test Recipe" : "Test Usage");
  out->iconItem = item;
  RecipeInfo_Line(out, "mode %d", mode);
  out->buildContent = TestInfoBuildContent;
  out->drawOverride = TestInfoDraw;
  out->user = &testInfoMarker;
  return true;
}

static void QueueItem(const char *name) {
  ItemDef def = {0};
  def.name = name;
  def.displayName = name;
  def.icon = "";
  def.maxStack = 64;
  def.type = ITEM_TYPE_MATERIAL;
  Item_Register(def);
}

static void QueueFluidCell(const char *name, uint32_t capacity) {
  ItemDef def = {0};
  def.name = name;
  def.displayName = name;
  def.icon = "";
  def.maxStack = 1;
  def.type = ITEM_TYPE_CONSUMABLE;
  def.fluidCapacity = capacity;
  Item_Register(def);
}

static void GiveMain(ItemId id, uint64_t count) {
  for (int i = 0; i < INV_SLOTS && count > 0; i++) {
    if (game.mainInv[i].count != 0)
      continue;
    uint64_t take = count < 64 ? count : 64;
    game.mainInv[i] = (ItemStack){id, take, {0, 0}};
    count -= take;
  }
}

static void AddCraftRecipe(ItemId in, uint64_t inCount, ItemId out) {
  Recipe r = {0};
  snprintf(r.machine, sizeof(r.machine), "%s", RECIPE_MACHINE_CRAFTING_TABLE);
  r.inputs = malloc(sizeof(Ingredient));
  assert(r.inputs != NULL);
  r.inputs[0] =
      (Ingredient){.kind = INGREDIENT_ITEM, .item = in, .amount = inCount};
  r.inputCount = 1;
  r.outputs = calloc(1, sizeof(Ingredient));
  assert(r.outputs != NULL);
  r.outputs[0] =
      (Ingredient){.kind = INGREDIENT_ITEM, .item = out, .amount = 1};
  r.outputCount = 1;
  r.outputChance = calloc(1, 1);
  assert(r.outputChance != NULL);
  r.outputChance[0] = 100;
  Recipes_Register(r);
}

int main(void) {
  SetTraceLogLevel(LOG_NONE);
  SetConfigFlags(FLAG_WINDOW_HIDDEN);
  QueueItem("UiTest Input");
  QueueItem("UiTest Output");
  QueueFluidCell("UiTest Cell", 1000);
  memset(&game, 0, sizeof(game));
  RegistryCook_Disable();
  Game_Init(&game);
  memset(game.mainInv, 0, sizeof(game.mainInv));
  memset(game.craftInv, 0, sizeof(game.craftInv));
  game.cursorStack = (ItemStack){0};

  ItemId in = Item_FromName("UiTest Input");
  ItemId out = Item_FromName("UiTest Output");
  assert(in != ITEM_NONE && out != ITEM_NONE);
  AddCraftRecipe(in, 2, out);

  {
    ItemStack inv[4] = {0};
    uint64_t maxs = (uint64_t)ItemStack_Max(in);
    assert(maxs > 1);
    assert(CanAddToInventory(inv, 4, (ItemStack){in, maxs, {0, 0}}));
    assert(!CanAddToInventory(inv, 1, (ItemStack){in, maxs + 1, {0, 0}}));
    assert(StacksMatch((ItemStack){in, 1, {0, 0}}, (ItemStack){in, 5, {0, 0}}));
    assert(
        !StacksMatch((ItemStack){in, 1, {0, 0}}, (ItemStack){out, 1, {0, 0}}));
    assert(Inv_Add(inv, 4, (ItemStack){in, maxs + 36, {0, 0}}));
    assert(inv[0].count == maxs && inv[1].count == 36);
    assert(Inv_Add(inv, 4, (ItemStack){in, maxs - 36 + 2, {0, 0}}));
    assert(inv[1].count == maxs && inv[2].count == 2);
    ItemStack rest = (ItemStack){in, maxs + 3, {0, 0}};
    InvTransferInto(inv, 4, &rest);
    assert(rest.count == 0);
    assert(inv[2].count == maxs && inv[3].count == 5);
  }

  {
    GuiScreen screen;
    GuiScreen_Init(&screen, 10, 10, 800, 600, "Test");
    BuildInventoryScreen(&game, &screen);
    assert(screen.slotCount >= 9 + INV_SLOTS);
    int idx = -1;
    Vector2 inside = {screen.slots[0].rect.x + 1.0f,
                      screen.slots[0].rect.y + 1.0f};
    GuiSlot *sl = Gui_HitTest(&screen, inside, &idx);
    assert(sl == &screen.slots[0] && idx == 0);
    assert(Gui_HitTest(&screen, (Vector2){-100, -100}, NULL) == NULL);
    for (int i = 0; i < screen.slotCount; i++)
      assert(screen.slots[i].rect.width > 0 && screen.slots[i].rect.height > 0);
    GuiScreen_Free(&screen);

    GuiScreen_Init(&screen, 10, 10, 800, 600, "Bookmarks");
    BuildBookmarkListScreen(&game, &screen);
    assert(screen.slotCount >= 0);
    GuiScreen_Free(&screen);
  }

  ItemId cell = Item_FromName("UiTest Cell");
  FluidId water = Fluid_FromName("water");
  assert(cell != ITEM_NONE && water != FLUID_NONE);
  {
    GuiSlot list = {0};
    list.flags = GUI_SLOT_FLAG_FLUID_LIST;
    list.fluidEntry = water;
    game.cursorStack = (ItemStack){cell, 1, {0, 0}};
    assert(InvFluidCellClick(&game, &list, false, true));
    assert(game.cursorStack.fluid.id == water &&
           game.cursorStack.fluid.amount == 1000);
    assert(!InvFluidCellClick(&game, &list, true, false));
  }
  {
    GuiSlot ghost = {0};
    ghost.flags = GUI_SLOT_FLAG_FLUID_TANK;
    ghost.ghostFluid = (FluidStack){water, 200};
    game.cursorStack = (ItemStack){cell, 1, {0, 0}};
    assert(InvFluidCellClick(&game, &ghost, false, true));
    assert(game.cursorStack.fluid.id == water &&
           game.cursorStack.fluid.amount == 200);
  }
  {
    GuiSlot list = {0};
    list.flags = GUI_SLOT_FLAG_FLUID_LIST;
    list.fluidEntry = water;
    game.cursorStack = (ItemStack){0};
    game.hotbarSlot = 0;
    game.mainInv[MAIN_INV_SLOTS] = (ItemStack){cell, 1, {0, 0}};
    assert(InvFluidCellClick(&game, &list, false, true));
    assert(game.mainInv[MAIN_INV_SLOTS].fluid.id == water &&
           game.mainInv[MAIN_INV_SLOTS].fluid.amount == 1000);
    game.mainInv[MAIN_INV_SLOTS] = (ItemStack){0};
  }
  {
    GuiSlot list = {0};
    list.flags = GUI_SLOT_FLAG_FLUID_LIST;
    list.fluidEntry = water;
    game.cursorStack = (ItemStack){cell, 5, {0, 0}};
    assert(InvFluidCellClick(&game, &list, false, true));
    assert(game.cursorStack.count == 4 && game.cursorStack.fluid.amount == 0);
    int filled = 0;
    for (int i = 0; i < INV_SLOTS; i++)
      if (game.mainInv[i].id == cell && game.mainInv[i].fluid.id == water &&
          game.mainInv[i].fluid.amount == 1000)
        filled++;
    assert(filled == 1);
    game.cursorStack = (ItemStack){0};
  }
  {
    Vector3 pp = game.player.camera.position;
    int bx = (int)pp.x + 2, by = (int)pp.y, bz = (int)pp.z;
    BlockId drum = Block_FromName("Drum");
    assert(drum != BLOCK_AIR);
    World_SetBlock(&game.world, bx, by, bz, drum);
    for (int spin = 0; spin < 5000; spin++) {
      if (World_EnsureBlockState(&game.world, bx, by, bz) != NULL)
        break;
      World_Update(&game.world, pp);
    }
    assert(World_BlockStateSetFluid(&game.world, bx, by, bz, 0, FLUID_NONE, 0,
                                    8000));
    GuiSlot tank = {0};
    tank.flags = GUI_SLOT_FLAG_FLUID_TANK;
    tank.world = &game.world;
    tank.wx = bx;
    tank.wy = by;
    tank.wz = bz;
    tank.fluidTank = 0;
    FluidCapability fc = {0};
    assert(World_GetFluidCapability(&game.world, bx, by, bz, &fc));
    FluidStack fs = {0};
    U128 cap = 0;

    game.cursorStack = (ItemStack){cell, 1, {water, 400}};
    assert(InvFluidCellClick(&game, &tank, true, false));
    assert(game.cursorStack.fluid.amount == 0 &&
           game.cursorStack.fluid.id == FLUID_NONE);
    assert(FluidCap_Get(&fc, 0, &fs, &cap));
    assert(fs.id == water && fs.amount == 400);

    game.cursorStack = (ItemStack){cell, 1, {0, 0}};
    assert(InvFluidCellClick(&game, &tank, false, true));
    assert(game.cursorStack.fluid.id == water &&
           game.cursorStack.fluid.amount == 400);
    assert(FluidCap_Get(&fc, 0, &fs, &cap) && fs.amount == 0);

    assert(FluidCap_Add(&fc, 0, water, 100) == 100);
    game.cursorStack = (ItemStack){cell, 1, {water, 50}};
    assert(InvFluidCellClick(&game, &tank, true, false));
    assert(game.cursorStack.fluid.amount == 0);
    assert(FluidCap_Get(&fc, 0, &fs, &cap) && fs.amount == 150);

    ItemStack cellStack = {cell, 1, {water, 500}};
    GuiSlot cellSlot = {0};
    cellSlot.stack = &cellStack;
    ItemId outItem = ITEM_NONE;
    FluidId outFluid = FLUID_NONE;
    assert(RecipeView_SlotTarget(&cellSlot, NULL, &outItem, &outFluid));
    assert(outFluid == water && outItem == ITEM_NONE);
    for (int i = 0; i < arrlen(game.drops); i++)
      game.drops[i].active = false;
  }

  {
    const Recipe *r = Recipes_Get(Recipes_Count() - 1);
    assert(r != NULL);
    char missing[256];
    assert(!RecipeView_CanFill(&game, r, missing, sizeof(missing)));
    assert(strstr(missing, "Missing:") != NULL);
    GiveMain(in, 2);
    assert(RecipeView_CanFill(&game, r, missing, sizeof(missing)));
    assert(missing[0] == '\0');
    assert(RecipeView_FillBack(&game, r, false, missing, sizeof(missing)));
  }

  {
    Vector3 pp = game.player.camera.position;
    int mx = (int)pp.x + 3, my = (int)pp.y, mz = (int)pp.z;
    BlockId eid = BLOCK_AIR;
    for (BlockId b = 1; b < Block_Count() && eid == BLOCK_AIR; b++) {
      const MachineDef *cand = Block_GetMachineDef(b);
      if (cand != NULL && cand->fluidTankCount > 0 && cand->tickFn != NULL &&
          cand->buildGuiSlots == NULL && cand->multiblock == NULL)
        eid = b;
    }
    assert(eid != BLOCK_AIR);
    World_SetBlock(&game.world, mx, my, mz, eid);
    for (int spin = 0; spin < 5000; spin++) {
      if (World_EnsureBlockState(&game.world, mx, my, mz) != NULL)
        break;
      World_Update(&game.world, pp);
    }
    const MachineDef *em = Block_GetMachineDef(eid);
    assert(em != NULL && em->fluidTankCount > 0);
    assert(Gui_OpenMachine(&game, &game.world, mx, my, mz, em));
    GuiSlot *tankSlot = NULL;
    for (int i = 0; i < game.gui.slotCount && tankSlot == NULL; i++)
      if (game.gui.slots[i].flags & GUI_SLOT_FLAG_FLUID_TANK)
        tankSlot = &game.gui.slots[i];
    assert(tankSlot != NULL && tankSlot->world == &game.world);
    FluidCapability fc = {0};
    assert(World_GetFluidCapability(&game.world, mx, my, mz, &fc));
    assert(FluidCap_Ensure(&fc, em->fluidTankCount));
    assert(World_BlockStateSetFluid(&game.world, mx, my, mz,
                                    tankSlot->fluidTank, water, 300, 1000));
    game.cursorStack = (ItemStack){cell, 1, {0, 0}};
    assert(InvFluidCellClick(&game, tankSlot, false, true));
    assert(game.cursorStack.fluid.id == water &&
           game.cursorStack.fluid.amount == 300);
    GuiScreen_Clear(&game.gui);
    game.guiOpen = false;
    game.invOpen = false;
  }

  {
    GuiScreen listScreen;
    GuiScreen_Init(&listScreen, 0, 0, 400, 400, "Items");
    snprintf(game.guiSearch, sizeof(game.guiSearch), "water");
    BuildItemListScreen(&game, &listScreen);
    GuiSlot *fsl = NULL;
    for (int i = 0; i < listScreen.slotCount && fsl == NULL; i++)
      if (listScreen.slots[i].flags & GUI_SLOT_FLAG_FLUID_LIST)
        fsl = &listScreen.slots[i];
    assert(fsl != NULL);
    game.cursorStack = (ItemStack){cell, 1, {0, 0}};
    assert(InvFluidCellClick(&game, fsl, false, true));
    assert(game.cursorStack.fluid.id != FLUID_NONE);
    game.cursorStack = (ItemStack){0};
    GuiSlot_Click(fsl, &game.cursorStack, GUI_MOUSE_LEFT, &listScreen);
    assert(game.cursorStack.id != ITEM_NONE && game.cursorStack.count == 1);
    assert(Item_Get(game.cursorStack.id)->fluidCapacity > 0);
    assert(game.cursorStack.fluid.id == fsl->fluidEntry);
    assert(game.cursorStack.fluid.amount ==
           Item_Get(game.cursorStack.id)->fluidCapacity);
    game.cursorStack = (ItemStack){cell, 1, {0, 0}};
    GuiSlot_Click(fsl, &game.cursorStack, GUI_MOUSE_LEFT, &listScreen);
    assert(game.cursorStack.id != cell);
    assert(game.cursorStack.fluid.id == fsl->fluidEntry);
    GuiScreen_Free(&listScreen);
    game.guiSearch[0] = '\0';
  }

  {
    game.cursorStack = (ItemStack){cell, 1, {water, 700}};
    Game_DropGuiStack(&game, &game.cursorStack, true);
    assert(game.cursorStack.count == 0);
    DroppedItem *drop = NULL;
    for (int i = 0; i < arrlen(game.drops); i++)
      if (game.drops[i].active) {
        drop = &game.drops[i];
        break;
      }
    assert(drop != NULL);
    assert(drop->fluid.id == water && drop->fluid.amount == 700);
    drop->pos = game.player.camera.position;
    drop->vel = (Vector3){0, 0, 0};
    drop->pickupDelay = 0.0f;
    memset(game.mainInv, 0, sizeof(game.mainInv));
    Game_UpdateDrops(&game, 0.0f);
    bool found = false;
    for (int i = 0; i < INV_SLOTS; i++)
      if (game.mainInv[i].id == cell && game.mainInv[i].fluid.id == water &&
          game.mainInv[i].fluid.amount == 700)
        found = true;
    assert(found);
  }

  {
    BlockId conduitId = Block_FromName("Fluid Conduit");
    assert(conduitId != BLOCK_AIR);
    BlockType *ct = Block_GetType(conduitId);
    assert(ct != NULL && ct->onInteract != NULL);
    World w;
    World_Init(&w, 0);
    w.render_distance = 2;
    for (int i = 0; i < 300; i++)
      World_Update(&w, (Vector3){0, 0, 0});
    int x = 3, y = -20, z = 3;
    World_SetBlock(&w, x, y, z, conduitId);
    assert(World_EnsureBlockState(&w, x, y, z) != NULL);
    FluidId water = Fluid_FromName("water");
    assert(water != FLUID_NONE);
    ItemId cell = Item_FromName("Stick");
    assert(cell != ITEM_NONE);
    game.cursorStack = (ItemStack){cell, 1, {water, 1000}};
    assert(ct->onInteract(&w, x, y, z, &game));
    GuiSlot *fslot = &game.gui.slots[0];
    GuiSlot_Click(fslot, &game.cursorStack, GUI_MOUSE_LEFT, &game.gui);
    BlockState *fst = World_GetBlockState(&w, x, y, z);
    assert(fst != NULL);
    assert(BlockState_GetFluid(fst, "filter0", FLUID_NONE) == water);
    game.guiOpen = false;
    game.invOpen = false;
    GuiScreen_Free(&game.gui);
    World_Unload(&w);
  }

  {
    BlockId conduitId = Block_FromName("Fluid Conduit");
    assert(conduitId != BLOCK_AIR && Block_IsConnectable(conduitId));
    BlockId cableId = BLOCK_AIR;
    for (BlockId b = 1; b < Block_Count(); b++)
      if (Block_IsCable(b) && b != conduitId) {
        cableId = b;
        break;
      }
    assert(cableId != BLOCK_AIR);
    const Chunk *nb[3][3] = {0};
    Vector3 verts[512];
    Vector3 norms[512];
    float uvs[1024];
    unsigned char cols[2048];
    int vcount = 0;
    Connectable_PushMesh(verts, norms, uvs, cols, &vcount, nb, 0, 0, 0,
                         conduitId, 0.0f, 0.0f, 0.0f, 255, NULL);
    assert(vcount == 36);
    float thickness = Block_GetConnectThickness(conduitId);
    assert(thickness > 0.0f && thickness < 1.0f);
    float lo = (1.0f - thickness) / 2.0f, hi = 1.0f - lo;
    for (int i = 0; i < vcount; i++) {
      assert(verts[i].x >= lo && verts[i].x <= hi);
      assert(verts[i].y >= lo && verts[i].y <= hi);
      assert(verts[i].z >= lo && verts[i].z <= hi);
    }
  }

  {
    ItemId infoItem = Item_FromName("UiTest Input");
    assert(infoItem != ITEM_NONE);
    testInfoItem = infoItem;
    RecipeInfo_Register(TestInfoProvider);
    RecipeInfoPage pages[4];
    int n = RecipeInfo_BuildAll(&game, infoItem, FLUID_NONE, 0, pages, 4);
    assert(n == 1 && strcmp(pages[0].header, "Test Recipe") == 0);
    n = RecipeInfo_BuildAll(&game, infoItem, FLUID_NONE, 1, pages, 4);
    assert(n == 1 && strcmp(pages[0].header, "Test Usage") == 0);
    assert(RecipeInfo_BuildAll(&game, infoItem, FLUID_NONE, 0, pages, 1) == 1);
    assert(RecipeInfo_BuildAll(&game, infoItem, FLUID_NONE, 0, NULL, 0) == 1);
    assert(RecipeInfo_HasLeadingInfo(&game, infoItem, FLUID_NONE, 0));
    assert(pages[0].buildContent == TestInfoBuildContent);
    assert(pages[0].drawOverride == TestInfoDraw);
    assert(pages[0].user == &testInfoMarker);
    GuiScreen scr = {0};
    GuiLayout l = Gui_MakeLayout(800, 600);
    pages[0].buildContent(&scr, &l, &game, pages[0].user);
    assert(scr.slotCount == 1 && testInfoBuildUser == &testInfoMarker);
    pages[0].drawOverride(&scr, &game, pages[0].user);
    assert(testInfoDrawUser == &testInfoMarker);
    GuiScreen_Free(&scr);
    ItemId other = Item_FromName("UiTest Output");
    assert(RecipeInfo_BuildAll(&game, other, FLUID_NONE, 0, pages, 4) == 0);
  }

  {
    ItemId box = Item_FromName("ULV Mystery Box");
    assert(box != ITEM_NONE);
    RecipeInfoPage pages[4];
    assert(RecipeInfo_BuildAll(&game, box, FLUID_NONE, 0, pages, 4) == 0);
    int n = RecipeInfo_BuildAll(&game, box, FLUID_NONE, 1, pages, 4);
    assert(n == 1 && strcmp(pages[0].header, "Mystery Box") == 0);
    GuiScreen scr = {0};
    GuiLayout l = Gui_MakeLayout(800, 600);
    pages[0].buildContent(&scr, &l, &game, pages[0].user);
    assert(scr.slotCount > 0);
    pages[0].drawOverride(&scr, &game, pages[0].user);
    GuiScreen_Free(&scr);
    ItemId stone = Item_FromName("Stone Dust");
    assert(stone != ITEM_NONE);
    n = RecipeInfo_BuildAll(&game, stone, FLUID_NONE, 0, pages, 4);
    bool foundSource = false;
    for (int i = 0; i < n; i++)
      if (strcmp(pages[i].header, "Mystery Box") == 0) {
        foundSource = true;
        assert(pages[i].lastTab);
      }
    assert(foundSource);
    assert(!RecipeInfo_HasLeadingInfo(&game, stone, FLUID_NONE, 0));
    RecipeView_OpenTarget(&game, stone, FLUID_NONE, 0);
    assert(game.recipeView.open && game.recipeView.index > 0);
    game.recipeView.open = false;
  }

  {
    BlockId oreBlock = BLOCK_AIR;
    ItemId oreDrop = ITEM_NONE;
    for (BlockId b = 1; b < Block_Count(); b++)
      if (Block_MinerGatherable(b, &oreDrop) != NULL) {
        oreBlock = b;
        break;
      }
    assert(oreBlock != BLOCK_AIR && oreDrop != ITEM_NONE);
    ItemId drop = ITEM_NONE;
    assert(Block_MinerGatherable(Block_FromName("Stone"), &drop) == NULL);
    assert(Block_MinerGatherable(Block_FromName("Clay"), &drop) != NULL);
    assert(Block_MinerGatherable(Block_FromName("Kaolin Clay"), &drop) != NULL);
  }

  {
    MachineSlot slots[3] = {{.role = MACHINE_SLOT_INPUT},
                            {.role = MACHINE_SLOT_OUTPUT},
                            {.role = MACHINE_SLOT_AUX}};
    MachineDef m = {0};
    m.slots = slots;
    m.slotCount = 3;
    m.providenceSlot = MACHINE_PROVIDENCE_SLOT_ALWAYS;
    ItemStack preview[3] = {{in, 1, {0, 0}}, {out, 1, {0, 0}}, {in, 1, {0, 0}}};
    MachineDef filtered = {0};
    MachineSlot filteredSlots[3];
    MachineFluidTankDef filteredTanks[BLOCK_FLUID_TANKS_MAX];
    ItemStack filteredStacks[3];
    Recipe r = {0};
    assert(RecipeViewBuildFilteredDef(&r, &m, preview, &filtered, filteredSlots,
                                      filteredTanks, filteredStacks));
    assert(filtered.providenceSlot == MACHINE_PROVIDENCE_SLOT_NEVER);
    assert(filtered.slotCount == 2);
    assert(filteredSlots[0].role == MACHINE_SLOT_INPUT);
    assert(filteredSlots[1].role == MACHINE_SLOT_OUTPUT);
  }

  {
    MachineDef md = {0};
    snprintf(md.id, sizeof(md.id), "ui_test_machine");
    snprintf(md.name, sizeof(md.name), "UI Test Machine");
    md.recipeId = "ui_test_primary";
    md.extraRecipeIds[0] = "ui_test_extra";
    md.extraRecipeIdCount = 1;
    assert(Machine_Register(md));
    for (int k = 0; k < 2; k++) {
      Recipe r = {0};
      snprintf(r.machine, sizeof(r.machine), "%s",
               k == 0 ? "ui_test_primary" : "ui_test_extra");
      r.inputs = malloc(sizeof(Ingredient));
      assert(r.inputs != NULL);
      r.inputs[0] =
          (Ingredient){.kind = INGREDIENT_ITEM, .item = in, .amount = 1};
      r.inputCount = 1;
      r.outputs = calloc(1, sizeof(Ingredient));
      assert(r.outputs != NULL);
      r.outputs[0] =
          (Ingredient){.kind = INGREDIENT_ITEM, .item = out, .amount = 1};
      r.outputCount = 1;
      r.outputChance = calloc(1, 1);
      assert(r.outputChance != NULL);
      r.outputChance[0] = 100;
      Recipes_Register(r);
    }
    const MachineDef *reg = Machine_Find("ui_test_machine");
    assert(reg != NULL);
    assert(RecipeView_OpenMachine(&game, reg));
    int indices[16];
    int n = RecipeView_Indices(&game, indices, 16);
    bool sawPrimary = false, sawExtra = false;
    for (int i = 0; i < n; i++) {
      const Recipe *rr = Recipes_Get(indices[i]);
      if (rr == NULL)
        continue;
      if (strcmp(rr->machine, "ui_test_primary") == 0)
        sawPrimary = true;
      if (strcmp(rr->machine, "ui_test_extra") == 0)
        sawExtra = true;
    }
    assert(sawPrimary && sawExtra);
    game.recipeView.open = false;
  }

  {
    assert(Search_MatchRank("Steel Ingot", "steel ingot") == 0);
    assert(Search_MatchRank("Steel Ingot", "STEEL INGOT") == 0);
    assert(Search_MatchRank("Steel Ingot", "steel") == 1);
    assert(Search_MatchRank("Steel Ingot", "ingot") == 2);
    assert(Search_MatchRank("Steel Ingot", "ste ingot") == 2);
    assert(Search_MatchRank("Steel Ingot", "ingot steel") == 2);
    assert(Search_MatchRank("Steel Ingot", "stngt") == 3);
    assert(Search_MatchRank("Steel Ingot", "xyz") == -1);
    assert(Search_MatchRank("Steel Ingot", "") == 2);
    assert(Search_MatchRank("Steel Ingot", "  ste") == 1);
    assert(Search_MatchRank(NULL, "steel") == -1);
  }

  {
    char buf[32];
    Minimap_FormatTime(buf, sizeof(buf), 0);
    assert(strcmp(buf, "00:00:00") == 0);
    Minimap_FormatTime(buf, sizeof(buf), 59);
    assert(strcmp(buf, "00:00:59") == 0);
    Minimap_FormatTime(buf, sizeof(buf), 3661);
    assert(strcmp(buf, "01:01:01") == 0);
    Minimap_FormatTime(buf, sizeof(buf), 90061);
    assert(strcmp(buf, "25:01:01") == 0);
    Minimap_FormatTime(buf, sizeof(buf), 360000);
    assert(strcmp(buf, "100:00:00") == 0);
  }

  printf("ok\n");
  return 0;
}
