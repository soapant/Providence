#include "items.h"
#include "game.h"
#include "gui.h"
#include "module_init.h"
#include "recipes.h"
#include "save_io.h"
#include <stddef.h>
#include <string.h>

#define BACKPACK_SLOT_COUNT 54

typedef struct BackpackPayload {
  ItemStack slots[BACKPACK_SLOT_COUNT];
} BackpackPayload;

static ItemId backpackIdCached = ITEM_NONE;

static ItemId BackpackId(void) {
  if (backpackIdCached == ITEM_NONE)
    backpackIdCached = Item_FromName("Backpack");
  return backpackIdCached;
}

static bool Backpack_IsItem(ItemId id) {
  return id != ITEM_NONE && id == BackpackId();
}

static void BackpackSerialize(const void *payload, SaveBuf *buf) {
  const BackpackPayload *p = payload;
  for (int i = 0; i < BACKPACK_SLOT_COUNT; i++) {
    SaveBuf_U32(buf, (uint32_t)p->slots[i].id);
    SaveBuf_U64(buf, p->slots[i].count);
    SaveBuf_U32(buf, (uint32_t)p->slots[i].fluid.id);
    SaveBuf_U32(buf, p->slots[i].fluid.amount);
    SaveBuf_U32(buf, (uint32_t)p->slots[i].durability);
  }
}

static void BackpackDeserialize(void *payload, SaveCursor *cursor) {
  BackpackPayload *p = payload;
  for (int i = 0; i < BACKPACK_SLOT_COUNT; i++) {
    uint32_t v32 = 0;
    uint64_t v64 = 0;
    if (!SaveCursor_U32(cursor, &v32))
      return;
    p->slots[i].id = (ItemId)v32;
    if (!SaveCursor_U64(cursor, &v64))
      return;
    p->slots[i].count = v64;
    if (!SaveCursor_U32(cursor, &v32))
      return;
    p->slots[i].fluid.id = (FluidId)v32;
    if (!SaveCursor_U32(cursor, &v32))
      return;
    p->slots[i].fluid.amount = v32;
    if (!SaveCursor_U32(cursor, &v32))
      return;
    p->slots[i].durability = (uint16_t)v32;
  }
}

static const ItemInstanceKind backpackKind = {
    .name = "backpack",
    .payloadSize = sizeof(BackpackPayload),
    .serialize = BackpackSerialize,
    .deserialize = BackpackDeserialize,
};

static bool Backpack_TryOpen(GameState *game, ItemStack *stack) {
  if (game == NULL || stack == NULL || !Backpack_IsItem(stack->id))
    return false;
  BackpackPayload *payload = ItemInstance_Get("backpack", stack);
  if (payload == NULL)
    return false;
  GuiLayout l = Gui_MakeLayout(game->w, game->h);
  int rowStep = l.slotSize + l.pad;
  l.panelH += 3 * rowStep;
  l.panelY -= (3 * rowStep) / 2;
  if (l.panelY < 4)
    l.panelY = 4;
  l.contentY = l.panelY + l.pad + 20;
  l.mainY = l.contentY + 6 * rowStep + 8;
  l.panelH = (l.mainY - l.panelY) + 4 * rowStep + l.pad;
  GuiScreen_Clear(&game->gui);
  GuiScreen_Init(&game->gui, l.panelX, l.panelY, l.panelW, l.panelH,
                 "Backpack");
  game->gui.detached = true;
  game->gui.contentY = l.contentY;
  game->gui.mainY = l.mainY;
  game->gui.showItemList = true;
  Rectangle viewport = {(float)l.contentX, (float)l.contentY,
                        (float)(l.panelW - l.pad * 2),
                        (float)(l.mainY - l.contentY)};
  Gui_BeginScrollArea(&game->gui, viewport);
  int pad = GUI_SLOT_PAD;
  int step = GUI_SLOT_SIZE + pad;
  int maxCols = (int)((viewport.width + pad) / step);
  if (maxCols < 1)
    maxCols = 1;
  int maxRows = (int)((viewport.height + pad) / step);
  if (maxRows < 1)
    maxRows = 1;
  int total = BACKPACK_SLOT_COUNT;
  int cols = 1;
  while (cols * cols < total && cols < maxCols)
    cols++;
  if (total > 0 && (total + cols - 1) / cols > maxRows) {
    cols = (total + maxRows - 1) / maxRows;
    if (cols > maxCols)
      cols = maxCols;
    if (cols < 1)
      cols = 1;
  }
  for (int i = 0; i < total; i++) {
    int x = (int)viewport.x + (i % cols) * step;
    int y = (int)viewport.y + (i / cols) * step;
    Rectangle rect = {(float)x, (float)y, (float)l.slotSize,
                      (float)l.slotSize};
    Gui_AddSlotEx(&game->gui, rect, &payload->slots[i],
                  GUI_SLOT_FLAG_CONTAINER, i, NULL);
  }
  Gui_EndScrollArea(&game->gui);
  Gui_AppendInventory(&game->gui, game->mainInv, 36, l.mainX, l.mainY,
                      l.slotSize, l.pad);
  game->guiOpen = true;
  game->invOpen = true;
  EnableCursor();
  game->skipMouseDelta = true;
  return true;
}

static bool BackpackUse(Item *item, ItemStack *stack, GameState *game,
                        int button, bool holding) {
  (void)item;
  (void)holding;
  return button == ITEM_USE_RIGHT && Backpack_TryOpen(game, stack);
}

static void BackpackInit(void) {
  ItemInstance_RegisterKind(&backpackKind);
  static ItemDef def = {
      .name = "Backpack",
      .displayName = "Backpack",
      .icon = "assets/item/backpack.png",
      .maxStack = 1,
      .type = ITEM_TYPE_MATERIAL,
      .onUse = BackpackUse,
  };
  Item_Register(def);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, BackpackInit);

RECIPE_MODULE(BackpackRecipes, "crafting_table", VOLT_ULV) {
  recipe("8 Resin + 2 O Ring + 1 Steel Ring -> 1 Backpack");
}
